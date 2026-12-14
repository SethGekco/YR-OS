// Library Gamma 2 (Ares 0.2): the superweapons' general keys (SW.Range=,
// SW.CreateRadarEvent=, SW.AffectsHouse=, SW.AffectsTarget=,
// SW.Deferment=, SW.PostDependent=, PreClick=/PostClick=/PreDependent=
// hard-coded) and Type=SonarPulse's SW.Range=.

#include "w12n_common.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "radar/radareventclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <vector>

using namespace W12n;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

void TestKeys()
{
	SuperWeaponTypeClass & round = Super("G2SROUND", 1);
	SuperWeaponTypeClass & box = Super("G2SBOX", 1);
	SuperWeaponTypeClass & world = Super("G2SWORLD", 1);
	SuperWeaponTypeClass & plain = Super("G2SPLAIN", 1);
	CCINIClass ini;
	ini.WriteString("G2SROUND", "SW.Range", "3.5");
	ini.WriteString("G2SROUND", "SW.AffectsHouse", "team");
	ini.WriteString("G2SROUND", "SW.AffectsTarget", "land, Buildings");
	ini.WriteString("G2SROUND", "SW.Deferment", "45");
	ini.WriteString("G2SBOX", "SW.Range", "4,6");
	ini.WriteString("G2SBOX", "SW.AffectsHouse", "allies,ENEMIES");
	ini.WriteString("G2SBOX", "SW.AffectsTarget", "nonsense");
	ini.WriteString("G2SWORLD", "SW.Range", "-1");
	ini.WriteString("G2SWORLD", "SW.AffectsHouse", "none");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&round, &box, &world, &plain}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	CellStruct const centre{20, 20};
	Check("gamma1: the type's own range", !Library::Gamma2::In_Range(&round, centre, CellStruct{24, 20}, 2.0)
		&& Library::Gamma2::Deferment(&round, 7) == 7 && Library::Gamma2::House_Mask(&round, 7) == 7);

	Library::Select(Library::Id::Gamma2);
	for (SuperWeaponTypeClass * type : {&round, &box, &world, &plain}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("a radius", Library::Gamma2::In_Range(&round, centre, CellStruct{23, 20}, 1.0)
		&& Library::Gamma2::In_Range(&round, centre, CellStruct{22, 22}, 1.0)
		&& !Library::Gamma2::In_Range(&round, centre, CellStruct{24, 20}, 1.0)
		&& !Library::Gamma2::In_Range(&round, centre, CellStruct{23, 22}, 1.0));
	Check("beyond the 10 cells of CellSpread", Library::Gamma2::In_Range(&world, centre, CellStruct{200, 3}, 1.0));
	Check("a rectangle 4 wide, 6 high", Library::Gamma2::In_Range(&box, centre, CellStruct{18, 17}, 1.0)
		&& Library::Gamma2::In_Range(&box, centre, CellStruct{21, 22}, 1.0)
		&& !Library::Gamma2::In_Range(&box, centre, CellStruct{22, 20}, 1.0)
		&& !Library::Gamma2::In_Range(&box, centre, CellStruct{20, 23}, 1.0)
		&& !Library::Gamma2::In_Range(&box, centre, CellStruct{17, 20}, 1.0));
	Check("no key: the type's default", Library::Gamma2::In_Range(&plain, centre, CellStruct{22, 20}, 2.0)
		&& !Library::Gamma2::In_Range(&plain, centre, CellStruct{23, 20}, 2.0)
		&& Library::Gamma2::Range_Radius(&plain, 5.0) == 5.0 && Library::Gamma2::Range_Radius(&round, 5.0) == 3.5
		&& Library::Gamma2::Range_Radius(&box, 5.0) == 5.0);
	Check("SW.Deferment", Library::Gamma2::Deferment(&round, 7) == 45 && Library::Gamma2::Deferment(&plain, 7) == 7);
	using Library::Gamma2::Affects_Allies;
	using Library::Gamma2::Affects_Enemies;
	using Library::Gamma2::Affects_Owner;
	Check("SW.AffectsHouse: team, a list, none, the default",
		Library::Gamma2::House_Mask(&round, 0) == (Affects_Owner | Affects_Allies)
		&& Library::Gamma2::House_Mask(&box, 0) == (Affects_Allies | Affects_Enemies)
		&& Library::Gamma2::House_Mask(&world, 7) == 0 && Library::Gamma2::House_Mask(&plain, 7) == 7);
	Check("SW.AffectsTarget: a list, case blind; unknown words: the default",
		Library::Gamma2::Target_Mask(&round, 0) == (Library::Gamma2::Target_Land | Library::Gamma2::Target_Buildings)
		&& Library::Gamma2::Target_Mask(&box, 9) == 9);
	Library::Clear();
}

