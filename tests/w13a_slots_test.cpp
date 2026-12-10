// VERIFIES 0x6F3D60
// VERIFIES 0x521D30
// VERIFIES 0x453A70
// VERIFIES 0x453BF0
// VERIFIES 0x70EF00
// VERIFIES 0x41BFE0
// VERIFIES 0x522700
// VERIFIES 0x746670
// VERIFIES 0x51F330
// VERIFIES 0x521760
// Expected values by hand from the disassembly (wave 13a): the turret and
// barrel points of slot 192 (TechnoClass, InfantryClass, BuildingClass and
// the building's barrel end), the disguise slots 230 and 283 (TechnoClass,
// InfantryClass, UnitClass), InfantryClass slot 266 and the soldier's
// parachute drop. Each body is called by its qualified name on the wave
// 10a world's objects; the slots they call stay the fakes' recorders
// (GetFLH, SetTarget, IsCloseEnough, EnterIdleMode, PlayAnim, Unlimbo,
// RadarTrackingFlash), and GreatestThreat (slot 241) and the disguise
// answers (slots 49, 51, 52) are scripted by small subclasses. The view's
// matrix is the identity, so a pixel offset lands on the leptons as it is.
// The turns used are east (none) and an eighth, whose products are far
// from an integer boundary.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"
#include "trigger/destroyedobjects.h"
#include "types/weapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * world = nullptr;

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

// The disguise answers of slots 49, 51 and 52, scripted.
template<class Base>
struct Masked : Base
{
	bool IsDisguised() const override { return MaskOn; }
	ObjectTypeClass * GetDisguise(bool againstAllies) const override
	{
		LastAgainstAllies = againstAllies;
		return MaskType;
	}
	HouseClass * GetDisguiseHouse(bool againstAllies) const override
	{
		LastAgainstAllies = againstAllies;
		return MaskHouse;
	}
	bool MaskOn = false;
	ObjectTypeClass * MaskType = nullptr;
	HouseClass * MaskHouse = nullptr;
	mutable bool LastAgainstAllies = false;
};

// A soldier whose FLH (slot 44) records what it was asked, and whose
// threat scan (slot 241) is scripted.
struct Soldier : FakeInfantry
{
	CoordStruct * GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const override
	{
		LastIndex = weaponIndex;
		LastBase = base;
		*result = CoordStruct{11, 22, 33};
		return result;
	}
	AbstractClass * GreatestThreat(unsigned threat, CoordStruct * coords, bool onlyTargetHouseEnemy) override
	{
		++ThreatsAsked;
		LastThreatKinds = threat;
		LastThreatFrom = *coords;
		LastThreatEnemyOnly = onlyTargetHouseEnemy;
		return Threat;
	}
	mutable int LastIndex = 99;
	mutable CoordStruct LastBase{9, 9, 9};
	AbstractClass * Threat = nullptr;
	int ThreatsAsked = 0;
	unsigned LastThreatKinds = 0;
	CoordStruct LastThreatFrom{};
	bool LastThreatEnemyOnly = true;
};

struct Identity
{
	Identity() : Saved(world->Tactical.IsoTransformMatrix) { Matrix3D_MakeIdentity(&world->Tactical.IsoTransformMatrix); }
	~Identity() { world->Tactical.IsoTransformMatrix = Saved; }
	Matrix3D Saved;
};

// --- 0x6F3D60, 0x521D30 -----------------------------------------------------

