// Library Gamma 1 (Ares 0.1): restored Tiberian Sun logic, part (f):
// laser fences light when a post's build-up ends; the firestorm wall;
// WaterVoxel=.

#include "w11y_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

HouseClass * const Ours = reinterpret_cast<HouseClass *>(0x1000); // only compared

struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, int x, int y, unsigned short facing = 0, HouseClass * owner = Ours)
	{
		Type = type;
		Owner = owner;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		HasPower = true;
		StuffEnabled = true;
		PrimaryFacing.SetCurrent(DirStruct{facing, 0});
		Cell = &world.At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Standing()
	{
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
		NextObject = nullptr;
		Retire(*this);
	}
	CellClass * Cell;
};

void TestBuiltPost()
{
	static BuildingTypeClass postType;
	postType.LaserFencePost = true;
	postType.GuardRange = 4 * 256;
	static BuildingTypeClass fenceType;
	fenceType.LaserFence = true;

	Standing a(&postType, 5, 5);
	Standing f1(&fenceType, 6, 5, 0x4000);
	Standing f2(&fenceType, 7, 5, 0x4000);
	Standing b(&postType, 8, 5);
	a.CurrentMission = Mission::Guard;
	b.CurrentMission = Mission::Construction; // its build-up just ended,
	b.QueuedMission = Mission::Guard;         // Guard queued
	f1.LaserFenceFrame = 12;
	f2.LaserFenceFrame = 12;

	Library::Clear();
	b.CreateEndPost(false);
	Check("gamemd: a post still in Construction leaves the fence dark", f1.LaserFenceFrame == 12
		&& f2.LaserFenceFrame == 12);
	Library::Gamma1::Finish_Post(&b);
	Check("gamemd: no relighting", f1.LaserFenceFrame == 12);

	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Finish_Post(&b);
	// From b westward: first 2, middle 0, last 1.
	Check("gamma1: the built post lights its fence", f2.LaserFenceFrame == 2 && f1.LaserFenceFrame == 1);
	Check("gamma1: the mission is left as it was", b.CurrentMission == Mission::Construction
		&& b.QueuedMission == Mission::Guard);

	f1.LaserFenceFrame = 12;
	f2.LaserFenceFrame = 12;
	b.CreateEndPost(true);
	Check("gamma1: otherwise a post in Construction still holds nothing", f1.LaserFenceFrame == 8);
	Library::Gamma1::Finish_Post(&f1);
	Check("gamma1: a section is not a post", f1.LaserFenceFrame == 8);
	a.StuffEnabled = false; // switched off
	Library::Gamma1::Finish_Post(&b);
	Check("gamma1: the far post must hold too", f1.LaserFenceFrame == 8);
	Library::Clear();
}

void TestWaterVoxel()
{
	UnitTypeClass & apc = *new UnitTypeClass("G1FAPC"); // kept: types outlive the arrays
	UnitTypeClass & tank = *new UnitTypeClass("G1FTANK");
	CCINIClass rules;
	rules.WriteString("G1FAPC", "WaterVoxel", "yes");
	CCINIClass * const before = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;

	Library::Clear();
	Check("gamemd: no water voxel", !Library::Gamma1::Water_Voxel(&apc));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: WaterVoxel= loads the WO pair", Library::Gamma1::Water_Voxel(&apc));
	Check("gamma1: not without the key", !Library::Gamma1::Water_Voxel(&tank));

	FakeUnit unit;
	unit.Type = &apc;
	unit.Location = CoordStruct{9 * 256 + 128, 9 * 256 + 128, 0};
	CellClass & cell = world.At(9, 9);
	LandType const land = cell.Land;
	Check("gamma1: no WO voxel loaded, the body", !Library::Gamma1::Water_Body(&unit, &apc));
	apc.TurretVoxel.VXL = reinterpret_cast<VoxLib *>(0x10); // only tested for null
	cell.Land = LandType::Clear;
	Check("gamma1: on land, the body", !Library::Gamma1::Water_Body(&unit, &apc));
	cell.Land = LandType::Water;
	Check("gamma1: on water, the WO voxel", Library::Gamma1::Water_Body(&unit, &apc));
	unit.OnBridge = true;
	Check("gamma1: on a bridge, the body", !Library::Gamma1::Water_Body(&unit, &apc));
	unit.OnBridge = false;
	apc.Turret = true;
	Check("gamma1: a turret holds that slot", !Library::Gamma1::Water_Body(&unit, &apc));
	apc.Turret = false;
	Library::Clear();
	Check("gamemd: the body", !Library::Gamma1::Water_Body(&unit, &apc));

	apc.TurretVoxel.VXL = nullptr;
	cell.Land = land;
	unit.Type = nullptr; // a running game's unit asks its house about its type as it goes
	CCINIClass::INI_Rules = before;
}

