// Library Delta 3 (Phobos 0.3), batch d-6d: LimboDelivery
// (delta3limbo.cpp). Buildings delivered to limbo by a superweapon, with
// their IDs; what the house counts (its buildings, the type counts,
// FactoryPlant=, OrePurifier=, the power, in a campaign too); random
// deliveries by roll chances and weights; LimboKill= by ID and house;
// AutoDeath= of a delivered building. The buildings are fakes made through
// Limbo_Make (as CreateObject's Init: tracked); the hooks in
// SuperClass::Launch, UpdateSpySat, UpdateSuperWeaponsUnavailable, AISupers
// and HouseClass::Update are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <algorithm>
#include <cstdio>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace Library {
namespace Delta3 {
extern BuildingClass * (*Limbo_Make)(BuildingTypeClass *, HouseClass *);
extern void (*Limbo_Gone)(BuildingClass *);
} // namespace Delta3
} // namespace Library

namespace {

std::vector<BuildingClass *> made;
std::vector<BuildingClass *> gone;

BuildingClass * Make(BuildingTypeClass * type, HouseClass * house)
{
	FakeBuilding * const building = new FakeBuilding; // kept
	building->Type = type;
	building->Owner = house;
	building->IsAlive = true;
	building->InLimbo = true;
	building->IsOnMap = false;
	building->Health = type->Strength;
	house->AddTracking(building); // CreateObject's Init
	made.push_back(building);
	return building;
}

void Gone(BuildingClass * building)
{
	building->Owner->RemoveTracking(building); // the destructor's
	building->IsAlive = false;
	gone.push_back(building);
}

void Read(std::initializer_list<Library::Id> ids, CCINIClass & ini, std::initializer_list<TechnoTypeClass *> types,
	std::initializer_list<SuperWeaponTypeClass *> supers)
{
	Library::Clear();
	for (Library::Id id : ids) {
		Library::Select(id);
	}
	for (TechnoTypeClass * type : types) {
		Library::Read_Techno_Type(type, &ini);
	}
	for (SuperWeaponTypeClass * type : supers) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	Library::Read_General(&ini);
}

bool Has(HouseClass const & house, BuildingClass const * building)
{
	for (int i = 0; i < house.Buildings.Count; ++i) {
		if (house.Buildings.Items[i] == building) {
			return true;
		}
	}
	return false;
}

struct Houses
{
	HouseClass & Own = *new HouseClass;   // kept
	HouseClass & Enemy = *new HouseClass; // kept
	Houses()
	{
		HouseTypeClass & land = *new HouseTypeClass("D3LLAND"); // kept
		Own.Type = Enemy.Type = &land;
		Own.ArrayIndex = 0;
		Enemy.ArrayIndex = 2;
	}
};

void TestDelivery()
{
	BuildingTypeClass & plantType = *new BuildingTypeClass("D3LPLANT"); // kept
	plantType.Strength = 1000;
	plantType.Power = 100;
	BuildingTypeClass & labType = *new BuildingTypeClass("D3LLAB"); // kept
	labType.Strength = 500;
	labType.FactoryPlant = true;
	labType.UnitsCostBonus = 0.5;
	labType.OrePurifier = true;
	SuperWeaponTypeClass & deliver = *new SuperWeaponTypeClass("D3LDELIVER"); // kept
	SuperWeaponTypeClass & kill = *new SuperWeaponTypeClass("D3LKILL");       // kept
	SuperWeaponTypeClass & killEnemy = *new SuperWeaponTypeClass("D3LKILLE"); // kept
	SuperWeaponTypeClass & dice = *new SuperWeaponTypeClass("D3LDICE");       // kept
	SuperWeaponTypeClass & even = *new SuperWeaponTypeClass("D3LEVEN");       // kept
	CCINIClass ini;
	ini.WriteString("D3LDELIVER", "LimboDelivery.Types", "D3LPLANT, D3LLAB");
	ini.WriteString("D3LDELIVER", "LimboDelivery.IDs", "1, 2");
	ini.WriteString("D3LKILL", "LimboKill.IDs", "1");
	ini.WriteString("D3LKILLE", "LimboKill.IDs", "2");
	ini.WriteString("D3LKILLE", "LimboKill.Affects", "enemies");
	ini.WriteString("D3LDICE", "LimboDelivery.Types", "D3LPLANT, D3LLAB");
	ini.WriteString("D3LDICE", "LimboDelivery.IDs", "7, 8");
	ini.WriteString("D3LDICE", "LimboDelivery.RollChances", "100%, 0%, 1.0");
	ini.WriteString("D3LDICE", "LimboDelivery.RandomWeights", "0, 1");
	ini.WriteString("D3LEVEN", "LimboDelivery.Types", "D3LPLANT");
	ini.WriteString("D3LEVEN", "LimboDelivery.RollChances", "100%, 100%");
	auto const types = {static_cast<TechnoTypeClass *>(&plantType), static_cast<TechnoTypeClass *>(&labType)};
	auto const supers = {&deliver, &kill, &killEnemy, &dice, &even};
	Houses houses;
	HouseClass & own = houses.Own;
	HouseClass & enemy = houses.Enemy;
	SuperClass & ours = *new SuperClass(&deliver, &own);      // kept
	SuperClass & theirs = *new SuperClass(&deliver, &enemy);  // kept
	SuperClass & killer = *new SuperClass(&kill, &own);       // kept
	SuperClass & hunter = *new SuperClass(&killEnemy, &own);  // kept
	SuperClass & roller = *new SuperClass(&dice, &own);       // kept
	SuperClass & evener = *new SuperClass(&even, &own);       // kept
	auto const make = Library::Delta3::Limbo_Make;
	auto const go = Library::Delta3::Limbo_Gone;
	Library::Delta3::Limbo_Make = &Make;
	Library::Delta3::Limbo_Gone = &Gone;

	Read({Library::Id::Delta2}, ini, types, supers);
	Library::Delta3::Super_Launched(&ours);
	Check("Delta2: nothing delivered", made.empty() && own.Buildings.Count == 0);

	Read({Library::Id::Delta3}, ini, types, supers);
	own.RecheckPower = false;
	Library::Delta3::Super_Launched(&ours);
	Check("both delivered to the firing house", made.size() == 2 && own.Buildings.Count == 2);
	BuildingClass * const plant = made[0];
	BuildingClass * const lab = made[1];
	Check("in limbo, known as delivered", plant->InLimbo && Library::Delta3::Limbo_Delivered(plant)
		&& Library::Delta3::Limbo_Delivered(lab));
	Check("their IDs", Library::Delta3::Limbo_Count(&own, 1) == 1 && Library::Delta3::Limbo_Count(&own, 2) == 1);
	Check("counted as the house's (owned and active)", own.OwnedBuildingTypes.GetItemCount(plantType.ArrayIndex) == 1
		&& own.ActiveBuildingTypes.GetItemCount(plantType.ArrayIndex) == 1);
	Check("FactoryPlant= lowers the costs", own.CostUnitsMult == 0.5f);
	CheckIs("OrePurifier= counted", own.NumOrePurifiers, 1);
	Check("power, tech tree, radar rechecked", own.RecheckPower && own.RecheckTechTree && own.RecheckRadar);

	// The power, in a campaign the player's house too (0.3.0.1).
	int const mode = SessionClass::Instance.GameMode;
	HouseClass * const player = HouseClass::CurrentPlayer;
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
	own.IsHumanPlayer = true;
	HouseClass::CurrentPlayer = &own;
	own.UpdatePower();
	CheckIs("the delivered plant's power", own.PowerOutput, 100);
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	own.UpdatePower();
	CheckIs("in a skirmish too", own.PowerOutput, 100);
	SessionClass::Instance.GameMode = mode;
	HouseClass::CurrentPlayer = player;
	own.IsHumanPlayer = false;

	Library::Delta3::Super_Launched(&theirs);
	Check("the enemy's own pair", made.size() == 4 && enemy.Buildings.Count == 2);
	BuildingClass * const enemyLab = made[3];

	// LimboKill=.
	Library::Delta3::Super_Launched(&killer);
	Check("LimboKill.IDs=1: the firing house's plant gone", gone.size() == 1 && gone[0] == plant
		&& !Has(own, plant) && !Library::Delta3::Limbo_Delivered(plant));
	Check("its counts lost", own.OwnedBuildingTypes.GetItemCount(plantType.ArrayIndex) == 0
		&& own.ActiveBuildingTypes.GetItemCount(plantType.ArrayIndex) == 0);
	Check("Affects=self (default): the enemy's ID 1 kept", Library::Delta3::Limbo_Count(&enemy, 1) == 1);
	Library::Delta3::Super_Launched(&hunter);
	Check("Affects=enemies: the enemy's ID 2 gone", gone.size() == 2 && gone[1] == enemyLab
		&& Library::Delta3::Limbo_Count(&enemy, 2) == 0);
	Check("its plant and purifier lost", enemy.CostUnitsMult == 1.0f && enemy.NumOrePurifiers == 0);
	Check("the firing house's ID 2 kept", Library::Delta3::Limbo_Count(&own, 2) == 1 && Has(own, lab));

	// Random deliveries.
	std::size_t const before = made.size();
	Library::Delta3::Super_Launched(&roller);
	Check("100%, 0%, 1.0 rolls with RandomWeights=0,1: two labs", made.size() == before + 2
		&& made[before]->Type == &labType && made[before + 1]->Type == &labType);
	Check("with the lab's ID", Library::Delta3::Limbo_Count(&own, 8) == 2 && Library::Delta3::Limbo_Count(&own, 7) == 0);
	Library::Delta3::Super_Launched(&evener);
	Check("rolls without weights: one each (no ID)", made.size() == before + 4
		&& Library::Delta3::Limbo_Count(&own, -1) == 2);

	Library::Clear();
	Library::Delta3::Limbo_Make = make;
	Library::Delta3::Limbo_Gone = go;
	for (BuildingClass * building : made) {
		building->InLimbo = true;
	}
	own.Buildings.Clear();
	enemy.Buildings.Clear();
	own.FactoryPlants.Clear();
	enemy.FactoryPlants.Clear();
	made.clear();
	gone.clear();
}

void TestAutoDeath()
{
	BuildingTypeClass & beaconType = *new BuildingTypeClass("D3LBEACON"); // kept
	beaconType.Strength = 100;
	SuperWeaponTypeClass & call = *new SuperWeaponTypeClass("D3LCALL"); // kept
	CCINIClass ini;
	ini.WriteString("D3LBEACON", "AutoDeath.Behavior", "kill");
	ini.WriteString("D3LBEACON", "AutoDeath.AfterDelay", "10");
	ini.WriteString("D3LCALL", "LimboDelivery.Types", "D3LBEACON");
	Houses houses;
	SuperClass & caller = *new SuperClass(&call, &houses.Own); // kept
	auto const make = Library::Delta3::Limbo_Make;
	auto const go = Library::Delta3::Limbo_Gone;
	Library::Delta3::Limbo_Make = &Make;
	Library::Delta3::Limbo_Gone = &Gone;
	int const frame = Unsorted::CurrentFrame;

	Read({Library::Id::Delta3}, ini, {&beaconType}, {&call});
	Unsorted::CurrentFrame = 100;
	Library::Delta3::Super_Launched(&caller);
	Library::Delta3::Limbo_Update(&houses.Own);
	Check("delivered, not due yet", made.size() == 1 && gone.empty());
	Unsorted::CurrentFrame = 109;
	Library::Delta3::Limbo_Update(&houses.Enemy);
	Library::Delta3::Limbo_Update(&houses.Own);
	Check("still not", gone.empty());
	Unsorted::CurrentFrame = 110;
	Library::Delta3::Limbo_Update(&houses.Enemy);
	Check("another house's update: not it", gone.empty());
	Library::Delta3::Limbo_Update(&houses.Own);
	Check("AfterDelay=10: gone from the game", gone.size() == 1 && houses.Own.Buildings.Count == 0
		&& Library::Delta3::Limbo_Count(nullptr, -2) == 0);

	Unsorted::CurrentFrame = frame;
	Library::Clear();
	Library::Delta3::Limbo_Make = make;
	Library::Delta3::Limbo_Gone = go;
	made.clear();
	gone.clear();
}

} // namespace