void TestTurretPoint()
{
	world->Reset();
	static UnitTypeClass type;
	FakeTechno techno(AbstractType::Unit);
	techno.TypePtr = &type;
	techno.Location = CoordStruct{1000, 2000, 300};
	techno.PrimaryFacing.DesiredFacing.Raw = 0x4000; // east
	type.TurretOffset = 30;
	CoordStruct out{-1, -1, -1};
	CoordStruct * const returned = techno.TechnoClass::vt_entry_300(&out, 0);
	Check("turret point: the buffer, TurretOffset forward", returned == &out && Same(out, 1030, 2000, 300));
	// The turn comes after the offset: the pivot does not move.
	techno.PrimaryFacing.DesiredFacing.Raw = 0x6000;
	techno.TechnoClass::vt_entry_300(&out, 5);
	Check("turret point: the facing does not move it, the index is not read", Same(out, 1030, 2000, 300));
	type.TurretOffset = 0;
	techno.TechnoClass::vt_entry_300(&out, 0);
	Check("turret point: no offset, the object's point", Same(out, 1000, 2000, 300));

	// A foot with a locomotor starts from its draw matrix (a shift of 10,
	// 20, 30; the matrix's Y is the map's -Y).
	struct Shift : FakeLocomotion
	{
		Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override
		{
			LastKey = key;
			Matrix3D matrix;
			Matrix3D_MakeIdentity(&matrix);
			Matrix3D_Translate(&matrix, 10.0f, 20.0f, 30.0f);
			return matrix;
		}
		VoxelIndexKey * LastKey = reinterpret_cast<VoxelIndexKey *>(this);
	};
	Shift legs;
	FakeFoot foot(AbstractType::Unit);
	foot.TypePtr = &type;
	foot.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Foot);
	foot.Locomotor = &legs;
	foot.Location = CoordStruct{1000, 2000, 300};
	type.TurretOffset = 30;
	foot.TechnoClass::vt_entry_300(&out, 0);
	Check("turret point: a foot on its locomotor's matrix, asked without a key",
		Same(out, 1040, 1980, 330) && legs.LastKey == nullptr);
	foot.Locomotor = nullptr;
	type.TurretOffset = 0;

	// InfantryClass: the FLH of the weapon with no base offset.
	Soldier soldier;
	soldier.Location = CoordStruct{5, 6, 7};
	soldier.InfantryClass::vt_entry_300(&out, 1);
	Check("soldier: its FLH for the weapon, no base", Same(out, 11, 22, 33) && soldier.LastIndex == 1
		&& Same(soldier.LastBase, 0, 0, 0));
}

// --- 0x453A70, 0x453BF0 -----------------------------------------------------

