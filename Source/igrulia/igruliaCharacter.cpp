// Copyright Epic Games, Inc. All Rights Reserved.

#include "igruliaCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "igrulia.h"
#include "AbilitySystemComponent.h"
#include "igruliaAttributeSet.h"
#include "igruliaPlayerState.h"
#include "igruliaGameMode.h"
#include "igruliaTags.h"
#include "igruliaDamage.h"
#include "igruliaMovementComponent.h"
#include "igruliaBalance.h"
#include "igruliaKael.h"
#include "igruliaLantern.h"
#include "igruliaNaomi.h"
#include "igruliaStatus.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"

AigruliaCharacter::AigruliaCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UigruliaMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // напарник не смикає камеру
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	JumpMaxCount = 2;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;
	// Камера над правим плечем: герой не закриває приціл
	CameraBoom->SocketOffset = FVector(0.f, 65.f, 75.f);

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	Kael = CreateDefaultSubobject<UigruliaKaelComponent>(TEXT("Kael"));
	Naomi = CreateDefaultSubobject<UigruliaNaomiComponent>(TEXT("Naomi"));
	Status = CreateDefaultSubobject<UigruliaStatusComponent>(TEXT("Status"));

	// Tick: кнопки героя в гравця, витривалість і нокаут на сервері
	PrimaryActorTick.bCanEverTick = true;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

UAbilitySystemComponent* AigruliaCharacter::GetAbilitySystemComponent() const
{
	// Мертве тіло вже без PlayerState, тому повертає nullptr і не приймає ударів
	if (const AigruliaPlayerState* PS = GetPlayerState<AigruliaPlayerState>())
	{
		return PS->GetAbilitySystemComponent();
	}
	return nullptr;
}

const UigruliaAttributeSet* AigruliaCharacter::GetAttributeSet() const
{
	if (const AigruliaPlayerState* PS = GetPlayerState<AigruliaPlayerState>())
	{
		return PS->GetAttributeSet();
	}
	return nullptr;
}

bool AigruliaCharacter::CanJumpInternal_Implementation() const
{
	const UigruliaMovementComponent* Move = Cast<UigruliaMovementComponent>(GetCharacterMovement());
	if (bCarrying)
	{
		return Super::CanJumpInternal_Implementation() && JumpCurrentCount == 0 && !Move->IsFalling(); // з лампадою лише звичайний стрибок
	}
	return Super::CanJumpInternal_Implementation() || (Move && Move->CanWallJump());
}

bool AigruliaCharacter::IsVulnerableMoment() const
{
	if (IsReviving() || !GetCharacterMovement()->IsMovingOnGround())
	{
		return true;
	}
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive())
			{
				return true;
			}
		}
	}
	return false;
}

void AigruliaCharacter::BeginPlay()
{
	Super::BeginPlay();

	DefaultWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	DefaultJumpMaxCount = JumpMaxCount;

	// Анімації ударів не тягнуть тіло вперед: рухом керує гравець
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
	}
}

void AigruliaCharacter::InitAbilityActorInfo()
{
	// Власник GAS - PlayerState, аватар (тіло) - цей персонаж
	if (AigruliaPlayerState* PS = GetPlayerState<AigruliaPlayerState>())
	{
		if (UAbilitySystemComponent* ASC = PS->GetAbilitySystemComponent())
		{
			ASC->InitAbilityActorInfo(PS, this);
		}
		ApplyHero();
	}
}

void AigruliaCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Сервер: тіло отримало гравця
	InitAbilityActorInfo();
	if (AigruliaPlayerState* PS = GetPlayerState<AigruliaPlayerState>())
	{
		PS->InitializeAbilitySystem();
	}
}

void AigruliaCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Клієнт: PlayerState прийшов з мережі
	InitAbilityActorInfo();
}

