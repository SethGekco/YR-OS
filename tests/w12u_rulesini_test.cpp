// RulesClass: the difficulty, vehicle list, old team list, ground and
// multiplayer dialog readers; UnitClass: the scenario's [Units] (wave 12b, upper range).
// VERIFIES 0x674500
// VERIFIES 0x672360
// VERIFIES 0x672740
// VERIFIES 0x674000
// VERIFIES 0x7436E0
// VERIFIES 0x743270
// VERIFIES 0x671EA0
//
// Expected values by hand from the pseudocode and the disassembly. A
// value read as a float stays itself through the chopping float store; a
// percentage does not: "30%" reads as 30 * 0.01, the double just below
// 0.3, which the store chops to the float just below 0.3f (0.3f lies
// above 0.3). UnitClass is concrete since wave 21a: ReadINI makes the
// vehicle, which cannot be put down (Game::IsActive is off, so
// ObjectClass::Unlimbo refuses) and is deleted again; its line's follower
// index is kept, and the link pass over Array runs on whatever Array holds.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "team/teamtypeclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

using namespace W10a;

namespace {

std::string Read(INIClass & ini, char const * section, char const * key)
{
	char buffer[0x200] = {};
	ini.ReadString(section, key, "", buffer, sizeof(buffer));
	return buffer;
}

void TestDifficulties()
{
	RulesClass & rules = *RulesClass::Instance;
	for (DifficultyStruct & difficulty : rules.Difficulties) {
		difficulty = DifficultyStruct{};
		difficulty.FirepowerBias = 7.0;
	}
	CCINIClass ini;
	ini.WriteString("Easy", "FirePower", "1.5");
	ini.WriteString("Difficult", "Armor", "0.5");
	Check("difficulties: true", rules.Read_Difficulties(&ini));
	DifficultyStruct const & easy = rules.Difficulties[0];
	Check("easy: FirePower", easy.FirepowerBias == 1.5);
	Check("easy: the defaults", easy.ArmorBias == 1.0 && easy.GroundspeedBias == 1.0 && easy.BuildTimeBias == 1.0
		&& easy.RepairDelay == 0.02 && easy.BuildDelay == 0.03 && easy.DestroyWalls && !easy.BuildSlowdown);
	Check("normal: no section, untouched", rules.Difficulties[1].FirepowerBias == 7.0 && rules.Difficulties[1].ArmorBias == 0.0);
	Check("difficult: Armor", rules.Difficulties[2].ArmorBias == 0.5 && rules.Difficulties[2].FirepowerBias == 1.0);
}

void TestVehicleTypes()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	Check("vehicle types: no list", !rules.Read_VehicleTypes(&empty));
	int const before = UnitTypeClass::Array.Count;
	CCINIClass ini;
	ini.WriteString("VehicleTypes", "0", "W12UA");
	ini.WriteString("VehicleTypes", "1", "W12UB");
	ini.WriteString("VehicleTypes", "2", "w12ua");
	ini.WriteString("VehicleTypes", "3", "none");
	Check("vehicle types: a list", rules.Read_VehicleTypes(&ini));
	CheckIs("vehicle types: two made", UnitTypeClass::Array.Count, before + 2);
	Check("vehicle types: in list order", UnitTypeClass::Array.Count == before + 2
		&& std::strcmp(UnitTypeClass::Array.Items[before]->ID, "W12UA") == 0
		&& std::strcmp(UnitTypeClass::Array.Items[before + 1]->ID, "W12UB") == 0);
}