void TestBuildingPoint()
{
	world->Reset();
	Identity identity;
	static BuildingTypeClass type;
	static WeaponTypeClass gun;
	static FakeInfantry occupant;
	type.Strength = 100;
	type.Weapon[0].WeaponType = &gun;
	gun.Burst = 2;
	HouseClass house;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	Place(building, Centre(5, 5));
	building.PrimaryFacing.DesiredFacing.Raw = 0x4000; // east: no turn
	building.BarrelFacing.DesiredFacing.Raw = 0x4000;
	CoordStruct render{};
	building.GetRenderCoords(&render);
	auto const at = [&](CoordStruct const & got, int dx, int dy, int dz) {
		return Same(got, render.X + dx, render.Y + dy, render.Z + dz);
	};
	CoordStruct out{-1, -1, -1};

	// Garrisoned: the firing occupant's muzzle pixel, the height untouched.
	type.CanBeOccupied = true;
	type.MuzzleFlash[1] = Point2D{7, -3};
	building.Occupants.AddItem(&occupant);
	building.FiringOccupantIndex = 1;
	type.TurretOffset = 50;
	CoordStruct * const returned = building.BuildingClass::vt_entry_300(&out, 0);
	Check("building: a garrison's muzzle", returned == &out && at(out, 7, -3, 0));
	building.Occupants.Count = 0;
	Check("building: CanBeOccupied but empty: the turret point", (building.BuildingClass::vt_entry_300(&out, 0), at(out, 50, 0, 0)));
	type.CanBeOccupied = false;

	// The primary fire pixel, unless both are 0xFFFF.
	type.PrimaryFirePixelOffset = Point2D{4, 0xFFFF};
	building.BuildingClass::vt_entry_300(&out, 0);
	Check("building: PrimaryFirePixelOffset", at(out, 4, 0xFFFF, 0));
	type.PrimaryFirePixelOffset = Point2D{0xFFFF, 0xFFFF};

	// A voxel turret adds the turret animation's position to the pivot.
	type.TurretAnimIsVoxel = true;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{-6, 9};
	building.BuildingClass::vt_entry_300(&out, 0);
	Check("building: a voxel turret's offset", at(out, 50 - 6, 9, 0));
	type.TurretAnimIsVoxel = false;
	type.TurretOffset = 0;

	// A voxel barrel: its end, from the barrel pivots (none here), scaled
	// by 1, the lateral offset by shot, then the turret animation's place.
	type.BarrelAnimIsVoxel = true;
	type.VoxelBarrelScale = 1.0;
	type.VoxelBarrelOffsetToBarrelEnd = CoordStruct{100, 10, 5};
	building.CurrentBurstIndex = 0;
	building.BuildingClass::vt_entry_300(&out, 0);
	Check("barrel: the first shot's side (the matrix's +Y is the map's -Y), plus the turret place",
		at(out, 100 - 6, -10 + 9, 5));
	building.CurrentBurstIndex = 1;
	building.BuildingClass::GetBarrelEndCoords(&out, 0, false);
	Check("barrel: the second shot's side", at(out, 100 - 6, 10 + 9, 5));
	building.CurrentBurstIndex = 2;
	building.BuildingClass::GetBarrelEndCoords(&out, 0, false);
	Check("barrel: later shots in the middle", at(out, 100 - 6, 9, 5));
	building.CurrentBurstIndex = 0;
	CoordStruct * const barrel = building.BuildingClass::GetBarrelEndCoords(&out, 0, true);
	Check("barrel: the previous shot of the first is the burst's last (Burst - 1 = 1)", barrel == &out
		&& at(out, 100 - 6, 10 + 9, 5));
	building.CurrentBurstIndex = 2;
	building.BuildingClass::GetBarrelEndCoords(&out, 0, true);
	Check("barrel: the previous shot of the third is the second", at(out, 100 - 6, 10 + 9, 5));
	building.CurrentBurstIndex = 0;
	// Turned an eighth (direction 12, south-east): 100 forward is 70.8
	// east and 70.6 south (the game's table trigonometry, as for GetFLH).
	type.VoxelBarrelOffsetToBarrelEnd = CoordStruct{100, 0, 0};
	building.PrimaryFacing.DesiredFacing.Raw = 0x6000;
	building.BuildingClass::GetBarrelEndCoords(&out, 0, false);
	Check("barrel: turned with the building", at(out, 70 - 6, 70 + 9, 0));
	type.BarrelAnimIsVoxel = false;
	type.BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position = Point2D{0, 0};
	Retire(building);
}

// --- 0x70EF00 ---------------------------------------------------------------

