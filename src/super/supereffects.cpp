#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

// All of these globals start zeroed in the executable.
bool LightningStorm::Active = false;
int LightningStorm::Deferment = 0;
bool LightningStorm::TimeToEnd = false;
unsigned NukeFlash::Status = 0;
unsigned PsyDom::Status = 0;
int ChronoScreenEffect::Status = 0;

// gamemd 0x53A090 LightningStorm::RequestStop()
void LightningStorm::RequestStop()
{
	if (Active) {
		TimeToEnd = true;
	}
}

// gamemd 0x53A0E0 LightningStorm::HasDeferment()
bool LightningStorm::HasDeferment()
{
	if (!Active && Deferment < 1) {
		return false;
	}
	return true;
}

// gamemd 0x53A100 LightningStorm::IsActive() (?)
bool LightningStorm::IsActive()
{
	return Active;
}

// gamemd 0x53A110 NukeFlash::IsFadingIn()
bool NukeFlash::IsFadingIn()
{
	return Status == 1;
}

// gamemd 0x53A120 NukeFlash::IsFadingOut()
bool NukeFlash::IsFadingOut()
{
	return Status == 2;
}

// gamemd 0x53B400 PsyDom::Active()
bool PsyDom::Active()
{
	return Status != 0;
}

// gamemd 0x53BAD0 ChronoScreenEffect::Active()
bool ChronoScreenEffect::Active()
{
	return Status != 0;
}

// gamemd 0x53BAE0 ChronoScreenEffect::IsActive() (?)
bool ChronoScreenEffect::IsActive()
{
	return Status != 0;
}