void TestOldTeams()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	Check("old teams: no list", !rules.Read_Teams_Obsolete(&empty));
	TeamTypeClass * const existing = new TeamTypeClass("W12UOLD");
	int const before = TeamTypeClass::Array.Count;
	CCINIClass ini;
	ini.WriteString("Teams", "0", "W12UOLD");
	ini.WriteString("Teams", "1", "W12UNEW");
	ini.WriteString("W12UOLD", "Priority", "4");
	ini.WriteString("W12UOLD", "Max", "2");
	ini.WriteString("W12UNEW", "Priority", "6");
	Check("old teams: a list", rules.Read_Teams_Obsolete(&ini));
	TeamTypeClass * const made = TeamTypeClass::FindByNameOrID("W12UNEW");
	CheckIs("old teams: one made", TeamTypeClass::Array.Count, before + 1);
	Check("old teams: the existing one read its section", existing->Priority == 4 && existing->Max == 2);
	Check("old teams: the new one read its section", made != nullptr && made->Priority == 6);
}

void TestGround()
{
	GroundType::Data const saved[12] = {
		GroundType::Array[0], GroundType::Array[1], GroundType::Array[2], GroundType::Array[3],
		GroundType::Array[4], GroundType::Array[5], GroundType::Array[6], GroundType::Array[7],
		GroundType::Array[8], GroundType::Array[9], GroundType::Array[10], GroundType::Array[11],
	};
	for (GroundType::Data & ground : GroundType::Array) {
		for (float & cost : ground.Cost) {
			cost = 0.25f;
		}
		ground.Buildable = true;
	}
	CCINIClass ini;
	ini.WriteString("Clear", "Foot", "0.5");
	ini.WriteString("Clear", "Track", "1.5");
	ini.WriteString("Clear", "Hover", "30%");
	ini.WriteString("Clear", "Amphibious", "-2");
	ini.WriteString("Clear", "Buildable", "yes");
	ini.WriteString("Water", "Float", "0.75");
	Check("ground: true", RulesClass::Instance->Read_LandCharacteristics(&ini));
	GroundType::Data const & clear = GroundType::Array[static_cast<int>(LandType::Clear)];
	Check("clear: Foot", clear.Cost[0] == 0.5f);
	Check("clear: Track at most 1", clear.Cost[1] == 1.0f);
	Check("clear: Wheel by default", clear.Cost[2] == 1.0f);
	Check("clear: Hover 30% chopped to the float below 0.3f", clear.Cost[3] == std::nextafter(0.3f, 0.0f));
	Check("clear: Winged always 1", clear.Cost[4] == 1.0f);
	Check("clear: Float, FloatBeach by default", clear.Cost[5] == 1.0f && clear.Cost[7] == 1.0f);
	Check("clear: Amphibious below 1 kept", clear.Cost[6] == -2.0f);
	Check("clear: Buildable", clear.Buildable);
	GroundType::Data const & water = GroundType::Array[static_cast<int>(LandType::Water)];
	Check("water: Float", water.Cost[5] == 0.75f && water.Cost[0] == 1.0f);
	Check("water: not Buildable by default", !water.Buildable);
	GroundType::Data const & road = GroundType::Array[static_cast<int>(LandType::Road)];
	Check("road: no section, untouched", road.Cost[0] == 0.25f && road.Cost[4] == 0.25f && road.Buildable);
	for (int i = 0; i < 12; ++i) {
		GroundType::Array[i] = saved[i];
	}
}

// The objects the [Units] tests share: never deleted.
struct UnitsFixture
{
	UnitsFixture()
	{
		std::strcpy(americans.PlainName, "Americans");
		std::strcpy(russians.PlainName, "Russians");
		americans.Type = &country;
		russians.Type = &country;
		americans.ArrayIndex = 0;
		russians.ArrayIndex = 1;
		std::strcpy(mtnk.ID, "MTNK");
		mtnk.Strength = 300;
		// Indexes, so a house can count a vehicle made of them
		// (HouseClass::AddTracking 0x4FF700).
		mtnk.ArrayIndex = 0;
		htnk.ArrayIndex = 1;
		std::strcpy(htnk.ID, "HTNK");
		htnk.Strength = 200;
		std::strcpy(tagType->ID, "01000003");
		tag->Type = tagType;
	}
	HouseTypeClass country;
	HouseClass americans;
	HouseClass russians;
	UnitTypeClass mtnk;
	UnitTypeClass htnk;
	TagTypeClass * tagType = new TagTypeClass;
	TagClass * tag = new TagClass;
};