void TestCanDisguiseAs()
{
	world->Reset();
	static UnitTypeClass type;
	static WeaponTypeClass gun;
	FakeUnit unit;
	unit.Type = &type;
	Place(unit, Centre(4, 4));
	Masked<FakeUnit> other;
	FakeTechno tree(AbstractType::Terrain);
	CellClass & cell = world->At(6, 6);
	auto const can = [&](AbstractClass * target) { return unit.TechnoClass::CanDisguiseAs(target); };

	type.Weapon[0].WeaponType = nullptr;
	Check("disguise: no weapon, nothing", !can(&tree));
	type.Weapon[0].WeaponType = &gun;
	world->Rules.TreeTargeting = false;
	gun.TerrainFire = false;
	Check("disguise: a tree without TreeTargeting or TerrainFire", !can(&tree));
	world->Rules.TreeTargeting = true;
	Check("disguise: a tree with TreeTargeting", can(&tree));
	world->Rules.TreeTargeting = false;
	gun.TerrainFire = true;
	Check("disguise: a tree with TerrainFire", can(&tree));

	// A rock overlay.
	int const before = OverlayTypeClass::Array.Count;
	OverlayTypeClass * const rock = new OverlayTypeClass("ROCK01");
	new OverlayTypeClass("GASAND"); // an overlay that is not a rock, at before + 1
	rock->IsARock = true;
	cell.OverlayTypeIndex = before;
	Check("disguise: a rock's cell", can(&cell));
	cell.OverlayTypeIndex = before + 1;
	Check("disguise: another overlay's cell, not", !can(&cell));
	cell.OverlayTypeIndex = -1;
	Check("disguise: a cell without an overlay, not", !can(&cell));
	gun.TerrainFire = false;
	cell.OverlayTypeIndex = before;
	Check("disguise: a rock without TerrainFire, not", !can(&cell));
	gun.TerrainFire = true;
	cell.OverlayTypeIndex = -1;

	// An object disguised with no house (a mirage tank's tree).
	other.MaskOn = true;
	other.MaskHouse = nullptr;
	Check("disguise: an object disguised without a house", can(&other) && other.LastAgainstAllies);
	HouseClass house;
	other.MaskHouse = &house;
	Check("disguise: disguised with a house, not", !can(&other));
	other.MaskOn = false;
	other.MaskHouse = nullptr;
	Check("disguise: undisguised, not", !can(&other));
	OverlayTypeClass::Array.Count = before; // the types stay allocated
	type.Weapon[0].WeaponType = nullptr;
}

// --- 0x41BFE0, 0x522700, 0x746670 -------------------------------------------

void TestDisguiseAs()
{
	world->Reset();
	static InfantryTypeClass spyType;
	static InfantryTypeClass otherType;
	static InfantryTypeClass maskType;
	static UnitTypeClass tankType;
	static UnitTypeClass treeType;
	static WeaponTypeClass gun;
	HouseClass mine;
	HouseClass theirs;
	HouseClass masked;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 77;

	Soldier spy;
	spy.Type = &spyType;
	spy.Owner = &mine;
	spy.TechnoClass::vt_entry_428();
	Check("slot 266: TechnoClass's is empty", spy.RadarFlashes == 0 && spy.EnterIdles == 0 && spy.TargetsSet == 0);

	Masked<FakeInfantry> soldier;
	soldier.Type = &otherType;
	soldier.Owner = &theirs;
	FakeUnit tank;
	tank.Type = &tankType;
	spy.InfantryClass::DisguiseAs(nullptr);
	spy.InfantryClass::DisguiseAs(&tank);
	Check("spy: not as nothing or a vehicle", !spy.Disguised && spy.Disguise == nullptr && spy.RadarFlashes == 0);
	spy.InfantryClass::DisguiseAs(&soldier);
	Check("spy: as a soldier, its type and owner", spy.Disguised && spy.DisguiseCreationFrame == 77
		&& spy.Disguise == &otherType && spy.DisguisedAsHouse == &theirs && spy.RadarFlashes == 1);
	soldier.MaskOn = true;
	soldier.MaskType = &maskType;
	soldier.MaskHouse = &masked;
	spy.InfantryClass::DisguiseAs(&soldier);
	Check("spy: as a disguised soldier, its disguise", spy.Disguise == &maskType && spy.DisguisedAsHouse == &masked
		&& soldier.LastAgainstAllies && spy.RadarFlashes == 2);

	// UnitClass.
	FakeUnit mirage;
	mirage.Type = &tankType;
	mirage.Owner = &mine;
	Place(mirage, Centre(3, 3));
	tankType.Weapon[0].WeaponType = &gun;
	gun.TerrainFire = true;
	Masked<FakeUnit> other;
	other.Type = &tankType;
	mirage.UnitClass::DisguiseAs(nullptr);
	mirage.UnitClass::DisguiseAs(&other);
	mirage.UnitClass::DisguiseAs(&soldier);
	Check("mirage: not as nothing, an undisguised vehicle or a soldier", !mirage.Disguised
		&& mirage.Disguise == nullptr && mirage.RadarFlashes == 0);
	other.MaskOn = true;
	other.MaskType = &maskType;
	other.MaskHouse = &masked;
	mirage.UnitClass::DisguiseAs(&other);
	Check("mirage: as a disguised vehicle, its disguise", mirage.Disguised && mirage.Disguise == &maskType
		&& mirage.DisguisedAsHouse == &masked && mirage.RadarFlashes == 1);
	FakeTechno tree(AbstractType::Terrain);
	tree.TypePtr = &treeType;
	mirage.UnitClass::DisguiseAs(&tree);
	Check("mirage: as a tree, its type and no house", mirage.Disguise == &treeType && mirage.DisguisedAsHouse == nullptr
		&& mirage.RadarFlashes == 2);
	CellClass & cell = world->At(7, 7);
	int const before = OverlayTypeClass::Array.Count;
	OverlayTypeClass * const rock = new OverlayTypeClass("ROCK02");
	rock->IsARock = true;
	cell.OverlayTypeIndex = -1;
	mirage.DisguisedAsHouse = &masked;
	mirage.UnitClass::DisguiseAs(&cell);
	Check("mirage: not as a cell it cannot take", mirage.Disguise == &treeType && mirage.DisguisedAsHouse == &masked
		&& mirage.RadarFlashes == 2);
	cell.OverlayTypeIndex = before;
	mirage.UnitClass::DisguiseAs(&cell);
	Check("mirage: as a rock's cell, the overlay's type and no house", mirage.Disguise == rock
		&& mirage.DisguisedAsHouse == nullptr && mirage.RadarFlashes == 3);
	cell.OverlayTypeIndex = -1;
	OverlayTypeClass::Array.Count = before;
	tankType.Weapon[0].WeaponType = nullptr;
	mirage.Disguise = nullptr;
	spy.Disguise = nullptr;
	Unsorted::CurrentFrame = savedFrame;
}

