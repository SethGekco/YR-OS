// BuildingClass: an upgrade taken off, a fence post taking its fences down
// (wave 11b, lower range).
// VERIFIES 0x451690 (BuildingClass::RemoveLastUpgrade (?))
// VERIFIES 0x452A40 (BuildingClass::RemoveLaserFences (?))
//
// Expected values by hand from the disassembly. HouseClass 0x50AF10 (the
// house rechecking its superweapons) is converted and verified in
// tests/w12a_supers_test.cpp; here the owner has one superweapon, present,
// holdable and granted by nothing on the map, which a recheck takes away
// (SuperClass::Lose): that it is gone shows the recheck.
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "super/superclass.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"

using namespace W11y;

namespace {

int destroyed = 0;

// AnimClass keeps ObjectClass's pure virtuals; the test needs instances.
class Anim : public FakeAnim
{
public:
	~Anim() override { ++destroyed; }
	HouseClass * GetOwningHouse() const override { return nullptr; }
	ObjectTypeClass * GetType() const override { return nullptr; }
};

// The owner's superweapon: a recheck takes it away; Rechecked() tells
// whether one did and gives it back.
struct Rechecks
{
	explicit Rechecks(HouseClass & house) : House(house)
	{
		Super.Type = &Type;
		Super.IsPresent = true;
		Super.CanHold = true;
		house.Supers.AddItem(&Super);
		HouseClass::CurrentPlayer = &house;
		Game::IsActive = true;
	}
	~Rechecks()
	{
		House.Supers.Clear();
		HouseClass::CurrentPlayer = nullptr;
		Game::IsActive = false;
	}
	bool Rechecked()
	{
		bool const lost = !Super.IsPresent;
		Super.IsPresent = true;
		return lost;
	}
	HouseClass & House;
	SuperWeaponTypeClass Type;
	SuperClass Super{};
};

void Test_RemoveLastUpgrade()
{
	HouseClass house;
	BuildingTypeClass plain;
	BuildingTypeClass super;
	super.SuperWeapon = 2;
	BuildingTypeClass turret;
	turret.Turret = true;
	BuildingTypeClass turretSuper;
	turretSuper.Turret = true;
	turretSuper.SuperWeapon = 0;

	FakeBuilding building;
	building.Owner = &house;
	Rechecks rechecks(house);

	// None placed: nothing.
	Check("upgrade: none placed, false", !building.RemoveLastUpgrade());

	// Two ordinary upgrades: the last one's animation and level go.
	building.Upgrades[0] = &plain;
	building.Upgrades[1] = &plain;
	building.UpgradeLevel = 2;
	building.WallTowerTurret = 1;
	building.Anims[0] = new Anim;
	building.Anims[1] = new Anim;
	destroyed = 0;
	Check("upgrade: true", building.RemoveLastUpgrade());
	Check("upgrade: the second level's animation", destroyed == 1 && building.Anims[1] == nullptr
		&& building.Anims[0] != nullptr);
	Check("upgrade: one level less", building.UpgradeLevel == 1 && building.Upgrades[1] == nullptr
		&& building.Upgrades[0] == &plain);
	Check("upgrade: the turret left, no recheck", building.WallTowerTurret == 1 && !rechecks.Rechecked());

	// The last one granted a superweapon: the owner rechecks.
	building.Upgrades[0] = &super;
	Check("upgrade with a superweapon: true", building.RemoveLastUpgrade());
	Check("upgrade with a superweapon: gone", destroyed == 2 && building.Anims[0] == nullptr
		&& building.UpgradeLevel == 0 && building.Upgrades[0] == nullptr);
	Check("upgrade with a superweapon: the owner rechecks", rechecks.Rechecked() && house.RecheckTechTree);

	// A turret upgrade on top of two others: every level goes, only the
	// turret animation is destroyed, the third slot is cleared alone.
	building.Upgrades[0] = &plain;
	building.Upgrades[1] = &plain;
	building.Upgrades[2] = &turret;
	building.UpgradeLevel = 3;
	building.Anims[0] = new Anim;
	building.Anims[2] = new Anim;
	building.Anims[9] = new Anim;
	destroyed = 0;
	Check("turret: true", building.RemoveLastUpgrade());
	Check("turret: the turret animation only", destroyed == 1 && building.Anims[9] == nullptr
		&& building.Anims[2] != nullptr && building.Anims[0] != nullptr);
	Check("turret: every level, the last upgrade cleared", building.UpgradeLevel == 0
		&& building.Upgrades[2] == nullptr && building.Upgrades[1] == &plain && building.Upgrades[0] == &plain);
	Check("turret: no turret any more, no recheck", building.WallTowerTurret == -1 && !rechecks.Rechecked());

	// A turret upgrade granting superweapon 0 (not -1) rechecks too.
	building.Upgrades[0] = &turretSuper;
	building.UpgradeLevel = 1;
	building.WallTowerTurret = 2;
	Check("turret with a superweapon: true", building.RemoveLastUpgrade());
	Check("turret with a superweapon: gone, the owner rechecks", building.UpgradeLevel == 0
		&& building.Upgrades[0] == nullptr && building.WallTowerTurret == -1 && rechecks.Rechecked());

	// An empty upgrade slot below the level: an ordinary removal.
	building.Upgrades[0] = nullptr;
	building.UpgradeLevel = 1;
	building.WallTowerTurret = 2;
	Check("empty slot: true", building.RemoveLastUpgrade());
	Check("empty slot: one level less, its animation, nothing else", building.UpgradeLevel == 0
		&& building.Anims[0] == nullptr && building.Anims[2] != nullptr && building.WallTowerTurret == 2
		&& !rechecks.Rechecked());

	building.Upgrades[0] = nullptr;
	building.Upgrades[1] = nullptr;
	building.DestroyNthAnim(BuildingAnimSlot::All);
}

World * worldPointer = nullptr;
#define world (*worldPointer)

// A fence post or section standing on a cell (as tests/w11y_fence_test.cpp).
struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, HouseClass * owner, int x, int y, unsigned short facing = 0)
	{
		Type = type;
		Owner = owner;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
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
		Retire(*this); // the destructor is real (tests/fakes.h)
	}
	CellClass * Cell;
};

