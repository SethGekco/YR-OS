// Library Gamma 1 (Ares 0.1), part l1: solid buildings ([Projectile]
// SubjectToBuildings=, [BuildingArt] SolidHeight=) and urban combat
// pass-through (UC.PassThrough=, UC.FatalRate=, UC.DamageMultiplier=,
// [Projectile] SubjectToTrenches=) and raids (Bunker.Raidable=).

#include "w12n_common.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

BuildingTypeClass & Building(char const * id, char const * image, int height)
{
	BuildingTypeClass & type = *new BuildingTypeClass(id); // kept: types outlive the arrays
	std::strcpy(type.ImageFile, image);
	type.Height = height;
	return type;
}

void TestSolid(World & world)
{
	BulletTypeClass & shell = *new BulletTypeClass("G1SOLIDSHELL"); // kept
	BulletTypeClass & lob = *new BulletTypeClass("G1SOLIDLOB");
	BuildingTypeClass & low = Building("G1SOLIDLOW", "G1SOLIDLOWART", 4);
	BuildingTypeClass & full = Building("G1SOLIDFULL", "G1SOLIDFULLART", 3);
	BuildingTypeClass & open = Building("G1SOLIDOPEN", "G1SOLIDOPENART", 4);
	CCINIClass ini;
	ini.WriteString("G1SOLIDSHELL", "SubjectToBuildings", "yes");
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("G1SOLIDLOWART", "SolidHeight", "2");
	art.WriteString("G1SOLIDFULLART", "SolidHeight", "-1");

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Bullet_Type(&shell, &ini);
	Library::Read_Bullet_Type(&lob, &ini);
	for (BuildingTypeClass * type : {&low, &full, &open}) {
		Library::Read_Techno_Type(type, &ini);
	}

	FakeBuilding building;
	building.Type = &low;
	CellClass & cell = world.At(5, 5);
	cell.FirstObject = &building;
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding looks only in a running game
	CoordStruct at = Centre(5, 5);
	int const ground = MapClass::Instance.GetZPos(at);
	TypedFakeBullet bullet;
	bullet.Type = &shell;
	Place(bullet, CoordStruct{at.X, at.Y, ground + 300});
	bullet.Height = 300; // the fake answers GetHeight with this
	CoordStruct where;
	Check("below the solid height: explodes", Library::Gamma1::Hits_Solid_Building(&bullet, &cell)
		&& bullet.BulletClass::ShouldExplode(&where));
	bullet.Height = 600;
	Check("above it: flies on", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell)
		&& !bullet.BulletClass::ShouldExplode(&where));
	building.Type = &full;
	bullet.Height = 700;
	Check("negative: the whole Height (3 cells)", Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	bullet.Height = 800;
	Check("over the whole Height: flies on", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	bullet.Height = 100;
	building.Type = &open;
	Check("no SolidHeight: not solid", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	building.Type = &low;
	bullet.Owner = &building;
	Check("the building that fired it: not stopped", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell));
	bullet.Owner = nullptr;
	bullet.Type = &lob;
	Check("not subject to buildings: flies on", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell)
		&& !bullet.BulletClass::ShouldExplode(&where));
	bullet.Type = &shell;
	Check("an empty cell: flies on", !Library::Gamma1::Hits_Solid_Building(&bullet, &world.At(6, 6)));
	Library::Clear();
	Check("not chosen: flies on", !Library::Gamma1::Hits_Solid_Building(&bullet, &cell)
		&& !bullet.BulletClass::ShouldExplode(&where));

	Game::IsActive = active;
	cell.FirstObject = nullptr;
}

struct Occupant
{
	Occupant(InfantryTypeClass & type, HouseClass & house)
	{
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.Health = 100;
		legs.Link_To_Object(&soldier);
		soldier.Locomotor = &legs;
	}
	FakeInfantry soldier;
	FakeLocomotion legs;
};