void AigruliaCharacter::Attack()
{
	if (!CanAct() || Kael->IsBlocking() || (GetHero() == EigruliaHero::Naomi && Naomi->Release()))
	{
		return; // заряджене заклинання вилетіло замість удару
	}
	if (IsAttackActive())
	{
		AttackBufferedUntil = GetWorld()->GetTimeSeconds() + 0.35;
		return;
	}

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->TryActivateAbilitiesByTag(FGameplayTagContainer(igruliaTags::AttackBasic()));
	}
}

void AigruliaCharacter::TestDamage()
{
	// Виконується там, де ввели команду (клієнт чи хост), і просить сервер змінити HP
	Server_TestDamage();
}

void AigruliaCharacter::Server_TestDamage_Implementation()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!ASC || LifeState == EigruliaLifeState::Dead)
	{
		return;
	}

	// Шкода йде тим самим шляхом, що й від ударів: ефект GE_Damage
	igruliaDamage::Apply(ASC, ASC, 25.f, igruliaTags::DamagePhysical());
}

void AigruliaCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaCharacter, LifeState);
	DOREPLIFETIME(AigruliaCharacter, bStunned);
	DOREPLIFETIME(AigruliaCharacter, bCarrying);
	DOREPLIFETIME(AigruliaCharacter, bVeiled);
	DOREPLIFETIME(AigruliaCharacter, BleedOutRemaining);
	DOREPLIFETIME(AigruliaCharacter, ReviveProgress);
	DOREPLIFETIME(AigruliaCharacter, CurrentReviver);
}

// ----- Стан життя (сервер) -----

void AigruliaCharacter::HandleHealthChanged(float OldValue, float NewValue)
{
	// Будь-яка шкода перериває підйом, який веде цей гравець
	if (NewValue < OldValue)
	{
		StopReviving();
	}

	if (NewValue <= 0.f && LifeState == EigruliaLifeState::Alive)
	{
		EnterDowned();
	}
}

void AigruliaCharacter::HandleDamageWhileDowned(float Damage)
{
	if (LifeState != EigruliaLifeState::Downed)
	{
		return;
	}

	BleedOutRemaining -= Damage * BleedOutSecondsPerDamage;
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s hit while downed, bleed-out %.1f s"), *GetName(), BleedOutRemaining);
	if (BleedOutRemaining <= 0.f)
	{
		Die();
	}
}

void AigruliaCharacter::EnterDowned()
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DOWNED for %.0f s"), *GetName(), BleedOutDuration);

	StopReviving();
	Status->Clear();
	Kael->ResetScythe();
	bStunned = false;
	LifeState = EigruliaLifeState::Downed;
	BleedOutRemaining = BleedOutDuration;
	ReviveProgress = 0.f;
	CurrentReviver = nullptr;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->CancelAllAbilities();
		ASC->AddLooseGameplayTag(igruliaTags::StateDowned(), 1, EGameplayTagReplicationState::TagOnly);
	}

	OnRep_LifeState(); // на сервері OnRep не викликається сам
	NotifyLifeStateChanged();
}

void AigruliaCharacter::ReviveFromDowned()
{
	if (LifeState != EigruliaLifeState::Downed)
	{
		return;
	}

	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s REVIVED by %s"), *GetName(), *GetNameSafe(CurrentReviver));

	if (CurrentReviver)
	{
		CurrentReviver->ReviveTarget = nullptr;
	}
	CurrentReviver = nullptr;
	ReviveProgress = 0.f;
	LifeState = EigruliaLifeState::Alive;

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->RemoveLooseGameplayTag(igruliaTags::StateDowned(), 1, EGameplayTagReplicationState::TagOnly);
		if (const UigruliaAttributeSet* Attributes = GetAttributeSet())
		{
			ASC->SetNumericAttributeBase(UigruliaAttributeSet::GetHealthAttribute(),
				Attributes->GetMaxHealth() * ReviveHealthFraction);
		}
	}

	OnRep_LifeState();
	NotifyLifeStateChanged();
}