// A live vehicle on the map at `where`.
void Place(FakeUnit & unit, UnitTypeClass * type, HouseClass * owner, CoordStruct const & where)
{
	unit.Type = type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.InLimbo = false;
	unit.Location = where;
}

void TestWriteUnits(UnitsFixture & fx)
{
	FakeUnit pulling;
	Place(pulling, &fx.mtnk, &fx.americans, CoordStruct{5 * 256 + 10, 6 * 256 + 200, 0});
	pulling.Health = 150;
	pulling.PrimaryFacing.SetCurrent(DirStruct{0x4000, 0});
	pulling.CurrentMission = Mission::Guard;
	pulling.Group = -1;
	pulling.RecruitableA = true;
	pulling.RecruitableB = false;
	FakeUnit limbo;
	Place(limbo, &fx.mtnk, &fx.americans, CoordStruct{256, 256, 0});
	limbo.InLimbo = true;
	FakeUnit dead;
	Place(dead, &fx.mtnk, &fx.americans, CoordStruct{256, 256, 0});
	dead.IsAlive = false;
	FakeUnit pulled;
	Place(pulled, &fx.htnk, &fx.russians, CoordStruct{2 * 256, 3 * 256, 0});
	pulled.Health = 200;
	pulled.PrimaryFacing.SetCurrent(DirStruct{0xFFC0, 0});
	pulled.CurrentMission = Mission::Hunt;
	pulled.AttachedTag = fx.tag;
	pulled.Veterancy.Veterancy = 1.0f;
	pulled.Group = 3;
	pulled.OnBridge = true;
	pulled.RecruitableA = false;
	pulled.RecruitableB = true;
	pulling.FollowerCar = &pulled;

	UnitClass * items[5] = {&pulling, &limbo, &dead, nullptr, &pulled};
	{
		LentArray<UnitClass *> lent(UnitClass::Array, items, 5);
		CCINIClass ini;
		ini.WriteString("Units", "9", "stale");
		UnitClass::WriteINI(&ini);
		CheckIs("write: two lines", ini.GetKeyCount("Units"), 2);
		Check("write: the old section went", Read(ini, "Units", "9").empty());
		Check("write: the puller", Read(ini, "Units", "0") == "Americans,MTNK,128,5,6,64,Guard,None,0,-1,0,4,1,0");
		Check("write: the pulled", Read(ini, "Units", "4") == "Russians,HTNK,256,2,3,0,Hunt,01000003,100,3,1,-1,0,1");
	}
	pulling.FollowerCar = nullptr;
	pulled.AttachedTag = nullptr;
}