void TestPassThrough()
{
	BuildingTypeClass & trench = Building("G1UCTRENCH", "G1UCTRENCH", 1);
	trench.Strength = 400;
	BuildingTypeClass & fatal = Building("G1UCFATAL", "G1UCFATAL", 1);
	BuildingTypeClass & tight = Building("G1UCTIGHT", "G1UCTIGHT", 1);
	BulletTypeClass & grenade = *new BulletTypeClass("G1UCGRENADE"); // kept
	WarheadTypeClass & warhead = *new WarheadTypeClass("G1UCWH");
	InfantryTypeClass & gi = *new InfantryTypeClass("G1UCGI");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G1HOMELAND"); // kept: a house always has a country
	CCINIClass ini;
	ini.WriteString("G1UCTRENCH", "UC.PassThrough", "100%");
	ini.WriteString("G1UCTRENCH", "UC.DamageMultiplier", "50%");
	ini.WriteString("G1UCFATAL", "UC.PassThrough", "1");
	ini.WriteString("G1UCFATAL", "UC.FatalRate", "100%");
	ini.WriteString("G1UCTIGHT", "UC.PassThrough", "0.0001%");
	ini.WriteString("G1UCGRENADE", "SubjectToTrenches", "no");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (BuildingTypeClass * type : {&trench, &fatal, &tight}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Read_Bullet_Type(&grenade, &ini);

	FakeBuilding building;
	building.Type = &trench;
	building.Owner = &house;
	int damage = 80;
	Check("empty: the building takes it", !Library::Gamma1::Pass_Through(&building, &damage, &warhead, nullptr, false, nullptr));
	Occupant first(gi, house);
	building.Occupants.AddItem(&first.soldier);
	Check("passed through: the occupant, times the multiplier", Library::Gamma1::Pass_Through(&building, &damage,
		&warhead, nullptr, false, nullptr) && first.soldier.DamagesReceived == 1 && first.soldier.LastDamage == 40
		&& first.soldier.LastDamageWarhead == &warhead && building.Occupants.Count == 1);
	Check("defences ignored: the building", !Library::Gamma1::Pass_Through(&building, &damage, &warhead, nullptr, true,
		nullptr));
	int heal = -30;
	Check("healing: the building", !Library::Gamma1::Pass_Through(&building, &heal, &warhead, nullptr, false, nullptr));
	first.soldier.DamageResult = DamageState::NowDead;
	Check("killed by it: out of the building, gone", Library::Gamma1::Pass_Through(&building, &damage, &warhead,
		nullptr, false, nullptr) && building.Occupants.Count == 0 && first.soldier.UnInits == 1);

	building.Type = &fatal;
	Occupant second(gi, house);
	building.Occupants.AddItem(&second.soldier);
	Check("fatal: killed outright", Library::Gamma1::Pass_Through(&building, &damage, &warhead, nullptr, false, nullptr)
		&& second.soldier.DamagesReceived == 0 && second.soldier.UnInits == 1 && building.Occupants.Count == 0);

	building.Type = &tight;
	Occupant third(gi, house);
	building.Occupants.AddItem(&third.soldier);
	Check("a tiny chance: the building", !Library::Gamma1::Pass_Through(&building, &damage, &warhead, nullptr, false,
		nullptr));
	TypedFakeBullet bullet;
	bullet.Type = &grenade;
	Library::Gamma1::Note_Detonating(&bullet);
	Check("SubjectToTrenches=no: always through", Library::Gamma1::Pass_Through(&building, &damage, &warhead, nullptr,
		false, nullptr) && third.soldier.DamagesReceived == 1 && third.soldier.LastDamage == 80);
	Library::Gamma1::Note_Detonating(nullptr);

	// In BuildingClass::ReceiveDamage: the building is spared.
	building.Type = &trench;
	building.Health = 400;
	building.IsAlive = true;
	int shot = 60;
	Check("ReceiveDamage: unaffected, the occupant hit", building.BuildingClass::ReceiveDamage(&shot, 0, &warhead,
		nullptr, false, false, nullptr) == DamageState::Unaffected && building.Health == 400
		&& third.soldier.DamagesReceived == 2 && third.soldier.LastDamage == 30);
	building.Occupants.Clear();
	Library::Clear();
}

void TestRaid()
{
	BuildingTypeClass & bunker = Building("G1UCBUNKER", "G1UCBUNKER", 1);
	BuildingTypeClass & plain = Building("G1UCPLAIN", "G1UCPLAIN", 1);
	for (BuildingTypeClass * type : {&bunker, &plain}) {
		type->CanBeOccupied = true;
		type->MaxNumberOccupants = 2;
		type->Strength = 100;
	}
	InfantryTypeClass & gi = *new InfantryTypeClass("G1UCRAIDER"); // kept
	gi.Occupier = true;
	HouseTypeClass & country = *new HouseTypeClass("G1UCLAND"); // kept
	HouseClass & owner = *new HouseClass;
	owner.Type = &country;
	owner.ArrayIndex = 0;
	HouseClass & raider = *new HouseClass;
	raider.Type = &country;
	raider.ArrayIndex = 1;
	CCINIClass ini;
	ini.WriteString("G1UCBUNKER", "Bunker.Raidable", "yes");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (BuildingTypeClass * type : {&bunker, &plain}) {
		Library::Read_Techno_Type(type, &ini);
	}

	FakeBuilding building;
	building.Type = &bunker;
	building.Owner = &owner;
	building.Health = 100;
	building.UniqueID = 7001;
	building.Location = Centre(5, 5);
	Occupant own(gi, owner);
	Occupant enemy(gi, raider);
	enemy.soldier.UniqueID = 7002;
	Check("the owner's soldier gets in (a usable cell)", building.CanBeOccupiedBy(&own.soldier));
	Check("raidable, empty: the enemy's too", building.CanBeOccupiedBy(&enemy.soldier));
	building.Type = &plain;
	Check("not raidable: not the enemy's", !building.CanBeOccupiedBy(&enemy.soldier));
	building.Type = &bunker;
	building.Health = 20;
	Check("raidable but in the red: nobody's", !building.CanBeOccupiedBy(&enemy.soldier));
	building.Health = 100;

	building.Occupants.AddItem(&enemy.soldier);
	Library::Gamma1::Raid(&building, &enemy.soldier);
	Check("raided: to the raider", building.OwningHousesSet == 1 && building.LastOwningHouseSet == &raider);
	building.Owner = &raider; // the fake records the change only
	Check("held by the raider: not sellable", Library::Gamma1::Raided(&building) && !building.BuildingClass::CanBeSold());
	Check("held: the true owner's soldier stays out", !building.CanBeOccupiedBy(&own.soldier));
	Library::Gamma1::Return_Raided(&building);
	Check("occupied: kept", building.OwningHousesSet == 1);
	building.Occupants.Clear();
	Library::Gamma1::Return_Raided(&building);
	Check("emptied: back to the owner", building.OwningHousesSet == 2 && building.LastOwningHouseSet == &owner);
	building.Owner = &owner;
	Check("back: not raided", !Library::Gamma1::Raided(&building));
	Library::Gamma1::Return_Raided(&building);
	Check("back: nothing more", building.OwningHousesSet == 2);

	Library::Clear();
	Check("not chosen: the enemy stays out", !building.CanBeOccupiedBy(&enemy.soldier));
}

} // namespace

int main()
{
	static World world;
	TestSolid(world);
	TestPassThrough();
	TestRaid();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
