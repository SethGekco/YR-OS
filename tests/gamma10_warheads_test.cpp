// Library Gamma 10 (Ares 0.E): the warheads' durations, Sonar.Duration=,
// Flash.Duration=, NukeFlash.Duration= and DisableWeapons.Duration=. The
// hooks (BulletClass's detonation and NUKE ground path,
// TechnoClass::IsReadyToCloak and GetFireError) are checked by the code
// review.

#include "w10a_world.h"
#include "fakes.h"

#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "super/nukeflash.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void TestNukeFlash()
{
	WarheadTypeClass & nuke = *new WarheadTypeClass("NUKE"); // kept
	WarheadTypeClass & plain = *new WarheadTypeClass("G10WPLAIN"); // kept
	WarheadTypeClass & bright = *new WarheadTypeClass("G10WBRIGHT"); // kept
	CCINIClass rules;
	rules.WriteString("G10WBRIGHT", "NukeFlash.Duration", "45");

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Warhead_Type(&bright, &rules);
	Check("gamma9: gamemd's flash", Library::Gamma10::Nuke_Flash_Duration(&nuke) == -1
		&& !Library::Gamma10::Flash_Nuke(&nuke));

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_Warhead_Type(&bright, &rules);
	Check("gamma10: NUKE 30", Library::Gamma10::Nuke_Flash_Duration(&nuke) == 30);
	Check("gamma10: another 0", Library::Gamma10::Nuke_Flash_Duration(&plain) == 0);
	Check("gamma10: given 45", Library::Gamma10::Nuke_Flash_Duration(&bright) == 45);
	NukeFlash::Status = 0;
	Check("gamma10: 0, no flash", Library::Gamma10::Flash_Nuke(&plain) && NukeFlash::Status == 0);
	rules.WriteString("NUKE", "NukeFlash.Duration", "0");
	Library::Read_Warhead_Type(&nuke, &rules);
	Check("gamma10: NUKE turned off", Library::Gamma10::Nuke_Flash_Duration(&nuke) == 0);
	Library::Clear();
}

void TestDurations()
{
	UnitTypeClass & tankType = *new UnitTypeClass("G10WTANK"); // kept
	WarheadTypeClass & pulse = *new WarheadTypeClass("G10WPULSE"); // kept
	CCINIClass rules;
	rules.WriteString("G10WPULSE", "Sonar.Duration", "50");
	rules.WriteString("G10WPULSE", "DisableWeapons.Duration", "20");
	pulse.CellSpread = 1.0;
	FakeUnit tank;
	tank.Type = &tankType;
	tank.Location = CoordStruct{40 * 256 + 128, 40 * 256 + 128, 0};
	tank.IsAlive = true;
	tank.InLimbo = false;
	tank.Health = 100;
	Unsorted::CurrentFrame = 1000;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Warhead_Type(&pulse, &rules);
	Library::Gamma10::Apply_Durations(&pulse, CoordStruct{40 * 256 + 128, 40 * 256 + 128, 0}, nullptr, 10);
	Check("gamma9: nothing held", !Library::Gamma10::Sonar_Holds(&tank) && !Library::Gamma10::Weapons_Disabled(&tank));

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_Warhead_Type(&pulse, &rules);
	Library::Gamma10::Apply_Durations(&pulse, CoordStruct{41 * 256 + 128, 40 * 256 + 128, 0}, nullptr, 10);
	Check("gamma10: held within the spread", Library::Gamma10::Sonar_Holds(&tank)
		&& Library::Gamma10::Weapons_Disabled(&tank));
	Unsorted::CurrentFrame = 1020;
	Check("gamma10: the weapons back after 20", !Library::Gamma10::Weapons_Disabled(&tank)
		&& Library::Gamma10::Sonar_Holds(&tank));
	Unsorted::CurrentFrame = 1050;
	Check("gamma10: the sonar off after 50", !Library::Gamma10::Sonar_Holds(&tank));
	Library::Gamma10::Apply_Durations(&pulse, CoordStruct{45 * 256 + 128, 40 * 256 + 128, 0}, nullptr, 10);
	Check("gamma10: outside the spread", !Library::Gamma10::Sonar_Holds(&tank));
	// AttachEffect.PenetratesIronCurtain=: a curtained techno blocks the
	// warhead's effect unless it says yes.
	Check("gamma10: not curtained, not blocked", !Library::Gamma10::Effect_Blocked(&pulse, &tank));
	tank.IronCurtainTimer.Start(100);
	Check("gamma10: curtained, blocked", Library::Gamma10::Effect_Blocked(&pulse, &tank));
	rules.WriteString("G10WPULSE", "AttachEffect.PenetratesIronCurtain", "yes");
	Library::Read_Warhead_Type(&pulse, &rules);
	Check("gamma10: penetrating, not blocked", !Library::Gamma10::Effect_Blocked(&pulse, &tank));
	Library::Clear();
	Check("cleared", !Library::Gamma10::Sonar_Holds(&tank) && !Library::Gamma10::Effect_Blocked(&pulse, &tank));
	tank.IronCurtainTimer.Start(0);
	tank.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestNukeFlash();
	TestDurations();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
