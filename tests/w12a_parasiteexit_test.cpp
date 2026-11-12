// A parasite leaves its victim (wave 12a).
// VERIFIES 0x62A4A0 (ParasiteClass::ExitUnit)
//
// Expected values by hand from the disassembly. The world's cells are clear
// ground in movement zone 7 (one table for movement zone 2) that speed type
// 2 walks, so IsClearToMove passes unless a cell is occupied; a blocked
// cell is swapped for TechnoClass::NearbyLocation's answer, which at frame
// 100 around (7, 7) is (8, 6) (w11u_nearby_test pins it). The facings: a
// victim facing 0 (north) is turned a quarter forward to 0x3FFF, which
// points the way out east (AdjacentCell 2) and the owner at DirType 64;
// 0x2000 turns to 0x5FFF (south-east, 3; 96); 0xF000 rounds to direction
// 0 and turns forward through the wrap to 0x2FFF (north-east, 1; 48).
// The owner's Unlimbo, UnInit, SetTarget, SetDestination and EnterIdleMode
// are the test doubles' recorders; Select, UpdateSight and GetWeapon are
// recorded by the drone below. The team rejoin (TeamClass::AddMember,
// verified elsewhere) is not exercised: OldTeam stays null.
#include "w10a_world.h"

#include "anim/animclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "parasite/parasiteclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// Bare clear ground at frame 100 with one movement zone table (every cell
// in zone 7) for movement zone 2. Reset frees the tables it finds, so the
// static one is taken out first.
void Fresh()
{
	static unsigned short zones[4] = {7, 7, 7, 7};
	MapClass::Instance.MovementZones[2] = nullptr;
	world.Reset();
	MapClass::Instance.MovementZones[2] = zones;
	Unsorted::CurrentFrame = 100;
}

bool At(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

bool Watching(AbstractClass * object)
{
	return PointerExpiredNotification::NotifyInvalidAnim.Array.FindItemIndex(object) != -1;
}

// A terror drone or squid that records what the way out asks of it beyond
// the doubles' own records.
class Drone : public FakeFoot
{
public:
	Drone() : FakeFoot(AbstractType::Unit)
	{
		Weapon.WeaponType = &Kind;
		Kind.ROF = 30;
	}
	bool Select() override
	{
		++Selects;
		return true;
	}
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		++Sights;
		SightZero = !outerRingsOnly && !unused && !forHouse && house == nullptr && range == 0;
	}
	WeaponStruct * GetWeapon(int index) override
	{
		LastWeaponIndex = index;
		return &Weapon;
	}
	int Selects = 0;
	int Sights = 0;
	bool SightZero = false;
	int LastWeaponIndex = -1;
	WeaponTypeClass Kind;
	WeaponStruct Weapon{};
};

// A drone inside a victim at cell (7, 7), the grapple animation playing and
// watched, the suppression over; the victim faces `facing`.
struct Scene
{
	explicit Scene(unsigned short facing, bool naval = false)
	{
		DroneType.SpeedType = 2;
		DroneType.MovementZone = 2;
		DroneType.Naval = naval;
		VictimType.SpeedType = 2;
		VictimType.MovementZone = 2;
		Owner.TypePtr = &DroneType;
		Owner.Owner = &House;
		Owner.Health = 120;
		Victim.TypePtr = &VictimType;
		Victim.Location = CoordStruct{7 * 256 + 128, 7 * 256 + 128, 0};
		Victim.PrimaryFacing.DesiredFacing = DirStruct{facing, 0};
		Victim.PrimaryFacing.StartFacing = DirStruct{facing, 0};
		Victim.PrimaryFacing.RotationTimer.TimeLeft = 0;
		Victim.AngleRotatedSideways = 0.5f;
		Victim.ParalysisTimer.StartTime = 3;
		Victim.ParalysisTimer.TimeLeft = 77;
		Victim.ParasiteEatingMe = &Owner;
		Parasite = new ParasiteClass(&Owner);
		Parasite->Victim = &Victim;
		Parasite->SuppressionTimer.StartTime = Unsorted::CurrentFrame - 60;
		Parasite->SuppressionTimer.TimeLeft = 50;
		Parasite->GrappleAnim = &Grapple;
		Parasite->GrappleState = 2;
		Parasite->GrappleAnimFrame = 6;
		Parasite->GrappleAnimDelay = 3;
		Parasite->GrappleAnimGotInvalid = true;
		PointerExpiredNotification::NotifyInvalidAnim.Array.AddItem(Parasite);
		Owner.ParasiteImUsing = Parasite;
		Owner.ArchiveTarget = &Victim;
	}
	~Scene()
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidAnim.Array;
		int const index = list.FindItemIndex(Parasite);
		if (index != -1) {
			list.RemoveItem(index);
		}
		Parasite->GrappleAnim = nullptr;
		Parasite->GrappleAnimGotInvalid = false;
		// FootClass's destructor would delete it again.
		Owner.ParasiteImUsing = nullptr;
		delete Parasite;
	}
	// The victim let go as every way out leaves it (the sideways roll
	// aside).
	bool Released() const
	{
		return Parasite->Victim == nullptr && Victim.ParasiteEatingMe == nullptr
			&& Victim.ParalysisTimer.StartTime == Unsorted::CurrentFrame && Victim.ParalysisTimer.TimeLeft == 0;
	}
	// The owner died in the victim.
	bool Died() const { return Owner.Health == 0 && Owner.UnInits == 1 && Owner.EnterIdles == 0; }
	// The grapple left as it was.
	bool GrappleKept() const
	{
		return Parasite->GrappleAnim == &Grapple && Grapple.UnInits == 0 && Parasite->GrappleState == 2
			&& Parasite->GrappleAnimFrame == 6 && Parasite->GrappleAnimDelay == 3 && Parasite->GrappleAnimGotInvalid
			&& Watching(Parasite);
	}
	HouseTypeClass Country;
	HouseClass House;
	UnitTypeClass DroneType;
	UnitTypeClass VictimType;
	Drone Owner;
	FakeFoot Victim{AbstractType::Unit};
	FakeAnim Grapple;
	ParasiteClass * Parasite = nullptr;
};