void AigruliaCharacter::Die()
{
	if (LifeState == EigruliaLifeState::Dead)
	{
		return;
	}

	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DIED (waiting for revive)"), *GetName());

	StopReviving();
	if (CurrentReviver)
	{
		CurrentReviver->ReviveTarget = nullptr;
	}
	CurrentReviver = nullptr;
	ReviveProgress = 0.f;
	BleedOutRemaining = 0.f;
	LifeState = EigruliaLifeState::Dead;
	DeadOwnerState = GetPlayerState();

	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->CancelAllAbilities();
		ASC->RemoveLooseGameplayTag(igruliaTags::StateDowned(), 1, EGameplayTagReplicationState::TagOnly);
		ASC->AddLooseGameplayTag(igruliaTags::StateDead(), 1, EGameplayTagReplicationState::TagOnly);
	}

	OnRep_LifeState();

	if (AController* DeadController = GetController())
	{
		// Тіло лишається у світі. Камеру на живого напарника переводить PlayerController (UpdateSpectateTarget)
		DeadController->UnPossess();
	}

	NotifyLifeStateChanged();
}

void AigruliaCharacter::NotifyLifeStateChanged()
{
	if (AigruliaGameMode* GameMode = GetWorld()->GetAuthGameMode<AigruliaGameMode>())
	{
		GameMode->CheckTeamWipe();
	}
}

void AigruliaCharacter::OnRep_LifeState()
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][%s] %s life state %d"),
		HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"), *GetName(), static_cast<int32>(LifeState));
	ApplyLifeStateVisuals();
}

void AigruliaCharacter::ApplyLifeStateVisuals()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();

	switch (LifeState)
	{
	case EigruliaLifeState::Alive:
		Movement->MaxWalkSpeed = DefaultWalkSpeed;
		JumpMaxCount = DefaultJumpMaxCount;
		break;

	case EigruliaLifeState::Downed:
		// Однаково на сервері й клієнті, інакше рух буде смикатися
		Movement->MaxWalkSpeed = DownedWalkSpeed;
		JumpMaxCount = 0;
		StopJumping();
		break;

	case EigruliaLifeState::Dead:
		Movement->DisableMovement();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // профіль скидає це налаштування
		GetMesh()->SetSimulatePhysics(true);
		break;
	}
}

// ----- Підйом напарника -----

void AigruliaCharacter::ReviveHoldStart()
{
	Server_SetReviveHeld(true);
}

void AigruliaCharacter::ReviveHoldEnd()
{
	Server_SetReviveHeld(false);
}

void AigruliaCharacter::Server_SetReviveHeld_Implementation(bool bHeld)
{
	StopReviving();

	if (!bHeld || !IsAlive())
	{
		return;
	}

	// З лампадою в руках та сама кнопка ставить її на підлогу
	if (bCarrying)
	{
		if (AigruliaLantern* Lantern = AigruliaLantern::Find(GetWorld()))
		{
			Lantern->Drop();
		}
		return;
	}

	if (AigruliaCharacter* Target = FindDownedAllyInRange())
	{
		if (!Target->CurrentReviver)
		{
			ReviveTarget = Target;
			Target->CurrentReviver = this;
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s starts reviving %s"), *GetName(), *Target->GetName());
		}
	}
	else if (AigruliaLantern* Lantern = AigruliaLantern::Find(GetWorld()))
	{
		Lantern->TryPickUp(this);
	}
}

AigruliaCharacter* AigruliaCharacter::FindDownedAllyInRange() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return nullptr;
	}

	AigruliaCharacter* Best = nullptr;
	float BestDistSq = FMath::Square(ReviveRadius);
	for (APlayerState* OtherState : GameState->PlayerArray)
	{
		AigruliaCharacter* Other = OtherState ? OtherState->GetPawn<AigruliaCharacter>() : nullptr;
		if (!Other || Other == this || !Other->IsDowned())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(GetActorLocation(), Other->GetActorLocation());
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Other;
		}
	}
	return Best;
}