// Delta 4 (Phobos 0.4): LimboKill.Affects= renamed LimboKill.Affected=.
void TestAffected()
{
	BuildingTypeClass & keepType = *new BuildingTypeClass("D4LKEEP"); // kept
	keepType.Strength = 100;
	SuperWeaponTypeClass & send = *new SuperWeaponTypeClass("D4LSEND");     // kept
	SuperWeaponTypeClass & oldName = *new SuperWeaponTypeClass("D4LOLD");  // kept
	SuperWeaponTypeClass & newName = *new SuperWeaponTypeClass("D4LNEW");  // kept
	CCINIClass ini;
	ini.WriteString("D4LSEND", "LimboDelivery.Types", "D4LKEEP");
	ini.WriteString("D4LSEND", "LimboDelivery.IDs", "5");
	ini.WriteString("D4LOLD", "LimboKill.IDs", "5");
	ini.WriteString("D4LOLD", "LimboKill.Affects", "enemies");
	ini.WriteString("D4LNEW", "LimboKill.IDs", "5");
	ini.WriteString("D4LNEW", "LimboKill.Affected", "enemies");
	Houses houses;
	SuperClass & sent = *new SuperClass(&send, &houses.Enemy);     // kept
	SuperClass & byOld = *new SuperClass(&oldName, &houses.Own);   // kept
	SuperClass & byNew = *new SuperClass(&newName, &houses.Own);   // kept
	auto const make = Library::Delta3::Limbo_Make;
	auto const go = Library::Delta3::Limbo_Gone;
	Library::Delta3::Limbo_Make = &Make;
	Library::Delta3::Limbo_Gone = &Gone;

	for (Library::Id id : {Library::Id::Delta3, Library::Id::Delta4}) {
		bool const four = id == Library::Id::Delta4;
		Read({id}, ini, {&keepType}, {&send, &oldName, &newName});
		Library::Delta3::Super_Launched(&sent);
		Library::Delta3::Super_Launched(&byOld);
		Check(four ? "Delta4: the old name not read (self)" : "Delta3: the old name read (enemies)",
			Library::Delta3::Limbo_Count(&houses.Enemy, 5) == (four ? 1 : 0));
		if (!four) {
			Library::Delta3::Super_Launched(&sent); // one again for the new name
		}
		Library::Delta3::Super_Launched(&byNew);
		Check(four ? "Delta4: LimboKill.Affected=enemies" : "Delta3: the new name not read (self)",
			Library::Delta3::Limbo_Count(&houses.Enemy, 5) == (four ? 0 : 1));
		houses.Enemy.Buildings.Clear();
	}

	Library::Clear();
	Library::Delta3::Limbo_Make = make;
	Library::Delta3::Limbo_Gone = go;
	for (BuildingClass * building : made) {
		building->InLimbo = true;
	}
	made.clear();
	gone.clear();
}

int main()
{
	static World world;
	TestDelivery();
	TestAutoDeath();
	TestAffected();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