void TestSuppressed()
{
	Fresh();
	// Started at 100 with 50 frames: still running. The owner dies where it
	// is; the victim is let go, its sideways roll kept.
	Scene scene(0);
	scene.Parasite->SuppressionTimer.StartTime = 100;
	scene.Parasite->ExitUnit();
	Check("suppressed: the owner dies", scene.Died() && scene.Owner.Unlimbos == 0);
	Check("suppressed: the victim let go", scene.Released());
	Check("suppressed: the sideways roll kept", scene.Victim.AngleRotatedSideways == 0.5f);
	Check("suppressed: the grapple left alone", scene.GrappleKept());
	// A timer never started with time on it counts as running too.
	Scene stopped(0);
	stopped.Parasite->SuppressionTimer.StartTime = -1;
	stopped.Parasite->SuppressionTimer.TimeLeft = 1;
	stopped.Parasite->ExitUnit();
	Check("suppressed, stopped with time: the owner dies", stopped.Died());
}

void TestOut()
{
	Fresh();
	Scene scene(0);
	scene.Owner.LastTargetSet = &scene.Victim;
	scene.Parasite->ExitUnit();
	Check("out: placed on the victim's cell, facing east", scene.Owner.Unlimbos == 1
		&& At(scene.Owner.LastUnlimboCoords, 1920, 1920, 0) && scene.Owner.LastUnlimboFacing == static_cast<DirType>(64));
	Check("out: alive, not reselected", scene.Owner.Health == 120 && scene.Owner.UnInits == 0 && scene.Owner.Selects == 0);
	Check("out: no mega mission, targets dropped", scene.Owner.ArchiveTarget == nullptr && scene.Owner.TargetsSet == 1
		&& scene.Owner.LastTargetSet == nullptr && scene.Owner.DestinationsSet == 1
		&& scene.Owner.LastDestinationSet == nullptr);
	Check("out: idle (false, true) and a look around with zeros", scene.Owner.EnterIdles == 1
		&& !scene.Owner.LastEnterIdleInitial && scene.Owner.LastEnterIdleUnused && scene.Owner.Sights == 1
		&& scene.Owner.SightZero);
	Check("out: held for three times weapon 0's ROF", scene.Owner.LastWeaponIndex == 0
		&& scene.Owner.ParalysisTimer.StartTime == 100 && scene.Owner.ParalysisTimer.TimeLeft == 90);
	Check("out: the grapple ended", scene.Parasite->GrappleAnim == nullptr && scene.Grapple.UnInits == 1
		&& scene.Parasite->GrappleState == 0 && scene.Parasite->GrappleAnimFrame == 0
		&& scene.Parasite->GrappleAnimDelay == 0 && !scene.Parasite->GrappleAnimGotInvalid
		&& !Watching(scene.Parasite));
	Check("out: the victim let go, upright", scene.Released() && scene.Victim.AngleRotatedSideways == 0.0f);

	// The victim's cell occupied: the cell NearbyLocation gives instead.
	world.At(7, 7).OccupationFlags = 1;
	Scene blocked(0);
	blocked.Parasite->ExitUnit();
	Check("out, blocked: placed at (8, 6)", blocked.Owner.Unlimbos == 1
		&& At(blocked.Owner.LastUnlimboCoords, 2176, 1664, 0) && blocked.Owner.EnterIdles == 1);
	world.At(7, 7).OccupationFlags = 0;

	// With a mega mission the targets stay.
	Scene busy(0);
	busy.Owner.MegaMission = Mission::Attack;
	busy.Parasite->ExitUnit();
	Check("out, mega mission: targets kept, still idles", busy.Owner.ArchiveTarget == &busy.Victim
		&& busy.Owner.TargetsSet == 0 && busy.Owner.DestinationsSet == 0 && busy.Owner.EnterIdles == 1);

	// Reselected only for the player's house; the flag stays otherwise.
	Scene theirs(0);
	theirs.Owner.ShouldBeReselectOnUnlimbo = true;
	HouseClass::CurrentPlayer = nullptr;
	theirs.House.IsHumanPlayer = false;
	theirs.House.IsInPlayerControl = false;
	theirs.Parasite->ExitUnit();
	Check("out, not the player's: the flag stays", theirs.Owner.ShouldBeReselectOnUnlimbo && theirs.Owner.Selects == 0);
	Scene mine(0);
	mine.Owner.ShouldBeReselectOnUnlimbo = true;
	HouseClass::CurrentPlayer = &mine.House;
	mine.House.IsHumanPlayer = true;
	mine.Parasite->ExitUnit();
	Check("out, the player's: reselected once", !mine.Owner.ShouldBeReselectOnUnlimbo && mine.Owner.Selects == 1);
	HouseClass::CurrentPlayer = nullptr;
}