void TestFirestorm()
{
	Library::Clear();
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G1FSTORM"); // kept: types outlive the arrays
	BuildingTypeClass & wallType = *new BuildingTypeClass("G1FWALL");
	BulletTypeClass & shell = *new BulletTypeClass("G1FSHELL");
	BulletTypeClass & ghost = *new BulletTypeClass("G1FGHOST");
	CCINIClass ini;
	ini.WriteString("G1FSTORM", "Type", "Firestorm");
	ini.WriteString("G1FSTORM", "Action", "Nuke");
	ini.WriteString("G1FWALL", "Firestorm.Wall", "yes");
	ini.WriteString("G1FGHOST", "SubjectToFirestorm", "no");
	storm.Type = 0;
	storm.Action = 5;
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Read_Super_Weapon_Type(&storm, &ini);
	Library::Gamma1::Read_Firestorm_Wall(&wallType, &ini);
	Library::Gamma1::Read_Bullet_Type(&shell, &ini);
	Library::Gamma1::Read_Bullet_Type(&ghost, &ini);
	Check("gamma1: Type=Firestorm is no gamemd kind", storm.Type == -1);
	Check("gamma1: charge and drain, one click", storm.UseChargeDrain && storm.Action == 0);
	Check("gamma1: Firestorm.Wall=", wallType.FirestormWall);

	static HouseClass house;
	static HouseClass enemy;
	house.ArrayIndex = 0;
	enemy.ArrayIndex = 1; // not the same house
	SuperClass super{};
	super.Type = &storm;
	super.Owner = &house;
	super.IsPresent = true;
	super.ChargeDrainState = 1;
	super.CustomChargeTime = 300;
	house.Supers.AddItem(&super);

	Shape shape(1, 1, 32);
	wallType.Image = shape.Get();
	Standing wall(&wallType, 10, 10, 0, &house);
	Standing east(&wallType, 11, 10, 0, &house);
	FakeUnit victim;
	victim.IsAlive = true;
	victim.InLimbo = false;
	victim.Health = 50;
	victim.NextObject = wall.NextObject;
	wall.NextObject = &victim;
	int const buildings = BuildingClass::Array.Count;
	BuildingClass::Array.AddItem(&wall);
	BuildingClass::Array.AddItem(&east);

	Check("gamma1: off, the connections", Library::Gamma1::Firestorm_Frame(&wall, 0) == 2);
	Check("gamma1: the launch switches it on", Library::Gamma1::Launch_Firestorm(&super)
		&& super.ChargeDrainState == 2 && house.FirestormActive);
	Check("gamma1: on, lit frames", Library::Gamma1::Firestorm_Frame(&wall, 0) == 2 + 16);
	Check("gamma1: what stands on it burns", victim.DamagesReceived == 1 && victim.LastDamage == 50);

	FakeUnit gunner;
	gunner.Owner = &enemy;
	FakeBullet round;
	round.Type = &shell;
	round.Owner = &gunner;
	round.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 300};
	Check("gamma1: an enemy's shell stops", Library::Gamma1::Firestorm_Stops(&round) && round.UnInits == 1);
	round.Type = &ghost;
	Check("gamma1: not SubjectToFirestorm", !Library::Gamma1::Firestorm_Stops(&round));
	round.Type = &shell;
	gunner.Owner = &house;
	Check("gamma1: the owner's own passes", !Library::Gamma1::Firestorm_Stops(&round));

	super.ChargeDrainState = 0; // drained
	Library::Gamma1::Firestorm_Update(&house);
	Check("gamma1: drained, off", !house.FirestormActive && Library::Gamma1::Firestorm_Frame(&wall, 0) == 2);
	gunner.Owner = &enemy;
	Check("gamma1: off, shells pass", !Library::Gamma1::Firestorm_Stops(&round));

	Library::Clear();
	house.FirestormActive = true;
	Check("gamemd: the stored frame", Library::Gamma1::Firestorm_Frame(&wall, 0) == 0);
	Check("gamemd: no launch of its own", !Library::Gamma1::Launch_Firestorm(&super));
	house.FirestormActive = false;
	wall.NextObject = victim.NextObject;
	victim.NextObject = nullptr;
	house.Supers.Clear();
	BuildingClass::Array.Count = buildings;
	wallType.Image = nullptr;
	round.Owner = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	worldPointer = &theWorld;
	Game::IsActive = true;
	TestBuiltPost();
	TestWaterVoxel();
	TestFirestorm();
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
