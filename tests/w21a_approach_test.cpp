// FootClass::ApproachTarget (0x4D5690) and UnitClass::ApproachTarget
// (0x7414E0), wave 21a, run by their qualified names on the small world of
// w10a_world.h. The foot's slots the body asks (the weapon range, the
// weapon slot, IsCloseEnough, SetTarget, SetDestination, GetDestination,
// IsInAir) are the test's doubles; the cells, the zones, IsClearToMove,
// InRange (a weapon of range -512 is always in range), NearByLocation and
// the path finder are the real ones. Expected values by hand from the
// disassembly: a weapon range of 1000 leaves 1000 - 128 - 179.2 = 692.8,
// chopped to 692 leptons for the first ring. A foot at the middle of cell
// (5, 5) and a target at the middle of (8, 8): atan2(768, -768) = 3 pi / 4,
// less pi / 2, times -10430.06 is -8191.7, truncated -8191 (0xE001); its
// 1/256 turn ((0xE001 >> 7) + 1) >> 1 is 224. The first turn (224 << 8,
// -8192 as a short) is 3 pi / 4 again: the spot is 692 x 0.7071 = 489
// leptons up and left of (2176, 2176), (1686, 1686), in cell (6, 6), well
// inside the cell whatever the last bit of the sine.
#include "w12n_common.h"

#include "astar/astarclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

World * worldPointer = nullptr;

CellClass & At(int x, int y)
{
	return worldPointer->At(x, y);
}

// A plain locomotor (not the jumpjet's): the executable asks the foot's
// locomotor for its class id through IPersist and raises E_POINTER
// without one (FIX FootApproachNoLocomotor), so every foot here has one.
struct Legs : FakeLocomotion
{
	Legs() { RefCount = 2; } // a member: never deleted by a release
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = ClassID{};
		return 0;
	}
};

// The slots the body asks, answered as the test says and recorded.
template<class Base>
struct Asker : Base
{
	using Base::Base;
	~Asker() { this->Locomotor = nullptr; }

	int GetWeaponRange(int) const override { return Range; }
	WeaponStruct * GetWeapon(int) override { return &Slot; }
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++this->DestinationsSet;
		this->LastDestinationSet = destination;
		LastDestinationUnknown = unknown;
		this->Destination = destination;
	}
	void SetTarget(AbstractClass * target) override
	{
		++this->TargetsSet;
		this->LastTargetSet = target;
		this->Target = target;
	}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass *) const override
	{
		*result = this->Location;
		return result;
	}
	bool IsInAir() const override { return InAir; }

	// The foot as each case starts it.
	void Reset()
	{
		this->Locomotor = &Walk;
		this->Location = Centre(5, 5);
		this->Target = nullptr;
		this->LocomotorTarget = nullptr;
		this->Destination = nullptr;
		this->unknown_5A0 = nullptr;
		this->unknown_abstract_array_588.Clear();
		this->CurrentMission = Mission::Attack;
		this->IsInPlayfield = true;
		this->CloseEnough = false;
		this->CloseEnoughAsked = 0;
		this->DestinationsSet = 0;
		this->LastDestinationSet = nullptr;
		this->TargetsSet = 0;
		this->LastTargetSet = nullptr;
		LastDestinationUnknown = false;
		Range = 1000;
		InAir = false;
	}

	Legs Walk;
	WeaponStruct Slot{};
	int Range = 1000;
	bool InAir = false;
	bool LastDestinationUnknown = false;
};

using Foot = Asker<FakeFoot>;
using Vehicle = Asker<FakeUnit>;

