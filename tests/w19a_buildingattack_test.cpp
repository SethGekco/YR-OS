// A building's attack mission (wave 19a, foundation): BuildingClass::
// Mission_Attack for a SAM site (the power wait, the aircraft check, the
// turn, the shot, the AARate pause) and for every other building (no
// target, each fire error of the table at 0x44B728, a voxel turret's snap
// with the ROT quirk, an upgrade that fires both weapons, a prism tower
// with and without a supporter, a delayed-fire building, a gattling's
// rate); with it TechnoTypeClass's "fires repeatedly" question (0x712130).
//
// Expected values by hand from the disassembly, on the wave 10a world.
// The building's own slots (fire error, fire, target, aim, turret, warp,
// the mission queue, its range and render point) are scripted and record
// their calls; FacingClass, StartDelayedFire (inlined in the original),
// the gattling rate steps and the power percentage are the converted
// bodies. The pause a SAM site answers is AARate in frames plus 0 to 2
// from the scenario's random numbers: a copy of the scenario's Randomizer
// gives the expected draw. Not exercised: TryNextPlanningTokenNode (the
// building is never warping in) and the Special animation a prism tower
// plays when charging (the test types have none).
// VERIFIES 0x44ACF0
// VERIFIES 0x712130
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <deque>
#include <utility>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

unsigned char const BuildingFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object);

// The fire errors (YRpp FireError).
enum : int { OK = 0, AMMO = 1, FACING = 2, REARM = 3, ROTATING = 4, ILLEGAL = 5, CANT = 6, MOVING = 7, RANGE = 8,
	CLOAKED = 9, BUSY = 10 };

struct Site : FakeBuilding
{
	// Slot 240: the scripted answers in turn (the last one repeats).
	int GetFireError(AbstractClass * target, int weaponIndex, bool checkRange) override
	{
		Asked.push_back(weaponIndex);
		AskedTarget = target;
		AskedRange = AskedRange && checkRange;
		int const answer = Errors.empty() ? Error : Errors.front();
		if (!Errors.empty()) {
			Errors.pop_front();
		}
		return answer;
	}
	BulletClass * Fire(AbstractClass * target, int weaponIndex) override
	{
		Fired.emplace_back(target, weaponIndex);
		return nullptr;
	}
	// Slot 242: the target taken as it is.
	void SetTarget(AbstractClass * target) override
	{
		Target = target;
		++Sets;
	}
	int SelectWeapon(AbstractClass *) const override { return Weapon; }
	DirStruct * FireAngleTo(DirStruct * buffer, AbstractClass *) const override
	{
		*buffer = Toward;
		return buffer;
	}
	bool HasTurret() const override { return Turret; }
	bool IsNotWarpingIn() const override { return false; }
	void QueueMission(Mission mission, bool start) override
	{
		Queued.push_back(mission);
		QueuedStart = QueuedStart || start;
	}
	bool NextMission() override
	{
		++Nexts;
		return true;
	}
	int GetWeaponRange(int weaponIndex) const override
	{
		RangeAsked = weaponIndex;
		return Range;
	}
	CoordStruct * GetRenderCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	void Forget()
	{
		Asked.clear();
		AskedTarget = nullptr;
		AskedRange = true;
		Errors.clear();
		Fired.clear();
		Sets = 0;
		Queued.clear();
		QueuedStart = false;
		Nexts = 0;
		RangeAsked = -1;
		Uncloaks = 0;
	}

	std::deque<int> Errors;
	int Error = OK;
	std::vector<int> Asked;
	AbstractClass * AskedTarget = nullptr;
	bool AskedRange = true;
	std::vector<std::pair<AbstractClass *, int>> Fired;
	int Sets = 0;
	int Weapon = 0;
	DirStruct Toward{};
	bool Turret = false;
	std::vector<Mission> Queued;
	bool QueuedStart = false;
	int Nexts = 0;
	int Range = 0;
	mutable int RangeAsked = -1;
};