void TestFailures()
{
	Fresh();
	// Unlimbo refuses: the owner dies, the victim is let go and upright.
	Scene refused(0);
	refused.Owner.UnlimboResult = false;
	refused.Parasite->ExitUnit();
	Check("refused: tried once", refused.Owner.Unlimbos == 1);
	Check("refused: the owner dies", refused.Died() && refused.Owner.Sights == 0);
	Check("refused: the victim let go, upright", refused.Released() && refused.Victim.AngleRotatedSideways == 0.0f);
	Check("refused: the grapple left alone", refused.GrappleKept());

	// The parasite may not exist on water: never tried.
	world.At(7, 7).Land = LandType::Water;
	Scene water(0);
	water.Parasite->ExitUnit();
	Check("water: not placed, the owner dies", water.Owner.Unlimbos == 0 && water.Died() && water.Released());
	world.At(7, 7).Land = LandType::Clear;

	// The way out of a naval owner at the zero cell: from (-1, 0) facing
	// north, east is (0, 0).
	Scene edge(0, true);
	edge.Victim.Location = CoordStruct{-384, 128, 0};
	edge.Parasite->ExitUnit();
	Check("zero cell: not placed, the owner dies", edge.Owner.Unlimbos == 0 && edge.Died() && edge.Released());
}

void TestNaval()
{
	Fresh();
	// The suppression timer is not asked: still running here.
	Scene squid(0x2000, true);
	squid.Parasite->SuppressionTimer.StartTime = 100;
	squid.Parasite->ExitUnit();
	Check("naval: south-east of the victim, facing 96", squid.Owner.Unlimbos == 1
		&& At(squid.Owner.LastUnlimboCoords, 2176, 2176, 0) && squid.Owner.LastUnlimboFacing == static_cast<DirType>(96));
	Check("naval: out and the victim let go", squid.Owner.EnterIdles == 1 && squid.Released());

	Scene wrapped(0xF000, true);
	wrapped.Parasite->ExitUnit();
	Check("naval, 0xF000: north-east through the wrap, facing 48", wrapped.Owner.Unlimbos == 1
		&& At(wrapped.Owner.LastUnlimboCoords, 2176, 1664, 0) && wrapped.Owner.LastUnlimboFacing == static_cast<DirType>(48));

	// An occupied cell beside the victim is swapped for one near the
	// victim (NearbyLocation searches from the victim's own cell, which is
	// free).
	world.At(8, 8).OccupationFlags = 1;
	Scene blocked(0x2000, true);
	blocked.Parasite->ExitUnit();
	Check("naval, blocked: the victim's own cell instead", blocked.Owner.Unlimbos == 1
		&& At(blocked.Owner.LastUnlimboCoords, 1920, 1920, 0));
	world.At(8, 8).OccupationFlags = 0;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	int const parasites = ParasiteClass::Array.Count;
	TestSuppressed();
	TestOut();
	TestFailures();
	TestNaval();
	Check("every parasite gone again", ParasiteClass::Array.Count == parasites);
	MapClass::Instance.MovementZones[2] = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