void AigruliaCharacter::StopReviving()
{
	if (ReviveTarget)
	{
		if (ReviveTarget->CurrentReviver == this)
		{
			UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s stops reviving %s"), *GetName(), *ReviveTarget->GetName());
			ReviveTarget->CurrentReviver = nullptr;
			ReviveTarget->ReviveProgress = 0.f;
		}
		ReviveTarget = nullptr;
	}
}

void AigruliaCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsLocallyControlled())
	{
		UigruliaMovementComponent* Movement = Cast<UigruliaMovementComponent>(GetCharacterMovement());
		Movement->bAttacking = IsAttackActive();
		Movement->bCasting = Naomi->IsEntering();
		if (IsAlive())
		{
			TickInput();
		}
	}
	if (!HasAuthority())
	{
		return;
	}

	if (bStunned)
	{
		StunLeft -= DeltaSeconds;
		bStunned = StunLeft > 0.f;
	}
	if (bVeiled)
	{
		VeilLeft -= DeltaSeconds;
		if (VeilLeft <= 0.f || !IsAlive())
		{
			SetVeil(0.f);
		}
	}
	StaminaQuiet += DeltaSeconds;
	const UigruliaAttributeSet* Attributes = GetAttributeSet();
	if (Attributes && IsAlive() && !Kael->IsBlocking() && StaminaQuiet > UigruliaBalance::Get().StaminaDelay
		&& Attributes->GetStamina() < Attributes->GetMaxStamina())
	{
		GetAbilitySystemComponent()->SetNumericAttributeBase(UigruliaAttributeSet::GetStaminaAttribute(),
			Attributes->GetStamina() + UigruliaBalance::Get().StaminaRegen * DeltaSeconds);
	}

	if (LifeState != EigruliaLifeState::Downed)
	{
		return;
	}

	// Підйом іде, поки напарник живий, поруч і тримає кнопку. Таймер кровотечі в цей час на паузі
	const bool bReviverValid = CurrentReviver
		&& CurrentReviver->IsAlive()
		&& CurrentReviver->ReviveTarget == this
		&& FVector::Dist(CurrentReviver->GetActorLocation(), GetActorLocation()) <= ReviveRadius * 1.25f;

	if (CurrentReviver && !bReviverValid)
	{
		CurrentReviver->StopReviving();
		CurrentReviver = nullptr;
		ReviveProgress = 0.f;
	}

	if (bReviverValid)
	{
		ReviveProgress += DeltaSeconds;
		if (ReviveProgress >= ReviveDuration)
		{
			ReviveFromDowned();
		}
		return;
	}

	BleedOutRemaining -= DeltaSeconds;
	if (BleedOutRemaining <= 0.f)
	{
		Die();
	}
}

void AigruliaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AigruliaCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AigruliaCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AigruliaCharacter::Look);

		// Атака: дія з Blueprint (IA_Attack) або запасні клавіші ЛКМ і F
		if (AttackAction)
		{
			EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &AigruliaCharacter::Attack);
		}
		else
		{
			PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AigruliaCharacter::Attack);
			PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &AigruliaCharacter::Attack);
		}

		// Підйом напарника: утримувати (IA_Revive) або запасна клавіша E
		if (ReviveAction)
		{
			EnhancedInputComponent->BindAction(ReviveAction, ETriggerEvent::Started, this, &AigruliaCharacter::ReviveHoldStart);
			EnhancedInputComponent->BindAction(ReviveAction, ETriggerEvent::Completed, this, &AigruliaCharacter::ReviveHoldEnd);
			EnhancedInputComponent->BindAction(ReviveAction, ETriggerEvent::Canceled, this, &AigruliaCharacter::ReviveHoldEnd);
		}
		else
		{
			PlayerInputComponent->BindKey(EKeys::E, IE_Pressed, this, &AigruliaCharacter::ReviveHoldStart);
			PlayerInputComponent->BindKey(EKeys::E, IE_Released, this, &AigruliaCharacter::ReviveHoldEnd);
		}
	}
	else
	{
		UE_LOG(Logigrulia, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AigruliaCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();
	if (Naomi->IsEntering())
	{
		return; // WASD зараз вводять руни
	}

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AigruliaCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AigruliaCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AigruliaCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AigruliaCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void AigruliaCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

// ----- Герой -----

EigruliaHero AigruliaCharacter::GetHero() const
{
	const AigruliaPlayerState* PS = GetPlayerState<AigruliaPlayerState>();
	return PS ? PS->GetHero() : EigruliaHero::None;
}

void AigruliaCharacter::ApplyHero()
{
	if (GetHero() == EigruliaHero::None)
	{
		return;
	}
	Kael->Refresh();
	Naomi->Refresh();

	// Тимчасово героїв розрізняє колір манекена
	const FLinearColor Color = GetHero() == EigruliaHero::Naomi ? FLinearColor(0.1f, 0.16f, 0.5f) : FLinearColor(0.35f, 0.03f, 0.04f);
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* Material = GetMesh()->CreateDynamicMaterialInstance(i))
		{
			Material->SetVectorParameterValue(TEXT("Paint Tint"), Color);
		}
	}
}

void AigruliaCharacter::TickInput()
{
	const APlayerController* PC = GetController<APlayerController>();
	if (!PC)
	{
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::LeftShift))
	{
		Cast<UigruliaMovementComponent>(GetCharacterMovement())->RequestDodge();
	}

	if (GetHero() == EigruliaHero::Kael)
	{
		Kael->SetBlocking(PC->IsInputKeyDown(EKeys::RightMouseButton));
		if (PC->WasInputKeyJustPressed(EKeys::Q))
		{
			Kael->ThrowOrRecall();
		}
		if (PC->WasInputKeyJustPressed(EKeys::LeftControl))
		{
			Kael->StepOrPlunge();
		}
		Kael->TickEnergyKey(PC->IsInputKeyDown(EKeys::R));
		if (PC->WasInputKeyJustPressed(EKeys::F))
		{
			Kael->DarkWave();
		}
		if (PC->WasInputKeyJustPressed(EKeys::C))
		{
			Kael->ShadowDash();
		}
	}
	else if (GetHero() == EigruliaHero::Naomi)
	{
		Naomi->SetEntering(PC->IsInputKeyDown(EKeys::LeftControl));
		const TPair<FKey, TCHAR> Runes[] = {
			{ EKeys::W, TEXT('U') }, { EKeys::S, TEXT('D') }, { EKeys::A, TEXT('L') }, { EKeys::D, TEXT('R') } };
		for (const TPair<FKey, TCHAR>& Rune : Runes)
		{
			if (PC->WasInputKeyJustPressed(Rune.Key))
			{
				Naomi->AddRune(Rune.Value);
			}
		}
		if (PC->WasInputKeyJustPressed(EKeys::RightMouseButton))
		{
			Naomi->Cancel();
		}
	}

	if (GetWorld()->GetTimeSeconds() < AttackBufferedUntil && !IsAttackActive())
	{
		AttackBufferedUntil = -1.0;
		Attack();
	}
}

bool AigruliaCharacter::IsAttackActive() const
{
	if (const UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.IsActive())
			{
				return true;
			}
		}
	}
	return false;
}

FigruliaAttackMove AigruliaCharacter::NextAttackMove()
{
	return GetHero() == EigruliaHero::Naomi ? Naomi->GetStaffMove() : Kael->NextMove();
}