unsigned short const East = 0x4000; // a section lying east-west
unsigned short const North = 0;     // a section lying north-south

void Test_RemoveLaserFences()
{
	static WarheadTypeClass warhead;
	world.Rules.C4Warhead = &warhead;
	int const destroyedObjects = DestroyedObjects.Count;
	HouseTypeClass country;
	HouseClass ours;
	ours.Type = &country;
	ours.ArrayIndex = 3;
	HouseClass theirs;
	theirs.Type = &country;
	theirs.ArrayIndex = 4;
	BuildingTypeClass postType;
	postType.LaserFencePost = true;
	postType.GuardRange = 3 * 256;
	BuildingTypeClass fenceType;
	fenceType.LaserFence = true;

	{
		// A post at (5, 5): sections north (lying north-south), east (two,
		// lying east-west), west (lying east-west); the one south lies the
		// wrong way.
		Standing post(&postType, &ours, 5, 5);
		Standing north(&fenceType, &ours, 5, 4, North);
		Standing east1(&fenceType, &ours, 6, 5, East);
		Standing east2(&fenceType, &ours, 7, 5, East);
		Standing west(&fenceType, &ours, 4, 5, East);
		Standing south(&fenceType, &ours, 5, 6, East);
		post.LaserFenceFrame = 0x10;
		post.RemoveLaserFences(0);
		Check("fences: the bits of north, east and west added", post.LaserFenceFrame == (0x10u | 1u | 2u | 8u));
		Check("fences: each removed", north.UnInits == 1 && east1.UnInits == 1 && east2.UnInits == 1
			&& west.UnInits == 1);
		Check("fences: the one lying the wrong way stays", south.UnInits == 0 && south.DamagesReceived == 0);
		Check("fences: not blown up", north.DamagesReceived == 0 && east1.DamagesReceived == 0);

		// Mode 1 blows them up; any other mode removes them.
		post.LaserFenceFrame = 0;
		post.RemoveLaserFences(1);
		Check("fences, mode 1: blown up", north.DamagesReceived == 1 && east1.DamagesReceived == 1
			&& east2.DamagesReceived == 1 && west.DamagesReceived == 1 && north.UnInits == 1
			&& north.LastDamageWarhead == &warhead);
		Check("fences, mode 1: the same bits", post.LaserFenceFrame == 11u);
		post.RemoveLaserFences(2);
		Check("fences, mode 2: removed", north.UnInits == 2 && north.DamagesReceived == 1);

		// Another house's section: no bit, left alone.
		north.Owner = &theirs;
		post.LaserFenceFrame = 0;
		post.RemoveLaserFences(0);
		Check("fences: another house's section no bit", post.LaserFenceFrame == 10u && north.UnInits == 2
			&& east1.UnInits == 3);
		north.Owner = &ours;

		// During scenario setup, or from a building that is no post:
		// nothing.
		post.LaserFenceFrame = 0;
		++Unsorted::ScenarioInit;
		post.RemoveLaserFences(0);
		--Unsorted::ScenarioInit;
		Check("fences: nothing during setup", post.LaserFenceFrame == 0 && north.UnInits == 2);
		east1.LaserFenceFrame = 0;
		east1.RemoveLaserFences(0);
		Check("fences: only a post", east1.LaserFenceFrame == 0 && east2.UnInits == 3);
	}
	{
		// Only the neighbouring cell is looked at: a section two cells
		// away is not reached.
		Standing post(&postType, &ours, 5, 5);
		Standing far(&fenceType, &ours, 7, 5, East);
		post.RemoveLaserFences(0);
		Check("fences: a gap next to the post, nothing", post.LaserFenceFrame == 0 && far.UnInits == 0);
	}
	DestroyedObjects.Count = destroyedObjects;
	world.Rules.C4Warhead = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	Test_RemoveLastUpgrade();
	static World theWorld;
	worldPointer = &theWorld;
	Game::IsActive = true; // CellClass::GetBuilding looks at the cells only in a running game
	Test_RemoveLaserFences();
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