void TestMasks()
{
	using namespace Library::Gamma2;
	int const land = Target_Land;
	Check("no ground word: both; no thing word: all", Target_Allowed(Target_Infantry, true, AbstractType::Infantry)
		&& Target_Allowed(Target_Water, true, AbstractType::Building) && Target_Allowed(0, false, AbstractType::None));
	Check("land only", Target_Allowed(land, false, AbstractType::Unit) && !Target_Allowed(land, true, AbstractType::Unit));
	Check("land, buildings", Target_Allowed(land | Target_Buildings, false, AbstractType::Building)
		&& !Target_Allowed(land | Target_Buildings, false, AbstractType::Infantry)
		&& !Target_Allowed(land | Target_Buildings, false, AbstractType::None)
		&& !Target_Allowed(land | Target_Buildings, true, AbstractType::Building));
	Check("units: vehicles and aircraft; empty: no one", Target_Allowed(Target_Units, false, AbstractType::Aircraft)
		&& Target_Allowed(Target_Units, false, AbstractType::Unit) && !Target_Allowed(Target_Units, false, AbstractType::None)
		&& Target_Allowed(Target_Empty, false, AbstractType::None));

	HouseClass & firer = *new HouseClass; // kept
	HouseClass & friend_ = *new HouseClass;
	HouseClass & foe = *new HouseClass;
	firer.ArrayIndex = 1;
	friend_.ArrayIndex = 2;
	foe.ArrayIndex = 3;
	firer.Allies = 1u << 2;
	Check("owner", House_Allowed(Affects_Owner, &firer, &firer) && !House_Allowed(Affects_Allies, &firer, &firer));
	Check("allies", House_Allowed(Affects_Allies, &firer, &friend_) && !House_Allowed(Affects_Enemies, &firer, &friend_));
	Check("enemies", House_Allowed(Affects_Enemies, &firer, &foe) && !House_Allowed(Affects_Owner | Affects_Allies, &firer, &foe));
}

void TestClicks()
{
	SuperWeaponTypeClass & sphere = Super("G2SSPHERE", 3);
	SuperWeaponTypeClass & warp = Super("G2SWARP", 4);
	SuperWeaponTypeClass & named = Super("G2SNAMED", 4);
	SuperWeaponTypeClass & nuke = Super("G2SNUKE", 0);
	SuperWeaponTypeClass & sphere2 = Super("G2SSPHERE2", 3);
	sphere.PreClick = false;
	warp.PostClick = false;
	warp.PreDependent = 3;
	nuke.PreClick = true;
	nuke.PostClick = true;
	CCINIClass ini;
	ini.WriteString("G2SSPHERE2", "SW.PostDependent", "g2snamed");
	ini.WriteString("G2SSPHERE2", "SW.CreateRadarEvent", "yes");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&sphere, &warp, &named, &nuke, &sphere2}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("gamma1: the INI's", !sphere.PreClick && !warp.PostClick && nuke.PreClick && nuke.PostClick);
	HouseClass & house = *new HouseClass; // kept
	std::vector<SuperClass *> supers;
	for (int i = 0; i < SuperWeaponTypeClass::Array.Count; ++i) {
		SuperClass * const super = new SuperClass{}; // kept
		super->Type = SuperWeaponTypeClass::Array.Items[i];
		super->Owner = &house;
		house.Supers.AddItem(super);
		supers.push_back(super);
	}
	SuperClass * dependent = nullptr;
	Check("gamma1: gamemd's warp and PreDependent",
		Library::Gamma2::Post_Dependent(supers[sphere.ArrayIndex], 4) == 4
		&& !Library::Gamma2::Pre_Dependent(&house, dependent));

	Library::Select(Library::Id::Gamma2);
	for (SuperWeaponTypeClass * type : {&sphere, &warp, &named, &nuke, &sphere2}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Check("hard-coded: the chronosphere's first click, the warp's second",
		sphere.PreClick && !sphere.PostClick && warp.PostClick && !warp.PreClick && warp.PreDependent == -1
		&& !nuke.PreClick && !nuke.PostClick);
	int firstWarp = -1;
	for (int i = 0; i < SuperWeaponTypeClass::Array.Count && firstWarp == -1; ++i) {
		if (SuperWeaponTypeClass::Array.Items[i]->Type == 4) {
			firstWarp = i;
		}
	}
	Check("no SW.PostDependent: the first ChronoWarp", Library::Gamma2::Post_Dependent(supers[sphere.ArrayIndex], 4) == firstWarp);
	Check("then the warp's chronosphere is the one aimed",
		Library::Gamma2::Pre_Dependent(&house, dependent) && dependent == supers[sphere.ArrayIndex]);
	Check("SW.PostDependent", Library::Gamma2::Post_Dependent(supers[sphere2.ArrayIndex], 4) == named.ArrayIndex);
	Check("its own chronosphere", Library::Gamma2::Pre_Dependent(&house, dependent) && dependent == supers[sphere2.ArrayIndex]);
	Check("none aimed: the house's first chronosphere", Library::Gamma2::Pre_Dependent(&house, dependent)
		&& dependent != nullptr && dependent->Type->Type == 3 && dependent->Type->ArrayIndex <= sphere.ArrayIndex);

	int const events = RadarEventClass::Array.Count;
	Library::Gamma2::Fired(supers[sphere.ArrayIndex], CellStruct{5, 6});
	Check("no SW.CreateRadarEvent: no event", RadarEventClass::Array.Count == events);
	Library::Gamma2::Fired(supers[sphere2.ArrayIndex], CellStruct{5, 6});
	Check("SW.CreateRadarEvent: one at the cell", RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 13 && RadarEventClass::Array.Items[events]->MapCoords.X == 5
		&& RadarEventClass::Array.Items[events]->MapCoords.Y == 6);
	RadarEventClass::Array.Count = events;
	Library::Clear();
	for (SuperClass * super : supers) {
		super->Type = nullptr;
		super->Owner = nullptr;
	}
	house.Supers.Count = 0;
}