FVector AigruliaCharacter::GetAimPoint() const
{
	FVector Eyes = GetActorLocation();
	FRotator View = GetBaseAimRotation();
	if (const APlayerController* PC = GetController<APlayerController>())
	{
		PC->GetPlayerViewPoint(Eyes, View);
	}
	// Починаємо на відстані героя: те, що між камерою і спиною, не рахується
	const FVector Start = Eyes + View.Vector() * FVector::Dist(Eyes, GetActorLocation());
	const FVector End = Eyes + View.Vector() * 6000.f;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HeroAim), false, this);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	return GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params) ? FVector(Hit.ImpactPoint) : End;
}

// ----- Бій -----

float AigruliaCharacter::GetStamina() const
{
	const UigruliaAttributeSet* Attributes = GetAttributeSet();
	return Attributes ? Attributes->GetStamina() : 0.f;
}

float AigruliaCharacter::GetSpeedScale() const
{
	if (bStunned)
	{
		return 0.1f;
	}
	return Status->GetSpeedScale() * (Kael->IsBlocking() ? UigruliaBalance::Get().BlockSpeed : 1.f);
}

void AigruliaCharacter::HandleAttackHits(int32 Count)
{
	if (GetHero() == EigruliaHero::Kael)
	{
		Kael->HandleHits(Count);
	}
}

void AigruliaCharacter::SpendStamina(float Amount)
{
	StaminaQuiet = 0.f;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UigruliaAttributeSet::GetStaminaAttribute(), GetStamina() - Amount);
	}
}

void AigruliaCharacter::HandleDodge()
{
	SpendStamina(UigruliaBalance::Get().DodgeCost);
	StopReviving();
	MakeInvulnerable(UigruliaBalance::Get().DodgeTime);
	Kael->HandleDodge();
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s dodges, stamina %.0f"), *GetName(), GetStamina());
}

void AigruliaCharacter::MakeInvulnerable(float Duration)
{
	InvulnerableUntil = FMath::Max(InvulnerableUntil, GetWorld()->GetTimeSeconds() + Duration);
}

void AigruliaCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (HasAuthority() && Cast<UigruliaMovementComponent>(GetCharacterMovement())->bPlunging)
	{
		Kael->HandlePlungeLanded();
	}
}

void AigruliaCharacter::SetVeil(float Duration)
{
	VeilLeft = Duration;
	if (bVeiled != (Duration > 0.f))
	{
		bVeiled = Duration > 0.f;
		UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s veil %s"), *GetName(), bVeiled ? TEXT("ON") : TEXT("OFF"));
		OnRep_Veiled();
	}
}

void AigruliaCharacter::OnRep_Veiled()
{
	// Заглушка, поки немає прозорого матеріалу: тіло затягує фіолетовою тінню
	UMaterialInstanceDynamic* Shade = nullptr;
	if (UMaterialInterface* Glow = bVeiled ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Enemies/M_EnemyGlow.M_EnemyGlow")) : nullptr)
	{
		Shade = UMaterialInstanceDynamic::Create(Glow, this);
		Shade->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.1f, 1.f));
	}
	GetMesh()->SetOverlayMaterial(Shade);
}

void AigruliaCharacter::InterruptAttack()
{
	AttackBufferedUntil = -1.0;
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->CancelAllAbilities();
	}
}

void AigruliaCharacter::Stun(float Duration)
{
	if (IsAlive())
	{
		bStunned = true;
		StunLeft = FMath::Max(StunLeft, Duration);
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			ASC->CancelAllAbilities();
		}
	}
}

float AigruliaCharacter::GetIncomingDamageScale(const FGameplayTagContainer& Types, const UAbilitySystemComponent* Attacker, float Damage)
{
	const float Scale = Status->GetDamageTakenScale();
	if (Types.HasTag(igruliaTags::DamageStatus()) || !IsAlive())
	{
		return Scale;
	}
	const AActor* Source = Attacker ? Attacker->GetAvatarActor() : nullptr;
	if (Source != this && GetWorld()->GetTimeSeconds() < InvulnerableUntil)
	{
		Kael->HandleEvade(Source);
		return 0.f; // ухилився
	}
	return Scale * Kael->TryBlock(Source, Damage * Scale);
}
