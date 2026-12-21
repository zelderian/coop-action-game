#include "igruliaProfile.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* ProfileSlot = TEXT("Profile");
}

uint8 UigruliaProfile::LoadAbsorbed()
{
	const UigruliaProfile* Profile = Cast<UigruliaProfile>(UGameplayStatics::LoadGameFromSlot(ProfileSlot, 0));
	return Profile ? Profile->Absorbed : 0;
}

void UigruliaProfile::SaveAbsorbed(uint8 Absorbed)
{
	UigruliaProfile* Profile = NewObject<UigruliaProfile>();
	Profile->Absorbed = Absorbed;
	UGameplayStatics::SaveGameToSlot(Profile, ProfileSlot, 0);
}