struct Things
{
	HouseClass House;
	BuildingTypeClass Type;
	BuildingTypeClass Upgrade;
	WeaponTypeClass Single;
	WeaponTypeClass Double;
	Site * Building = nullptr;
};

Things * things = nullptr;

// The building of the test at cell (5, 5), attacking, status 0, no target,
// facing north, a plain non-SAM type.
Site & Fresh()
{
	world->Reset();
	Things & t = *things;
	BuildingTypeClass & type = t.Type;
	type.Strength = 100;
	type.SAM = false;
	type.Powered = false;
	type.Drain = 0;
	type.IsGattling = false;
	type.RateUp = 0;
	type.RateDown = 0;
	type.WeaponStages = 0;
	type.WeaponStage[0] = 0;
	type.WeaponStage[1] = 0;
	type.TurretAnimIsVoxel = false;
	type.ROT = 0;
	type.IsAnimDelayedFire = false;
	type.DelayedFireDelay = 0;
	Site & b = *t.Building;
	b.Forget();
	b.Type = &t.Type;
	b.Owner = &t.House;
	b.AbstractFlags = BuildingFlags;
	b.Health = 100;
	Place(b, Centre(5, 5));
	b.CurrentMission = Mission::Attack;
	b.MissionStatus = 0;
	b.Target = nullptr;
	b.IsReadyToCommence = false;
	b.MissionAccumulateTime = 7;
	b.SupportingPrisms = 3;
	b.PrimaryFacing = FacingClass{};
	b.TurretAnimFrame = 0;
	b.GattlingValue = 100;
	b.CurrentGattlingStage = 0;
	b.UpgradeLevel = 0;
	b.Upgrades[0] = nullptr;
	b.PrismStage = 0;
	b.PrismTargetCoords = CoordStruct{-1, -1, -1};
	b.DelayBeforeFiring = 0;
	b.Weapon = 0;
	b.Toward = DirStruct{};
	b.Turret = false;
	b.Range = 0;
	t.House.PowerOutput = 0;
	t.House.PowerDrain = 0;
	RulesClass::Instance->PrismType = nullptr;
	return b;
}

// The pause: `frames` plus the scenario's next draw of 0 to 2.
int Delay(int frames)
{
	Randomizer twin = ScenarioClass::Instance->Random;
	return frames + twin.RandomRanged(0, 2);
}

using Shots = std::vector<std::pair<AbstractClass *, int>>;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

void TestFiresRepeatedly()
{
	Things & t = *things;
	BuildingTypeClass & type = t.Upgrade;
	t.Single.Burst = 1;
	t.Double.Burst = 2;
	type.Weapon[0].WeaponType = nullptr;
	type.Weapon[1].WeaponType = &t.Single;
	Check("repeat: no primary, no", !type.FiresRepeatedly());
	type.Weapon[0].WeaponType = &t.Single;
	type.Weapon[1].WeaponType = nullptr;
	Check("repeat: one single shot, no", !type.FiresRepeatedly());
	type.Weapon[1].WeaponType = &t.Single;
	Check("repeat: the same weapon twice, yes", type.FiresRepeatedly());
	type.Weapon[0].WeaponType = &t.Double;
	type.Weapon[1].WeaponType = nullptr;
	Check("repeat: a primary burst of 2, yes", type.FiresRepeatedly());
	type.Weapon[0].WeaponType = &t.Single;
	type.Weapon[1].WeaponType = &t.Double;
	Check("repeat: a secondary burst of 2, yes", type.FiresRepeatedly());
	WeaponTypeClass other;
	other.Burst = 1;
	type.Weapon[1].WeaponType = &other;
	Check("repeat: two single-shot weapons, no", !type.FiresRepeatedly());
	type.Weapon[0].WeaponType = nullptr;
	type.Weapon[1].WeaponType = nullptr;
}