void TestReadUnits(UnitsFixture & fx)
{
	FakeUnit a;
	FakeUnit b;
	FakeUnit c;
	a.FollowerCar = &b;
	b.FollowerCar = &c;
	c.FollowerCar = &a;
	UnitClass * items[3] = {&a, &b, &c};
	HouseClass * houses[2] = {&fx.americans, &fx.russians};
	HouseClass ** const savedHouses = HouseClass::ArrayItems;
	int const savedHouseCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	UnitTypeClass * types[1] = {&fx.mtnk};
	// The game registers its locomotor classes at start-up; the vehicle's
	// constructor makes the type's (Drive) and raises a COM error without
	// one, as the executable does (FIX UnitNewNoLocomotor).
	Platform_RegisterComClass(fx.mtnk.Locomotor, MakeStandInLocomotor);
	{
		LentArray<UnitClass *> lent(UnitClass::Array, items, 3);
		LentArray<UnitTypeClass *> lentTypes(UnitTypeClass::Array, types, 1);
		CCINIClass ini;
		ini.WriteString("Units", "0", "Americans,MTNK,256,5,5,64,Guard,None,0,-1,0,1,0,0");
		ini.WriteString("Units", "1", "Nobody,MTNK,256,5,5,64,Guard,None,0,-1,0,2,0,0");
		ini.WriteString("Units", "2", "Russians,NOPE,256,5,5,64,Guard,None,0,-1,0,0,0,0");
		// The lines are in the new format (x and y apart, then the
		// follower index as the eleventh field).
		int const savedFormat = ScenarioClass::NewINIFormat;
		ScenarioClass::NewINIFormat = 4;
		UnitClass::ReadINI(&ini);
		ScenarioClass::NewINIFormat = savedFormat;
		// Line 0 makes a vehicle that cannot be put down; line 1 names no
		// house and line 2 no type, so they read nothing more.
		CheckIs("read: the vehicle made is deleted again", UnitClass::Array.Count, 3);
		// Line 0's follower index (1) was read before the vehicle was
		// deleted: Array's first vehicle takes Array's second.
		Check("read: the first follows the second", a.FollowerCar == &b && b.IsFollowerCar);
		Check("read: no index for the others", b.FollowerCar == nullptr && c.FollowerCar == nullptr);
		Check("read: only the followed one is marked", !a.IsFollowerCar && !c.IsFollowerCar);

		// Library Delta 4 (Phobos 0.4): the index names a [Units] line
		// and only the lines' vehicles are paired; none was put down, so
		// the vehicles already there keep theirs.
		a.FollowerCar = &b;
		b.FollowerCar = &c;
		c.FollowerCar = &a;
		b.IsFollowerCar = false;
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		ScenarioClass::NewINIFormat = 4;
		UnitClass::ReadINI(&ini);
		ScenarioClass::NewINIFormat = savedFormat;
		Library::Clear();
		CheckIs("delta4 read: the vehicle made is deleted again", UnitClass::Array.Count, 3);
		Check("delta4 read: the others left as they were", a.FollowerCar == &b && b.FollowerCar == &c
			&& c.FollowerCar == &a && !a.IsFollowerCar && !b.IsFollowerCar && !c.IsFollowerCar);
		a.FollowerCar = nullptr;
		b.FollowerCar = nullptr;
		c.FollowerCar = nullptr;
	}
	HouseClass::ArrayItems = savedHouses;
	HouseClass::ArrayCount = savedHouseCount;
}

void TestMultiplayerDialog()
{
	RulesClass & rules = *RulesClass::Instance;
	CCINIClass empty;
	rules.Money = 77;
	Check("dialog: no section", !rules.Read_MultiplayerDialogSettings(&empty) && rules.Money == 77);
	rules.Shroud = true;
	rules.TechLevel = 5;
	rules.AllyChangeAllowed = true;
	CCINIClass ini;
	ini.WriteString("MultiplayerDialogSettings", "Money", "10000");
	ini.WriteString("MultiplayerDialogSettings", "AIDifficulty", "2");
	ini.WriteString("MultiplayerDialogSettings", "AIPlayers", "7");
	ini.WriteString("MultiplayerDialogSettings", "Crates", "yes");
	ini.WriteString("MultiplayerDialogSettings", "MCVRedeploys", "true");
	ini.WriteString("MultiplayerDialogSettings", "AllyChangeAllowed", "no");
	Check("dialog: true", rules.Read_MultiplayerDialogSettings(&ini));
	Check("dialog: Money", rules.Money == 10000);
	Check("dialog: AIDifficulty, AIPlayers", rules.AIDifficulty == 2 && rules.AIPlayers == 7);
	Check("dialog: an absent key keeps its value", rules.TechLevel == 5 && rules.Shroud);
	Check("dialog: Crates, MCVRedeploys", rules.Crates && rules.MCVRedeploys);
	Check("dialog: AllyChangeAllowed off", !rules.AllyChangeAllowed);
}

} // namespace

int main()
{
	static World world;
	TestDifficulties();
	TestVehicleTypes();
	TestOldTeams();
	TestGround();
	TestMultiplayerDialog();
	static UnitsFixture units;
	TestWriteUnits(units);
	TestReadUnits(units);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
