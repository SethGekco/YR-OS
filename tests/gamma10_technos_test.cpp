// Library Gamma 10 (Ares 0.E): Chronoshift.Crushable= and
// ChronoInfantryCrush= (Chrono_Crushes), Promote.IncludePassengers=
// (Promote_Passengers) and SpyEffect.SabotageDelay= (Sabotage). The hooks
// (TeleportLocomotionClass::Clear_Landing, TechnoClass's update, Gamma 1's
// Spy_Effects) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

// BuildingClass::Flash draws with the owner's colours, which this world
// does not have; the flash asked for is kept instead.
class FlashBuilding : public FakeBuilding
{
public:
	void Flash(int duration) override
	{
		Flashed = duration;
	}
	int Flashed = -1;
};

void TestChrono()
{
	UnitTypeClass & tankType = *new UnitTypeClass("G10TTANK"); // kept
	UnitTypeClass & hardType = *new UnitTypeClass("G10THARD"); // kept
	InfantryTypeClass & manType = *new InfantryTypeClass("G10TMAN"); // kept
	CCINIClass rules;
	rules.WriteString("G10THARD", "Chronoshift.Crushable", "no");
	rules.WriteString("General", "ChronoInfantryCrush", "no");
	FakeUnit tank;
	tank.Type = &tankType;
	FakeUnit hard;
	hard.Type = &hardType;
	FakeInfantry man;
	man.Type = &manType;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&hardType, &rules);
	Library::Read_General(&rules);
	Check("gamma9: the occupant crushed", Library::Gamma10::Chrono_Crushes(&tank, &hard)
		&& Library::Gamma10::Chrono_Crushes(&man, &tank));

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Check("gamma10: unset, crushed", Library::Gamma10::Chrono_Crushes(&tank, &hard)
		&& Library::Gamma10::Chrono_Crushes(&man, &tank));
	Library::Read_Techno_Type(&hardType, &rules);
	Library::Read_General(&rules);
	Check("gamma10: Crushable=no, the arrival dies", !Library::Gamma10::Chrono_Crushes(&tank, &hard));
	Check("gamma10: infantry onto a tank dies", !Library::Gamma10::Chrono_Crushes(&man, &tank));
	Check("gamma10: a tank onto a tank as before", Library::Gamma10::Chrono_Crushes(&tank, &tank));
	Check("gamma10: a tank onto infantry as before", Library::Gamma10::Chrono_Crushes(&tank, &man));
	Library::Clear();
	Check("cleared", Library::Gamma10::Chrono_Crushes(&man, &tank));
	tank.Type = nullptr;
	hard.Type = nullptr;
	man.Type = nullptr;
}

void TestPromotion()
{
	UnitTypeClass & ifvType = *new UnitTypeClass("G10TIFV"); // kept
	InfantryTypeClass & gunType = *new InfantryTypeClass("G10TGUN"); // kept
	gunType.Trainable = true;
	InfantryTypeClass & stiffType = *new InfantryTypeClass("G10TSTIFF"); // kept
	stiffType.Trainable = false;
	CCINIClass rules;
	rules.WriteString("G10TIFV", "Promote.IncludePassengers", "yes");
	FakeUnit ifv;
	ifv.Type = &ifvType;
	FakeInfantry gun;
	gun.Type = &gunType;
	FakeInfantry stiff;
	stiff.Type = &stiffType;
	ifv.Passengers.FirstPassenger = &gun;
	gun.NextObject = &stiff;
	stiff.NextObject = nullptr;
	gun.Veterancy.SetElite(true);

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&ifvType, &rules);
	ifv.Veterancy.SetVeteran(true);
	Library::Gamma10::Promote_Passengers(&ifv);
	Check("gamma9: the passengers keep theirs", gun.Veterancy.IsElite());

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_Techno_Type(&ifvType, &rules);
	Library::Gamma10::Promote_Passengers(&ifv);
	Check("gamma10: the trainable passenger takes the rank, elite to veteran", gun.Veterancy.IsVeteran());
	Check("gamma10: an untrainable one keeps its", stiff.Veterancy.IsRookie());
	ifv.Veterancy.SetElite(true);
	Library::Gamma10::Promote_Passengers(&ifv);
	Check("gamma10: elite", gun.Veterancy.IsElite() && stiff.Veterancy.IsRookie());
	Library::Clear();
	ifv.Passengers.FirstPassenger = nullptr;
	gun.NextObject = nullptr;
	ifv.Type = nullptr;
	gun.Type = nullptr;
	stiff.Type = nullptr;
}

void TestSabotage()
{
	BuildingTypeClass & labType = *new BuildingTypeClass("G10TLAB"); // kept
	BuildingTypeClass & delayType = *new BuildingTypeClass("G10TDELAY"); // kept
	CCINIClass rules;
	rules.WriteString("G10TLAB", "SpyEffect.SabotageDelay", "120");
	rules.WriteString("G10TDELAY", "SpyEffect.SabotageDelay", "-1");
	FlashBuilding lab;
	lab.Type = &labType;
	FlashBuilding other;
	other.Type = &delayType;
	Unsorted::CurrentFrame = 500;
	RulesClass::Instance->C4Delay = 0.5;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_Techno_Type(&labType, &rules);
	Check("gamma9: no charge", !Library::Gamma10::Sabotage(&lab) && !lab.C4Applied && lab.Flashed == -1);

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Library::Read_Techno_Type(&labType, &rules);
	Library::Read_Techno_Type(&delayType, &rules);
	Check("gamma10: charged for 120", Library::Gamma10::Sabotage(&lab) && lab.C4Applied
		&& lab.C4Timer.GetTimeLeft() == 120);
	Check("gamma10: flashing for half of it", lab.Flashed == 60);
	Check("gamma10: below 0, C4Delay's 450", Library::Gamma10::Sabotage(&other) && other.C4Timer.GetTimeLeft() == 450);
	Check("gamma10: a running charge not lengthened", !Library::Gamma10::Sabotage(&other)
		|| other.C4Timer.GetTimeLeft() == 450);
	Library::Clear();
	lab.C4Applied = false;
	other.C4Applied = false;
	lab.Type = nullptr;
	other.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestChrono();
	TestPromotion();
	TestSabotage();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