// --- 0x51F330 ---------------------------------------------------------------

void TestIdleScan()
{
	world->Reset();
	static InfantryTypeClass type;
	HouseClass house;
	Soldier soldier;
	soldier.Type = &type;
	soldier.Owner = &house;
	Place(soldier, CoordStruct{300, 400, 50});
	FakeTechno enemy(AbstractType::Unit);
	FakeTechno threat(AbstractType::Infantry);
	auto const reset = [&] {
		soldier.ThreatsAsked = 0;
		soldier.TargetsSet = 0;
		soldier.LastTargetSet = nullptr;
		soldier.EnterIdles = 0;
		soldier.CloseEnoughAsked = 0;
	};

	soldier.Target = &enemy;
	soldier.CloseEnough = true;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: a target in reach is kept", soldier.CloseEnoughAsked == 1 && soldier.LastCloseEnoughTarget == &enemy
		&& soldier.LastCloseEnoughWeapon == 0 && soldier.ThreatsAsked == 0 && soldier.TargetsSet == 0
		&& soldier.EnterIdles == 0);

	reset();
	soldier.CloseEnough = false;
	soldier.Threat = &threat;
	soldier.CurrentMission = Mission::Hunt;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: out of reach, the greatest threat (kind 1, from here, any house)", soldier.ThreatsAsked == 1
		&& soldier.LastThreatKinds == 1 && Same(soldier.LastThreatFrom, 300, 400, 50) && !soldier.LastThreatEnemyOnly
		&& soldier.TargetsSet == 1 && soldier.LastTargetSet == &threat && soldier.EnterIdles == 0);

	reset();
	soldier.Threat = nullptr;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: out of reach and no threat: the target dropped, then idle", soldier.TargetsSet == 1
		&& soldier.LastTargetSet == nullptr && soldier.EnterIdles == 1 && !soldier.LastEnterIdleInitial
		&& soldier.LastEnterIdleUnused);

	reset();
	soldier.Target = nullptr;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: no target, no threat: idle without SetTarget", soldier.CloseEnoughAsked == 0
		&& soldier.ThreatsAsked == 1 && soldier.TargetsSet == 0 && soldier.EnterIdles == 1);

	reset();
	soldier.CurrentMission = Mission::Guard;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: already guarding, nothing", soldier.TargetsSet == 0 && soldier.EnterIdles == 0);

	reset();
	soldier.CurrentMission = Mission::Hunt;
	type.JumpJet = true;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: a jumpjet soldier, nothing", soldier.TargetsSet == 0 && soldier.EnterIdles == 0);
	type.JumpJet = false;

	reset();
	soldier.Threat = &threat;
	soldier.InfantryClass::vt_entry_428();
	Check("idle: no target, a threat: taken, not idle", soldier.TargetsSet == 1 && soldier.LastTargetSet == &threat
		&& soldier.EnterIdles == 0);
}

