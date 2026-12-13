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
#include "igruliaGA_BasicAttack.h"
#include "Abilities/GameplayAbility.h"
#include "Engine/Engine.h"
#include "igruliaGE_Damage.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"

AigruliaCharacter::AigruliaCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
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

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// --- GAS ---
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	// Mixed: власник отримує повні дані ефектів, решта мінімум (рекомендовано для гравців)
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UigruliaAttributeSet>(TEXT("AttributeSet"));

	BasicAttackAbilityClass = UigruliaGA_BasicAttack::StaticClass();

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

UAbilitySystemComponent* AigruliaCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AigruliaCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Клієнт і сервер: власник і аватар - цей персонаж
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}

	// Смерть обробляє тільки сервер
	if (HasAuthority() && AbilitySystemComponent)
	{
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(
			UigruliaAttributeSet::GetHealthAttribute()).AddUObject(this, &AigruliaCharacter::OnHealthChanged);
	}
}

void AigruliaCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Сервер: повторна ініціалізація, коли з'явився контролер
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		// Видаємо навички тільки на сервері (власнику вони реплікуються самі)
		if (HasAuthority() && !bAbilitiesGranted && BasicAttackAbilityClass)
		{
			AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(BasicAttackAbilityClass, 1, INDEX_NONE, this));
			bAbilitiesGranted = true;
		}
	}
}

void AigruliaCharacter::OnRep_Controller()
{
	Super::OnRep_Controller();

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

void AigruliaCharacter::Attack()
{
	if (bDead)
	{
		return;
	}

	if (AbilitySystemComponent && BasicAttackAbilityClass)
	{
		AbilitySystemComponent->TryActivateAbilityByClass(BasicAttackAbilityClass);
	}
}

void AigruliaCharacter::TestDamage()
{
	// Виконується там, де ввели команду (клієнт чи хост), і просить сервер змінити HP
	Server_TestDamage();
}

void AigruliaCharacter::Server_TestDamage_Implementation()
{
	if (!AbilitySystemComponent || bDead)
	{
		return;
	}

	// Шкода йде тим самим шляхом, що й від ударів: ефект GE_Damage
	FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
	FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(UigruliaGE_Damage::StaticClass(), 1.f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(FGameplayTag::RequestGameplayTag(FName("Data.Damage")), -25.f);
		AbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
}

void AigruliaCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AigruliaCharacter, bDead);
}

void AigruliaCharacter::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s Health %.0f -> %.0f"),
		*GetName(), Data.OldValue, Data.NewValue);
	if (Data.NewValue <= 0.f)
	{
		Die();
	}
}

void AigruliaCharacter::Die()
{
	if (bDead)
	{
		return;
	}

	bDead = true;
	UE_LOG(Logigrulia, Log, TEXT("[TEST][SERVER] %s DIED, respawn in %.1f s"), *GetName(), RespawnDelay);
	OnRep_Dead(); // на сервері OnRep не викликається сам

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->AddLooseGameplayTag(FGameplayTag::RequestGameplayTag(FName("State.Dead")));
	}

	if (AController* DeadController = GetController())
	{
		DeadController->UnPossess();
		if (APlayerController* PlayerController = Cast<APlayerController>(DeadController))
		{
			// Камера лишається на тілі, поки йде відродження
			PlayerController->SetViewTarget(this);
		}

		// Через RespawnDelay GameMode створює нового персонажа на PlayerStart (з повним HP)
		TWeakObjectPtr<AController> WeakController(DeadController);
		FTimerHandle RespawnHandle;
		GetWorldTimerManager().SetTimer(RespawnHandle, FTimerDelegate::CreateLambda([WeakController]()
		{
			if (AController* Controller = WeakController.Get())
			{
				if (UWorld* World = Controller->GetWorld())
				{
					if (AGameModeBase* GameMode = World->GetAuthGameMode())
					{
						if (!Controller->GetPawn())
						{
							GameMode->RestartPlayer(Controller);
						}
					}
				}
			}
		}), RespawnDelay, false);
	}

	// Старе тіло зникає трохи пізніше за відродження
	SetLifeSpan(RespawnDelay + 5.f);
}

void AigruliaCharacter::OnRep_Dead()
{
	if (bDead)
	{
		UE_LOG(Logigrulia, Log, TEXT("[TEST][%s] %s ragdoll (OnRep_Dead)"),
			HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"), *GetName());
		GetCharacterMovement()->DisableMovement();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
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

		// Attack: ліва кнопка миші (запасна клавіша F). Пізніше перенесемо в Enhanced Input
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AigruliaCharacter::Attack);
		PlayerInputComponent->BindKey(EKeys::F, IE_Pressed, this, &AigruliaCharacter::Attack);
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