struct Scene
{
	Scene()
	{
		// The path finder's tables and each subzone's parent, as
		// w18l_footpatrol_test sets them up.
		AStarClass::Instance.SetMapDimensions(MapClass::Instance.MapRect);
		AStarClass::Instance.AllocateLevelTables();
		for (int y = 1; y < World::Side - 1; ++y) {
			for (int x = 1; x < World::Side - 1; ++x) {
				LevelAndPassabilityStruct2 const & entry = worldPointer->SubEntry(x, y);
				for (int level = 0; level < 2; ++level) {
					MapClass::Instance.SubzoneTracking[level].Items[entry.word_0[level]].unknown_word_18 =
						static_cast<unsigned short>(entry.word_0[level + 1]);
				}
			}
		}
		house = new HouseClass; // kept: the executable's houses live on
		house->ArrayIndex = 0;
		human = new HouseClass;
		human->ArrayIndex = 1;
		human->IsHumanPlayer = true;
		type.SpeedType = 2; // walks the world's clear ground
		type.MovementZone = 0;
		type.Strength = 100;
		type.CanApproachTarget = true;
		bullet.Arcing = false;
		weapon.Range = -512; // always in range
		weapon.Projectile = &bullet;
		air.TypePtr = &type;
		air.Owner = house;
		air.Slot.WeaponType = &weapon;
		victimType.Strength = 100;
		victim.TypePtr = &victimType;
		victim.Owner = human;
		Place(victim, Centre(8, 8));
		vehicleType.SpeedType = 2;
		vehicleType.MovementZone = 0;
		vehicleType.Strength = 100;
		vehicleType.CanApproachTarget = true;
		vehicle.Type = &vehicleType;
		vehicle.Owner = house;
		vehicle.Slot.WeaponType = &weapon;
	}

	HouseClass * house = nullptr;
	HouseClass * human = nullptr;
	UnitTypeClass type;
	UnitTypeClass victimType;
	UnitTypeClass vehicleType;
	BulletTypeClass bullet;
	WeaponTypeClass weapon;
	Foot air{AbstractType::Aircraft};
	FakeFoot victim{AbstractType::Infantry};
	Vehicle vehicle;
};