// --- 0x521760 ---------------------------------------------------------------

struct Cleanup
{
	Cleanup() : Anims(AnimClass::Array.Count), Destroyed(DestroyedObjects.Count) {}
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (anim->LastLayer != Layer::None) {
				DisplayClass::Instance.Remove(anim);
			}
			delete anim;
		}
		DestroyedObjects.Count = Destroyed;
		Game::IsActive = false;
	}
	int Count() const { return AnimClass::Array.Count - Anims; }
	int Anims;
	int Destroyed;
};

void TestParachute()
{
	world->Reset();
	static AnimTypeClass chute;
	chute.End = 10;
	chute.LoopEnd = 8;
	chute.Rate = 3;
	world->Rules.Parachute = &chute;
	static unsigned short zones[4] = {7, 7, 7, 7};
	MapClass::Instance.MovementZones[2] = zones;
	static InfantryTypeClass type;
	type.MovementZone = 2;
	type.SpeedType = 2;
	HouseClass house;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 1; // human: IsHumanPlayer
	CoordStruct const where{6 * 256 + 100, 6 * 256 + 140, 600};

	{
		FakeInfantry soldier;
		Cleanup cleanup;
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.CurrentMission = Mission::Sleep;
		Check("drop: outside the usable area, false", !soldier.InfantryClass::SpawnParachuted(CoordStruct{40, 40, 600}));
		Check("drop: outside, no mission, no sequence", soldier.QueuedMission == Mission::None
			&& soldier.AnimsPlayed == 0 && cleanup.Count() == 0);
	}
	{
		FakeInfantry soldier;
		Cleanup cleanup;
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.CurrentMission = Mission::Sleep;
		house.IsHumanPlayer = false;
		Check("drop: a computer's soldier lands", soldier.InfantryClass::SpawnParachuted(where));
		Check("drop: it hunts", soldier.QueuedMission == Mission::Hunt);
		Check("drop: plays Paradrop, forced, from the first frame", soldier.AnimsPlayed == 1
			&& soldier.LastAnimPlayed == Sequence::Paradrop && soldier.LastAnimForced && !soldier.LastAnimRandomStart);
		Check("drop: under its parachute", cleanup.Count() == 1 && soldier.Parachute != nullptr);
	}
	{
		FakeInfantry soldier;
		Cleanup cleanup;
		soldier.Type = &type;
		soldier.Owner = &house;
		soldier.CurrentMission = Mission::Sleep;
		house.IsHumanPlayer = true;
		Check("drop: a human's soldier lands and guards", soldier.InfantryClass::SpawnParachuted(where)
			&& soldier.QueuedMission == Mission::Guard && soldier.AnimsPlayed == 1);
	}
	SessionClass::Instance.GameMode = savedMode;
	world->Rules.Parachute = nullptr;
	MapClass::Instance.MovementZones[2] = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	// ColorScheme::Array[0], a scheme without a light convert, for the
	// parachute's palette (TechnoClass::GetRemapColour reads the owner's).
	if (ColorScheme::Array.Count == 0) {
		new ColorScheme();
	}
	TestTurretPoint();
	TestBuildingPoint();
	TestCanDisguiseAs();
	TestDisguiseAs();
	TestIdleScan();
	TestParachute();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