void TestSonar(World & world)
{
	SuperWeaponTypeClass & sonar = Super("G2SSONAR", 3);
	SuperWeaponTypeClass & whole = Super("G2SWHOLE", 3);
	CCINIClass ini;
	ini.WriteString("G2SSONAR", "Type", "SonarPulse");
	ini.WriteString("G2SSONAR", "SonarPulse.Range", "1");
	ini.WriteString("G2SSONAR", "SW.Range", "3");
	ini.WriteString("G2SWHOLE", "Type", "SonarPulse");
	ini.WriteString("G2SWHOLE", "SW.Range", "-1");
	ini.WriteString("G2SWHOLE", "SW.AffectsHouse", "all");
	ini.WriteString("G2SWHOLE", "SW.AffectsTarget", "land,water");
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	whole.Action = 5;
	Library::Read_Super_Weapon_Type(&sonar, &ini);
	Library::Read_Super_Weapon_Type(&whole, &ini);
	Check("the whole map: fired from the cameo", whole.Action == 0
		&& !Library::Gamma1::Cannot_Aim(&whole, CellStruct{0, 0}));

	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < 8; ++x) {
			world.At(x, y).Land = LandType::Water;
		}
	}
	HouseClass & firer = *new HouseClass; // kept
	HouseClass & foe = *new HouseClass;
	firer.ArrayIndex = 4;
	foe.ArrayIndex = 5;
	FakeTechno enemy(AbstractType::Unit);  // on water, 2 cells off
	FakeTechno own(AbstractType::Unit);    // on water, near
	FakeTechno far(AbstractType::Unit);    // on water, 4 cells off
	FakeTechno ashore(AbstractType::Unit); // an enemy, ashore, 3 cells off
	Place(enemy, Centre(5, 7));
	Place(own, Centre(5, 6));
	Place(far, Centre(1, 5));
	Place(ashore, Centre(8, 5));
	enemy.Owner = &foe;
	own.Owner = &firer;
	far.Owner = &foe;
	ashore.Owner = &foe;
	for (FakeTechno * techno : {&enemy, &own, &far, &ashore}) {
		techno->Cloakable = true;
		techno->CloakState = 2;
	}
	SuperClass super{};
	super.Type = &sonar;
	super.Owner = &firer;
	Unsorted::CurrentFrame = 100;
	Library::Gamma1::Launch_New_Type(&super, CellStruct{5, 5});
	Check("SW.Range, not SonarPulse.Range; enemies only; water only",
		enemy.Uncloaks == 1 && own.Uncloaks == 0 && far.Uncloaks == 0 && ashore.Uncloaks == 0);
	Check("SonarPulse.Delay: 60 frames by default", Library::Gamma1::Sonar_Holds(&enemy));
	Unsorted::CurrentFrame = 160;
	Library::Gamma1::Super_Types_Update(&firer);
	Check("then free", !Library::Gamma1::Sonar_Holds(&enemy));
	super.Type = &whole;
	Library::Gamma1::Launch_New_Type(&super, CellStruct{0, 0});
	Check("the whole map, as its keys allow", enemy.Uncloaks == 2 && own.Uncloaks == 1 && far.Uncloaks == 1
		&& ashore.Uncloaks == 1);
	Unsorted::CurrentFrame = 100;
	Library::Clear();
	super.Type = nullptr;
	super.Owner = nullptr;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < 8; ++x) {
			world.At(x, y).Land = LandType::Clear;
		}
	}
}

} // namespace

int main()
{
	static World world;
	TestKeys();
	TestMasks();
	TestClicks();
	TestSonar(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