void TestGivingUp(Scene & s)
{
	Vehicle & foot = s.vehicle;

	// The locomotor already follows the target, or no target: null.
	foot.Reset();
	foot.Target = &s.victim;
	foot.LocomotorTarget = &s.victim;
	// VERIFIES 0x4D5690
	Check("locomotor's target: null, nothing asked", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.CloseEnoughAsked == 0 && foot.DestinationsSet == 0);
	foot.Reset();
	// VERIFIES 0x4D5690
	Check("no target: null", foot.FootClass::ApproachTarget(false) == nullptr && foot.CloseEnoughAsked == 0);

	// Out of reach on a Sticky mission: the target and the destination
	// dropped (forced); asking only changes nothing.
	foot.Reset();
	foot.Target = &s.victim;
	foot.CurrentMission = Mission::Sticky;
	// VERIFIES 0x4D5690
	Check("sticky, asking: null, nothing done", foot.FootClass::ApproachTarget(true) == nullptr
		&& foot.CloseEnoughAsked == 1 && foot.TargetsSet == 0 && foot.DestinationsSet == 0 && foot.Target == &s.victim);
	// VERIFIES 0x4D5690
	Check("sticky: target and destination dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.LastTargetSet == nullptr && foot.DestinationsSet == 1
		&& foot.LastDestinationSet == nullptr && foot.LastDestinationUnknown);

	// A type that may not approach gives up on Guard, keeps on Attack
	// (here to the queued destination).
	s.vehicleType.CanApproachTarget = false;
	foot.Reset();
	foot.Target = &s.victim;
	foot.CurrentMission = Mission::Guard;
	// VERIFIES 0x4D5690
	Check("may not approach, guarding: dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.LastTargetSet == nullptr && foot.DestinationsSet == 1);
	foot.Reset();
	foot.Target = &s.victim;
	foot.CurrentMission = Mission::Hunt; // the computer's: kept
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	// VERIFIES 0x4D5690
	Check("may not approach, the computer hunting: kept", foot.FootClass::ApproachTarget(false) == &At(6, 9));
	foot.Owner = s.human;
	foot.Reset();
	foot.Target = &s.victim;
	foot.CurrentMission = Mission::Hunt; // a human's: dropped
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	// VERIFIES 0x4D5690
	Check("may not approach, a human hunting: dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.unknown_abstract_array_588.Count == 1);
	foot.Owner = s.house;
	s.vehicleType.CanApproachTarget = true;

	// LIBRARY Delta6 (Phobos 0.5): a vehicle that cannot move, Speed=0 or
	// none of its MovementRestrictedTo= ground around it, drops a target
	// out of reach on any mission; gamemd heads for it.
	int const speed = s.vehicleType.Speed;
	s.vehicleType.Speed = 0;
	Library::Clear();
	foot.Reset();
	foot.Target = &s.victim;
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	// VERIFIES 0x4D5690
	Check("cannot move, attacking: gamemd, the queued destination", foot.FootClass::ApproachTarget(false) == &At(6, 9)
		&& foot.TargetsSet == 0);
	Library::Select(Library::Id::Delta6);
	foot.Reset();
	foot.Target = &s.victim;
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	Check("cannot move, attacking: delta6, dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.LastTargetSet == nullptr && foot.DestinationsSet == 1);
	foot.Reset();
	foot.Target = &s.victim;
	foot.CurrentMission = Mission::Hunt; // the computer's
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	Check("cannot move, the computer hunting: delta6, dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.LastTargetSet == nullptr);
	foot.Reset();
	foot.Target = &s.victim;
	foot.CloseEnough = true;
	foot.FootClass::ApproachTarget(false);
	Check("cannot move, in reach: delta6, kept", foot.TargetsSet == 0 && foot.Target == &s.victim);
	s.vehicleType.Speed = 4;
	foot.Reset();
	foot.Target = &s.victim;
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	Check("moves: delta6, the queued destination", foot.FootClass::ApproachTarget(false) == &At(6, 9)
		&& foot.TargetsSet == 0);
	s.vehicleType.MovementRestrictedTo = LandType::Railroad;
	foot.Reset();
	foot.Target = &s.victim;
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	Check("no rail around: delta6, dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.LastTargetSet == nullptr);
	LandType const land = At(6, 5).Land;
	At(6, 5).Land = LandType::Railroad;
	foot.Reset();
	foot.Target = &s.victim;
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	Check("a rail beside it: delta6, the queued destination", foot.FootClass::ApproachTarget(false) == &At(6, 9)
		&& foot.TargetsSet == 0);
	At(6, 5).Land = land;
	s.vehicleType.MovementRestrictedTo = static_cast<LandType>(-1);
	s.vehicleType.Speed = speed;
	Library::Clear();
}

void TestQueueAndDestination(Scene & s)
{
	Vehicle & foot = s.vehicle;

	// Queued destinations: the first is the answer, set (not forced) and
	// taken off; asking leaves the queue.
	foot.Reset();
	foot.Target = &s.victim;
	foot.unknown_abstract_array_588.AddItem(&At(6, 9));
	foot.unknown_abstract_array_588.AddItem(&At(7, 9));
	// VERIFIES 0x4D5690
	Check("queue, asking: the first, kept", foot.FootClass::ApproachTarget(true) == &At(6, 9)
		&& foot.DestinationsSet == 0 && foot.unknown_abstract_array_588.Count == 2);
	// VERIFIES 0x4D5690
	Check("queue: the first, set unforced, taken off", foot.FootClass::ApproachTarget(false) == &At(6, 9)
		&& foot.DestinationsSet == 1 && foot.LastDestinationSet == &At(6, 9) && !foot.LastDestinationUnknown
		&& foot.unknown_abstract_array_588.Count == 1 && foot.unknown_abstract_array_588.Items[0] == &At(7, 9));

	// A destination on the ground stands: null. In the air the search goes
	// on (close enough in the playfield: null as well, nothing set).
	foot.Reset();
	foot.Target = &s.victim;
	foot.Destination = &At(6, 6);
	// VERIFIES 0x4D5690
	Check("destination, on the ground: null", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.Destination == &At(6, 6) && foot.DestinationsSet == 0);
	foot.InAir = true;
	foot.CloseEnough = true;
	// VERIFIES 0x4D5690
	Check("destination, in the air, close enough: null", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.Destination == &At(6, 6) && foot.DestinationsSet == 0);

	// CanRecalcApproachTarget: a target 3 x 768 leptons from the
	// destination is more than once (the multiplier) the range of 692
	// away: the destination is dropped, unless only asking.
	s.vehicleType.CanRecalcApproachTarget = true;
	foot.Reset();
	foot.Target = &s.victim;
	foot.Destination = &At(5, 5);
	foot.unknown_5A0 = &At(5, 5);
	foot.Range = 100; // 1086 leptons apart is more than 1 x 100
	// VERIFIES 0x4D5690
	Check("recalc, asking: the destination stands, null", foot.FootClass::ApproachTarget(true) == nullptr
		&& foot.Destination == &At(5, 5) && foot.unknown_5A0 == &At(5, 5));
	// Dropped, the body goes on to the queue.
	foot.unknown_abstract_array_588.AddItem(&At(7, 9));
	// VERIFIES 0x4D5690
	Check("recalc: the destination and +0x5A0 dropped, the queue next", foot.FootClass::ApproachTarget(false) == &At(7, 9)
		&& foot.unknown_5A0 == nullptr && foot.DestinationsSet == 1 && foot.LastDestinationSet == &At(7, 9));
	s.vehicleType.CanRecalcApproachTarget = false;

	// Close enough in the playfield: null.
	foot.Reset();
	foot.Target = &s.victim;
	foot.CloseEnough = true;
	// VERIFIES 0x4D5690
	Check("close enough in the playfield: null", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.DestinationsSet == 0 && foot.TargetsSet == 0);
}

void TestRing(Scene & s)
{
	// An aircraft takes the first clear spot of the first ring: (6, 6).
	Foot & air = s.air;
	air.Reset();
	air.Target = &s.victim;
	// VERIFIES 0x4D5690
	Check("ring, aircraft, asking: cell (6, 6), nothing set", air.FootClass::ApproachTarget(true) == &At(6, 6)
		&& air.DestinationsSet == 0);
	// VERIFIES 0x4D5690
	Check("ring, aircraft: cell (6, 6) set, forced", air.FootClass::ApproachTarget(false) == &At(6, 6)
		&& air.DestinationsSet == 1 && air.LastDestinationSet == &At(6, 6) && air.LastDestinationUnknown);

	// A vehicle needs a path from the spot to the target within 8 cells of
	// the straight distance: the open world has one.
	Vehicle & ground = s.vehicle;
	ground.Reset();
	ground.Target = &s.victim;
	// VERIFIES 0x4D5690
	Check("ring, vehicle: cell (6, 6) set", ground.FootClass::ApproachTarget(false) == &At(6, 6)
		&& ground.LastDestinationSet == &At(6, 6));

	// A vehicle bit on (6, 6) makes the vehicle walk the neighbours from
	// there: AdjacentCell[0] (0, -1) gives (6, 5). An aircraft (and only
	// a soldier skips the walk) does the same.
	At(6, 6).OccupationFlags = 0x20;
	ground.Reset();
	ground.Target = &s.victim;
	// VERIFIES 0x4D5690
	Check("ring, (6, 6) taken: its first neighbour (6, 5)", ground.FootClass::ApproachTarget(true) == &At(6, 5));
	At(6, 6).OccupationFlags = 0;
}

// LIBRARY Delta4 (Phobos 0.4): a carrier (a Spawner= weapon) close
// enough but standing at a bridge head, where GetFireError answers CANT.
// gamemd stays: null, nothing set. From Delta 4 it looks for a spot all
// the same and takes none at a bridge head.
void TestCarrierUnderBridge(Scene & s)
{
	Vehicle & carrier = s.vehicle;
	s.weapon.Spawner = true;
	At(5, 5).Flags |= 0x100u;
	carrier.Reset();
	carrier.Target = &s.victim;
	carrier.CloseEnough = true;
	Library::Clear();
	Check("carrier at a bridge head: gamemd, stays", carrier.FootClass::ApproachTarget(false) == nullptr
		&& carrier.DestinationsSet == 0 && carrier.TargetsSet == 0);
	Library::Select(Library::Id::Delta4);
	carrier.Reset();
	carrier.Target = &s.victim;
	carrier.CloseEnough = true;
	Check("carrier at a bridge head: Delta4, the first ring spot (6, 6)",
		carrier.FootClass::ApproachTarget(false) == &At(6, 6) && carrier.LastDestinationSet == &At(6, 6));
	// (6, 6) a bridge head too: not that one, nor one beside a bridge head.
	At(6, 6).Flags |= 0x100u;
	carrier.Reset();
	carrier.Target = &s.victim;
	carrier.CloseEnough = true;
	AbstractClass * const spot = carrier.FootClass::ApproachTarget(true);
	bool atHead = false;
	for (int y = 0; y < World::Side && spot != nullptr; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			if (spot == &At(x, y)) {
				atHead = Library::Delta4::Bridge_Spot(Centre(x, y));
			}
		}
	}
	Check("carrier, (6, 6) a bridge head too: Delta4, a spot away from both", spot != nullptr && spot != &At(6, 6)
		&& !atHead);
	// Not a carrier: as gamemd.
	s.weapon.Spawner = false;
	carrier.Reset();
	carrier.Target = &s.victim;
	carrier.CloseEnough = true;
	Check("not a carrier at a bridge head: Delta4, stays", carrier.FootClass::ApproachTarget(false) == nullptr
		&& carrier.DestinationsSet == 0);
	// In the air: it may launch there (GetFireError), so it stays.
	s.weapon.Spawner = true;
	carrier.Reset();
	carrier.Target = &s.victim;
	carrier.CloseEnough = true;
	carrier.InAir = true;
	Check("carrier in the air at a bridge head: Delta4, stays", carrier.FootClass::ApproachTarget(false) == nullptr
		&& carrier.DestinationsSet == 0);
	Library::Clear();
	s.weapon.Spawner = false;
	At(5, 5).Flags &= ~0x100u;
	At(6, 6).Flags &= ~0x100u;
	carrier.Reset();
}

void TestFallback(Scene & s)
{
	Vehicle & foot = s.vehicle;
	// A range of 100 leaves nothing inside the margin: no ring. A
	// HunterSeeker heads for the target itself.
	s.vehicleType.HunterSeeker = true;
	foot.Reset();
	foot.Target = &s.victim;
	foot.Range = 100;
	// VERIFIES 0x4D5690
	Check("no ring, HunterSeeker: the target, set forced", foot.FootClass::ApproachTarget(false) == &s.victim
		&& foot.DestinationsSet == 1 && foot.LastDestinationSet == &s.victim && foot.LastDestinationUnknown
		&& foot.TargetsSet == 0);
	s.vehicleType.HunterSeeker = false;

	// Anything else drops the target for a free cell near the target's
	// cell (what NearByLocation finds for the same question); null.
	foot.Reset();
	foot.Target = &s.victim;
	foot.Range = 100;
	CellStruct nearby;
	CellStruct const from{8, 8};
	int const zone = MapClass::Instance.GetMovementZoneType(CellStruct{5, 5}, static_cast<MovementZone>(0), false);
	CellStruct const expected = *MapClass::Instance.NearByLocation(nearby, from, 2, zone, static_cast<MovementZone>(0),
		false, 1, 1, false, true, false, false, CellStruct{0, 0}, false, false);
	// VERIFIES 0x4D5690
	Check("no ring: null, the target dropped", foot.FootClass::ApproachTarget(false) == nullptr
		&& foot.TargetsSet == 1 && foot.LastTargetSet == nullptr && foot.DestinationsSet == 1
		&& foot.LastDestinationSet == &At(expected.X, expected.Y) && foot.LastDestinationUnknown);
}

void TestUnit(Scene & s)
{
	Vehicle & unit = s.vehicle;

	// A human's vehicle with nothing special: FootClass's body, asked with
	// false even when only asking (Sticky: it drops the target).
	unit.Owner = s.human;
	unit.Reset();
	unit.Target = &s.victim;
	unit.CurrentMission = Mission::Sticky;
	// VERIFIES 0x7414E0
	Check("plain: FootClass's body with false (it acts)", unit.UnitClass::ApproachTarget(true) == nullptr
		&& unit.TargetsSet == 1 && unit.DestinationsSet == 1);

	// A computer's Crusher runs over a crushable enemy soldier nearer than
	// Rules Crush (384): (5, 5) to (6, 5) is 256.
	unit.Owner = s.house;
	s.vehicleType.Crusher = true;
	s.victimType.Crushable = true;
	unit.Reset();
	unit.Target = &s.victim;
	s.victim.Location = Centre(6, 5);
	// VERIFIES 0x7414E0
	Check("crusher, asking: the target, nothing set", unit.UnitClass::ApproachTarget(true) == &s.victim
		&& unit.DestinationsSet == 0);
	// VERIFIES 0x7414E0
	Check("crusher: the target, set forced", unit.UnitClass::ApproachTarget(false) == &s.victim
		&& unit.DestinationsSet == 1 && unit.LastDestinationSet == &s.victim && unit.LastDestinationUnknown);
	// Too far (8, 8) is 3 x 362 away: FootClass's body (the ring).
	s.victim.Location = Centre(8, 8);
	unit.Reset();
	unit.Target = &s.victim;
	// VERIFIES 0x7414E0
	Check("crusher, too far: FootClass's ring", unit.UnitClass::ApproachTarget(false) == &At(6, 6));
	s.vehicleType.Crusher = false;

	// An OmniCrusher drives over any crushable (here: enemy) object, but
	// not for a human's vehicle that is to lose its target.
	s.vehicleType.OmniCrusher = true;
	unit.Owner = s.human;
	s.victim.Owner = s.house;
	unit.Reset();
	unit.Target = &s.victim;
	// VERIFIES 0x7414E0
	Check("OmniCrusher: the target", unit.UnitClass::ApproachTarget(false) == &s.victim
		&& unit.LastDestinationSet == &s.victim);
	s.victim.Owner = s.human;
	unit.Reset();
	unit.Target = &s.victim;
	// VERIFIES 0x7414E0
	Check("OmniCrusher, an ally: FootClass's ring", unit.UnitClass::ApproachTarget(false) == &At(6, 6));
	s.victim.Owner = s.house;
	unit.ShouldLoseTargetNow = 1;
	unit.Reset();
	unit.Target = &s.victim;
	// VERIFIES 0x7414E0
	Check("OmniCrusher, a human's losing its target: FootClass's ring", unit.UnitClass::ApproachTarget(false) == &At(6, 6));
	unit.ShouldLoseTargetNow = 0;
	s.victim.Owner = s.human;
	s.vehicleType.OmniCrusher = false;
	s.victimType.Crushable = false;

	// A balloon with a Vertical projectile heads for the target.
	s.vehicleType.BalloonHover = true;
	s.bullet.Vertical = true;
	unit.Reset();
	unit.Target = &s.victim;
	// VERIFIES 0x7414E0
	Check("balloon, Vertical: the target", unit.UnitClass::ApproachTarget(false) == &s.victim
		&& unit.LastDestinationSet == &s.victim);
	s.bullet.Vertical = false;
	unit.Reset();
	unit.Target = &s.victim;
	// VERIFIES 0x7414E0
	Check("balloon, not Vertical: FootClass's ring", unit.UnitClass::ApproachTarget(false) == &At(6, 6));
	s.vehicleType.BalloonHover = false;
	unit.Owner = s.house;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	RulesClass::Instance = &theWorld.Rules;
	{
		static Scene scene;
		TestGivingUp(scene);
		TestQueueAndDestination(scene);
		TestRing(scene);
		TestCarrierUnderBridge(scene);
		TestFallback(scene);
		TestUnit(scene);
		scene.victim.InLimbo = true;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w21a_approach: all passed\n");
	return 0;
}
