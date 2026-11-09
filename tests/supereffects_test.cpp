// VERIFIES 0x53A090 (LightningStorm::RequestStop), VERIFIES 0x53A0E0
// (LightningStorm::HasDeferment), VERIFIES 0x53A100 (LightningStorm::IsActive),
// VERIFIES 0x53A110 (NukeFlash::IsFadingIn), VERIFIES 0x53A120
// (NukeFlash::IsFadingOut), VERIFIES 0x53B400 (PsyDom::Active), VERIFIES
// 0x53BAD0 (ChronoScreenEffect::Active) and VERIFIES 0x53BAE0
// (ChronoScreenEffect::IsActive). Expected values by hand from the
// pseudocode.
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	// Lightning storm.
	Check("fresh: not active, no deferment", !LightningStorm::IsActive() && !LightningStorm::HasDeferment() && !LightningStorm::TimeToEnd);
	LightningStorm::RequestStop();
	Check("RequestStop of no storm does nothing", !LightningStorm::TimeToEnd);
	LightningStorm::Deferment = 1;
	Check("a pending storm has a deferment", LightningStorm::HasDeferment());
	LightningStorm::Deferment = 0;
	LightningStorm::Active = true;
	Check("a running storm counts too, and is active", LightningStorm::HasDeferment() && LightningStorm::IsActive());
	LightningStorm::RequestStop();
	Check("RequestStop asks a running storm to end", LightningStorm::TimeToEnd);
	LightningStorm::Deferment = -5;
	LightningStorm::Active = false;
	Check("a negative deferment is none", !LightningStorm::HasDeferment());

	// Nuke flash.
	Check("flash inactive", !NukeFlash::IsFadingIn() && !NukeFlash::IsFadingOut());
	NukeFlash::Status = 1;
	Check("fading in", NukeFlash::IsFadingIn() && !NukeFlash::IsFadingOut());
	NukeFlash::Status = 2;
	Check("fading out", !NukeFlash::IsFadingIn() && NukeFlash::IsFadingOut());
	NukeFlash::Status = 3;
	Check("another status is neither", !NukeFlash::IsFadingIn() && !NukeFlash::IsFadingOut());

	// Psychic dominator.
	Check("dominator inactive", !PsyDom::Active());
	PsyDom::Status = 5;
	Check("dominator over still counts as active", PsyDom::Active());
	PsyDom::Status = 0;

	// Chrono screen effect.
	Check("chrono effect inactive", !ChronoScreenEffect::Active() && !ChronoScreenEffect::IsActive());
	ChronoScreenEffect::Status = -1;
	Check("chrono effect active", ChronoScreenEffect::Active() && ChronoScreenEffect::IsActive());

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