void TestNoTarget()
{
	Site & b = Fresh();
	CheckIs("no target: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("no target: target cleared, no support", b.Sets == 1 && b.Target == nullptr && b.SupportingPrisms == 0);
	Check("no target: Guard queued, not started, then next", b.Queued.size() == 1 && b.Queued[0] == Mission::Guard
		&& !b.QueuedStart && b.Nexts == 1);
	Check("no target: nothing asked or fired", b.Asked.empty() && b.Fired.empty() && !b.IsReadyToCommence);

	// Waiting: nothing queued.
	b.Forget();
	b.CurrentMission = Mission::Wait;
	CheckIs("no target, waiting: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("no target, waiting: nothing queued", b.Queued.empty() && b.Nexts == 0 && b.Sets == 1);
}

void TestPlainShot()
{
	static Vehicle target;
	Site & b = Fresh();
	b.Target = &target;
	b.Weapon = 1;
	CheckIs("shot: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("shot: asked with weapon 1 and range", b.Asked == std::vector<int>{1} && b.AskedTarget == &target && b.AskedRange);
	Check("shot: ready to commence", b.IsReadyToCommence);
	Check("shot: weapon 1 fired", b.Fired == Shots{{&target, 1}});
	Check("shot: turret frame counted, time kept", b.TurretAnimFrame == 1 && b.MissionAccumulateTime == 7);
	Check("shot: nothing queued, no delayed fire", b.Queued.empty() && b.PrismStage == 0);

	// A gattling: the rate goes up by RateUp x the accumulated time.
	Fresh();
	b.Target = &target;
	b.Type->IsGattling = true;
	b.Type->RateUp = 3;
	b.Type->WeaponStages = 2;
	b.Type->WeaponStage[0] = 1000;
	b.Type->WeaponStage[1] = 2000;
	CheckIs("gattling shot: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("gattling shot: weapon 0 fired", b.Fired == Shots{{&target, 0}});
	Check("gattling shot: rate up 3 x 7, time cleared, no turret frame", b.GattlingValue == 121
		&& b.MissionAccumulateTime == 0 && b.TurretAnimFrame == 0);
}

void TestErrors()
{
	static Vehicle target;
	// Out of range (AMMO, ILLEGAL and CANT go the same way): the target
	// dropped, Guard queued, the time cleared; no turn (no target left).
	for (int error : {AMMO, ILLEGAL, CANT, RANGE}) {
		Site & b = Fresh();
		b.Target = &target;
		b.Error = error;
		b.Toward = DirStruct{0x4000, 0};
		char what[64];
		std::snprintf(what, sizeof(what), "error %d: 1", error);
		CheckIs(what, b.BuildingClass::Mission_Attack(), 1);
		std::snprintf(what, sizeof(what), "error %d: dropped, Guard, next, no turn", error);
		Check(what, b.Target == nullptr && b.Sets == 1 && b.SupportingPrisms == 0 && b.Queued.size() == 1
			&& b.Queued[0] == Mission::Guard && b.Nexts == 1 && b.PrimaryFacing.DesiredFacing.Raw == 0
			&& b.MissionAccumulateTime == 0 && b.Fired.empty() && b.TurretAnimFrame == 0);
	}
	{
		// Waiting: back at once, the time kept.
		Site & b = Fresh();
		b.Target = &target;
		b.Error = RANGE;
		b.CurrentMission = Mission::Wait;
		CheckIs("range, waiting: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("range, waiting: dropped, nothing queued, time kept", b.Target == nullptr && b.Queued.empty()
			&& b.MissionAccumulateTime == 7);
	}
	{
		// A gattling slows down first: RateDown x the accumulated time.
		Site & b = Fresh();
		b.Target = &target;
		b.Error = RANGE;
		b.Type->IsGattling = true;
		b.Type->RateDown = 2;
		b.Type->WeaponStages = 2;
		CheckIs("range, gattling: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("range, gattling: rate down 2 x 7, Guard", b.GattlingValue == 86 && b.Queued.size() == 1
			&& b.MissionAccumulateTime == 0);
	}
	{
		// FACING: turn toward the target, answer 2.
		Site & b = Fresh();
		b.Target = &target;
		b.Error = FACING;
		b.Toward = DirStruct{0x4000, 0};
		CheckIs("facing: 2", b.BuildingClass::Mission_Attack(), 2);
		Check("facing: turning, target kept, nothing counted", b.PrimaryFacing.DesiredFacing.Raw == 0x4000
			&& b.Target == &target && b.TurretAnimFrame == 0 && b.MissionAccumulateTime == 7 && b.Fired.empty());
		Check("facing: asked once (no turret)", b.Asked.size() == 1);
	}
	{
		// REARM: the same, the turret frame counted.
		Site & b = Fresh();
		b.Target = &target;
		b.Error = REARM;
		b.Toward = DirStruct{0x2000, 0};
		CheckIs("rearm: 2", b.BuildingClass::Mission_Attack(), 2);
		Check("rearm: turning, frame counted", b.PrimaryFacing.DesiredFacing.Raw == 0x2000 && b.TurretAnimFrame == 1);
	}
	{
		// A gattling at REARM speeds up instead.
		Site & b = Fresh();
		b.Target = &target;
		b.Error = REARM;
		b.Type->IsGattling = true;
		b.Type->RateUp = 1;
		b.Type->WeaponStages = 2;
		b.Type->WeaponStage[0] = 1000;
		b.Type->WeaponStage[1] = 2000;
		CheckIs("rearm, gattling: 2", b.BuildingClass::Mission_Attack(), 2);
		Check("rearm, gattling: rate up 7, no frame", b.GattlingValue == 107 && b.MissionAccumulateTime == 0
			&& b.TurretAnimFrame == 0);
	}
	{
		// BUSY: 1, nothing else (a gattling slows down).
		Site & b = Fresh();
		b.Target = &target;
		b.Error = BUSY;
		b.Toward = DirStruct{0x4000, 0};
		CheckIs("busy: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("busy: no turn, time kept", b.PrimaryFacing.DesiredFacing.Raw == 0 && b.MissionAccumulateTime == 7
			&& b.Target == &target && b.Queued.empty());
		Fresh();
		b.Target = &target;
		b.Error = BUSY;
		b.Type->IsGattling = true;
		b.Type->RateDown = 10;
		b.Type->WeaponStages = 2;
		CheckIs("busy, gattling: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("busy, gattling: rate down 70", b.GattlingValue == 30 && b.MissionAccumulateTime == 0);
	}
	{
		// CLOAKED: uncloak, turn, the time cleared.
		Site & b = Fresh();
		b.Target = &target;
		b.Error = CLOAKED;
		b.Toward = DirStruct{0x6000, 0};
		CheckIs("cloaked: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("cloaked: uncloaked, turning, time cleared", b.Uncloaks == 1 && b.PrimaryFacing.DesiredFacing.Raw == 0x6000
			&& b.MissionAccumulateTime == 0 && b.Target == &target);
	}
	// ROTATING, MOVING and anything above BUSY: turn, the time cleared.
	for (int error : {int{ROTATING}, int{MOVING}, 11}) {
		Site & b = Fresh();
		b.Target = &target;
		b.Error = error;
		b.Toward = DirStruct{0x8000, 0};
		char what[64];
		std::snprintf(what, sizeof(what), "error %d: 1", error);
		CheckIs(what, b.BuildingClass::Mission_Attack(), 1);
		std::snprintf(what, sizeof(what), "error %d: turning, time cleared, target kept", error);
		Check(what, b.PrimaryFacing.DesiredFacing.Raw == 0x8000 && b.MissionAccumulateTime == 0 && b.Target == &target
			&& b.Queued.empty() && b.Fired.empty() && b.Uncloaks == 0);
	}
}

// A voxel turret facing north (ROT 0 on its facing) asked for `toward`
// with the type's ROT `rot`: FACING, then (if it snapped) OK.
Site & Turret(int rot, unsigned short toward)
{
	static Vehicle target;
	Site & b = Fresh();
	b.Target = &target;
	b.Turret = true;
	b.Type->TurretAnimIsVoxel = true;
	b.Type->ROT = rot;
	b.Toward = DirStruct{toward, 0};
	b.Errors = {FACING};
	b.Error = OK;
	return b;
}

void TestVoxelSnap()
{
	// ROT 0: always snaps, then fires.
	Site & b = Turret(0, 0x7000);
	CheckIs("snap, ROT 0: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("snap, ROT 0: facing set, asked twice, fired", b.PrimaryFacing.DesiredFacing.Raw == 0x7000
		&& b.PrimaryFacing.StartFacing.Raw == 0x7000 && b.Asked.size() == 2 && b.Fired.size() == 1);

	// ROT 16: 0x1000 at most.
	Turret(16, 0x1000);
	CheckIs("snap, ROT 16, 0x1000: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("snap, ROT 16, 0x1000: snapped", b.PrimaryFacing.StartFacing.Raw == 0x1000 && b.Fired.size() == 1);
	Turret(16, 0xF000); // -0x1000
	CheckIs("snap, ROT 16, -0x1000: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("snap, ROT 16, -0x1000: snapped", b.PrimaryFacing.StartFacing.Raw == 0xF000 && b.Fired.size() == 1);
	Turret(16, 0x1001);
	CheckIs("snap, ROT 16, 0x1001: 2", b.BuildingClass::Mission_Attack(), 2);
	Check("snap, ROT 16, 0x1001: turning, asked once", b.PrimaryFacing.DesiredFacing.Raw == 0x1001
		&& b.PrimaryFacing.StartFacing.Raw == 0 && b.Asked.size() == 1 && b.Fired.empty());

	// Only ROT's low byte counts: 272 is 16 again.
	Turret(272, 0x1000);
	CheckIs("snap, ROT 272 as 16: 1", b.BuildingClass::Mission_Attack(), 1);
	Turret(272, 0x1001);
	CheckIs("snap, ROT 272 as 16, 0x1001: 2", b.BuildingClass::Mission_Attack(), 2);
	// ROT 128 is -0x8000 as a signed short: magnitude 0x8000, always.
	Turret(128, 0x8000);
	CheckIs("snap, ROT 128: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("snap, ROT 128: snapped half round", b.PrimaryFacing.StartFacing.Raw == 0x8000 && b.Fired.size() == 1);
	// ROT 255: 0xFF00, -0x100, magnitude 0x100.
	Turret(255, 0x0101);
	CheckIs("snap, ROT 255, 0x101: 2", b.BuildingClass::Mission_Attack(), 2);
	Turret(255, 0x0100);
	CheckIs("snap, ROT 255, 0x100: 1", b.BuildingClass::Mission_Attack(), 1);

	// No turret, or a non-voxel one: no snap.
	Turret(0, 0x7000);
	b.Turret = false;
	CheckIs("no turret: 2", b.BuildingClass::Mission_Attack(), 2);
	Turret(0, 0x7000);
	b.Type->TurretAnimIsVoxel = false;
	CheckIs("SHP turret: 2", b.BuildingClass::Mission_Attack(), 2);
	Check("SHP turret: asked once", b.Asked.size() == 1);
}

void TestUpgrade()
{
	static Vehicle target;
	Things & t = *things;
	Site & b = Fresh();
	b.Target = &target;
	b.Weapon = 1;
	b.UpgradeLevel = 1;
	b.Upgrades[0] = &t.Upgrade;
	t.Upgrade.Weapon[0].WeaponType = &t.Double;
	CheckIs("upgrade, repeating: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("upgrade, repeating: both weapons fired", b.Fired == Shots{{&target, 0}, {&target, 1}} && b.TurretAnimFrame == 1);

	Fresh();
	b.Target = &target;
	b.Weapon = 1;
	b.UpgradeLevel = 1;
	b.Upgrades[0] = &t.Upgrade;
	t.Upgrade.Weapon[0].WeaponType = &t.Single;
	CheckIs("upgrade, single: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("upgrade, single: nothing fired, frame counted", b.Fired.empty() && b.TurretAnimFrame == 1);

	// An upgrade level without an upgrade fires as usual.
	Fresh();
	b.Target = &target;
	b.UpgradeLevel = 1;
	CheckIs("upgrade level, none: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("upgrade level, none: weapon 0", b.Fired == Shots{{&target, 0}});
	t.Upgrade.Weapon[0].WeaponType = nullptr;
}

void TestDelayedFire()
{
	static Vehicle target;
	Site & b = Fresh();
	b.Target = &target;
	b.Weapon = 1;
	b.Type->IsAnimDelayedFire = true;
	b.Type->DelayedFireDelay = 12;
	CheckIs("delayed: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("delayed: stage 1 with weapon 1, the delay", b.PrismStage == 1 && b.PrismTargetCoords.X == 1
		&& b.PrismTargetCoords.Y == 0 && b.PrismTargetCoords.Z == 0 && b.DelayBeforeFiring == 12);
	Check("delayed: nothing fired yet, frame counted", b.Fired.empty() && b.TurretAnimFrame == 1);
}

// LIBRARY Delta6 IsAnimDelayedBurst=no (Phobos 0.5): a burst's later
// shot fires without the charge; the first still charges.
void TestDelayedBurst()
{
	static Vehicle target;
	CCINIClass art;
	art.WriteString("D6BURSTART", "IsAnimDelayedBurst", "no");
	auto shoot = [&](Library::Id id, int burst) -> Site & {
		Site & b = Fresh();
		b.Target = &target;
		b.Weapon = 1;
		b.Type->IsAnimDelayedFire = true;
		b.Type->DelayedFireDelay = 12;
		Library::Clear();
		Library::Select(id);
		Library::Delta6::Read_Anims_Art(b.Type, &art, "D6BURSTART");
		b.CurrentBurstIndex = burst;
		b.BuildingClass::Mission_Attack();
		return b;
	};
	Site & first = shoot(Library::Id::Delta6, 0);
	Check("no: the burst's first shot charges", first.PrismStage == 1 && first.Fired.empty());
	Site & later = shoot(Library::Id::Delta6, 1);
	Check("no: a later shot fires at once", later.PrismStage == 0 && later.Fired == Shots{{&target, 1}});
	Site & old = shoot(Library::Id::Delta5, 1);
	Check("Delta5: a later shot charges", old.PrismStage == 1 && old.Fired.empty());
	old.CurrentBurstIndex = 0;
	Library::Clear();
}

// A prism tower of the house at cell (x, y), ready to support.
Site * Tower(int x, int y)
{
	Site * const tower = new Site; // never deleted
	tower->Type = &things->Type;
	tower->Owner = &things->House;
	tower->AbstractFlags = BuildingFlags;
	tower->Health = 100;
	tower->IsAlive = true;
	tower->CurrentMission = Mission::Guard;
	Place(*tower, Centre(x, y));
	things->House.Buildings.AddItem(tower);
	return tower;
}

void TestPrism()
{
	static Vehicle target;
	Things & t = *things;
	Site & b = Fresh();
	t.Type.DelayedFireDelay = 9;
	RulesClass::Instance->PrismType = &t.Type;
	RulesClass::Instance->PrismSupportMax = 8;
	b.Target = &target;
	b.IsAlive = true;
	b.Range = 3 * 256; // three cells
	b.SupportingPrisms = 0;
	t.House.Buildings.AddItem(&b);
	// Candidates: two cells away (the nearest that qualifies), one cell
	// away but attacking, draining, rearming, delayed, dead or of another
	// type, and three cells away; four cells away is out of range.
	Site * const near = Tower(7, 5);
	Site * const attacking = Tower(6, 5);
	attacking->CurrentMission = Mission::Attack;
	Site * const drained = Tower(5, 6);
	drained->DrainingMe = &target;
	Site * const rearming = Tower(4, 5);
	rearming->RearmTimer.Start(30);
	Site * const delayed = Tower(5, 4);
	delayed->DelayBeforeFiring = 2;
	Site * const dead = Tower(6, 6);
	dead->IsAlive = false;
	static BuildingTypeClass otherType;
	otherType.Strength = 100;
	Site * const other = Tower(4, 4);
	other->Type = &otherType;
	Site * const far = Tower(5, 8);
	Site * const tooFar = Tower(9, 5);

	CheckIs("prism: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("prism: the range of weapon 1 asked", b.RangeAsked == 1);
	Check("prism: one supporter", b.SupportingPrisms == 1);
	Check("prism: the nearest charges toward this tower's FLH", near->PrismStage == 2
		&& Same(near->PrismTargetCoords, b.Location) && near->DelayBeforeFiring == 9);
	Check("prism: the others left alone", attacking->PrismStage == 0 && drained->PrismStage == 0
		&& rearming->PrismStage == 0 && delayed->PrismStage == 0 && dead->PrismStage == 0 && other->PrismStage == 0
		&& far->PrismStage == 0 && tooFar->PrismStage == 0);
	Check("prism: the tower itself not charged, nothing fired", b.PrismStage == 0 && b.Fired.empty()
		&& b.TurretAnimFrame == 1);

	// Without the near one: the tower three cells away (exactly in range).
	near->IsAlive = false;
	near->PrismStage = 0;
	b.SupportingPrisms = 0;
	CheckIs("prism, far: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("prism, far: three cells is in range", far->PrismStage == 2 && b.SupportingPrisms == 1);

	// Full support: the tower charges itself with weapon 0.
	far->PrismStage = 0;
	near->IsAlive = true;
	b.SupportingPrisms = 8;
	CheckIs("prism, full: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("prism, full: self-charge at stage 1", b.PrismStage == 1 && Same(b.PrismTargetCoords, CoordStruct{0, 0, 0})
		&& b.DelayBeforeFiring == 9 && b.SupportingPrisms == 8 && near->PrismStage == 0 && far->PrismStage == 0);

	// No one in range: the tower charges itself.
	b.PrismStage = 0;
	b.SupportingPrisms = 0;
	b.Range = 200;
	CheckIs("prism, alone: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("prism, alone: self-charge", b.PrismStage == 1 && b.SupportingPrisms == 0 && near->PrismStage == 0);

	for (Site * tower : {near, attacking, drained, rearming, delayed, dead, other, far, tooFar}) {
		tower->DrainingMe = nullptr;
		Retire(*tower);
	}
	t.House.Buildings.Clear();
	RulesClass::Instance->PrismType = nullptr;
}

// A SAM site aiming at an aircraft `z` leptons up.
Site & Sam(AbstractClass * target, int status)
{
	Site & b = Fresh();
	b.Type->SAM = true;
	b.Target = target;
	b.MissionStatus = status;
	return b;
}

void TestSam()
{
	static FakeAircraft plane;
	static Vehicle tank;
	plane.Location = CoordStruct{1000, 1000, 400};

	// A powered drain below full power waits.
	Site & b = Sam(&plane, 0);
	b.Type->Powered = true;
	b.Type->Drain = 10;
	things->House.PowerOutput = 50;
	things->House.PowerDrain = 100;
	CheckIs("SAM, low power: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, low power: nothing", b.MissionStatus == 0 && b.Sets == 0 && b.Queued.empty()
		&& b.PrimaryFacing.DesiredFacing.Raw == 0);
	// Full power goes on: aimed (the facing within 0x2000).
	things->House.PowerOutput = 100;
	b.Toward = DirStruct{0x2000, 0};
	CheckIs("SAM, full power, aimed: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, full power, aimed: status 1", b.MissionStatus == 1 && b.Target == &plane);

	// Not an aircraft, or one on the ground: dropped, Guard.
	Sam(&tank, 0);
	CheckIs("SAM, a tank: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, a tank: dropped, Guard, next", b.Target == nullptr && b.Sets == 1 && b.Queued.size() == 1
		&& b.Queued[0] == Mission::Guard && b.Nexts == 1 && b.MissionStatus == 0);
	plane.Location.Z = 0;
	Sam(&plane, 0);
	CheckIs("SAM, landed: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, landed: dropped, Guard", b.Target == nullptr && b.Queued.size() == 1);
	plane.Location.Z = 400;
	Sam(nullptr, 0);
	CheckIs("SAM, none: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, none: Guard", b.Sets == 1 && b.Queued.size() == 1);

	// Too far round (0x2001 either way): turn, status 0.
	Sam(&plane, 0);
	b.Toward = DirStruct{0xDFFF, 0};
	CheckIs("SAM, off by -0x2001: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, off by -0x2001: turning", b.MissionStatus == 0 && b.PrimaryFacing.DesiredFacing.Raw == 0xDFFF);
	Sam(&plane, 0);
	b.Toward = DirStruct{0xE000, 0};
	CheckIs("SAM, off by -0x2000: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, off by -0x2000: aimed", b.MissionStatus == 1 && b.PrimaryFacing.DesiredFacing.Raw == 0);

	// Still turning: nothing.
	Sam(&plane, 0);
	b.PrimaryFacing.SetROT(1);
	b.PrimaryFacing.SetDesired(DirStruct{0x4000, 0});
	b.Toward = DirStruct{0, 0};
	CheckIs("SAM, turning: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM, turning: status 0, nothing asked", b.MissionStatus == 0 && b.PrimaryFacing.DesiredFacing.Raw == 0x4000);

	// Status 1: the fire error decides.
	Sam(&plane, 1);
	b.Error = OK;
	CheckIs("SAM 1, OK: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM 1, OK: both weapons, status 0", b.Fired == Shots{{&plane, 0}, {&plane, 1}} && b.MissionStatus == 0
		&& b.Asked == std::vector<int>{0} && b.AskedRange);
	for (int error : {ILLEGAL, CANT, RANGE}) {
		Sam(&plane, 1);
		b.Error = error;
		CheckIs("SAM 1, dropping error: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("SAM 1, dropping error: dropped, status 0, no Guard", b.Target == nullptr && b.MissionStatus == 0
			&& b.Queued.empty() && b.Fired.empty());
	}
	Sam(&plane, 1);
	b.Error = FACING;
	CheckIs("SAM 1, FACING: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM 1, FACING: back to aiming", b.Target == &plane && b.MissionStatus == 0);
	for (int error : {AMMO, REARM, MOVING, BUSY}) {
		Sam(&plane, 1);
		b.Error = error;
		CheckIs("SAM 1, other error: 1", b.BuildingClass::Mission_Attack(), 1);
		Check("SAM 1, other error: stays", b.Target == &plane && b.MissionStatus == 1 && b.Fired.empty());
	}
	Sam(&tank, 1);
	CheckIs("SAM 1, a tank: 1", b.BuildingClass::Mission_Attack(), 1);
	Check("SAM 1, a tank: dropped, status 0, no Guard", b.Target == nullptr && b.MissionStatus == 0 && b.Queued.empty()
		&& b.Asked.empty());

	// Any other status: AARate (0.5 minutes: 450 frames) plus 0 to 2.
	MissionControlClass::Array[static_cast<int>(Mission::Attack)].AARate = 0.5;
	Sam(&plane, 2);
	int expected = Delay(450);
	CheckIs("SAM 2: AARate", b.BuildingClass::Mission_Attack(), expected);
	Sam(&plane, 7);
	MissionControlClass::Array[static_cast<int>(Mission::Attack)].AARate = 0.2;
	expected = Delay(180);
	CheckIs("SAM 7: AARate 0.2", b.BuildingClass::Mission_Attack(), expected);
	Check("SAM 7: nothing asked", b.Asked.empty() && b.Fired.empty() && b.MissionStatus == 7);
}

} // namespace

int main()
{
	RulesToTheEnd(); // building types die announcing themselves to the rules
	world = new World;
	things = new Things; // never deleted
	things->House.ArrayIndex = 0;
	things->Building = new Site; // never deleted
	TestFiresRepeatedly();
	TestNoTarget();
	TestPlainShot();
	TestErrors();
	TestVoxelSnap();
	TestUpgrade();
	TestDelayedFire();
	TestDelayedBurst();
	TestPrism();
	TestSam();
	things->House.Buildings.Clear();
	Retire(*things->Building);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w19a_buildingattack: all passed\n");
	return 0;
}
