// Library Gamma 8 (Ares 0.C): bounty for kills (the killer's Bounty=, the
// victim's value by veterancy, enablers, enemies only, a negative value
// taking money, the display), SlamSound=, RandomCrateMoney=,
// FactoryPlant.Multiplier=, UnitLost.Suppress=; before the series gamemd's
// answers. The hooks (TechnoClass::RegisterDestruction, HouseClass's
// placing, CellClass's money crate, TechnoTypeClass::GetActualCost and
// GetRefund, FootClass::ReceiveDamage and Destroyed) are checked by the
// code review.

#include "w10a_world.h"
#include "fakes.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	static HouseTypeClass redType;
	static HouseTypeClass blueType;
	HouseClass & red = *new HouseClass;  // kept
	HouseClass & blue = *new HouseClass; // kept
	red.Type = &redType;
	red.ArrayIndex = 0;
	blue.Type = &blueType;
	blue.ArrayIndex = 1;
	UnitTypeClass & hunterType = *new UnitTypeClass("G8EHUNTER");   // kept
	UnitTypeClass & preyType = *new UnitTypeClass("G8EPREY");       // kept
	BuildingTypeClass & office = *new BuildingTypeClass("G8EOFFICE"); // kept
	WarheadTypeClass & quiet = *new WarheadTypeClass("G8EQUIET");   // kept
	WarheadTypeClass & loud = *new WarheadTypeClass("G8ELOUD");     // kept
	// The sound system up while the names are asked, so the sound has one
	// (as w10y_vox_test).
	int const started = AudioController::SystemStarted;
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	new VocClass("G8ESLAM"); // kept
	Check("the slam sound has a name", VocClass::FindIndex("G8ESLAM") >= 0);
	FakeUnit hunter;
	hunter.Type = &hunterType;
	hunter.Owner = &red;
	FakeUnit prey;
	prey.Type = &preyType;
	prey.Owner = &blue;
	FakeBuilding plant;
	plant.Type = &office;
	plant.Owner = &red;

	CCINIClass rules;
	rules.WriteString("G8EHUNTER", "Bounty", "yes");
	rules.WriteString("G8EPREY", "Bounty.Value", "100");
	rules.WriteString("G8EPREY", "Bounty.EliteValue", "300");
	rules.WriteString("G8EPREY", "FactoryPlant.Multiplier", "0.5");
	rules.WriteString("G8EOFFICE", "SlamSound", "G8ESLAM");
	rules.WriteString("G8EQUIET", "UnitLost.Suppress", "yes");
	auto read = [&](CCINIClass & ini) {
		Library::Read_Techno_Type(&hunterType, &ini);
		Library::Read_Techno_Type(&preyType, &ini);
		Library::Read_Techno_Type(&office, &ini);
		Library::Gamma8::Read_Economy_Warhead(&quiet, &ini);
		Library::Gamma8::Read_Economy_General(&ini);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read(rules);
	red.Balance = 1000;
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma7: no bounty", red.Balance, 1000);
	Check("gamma7: gamemd's slam, spread, plant bonus", Library::Gamma8::Slam_Sound(&plant, 7) == 7
		&& Library::Gamma8::Crate_Money_Spread(900) == 900 && Library::Gamma8::Plant_Bonus(&preyType, 0.6) == 0.6);
	Unsorted::CurrentFrame = 50;
	Library::Gamma8::Killed_By(&prey, &quiet);
	Check("gamma7: the unit lost said", !Library::Gamma8::Unit_Lost_Suppressed(&prey));

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	read(rules);
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma8: a rookie's value", red.Balance, 1100);
	prey.Veterancy = VeterancyStruct(1.0f);
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma8: a veteran's, Bounty.Value", red.Balance, 1200);
	prey.Veterancy = VeterancyStruct(2.0f);
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma8: an elite's own", red.Balance, 1500);
	Library::Gamma8::Give_Bounty(&hunter, &prey);
	CheckIs("gamma8: a killer without Bounty=yes earns nothing", blue.Balance, 0);
	red.Allies |= 1u << 1;
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma8: none for an ally", red.Balance, 1500);
	red.Allies = 0;
	int const texts = Library::Gamma7::Cash_Texts();
	Check("gamma8: not shown by default", texts == 0);

	CCINIClass map;
	map.WriteString("General", "BountyEnablers", "G8EOFFICE");
	map.WriteString("AudioVisual", "BountyDisplay", "yes");
	map.WriteString("G8EPREY", "Bounty.Value", "-50");
	map.WriteString("CrateRules", "RandomCrateMoney", "0");
	map.WriteString("G8EOFFICE", "SlamSound", "none");
	read(map);
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma8: an enabler not owned, none", red.Balance, 1500);
	red.OwnedBuildingTypes.Increment(office.ArrayIndex);
	Library::Gamma8::Give_Bounty(&prey, &hunter);
	CheckIs("gamma8: Bounty.Value resets the elite's, a negative takes", red.Balance, 1450);
	CheckIs("gamma8: shown", Library::Gamma7::Cash_Texts(), 1);
	CheckIs("gamma8: RandomCrateMoney=0", Library::Gamma8::Crate_Money_Spread(900), 0);
	CheckIs("gamma8: SlamSound=none", Library::Gamma8::Slam_Sound(&plant, 7), -1);

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	read(rules);
	CheckIs("gamma8: the type's slam", Library::Gamma8::Slam_Sound(&plant, 7), VocClass::FindIndex("G8ESLAM"));
	AudioController::SystemStarted = started;
	CheckIs("gamma8: another's gamemd's", Library::Gamma8::Slam_Sound(&hunter, 7), 7);
	CheckIs("gamma8: 900 by default", Library::Gamma8::Crate_Money_Spread(900), 900);
	Check("gamma8: half the bonus", std::fabs(Library::Gamma8::Plant_Bonus(&preyType, 0.6) - 0.8) < 1e-9
		&& Library::Gamma8::Plant_Bonus(&hunterType, 0.6) == 0.6);
	CCINIClass reverse;
	reverse.WriteString("G8EPREY", "FactoryPlant.Multiplier", "-1.0");
	read(reverse);
	Check("gamma8: reversed", std::fabs(Library::Gamma8::Plant_Bonus(&preyType, 0.6) - 1.4) < 1e-9);
	Library::Gamma8::Killed_By(&prey, &quiet);
	Check("gamma8: killed by a suppressing warhead, silent", Library::Gamma8::Unit_Lost_Suppressed(&prey));
	Check("gamma8: another victim not", !Library::Gamma8::Unit_Lost_Suppressed(&hunter));
	Unsorted::CurrentFrame = 51;
	Check("gamma8: another frame not", !Library::Gamma8::Unit_Lost_Suppressed(&prey));
	Library::Gamma8::Killed_By(&prey, &loud);
	Check("gamma8: another warhead said", !Library::Gamma8::Unit_Lost_Suppressed(&prey));
	Library::Clear();
	hunter.Owner = nullptr;
	prey.Owner = nullptr;
	plant.Owner = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
