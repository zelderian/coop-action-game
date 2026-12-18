#include "igruliaEnemyData.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/ConstructorHelpers.h"

UigruliaEnemyData::UigruliaEnemyData()
{
	// Лати: блискавка їх любить, вогонь по металу слабший
	DamageMultipliers.Add(igruliaTags::ElementLightning(), 1.5f);
	DamageMultipliers.Add(igruliaTags::ElementFire(), 0.6f);

	// Тимчасовий вигляд: стандартний манекен рушія
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"));
	Mesh = Manny.Object;

#define IGRULIA_ANIM(Field, Path) \
	{ \
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Finder(TEXT("/Game/Characters/Mannequins/Anims/" Path)); \
		Field = Finder.Object; \
	}
	IGRULIA_ANIM(MoveAnims.Idle, "Unarmed/MM_Idle");
	IGRULIA_ANIM(MoveAnims.Fall, "Unarmed/Jump/MM_Fall_Loop");
	IGRULIA_ANIM(MoveAnims.WalkForward, "Unarmed/Walk/MF_Unarmed_Walk_Fwd");
	IGRULIA_ANIM(MoveAnims.JogForward, "Unarmed/Jog/MF_Unarmed_Jog_Fwd");
	IGRULIA_ANIM(MoveAnims.WalkBack, "Unarmed/Walk/MF_Unarmed_Walk_Bwd");
	IGRULIA_ANIM(MoveAnims.JogBack, "Unarmed/Jog/MF_Unarmed_Jog_Bwd");
	IGRULIA_ANIM(MoveAnims.WalkLeft, "Unarmed/Walk/MF_Unarmed_Walk_Left");
	IGRULIA_ANIM(MoveAnims.JogLeft, "Unarmed/Jog/MF_Unarmed_Jog_Left");
	IGRULIA_ANIM(MoveAnims.WalkRight, "Unarmed/Walk/MF_Unarmed_Walk_Right");
	IGRULIA_ANIM(MoveAnims.JogRight, "Unarmed/Jog/MF_Unarmed_Jog_Right");
	IGRULIA_ANIM(GripPose, "Pistol/MF_Pistol_Idle_ADS");
	IGRULIA_ANIM(AttackClip.Sequence, "Unarmed/Attack/MM_Attack_01");
	IGRULIA_ANIM(SecondAttackClip.Sequence, "Unarmed/Attack/MM_Attack_02");
#undef IGRULIA_ANIM

	SecondAttackClip.Ready = 0.25f;
	SecondAttackClip.Hit = 0.42f;
	SecondAttackClip.End = 0.8f;
}
