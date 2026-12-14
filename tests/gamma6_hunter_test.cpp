// Library Gamma 6 (Ares 0.7): the Hunter Seeker. Type=HunterSeeker (a new
// type: no gamemd kind, the AI fires it at no target), its EVA lines and
// Text.Ready= (TXT_RELEASE); the hunter ([Side] HunterSeeker=, or the
// weapon's HunterSeeker.Type=) and its launch sites ([SpecialWeapons]
// HSBuilding=, or HunterSeeker.Buildings=); its target (gamemd's hunter
// scan with HunterSeeker.Ignore=, SW.AffectsHouse= and
// HunterSeeker.RandomOnly=); and its flight ([General] HunterSeeker*=,
// a vehicle's HunterSeeker.*=). The launch (SuperClass::Launch through
// Gamma 1's new types), the detonation (UnitClass::Update) and the fly
// locomotor's hooks are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

int main()
{
	static World world;
	world.Reset();
	SideClass & allied = *new SideClass("G6HSALLIED"); // kept
	int const alliedIndex = SideClass::Array.FindItemIndex(&allied);
	UnitTypeClass & seeker = *new UnitTypeClass("G6HSEEKER"); // kept
	UnitTypeClass & other = *new UnitTypeClass("G6HSOTHER"); // kept
	UnitTypeClass & tank = *new UnitTypeClass("G6HSTANK"); // kept
	UnitTypeClass & spared = *new UnitTypeClass("G6HSSPARED"); // kept
	BuildingTypeClass & plug = *new BuildingTypeClass("G6HSPLUG"); // kept
	BuildingTypeClass & temple = *new BuildingTypeClass("G6HSTEMPLE"); // kept
	SuperWeaponTypeClass & hunt = *new SuperWeaponTypeClass("G6HSSW"); // kept
	SuperWeaponTypeClass & own = *new SuperWeaponTypeClass("G6HSOWN"); // kept
	seeker.HunterSeeker = true;
	other.HunterSeeker = true;
	seeker.FlightLevel = 600;
	other.FlightLevel = 600;
	CCINIClass rules;
	rules.WriteString("General", "HunterSeekerDetonateProximity", "150");
	rules.WriteString("General", "HunterSeekerDescendProximity", "700");
	rules.WriteString("General", "HunterSeekerAscentSpeed", "40");
	rules.WriteString("General", "HunterSeekerDescentSpeed", "50");
	rules.WriteString("General", "HunterSeekerEmergeSpeed", "6");
	rules.WriteString("SpecialWeapons", "HSBuilding", "G6HSPLUG");
	rules.WriteString("G6HSALLIED", "HunterSeeker", "G6HSEEKER");
	rules.WriteString("G6HSOTHER", "HunterSeeker.AscentSpeed", "25");
	rules.WriteString("G6HSOTHER", "HunterSeeker.DetonateProximity", "0");
	rules.WriteString("G6HSSPARED", "HunterSeeker.Ignore", "yes");
	rules.WriteString("G6HSSW", "Type", "HunterSeeker");
	rules.WriteString("G6HSOWN", "Type", "HunterSeeker");
	rules.WriteString("G6HSOWN", "HunterSeeker.Type", "G6HSOTHER");
	rules.WriteString("G6HSOWN", "HunterSeeker.Buildings", "G6HSTEMPLE");
	rules.WriteString("G6HSOWN", "HunterSeeker.RandomOnly", "yes");
	auto const read = [&]() {
		Library::Read_General(&rules);
		for (UnitTypeClass * type : {&seeker, &other, &tank, &spared}) {
			Library::Read_Techno_Type(type, &rules);
		}
		for (SuperWeaponTypeClass * type : {&hunt, &own}) {
			type->Type = 5;
			Library::Read_Super_Weapon_Type(type, &rules);
		}
	};

	HouseTypeClass & country = *new HouseTypeClass("G6HSLAND"); // kept
	HouseTypeClass & passive = *new HouseTypeClass("G6HSPASSIVE"); // kept
	passive.MultiplayPassive = true;
	HouseClass & mine = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass; // kept
	HouseClass & neutral = *new HouseClass; // kept
	mine.Type = &country;
	foe.Type = &country;
	neutral.Type = &passive;
	mine.SideIndex = alliedIndex;
	mine.ArrayIndex = 0;
	foe.ArrayIndex = 1;
	neutral.ArrayIndex = 2;
	HouseClass * houses[3] = {&mine, &foe, &neutral};
	LentArray<HouseClass *> lentHouses(HouseClass::Array, houses, 3);

	FakeUnit hunter;
	FakeUnit friendly;
	FakeUnit enemy;
	FakeUnit ignored;
	FakeUnit civilian;
	hunter.Type = &seeker;
	hunter.Owner = &mine;
	friendly.Type = &tank;
	friendly.Owner = &mine;
	enemy.Type = &tank;
	enemy.Owner = &foe;
	ignored.Type = &spared;
	ignored.Owner = &foe;
	civilian.Type = &tank;
	civilian.Owner = &neutral;
	int x = 5;
	for (FakeUnit * unit : {&hunter, &friendly, &enemy, &ignored, &civilian}) {
		Place(*unit, Centre(x, 5));
		++x;
	}
	TechnoClass * technos[5] = {&hunter, &friendly, &enemy, &ignored, &civilian};
	LentArray<TechnoClass *> lentTechnos(TechnoClass::Array, technos, 5);
	Randomizer random(9u);

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	read();
	Check("gamma5: no such type", Library::Gamma1::New_Kind(&hunt) == 0 && hunt.Type == 5);
	Check("gamma5: no hunter flight", Library::Gamma6::Hunter_Climb(&seeker, 500, 20, false) == 20);
	Check("gamma5: no hunter", Library::Gamma6::Hunter_Type(&hunt, &mine) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	Check("gamma6: a new type", Library::Gamma1::New_Kind(&hunt) == 5 && Library::Gamma1::Is_New_Type(&hunt)
		&& hunt.Type == -1);
	Check("gamma6: the AI fires it at no target", Library::Gamma2::AI_Targeting(&hunt) == Library::Gamma2::Targeting_NoTarget);
	Check("gamma6: EVA_HunterSeekerDetected", std::strcmp(Library::Gamma1::Eva_Detected(&hunt, ""), "EVA_HunterSeekerDetected") == 0);
	Check("gamma6: EVA_HunterSeekerReady", std::strcmp(Library::Gamma1::Eva_Ready(&hunt, ""), "EVA_HunterSeekerReady") == 0);
	Check("gamma6: EVA_HunterSeekerLaunched", std::strcmp(Library::Gamma6::Kind_Eva(&hunt, 2, ""), "EVA_HunterSeekerLaunched") == 0);
	Check("gamma6: Text.Ready= TXT_RELEASE", Library::Gamma6::Kind_Ready_Text(&hunt) != nullptr
		&& std::strcmp(Library::Gamma6::Kind_Ready_Text(&hunt), "TXT_RELEASE") == 0);
	Check("gamma6: the side's hunter", Library::Gamma6::Hunter_Type(&hunt, &mine) == &seeker);
	Check("gamma6: the weapon's own", Library::Gamma6::Hunter_Type(&own, &mine) == &other);
	Check("gamma6: HSBuilding=", Library::Gamma6::Hunter_Launcher(&hunt, &plug)
		&& !Library::Gamma6::Hunter_Launcher(&hunt, &temple));
	Check("gamma6: HunterSeeker.Buildings=", Library::Gamma6::Hunter_Launcher(&own, &temple)
		&& !Library::Gamma6::Hunter_Launcher(&own, &plug));

	Check("gamma6: the general flight", Library::Gamma6::Hunter_Flight(&seeker, Library::Gamma6::HunterDetonate) == 150
		&& Library::Gamma6::Hunter_Flight(&seeker, Library::Gamma6::HunterDescent) == 50);
	Check("gamma6: a vehicle's own", Library::Gamma6::Hunter_Flight(&other, Library::Gamma6::HunterAscent) == 25
		&& Library::Gamma6::Hunter_Flight(&other, Library::Gamma6::HunterDetonate) == 0
		&& Library::Gamma6::Hunter_Flight(&other, Library::Gamma6::HunterEmerge) == 6);
	Check("gamma6: climbing at HunterSeekerAscentSpeed", Library::Gamma6::Hunter_Climb(&seeker, 500, 20, false) == 40);
	Check("gamma6: emerging at HunterSeekerEmergeSpeed", Library::Gamma6::Hunter_Climb(&seeker, 500, 20, true) == 6);
	Check("gamma6: no further than wanted", Library::Gamma6::Hunter_Climb(&seeker, 3, 20, false) == 3);
	Check("gamma6: not a hunter, gamemd's climb", Library::Gamma6::Hunter_Climb(&tank, 500, 20, false) == 20);
	Check("gamma6: descending at HunterSeekerDescentSpeed", Library::Gamma6::Hunter_Descent(&seeker, 500, 25) == 50);
	Check("gamma6: diving within HunterSeekerDescendProximity",
		Library::Gamma6::Hunter_Flight_Level(&seeker, 600, 350, true) == 300);
	Check("gamma6: full height beyond it", Library::Gamma6::Hunter_Flight_Level(&seeker, 300, 900, true) == 600);
	Check("gamma6: taking off, gamemd's", Library::Gamma6::Hunter_Flight_Level(&seeker, 600, 350, false) == 600);

	SessionClass::Instance.GameMode = 0;
	bool onlyFoes = true;
	bool sawCivilian = false;
	for (int i = 0; i < 40; ++i) {
		TechnoClass * const target = Library::Gamma6::Hunter_Target(&hunter, &hunt, random);
		onlyFoes = onlyFoes && (target == &enemy || target == &civilian);
		sawCivilian = sawCivilian || target == &civilian;
	}
	Check("gamma6: enemies only, never an ignored type", onlyFoes && sawCivilian);
	mine.IsHumanPlayer = true;
	SessionClass::Instance.GameMode = 3;
	bool preferred = true;
	for (int i = 0; i < 20; ++i) {
		preferred = preferred && Library::Gamma6::Hunter_Target(&hunter, &hunt, random) == &enemy;
	}
	Check("gamma6: a human's hunter prefers a player's things", preferred);
	bool any = false;
	for (int i = 0; i < 40; ++i) {
		any = any || Library::Gamma6::Hunter_Target(&hunter, &own, random) == &civilian;
	}
	Check("gamma6: HunterSeeker.RandomOnly=, any", any);
	SessionClass::Instance.GameMode = 0;
	mine.IsHumanPlayer = false;

	Library::Clear();
	Check("cleared: none", Library::Gamma6::Hunter_Type(&hunt, &mine) == nullptr);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
