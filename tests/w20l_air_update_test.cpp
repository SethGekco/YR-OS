// AircraftClass::Update (wave 20b, lower range): one logic frame of an
// aircraft, called by its qualified name on a fake aircraft in the wave
// 10a world. FootClass's frame (and TechnoClass's under it) is real; the
// aircraft is set up so it does nothing there, as in
// tests/w20l_foot_update_test.cpp. The aircraft records, in order, the
// target and destination it is told (slots 242 and 288), idling (slot
// 289), its destruction (slot 56) and removal (slot 62), NextMission (slot
// 123), and "|" when FootClass's frame starts (the first GetTechnoType).
// Covered: the lock by mission, the temporal weapon's frame, the chrono
// sparkle, the locomotor while warped (and a death there), the early end
// while warped out or phasing in under a temporal weapon, the target in
// the air and the cloaked one, a death in FootClass's frame, sinking (the
// fall, the end under the ground, the Wake spark from the scenario's
// generator), the Trailer, leaving the map, the invalid cell, the next
// mission, the spent round, the smoke and a Carryall's cargo. Expected
// values by hand from the pseudocode and the disassembly of 0x414BB0 (the
// mission table at 0x4151C0); random draws replayed from a twin of the
// scenario's generator, whose state after the frame shows how many draws
// were made.
// VERIFIES 0x414BB0
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "types/weapontypeclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "temporal/temporalclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

struct Plane : FakeAircraft
{
	bool IsInAir() const override { return Air; }
	TechnoTypeClass * GetTechnoType() const override
	{
		if (!Started) {
			Started = true;
			Log += "|;";
		}
		return AircraftClass::GetTechnoType();
	}
	void SetTarget(AbstractClass * target) override
	{
		Log += target == nullptr ? "T-;" : "T+;";
		Target = target;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Log += std::string(destination == nullptr ? "D-" : "D+") + (unknown ? "1;" : "0;");
		Destination = destination;
	}
	bool EnterIdleMode(bool initial, bool unused) override
	{
		Log += std::string("I") + (initial ? "1" : "0") + (unused ? "1;" : "0;");
		return false;
	}
	void RegisterDestruction(TechnoClass * destroyer) override { Log += destroyer == nullptr ? "X-;" : "X+;"; }
	void UnInit() override { Log += "U;"; }
	bool NextMission() override
	{
		Log += "N;";
		return true;
	}
	bool IsLeavingMap() const override { return Leaving; }

	bool Air = false;
	bool Leaving = false;
	mutable bool Started = false;
	mutable std::string Log;
};

// A target whose flight (slot 21) and sensing by a house (slot 203) the
// test sets.
struct Mark : Vehicle
{
	bool IsInAir() const override { return Air; }
	bool IsSensorVisibleToHouse(HouseClass * house) const override
	{
		++SensedAsked;
		LastSensedHouse = house;
		return Sensed;
	}
	bool Air = false;
	bool Sensed = false;
	mutable int SensedAsked = 0;
	mutable HouseClass * LastSensedHouse = nullptr;
};

// A locomotor that counts Process and can kill the object it moves.
struct Legs : Motor
{
	bool OPENYR_SYSTEM_CALL Process() override
	{
		++Processes;
		if (Kill != nullptr) {
			Kill->IsAlive = false;
		}
		return true;
	}
	int Processes = 0;
	ObjectClass * Kill = nullptr;
};

// A temporal weapon whose frame (slot 23) counts.
struct Clock : TemporalClass
{
	void Update() override { ++Updates; }
	int Updates = 0;
};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country;
	AircraftTypeClass Type;
	UnitTypeClass OtherType;
	Plane Air;
	Mark Victim;
	Vehicle Cargo;
	Legs Loco;
	Clock Temporal;
	AnimTypeClass * Sparkle = nullptr;
	AnimTypeClass * Wake = nullptr;
	AnimTypeClass * Trailer = nullptr;
	AnimTypeClass * Smoke = nullptr; // SGRYSMK1, made by TestSmoke
};

// A frame on which no periodic step of the frames runs (see the foot
// update test): not a multiple of 3, 16, 24, 100 or 1000, bit 2 clear,
// the low two bits not both clear.
constexpr int QuietFrame = 97;

int anims = 0;
int destroyed = 0;

// The aircraft at (5, 5) at full health, owned by a computer house in a
// campaign, on the ground, standing, nothing targeted, the targeting,
// mission and sight timers running; Guard; neither warped nor sinking.
void Arm(Rig & r)
{
	anims = AnimClass::Array.Count;
	destroyed = DestroyedObjects.Count;
	Unsorted::CurrentFrame = QuietFrame;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass & rules = *RulesClass::Instance;
	rules.RadApplicationDelay = 1;
	rules.RadLevelMax = 500;
	rules.SinkingSound = -1;
	rules.ConditionRed = 0.25;
	rules.ChronoSparkle1 = r.Sparkle;
	rules.Wake = r.Wake;
	ScenarioClass::Instance->Random = Randomizer(1u);
	r.House.ArrayIndex = 0;
	r.House.IsHumanPlayer = false;
	r.House.IsInPlayerControl = false;
	r.House.Type = &r.Country;
	r.House.Allies = 0;
	r.Enemy.ArrayIndex = 1;
	r.Enemy.Type = &r.Country;
	r.Enemy.Allies = 0;
	r.Type.Strength = 200;
	r.Type.Organic = false;
	r.Type.ResourceDestination = false;
	r.Type.DamageSparks = false;
	r.Type.ImmuneToRadiation = true;
	r.Type.BalloonHover = false;
	r.Type.Pushy = false;
	r.Type.HoverAttack = false;
	r.Type.DeployToLand = false;
	r.Type.WalkRate = 3;
	r.Type.IdleRate = 0;
	r.Type.MoveSound.Clear();
	r.Type.VoiceFalling = -1;
	r.Type.VoiceSinking = -1;
	r.Type.VoiceCrashing = -1;
	r.Type.SinkingSound = -1;
	r.Type.CrashingSound = -1;
	r.Type.Trailer = nullptr;
	r.Type.SpawnDelay = 3;
	r.Type.FlyBy = false;
	r.Type.FlyBack = false;
	r.Type.Carryall = false;
	r.OtherType.Strength = 100;

	Plane & a = r.Air;
	a.Type = &r.Type;
	a.Owner = &r.House;
	a.Locomotor = &r.Loco;
	r.Loco.Link_To_Object(&a);
	r.Loco.Moving = false;
	r.Loco.Processes = 0;
	r.Loco.Kill = nullptr;
	Place(a, Centre(5, 5));
	a.Health = 200;
	a.EstimatedHealth = 200;
	a.Target = nullptr;
	a.Destination = nullptr;
	a.Team = nullptr;
	a.Berzerk = false;
	a.CurrentMission = Mission::Guard;
	a.QueuedMission = Mission::None;
	a.TargetingTimer.Start(1000);
	a.UpdateTimer.Start(1000);
	a.SightTimer.Start(1000);
	a.Veterancy.Veterancy = 0.0f;
	a.CurrentRanking = 2;
	a.Flashing.DurationRemaining = 0;
	a.DrainingMe = nullptr;
	a.DrainTarget = nullptr;
	a.EMPLockRemaining = 0;
	a.CloakState = 0;
	a.ShouldLoseTargetNow = 0;
	a.Height = 0;
	a.OnBridge = false;
	a.IsInPlayfield = true;
	a.unknown_bool_6B3 = true;
	a.IonRippleBump = true;
	a.IsMoveSoundPlaying = false;
	a.MoveSoundDelay = 0;
	a.IsFallingDown = false;
	a.WasFallingDown = false;
	a.IsSinking = false;
	a.WasSinkingAlready = false;
	a.IsCrashing = false;
	a.WasCrashingAlready = false;
	a.DirectRockerLinkedUnit = nullptr;
	a.IsAttackedByLocomotor = false;
	a.BeingWarpedOut = false;
	a.WarpingOut = false;
	a.IsImmobilized = false;
	a.TemporalTargetingMe = nullptr;
	a.QueueUpToEnter = nullptr;
	a.ParasiteEatingMe = nullptr;
	a.MoveSoundAudioController.EventType = nullptr;
	a.Passengers.NumPassengers = 0;
	a.Passengers.FirstPassenger = nullptr;
	a.IsLocked = true;
	a.ShouldLoseAmmo = false;
	a.Ammo = 3;
	a.Ready = false;
	a.Air = false;
	a.Leaving = false;
	a.Started = false;
	a.Log.clear();
	r.Temporal.Updates = 0;

	r.Victim.Type = &r.OtherType;
	r.Victim.Owner = &r.Enemy;
	Place(r.Victim, Centre(6, 5));
	r.Victim.AbstractFlags = 0x7; // a techno, an object, a foot (the loading constructor sets none)
	r.Victim.CloakState = 0;
	r.Victim.Air = false;
	r.Victim.Sensed = false;
	r.Victim.SensedAsked = 0;
	r.Victim.LastSensedHouse = nullptr;
	r.Victim.DrainingMe = nullptr;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).RadLevel = 0.0;
			world->At(x, y).AttachedTag = nullptr;
			world->At(x, y).AltFlags = 0;
		}
	}
}

void Run(Rig & r)
{
	r.Air.AircraftClass::Update();
}

// The frame in a running game, where an animation is put on the map at
// its place (ObjectClass::Unlimbo places nothing otherwise).
void RunActive(Rig & r)
{
	Game::IsActive = true;
	Run(r);
	Game::IsActive = false;
}

// The animations made by the frame, oldest first.
std::vector<AnimClass *> Made()
{
	std::vector<AnimClass *> made;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		made.push_back(AnimClass::Array.Items[i]);
	}
	return made;
}

// The animations made go again (off the display's layers first).
void Clean()
{
	for (AnimClass * const anim : Made()) {
		if (Alive(anim)) {
			DisplayClass::Instance.Remove(anim);
		}
	}
	DropAnims(anims, destroyed);
}

bool SameState(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof(left.Table)) == 0;
}

// A seed whose first draw in [min, max] satisfies `want`.
template<class F>
unsigned SeedFor(int min, int max, F want)
{
	for (unsigned seed = 1;; ++seed) {
		Randomizer twin(seed);
		if (want(twin.RandomRanged(min, max))) {
			return seed;
		}
	}
}

// ---- The lock, the temporal weapon, warping ------------------------------

void TestLock(Rig & r)
{
	// Warped out, so the frame ends before FootClass's: the lock holds
	// through Attack, ParadropOverfly and the spy plane missions only.
	struct Case
	{
		Mission mission;
		bool kept;
	};
	Case const cases[] = {
		{Mission::Attack, true}, {Mission::ParadropOverfly, true}, {Mission::SpyplaneApproach, true},
		{Mission::SpyplaneOverfly, true}, {Mission::Guard, false}, {Mission::Sleep, false}, {Mission::None, false},
		{Mission::Move, false}, {Mission::ParadropApproach, false}, {Mission::Wait, false},
		{Mission::AttackMove, false}, {Mission::Count, false},
	};
	for (Case const & one : cases) {
		Arm(r);
		r.Air.BeingWarpedOut = true;
		r.Air.CurrentMission = one.mission;
		Run(r);
		std::string const label = "the lock in mission " + std::to_string(static_cast<int>(one.mission));
		Check(label.c_str(), r.Air.IsLocked == one.kept && !r.Air.Started);
	}
}

void TestWarp(Rig & r)
{
	// Warped out on frame 96 (a multiple of 24): a ChronoSparkle1 where
	// the aircraft is, the target and the destination go (with true), no
	// locomotor, and FootClass's frame does not run.
	Arm(r);
	r.Air.BeingWarpedOut = true;
	r.Air.Target = &r.Victim;
	r.Air.Destination = &world->At(7, 5);
	r.Air.TemporalTargetingMe = &r.Temporal;
	Unsorted::CurrentFrame = 96;
	RunActive(r);
	std::vector<AnimClass *> made = Made();
	Check("warped out: the temporal weapon's frame", r.Temporal.Updates == 1);
	Check("warped out on frame 96: one ChronoSparkle1 where the aircraft is, no delay", made.size() == 1
		&& made[0]->Type == r.Sparkle && made[0]->LoopDelay == 0 && made[0]->Location.X == 5 * 256 + 128
		&& made[0]->Location.Y == 5 * 256 + 128);
	Check("warped out: target and destination go, nothing more", r.Air.Log == "T-;D-1;" && r.Loco.Processes == 0
		&& r.Air.unknown_bool_6B3 && r.Air.Target == nullptr && r.Air.Destination == nullptr);
	Clean();

	// No sparkle on frame 97, nor without a ChronoSparkle1; nothing to
	// drop, nothing dropped.
	Arm(r);
	r.Air.BeingWarpedOut = true;
	Run(r);
	Check("warped out on frame 97: no sparkle; no target or destination, no calls", Made().empty() && r.Air.Log.empty());
	Arm(r);
	r.Air.BeingWarpedOut = true;
	RulesClass::Instance->ChronoSparkle1 = nullptr;
	Unsorted::CurrentFrame = 96;
	Run(r);
	Check("no ChronoSparkle1: no sparkle", Made().empty());
	Clean();

	// Library Delta 4 ChronoSparkleDisplayDelay=10 (Phobos 0.4).
	{
		CCINIClass ini;
		ini.WriteString("General", "ChronoSparkleDisplayDelay", "10");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Read_General(&ini);
		Arm(r);
		r.Air.BeingWarpedOut = true;
		Unsorted::CurrentFrame = 90;
		RunActive(r);
		Check("delta4 delay 10: frame 90, a sparkle", Made().size() == 1);
		Clean();
		Arm(r);
		r.Air.BeingWarpedOut = true;
		Unsorted::CurrentFrame = 96;
		RunActive(r);
		Check("delta4 delay 10: frame 96, none", Made().empty());
		Clean();
		Library::Clear();
	}

	// Warped out while immobilized: the locomotor runs first.
	Arm(r);
	r.Air.BeingWarpedOut = true;
	r.Air.IsImmobilized = true;
	r.Air.Target = &r.Victim;
	Run(r);
	Check("warped out, immobilized: Process, then the target goes", r.Loco.Processes == 1 && r.Air.Log == "T-;");
	// ... and a death there ends the frame.
	Arm(r);
	r.Air.BeingWarpedOut = true;
	r.Air.IsImmobilized = true;
	r.Air.Target = &r.Victim;
	r.Loco.Kill = &r.Air;
	Run(r);
	Check("killed by the locomotor: nothing more", r.Loco.Processes == 1 && r.Air.Log.empty() && r.Air.Target == &r.Victim);
	r.Air.IsAlive = true;
	// FIX AircraftUpdateNoLocomotor: a missing locomotor processes nothing
	// (the executable raises E_POINTER there).
	if constexpr (Fixes::Enabled) {
		Arm(r);
		r.Air.BeingWarpedOut = true;
		r.Air.IsImmobilized = true;
		r.Air.Target = &r.Victim;
		r.Air.Locomotor = nullptr;
		Run(r);
		Check("no locomotor: nothing processed, the target goes", r.Air.Log == "T-;");
		r.Air.Locomotor = &r.Loco;
	}

	// Phasing in under a temporal weapon: Process, then the early end.
	Arm(r);
	r.Air.WarpingOut = true;
	r.Air.TemporalTargetingMe = &r.Temporal;
	r.Air.Destination = &world->At(7, 5);
	Run(r);
	Check("phasing in, temporal weapon: its frame, Process, the destination goes, no FootClass frame",
		r.Temporal.Updates == 1 && r.Loco.Processes == 1 && r.Air.Log == "D-1;" && r.Air.unknown_bool_6B3);
	// Phasing in without one: Process, then on into FootClass's frame
	// (which processes again).
	Arm(r);
	r.Air.WarpingOut = true;
	Run(r);
	Check("phasing in, no temporal weapon: on to FootClass's frame", r.Loco.Processes == 2 && r.Air.Started
		&& !r.Air.unknown_bool_6B3);
}

// ---- Targets, FootClass's frame -----------------------------------------

// Library Alpha 6 (RockPatch 1.08 SE): an AACombat=yes Fighter type
// with an AA projectile keeps a target in the air; without either, or in
// Alpha 5 (which does not read the key), it is dropped as gamemd does.
void TestAirToAir(Rig & r)
{
	BulletTypeClass * const flak = new BulletTypeClass("W20LFLAK"); // never deleted
	WeaponTypeClass * const gun = new WeaponTypeClass("W20LGUN");   // never deleted
	gun->Projectile = flak;
	char const savedID[] = "W20LJET";
	std::strcpy(r.Type.ID, savedID);
	r.Type.Weapon[0].WeaponType = gun;
	CCINIClass ini;
	ini.WriteString("W20LJET", "AACombat", "yes");
	auto const kept = [&](Library::Id id, bool fighter, bool aa) {
		Library::Clear();
		Library::Select(id);
		Library::Read_Techno_Type(&r.Type, &ini);
		r.Type.Fighter = fighter;
		flak->AA = aa;
		Arm(r);
		r.Air.Target = &r.Victim;
		r.Victim.Air = true;
		Run(r);
		bool const result = r.Air.Target == &r.Victim;
		Library::Clear();
		return result;
	};
	Check("alpha6 AACombat, Fighter, AA: the target in the air kept", kept(Library::Id::Alpha6, true, true));
	Check("alpha6 AACombat without Fighter: dropped", !kept(Library::Id::Alpha6, false, true));
	Check("alpha6 AACombat without an AA projectile: dropped", !kept(Library::Id::Alpha6, true, false));
	Check("alpha5 does not read AACombat: dropped", !kept(Library::Id::Alpha5, true, true));
	r.Type.Fighter = false;
	r.Type.Weapon[0].WeaponType = nullptr;
	r.Type.ID[0] = '\0';
	r.Air.Target = nullptr;
	r.Victim.Air = false;
}

void TestTargets(Rig & r)
{
	// A target in the air is dropped before FootClass's frame.
	Arm(r);
	r.Air.Target = &r.Victim;
	r.Victim.Air = true;
	Run(r);
	Check("a target in the air: dropped first", r.Air.Log.rfind("T-;|;", 0) == 0 && r.Air.Target == nullptr);

	// A cloaked enemy the owner's sensors miss: dropped; the sensors asked
	// for the owner.
	Arm(r);
	r.Air.Target = &r.Victim;
	r.Victim.CloakState = 2;
	Run(r);
	Check("cloaked, not sensed: dropped first", r.Air.Log.rfind("T-;|;", 0) == 0 && r.Victim.SensedAsked == 1
		&& r.Victim.LastSensedHouse == &r.House);

	struct Case
	{
		char const * label;
		void (*set)(Rig &);
	};
	Case const kept[] = {
		{"cloaked but sensed: kept", [](Rig & rig) { rig.Victim.Sensed = true; }},
		{"cloaking (1): kept", [](Rig & rig) { rig.Victim.CloakState = 1; }},
		{"uncloaking (3): kept", [](Rig & rig) { rig.Victim.CloakState = 3; }},
		{"not a techno: kept", [](Rig & rig) { rig.Victim.AbstractFlags &= static_cast<unsigned char>(~0x1u); }},
	};
	for (Case const & one : kept) {
		Arm(r);
		r.Air.Target = &r.Victim;
		r.Victim.CloakState = 2;
		one.set(r);
		Run(r);
		Check(one.label, r.Air.Log.rfind("|;", 0) == 0 && r.Air.Target == &r.Victim);
		r.Victim.AbstractFlags |= 0x1u;
	}
	// Owned by the aircraft's own house (it can overpower it): not
	// dropped by this test (TechnoClass's frame drops such a target of a
	// computer house afterwards); the sensors are not asked.
	Arm(r);
	r.Air.Target = &r.Victim;
	r.Victim.CloakState = 2;
	r.Victim.Owner = &r.House;
	Run(r);
	Check("cloaked but overpowerable: not dropped before FootClass's frame", r.Air.Log.rfind("|;", 0) == 0
		&& r.Victim.SensedAsked == 0);

	// A death in FootClass's frame (the locomotor's Process) ends it.
	Arm(r);
	r.Loco.Kill = &r.Air;
	r.Air.ShouldLoseAmmo = true;
	r.Air.Ready = true;
	Run(r);
	Check("dead in FootClass's frame: nothing more", r.Loco.Processes == 1 && r.Air.Ammo == 3 && r.Air.ShouldLoseAmmo
		&& r.Air.Log == "|;");
	r.Air.IsAlive = true;
}

// ---- Sinking, the trailer -------------------------------------------------

void TestSinking(Rig & r)
{
	// 5 leptons down; nothing more on frame 97.
	Arm(r);
	r.Air.IsSinking = true;
	Run(r);
	Check("sinking: 5 leptons down, no spark", r.Air.Location.Z == -5 && r.Air.Location.X == 5 * 256 + 128
		&& r.Air.Location.Y == 5 * 256 + 128 && Made().empty() && r.Air.Log == "|;");

	// 400 under the ground is not yet the end; 401 is.
	Arm(r);
	r.Air.IsSinking = true;
	r.Air.Height = -400;
	Run(r);
	Check("sinking at -400: goes on", r.Air.Log == "|;");
	Arm(r);
	r.Air.IsSinking = true;
	r.Air.Height = -401;
	r.Air.ShouldLoseAmmo = true;
	Run(r);
	Check("sinking below -400: destroyed (no destroyer), removed, nothing more", r.Air.Log == "|;X-;U;"
		&& r.Air.ShouldLoseAmmo);

	// Frame 92 (a multiple of 4): a Wake spark beside the aircraft at
	// ground level, Y moved by the first draw and X by the second.
	unsigned const seed = SeedFor(-170, 170, [](int first) { return first != 0; });
	Randomizer twin(seed);
	int const dy = twin.RandomRanged(-170, 170);
	int const dx = twin.RandomRanged(-170, 170);
	Arm(r);
	ScenarioClass::Instance->Random = Randomizer(seed);
	r.Air.IsSinking = true;
	r.Air.Height = 100;
	r.Air.Location.Z = 300;
	Unsorted::CurrentFrame = 92;
	RunActive(r);
	std::vector<AnimClass *> made = Made();
	Check("sinking on frame 92: a Wake spark, no delay", made.size() == 1 && made[0]->Type == r.Wake
		&& made[0]->LoopDelay == 0);
	Check("sinking on frame 92: X by the second draw, Y by the first", made.size() == 1
		&& made[0]->Location.X == 5 * 256 + 128 + dx && made[0]->Location.Y == 5 * 256 + 128 + dy && dx != dy);
	Check("sinking on frame 92: two draws of the scenario's generator", SameState(ScenarioClass::Instance->Random, twin));
	Clean();
}

void TestTrailer(Rig & r)
{
	r.Type.Trailer = r.Trailer;
	Arm(r);
	r.Type.Trailer = r.Trailer;
	r.Type.SpawnDelay = 7;
	Unsorted::CurrentFrame = 98;
	RunActive(r);
	std::vector<AnimClass *> made = Made();
	Check("Trailer on frame 98 every 7: one, a frame late, where the aircraft is", made.size() == 1
		&& made[0]->Type == r.Trailer && made[0]->LoopDelay == 1 && made[0]->Location.X == 5 * 256 + 128
		&& made[0]->Location.Y == 5 * 256 + 128);
	Clean();
	Arm(r);
	r.Type.Trailer = r.Trailer;
	r.Type.SpawnDelay = 7;
	Run(r);
	Check("Trailer on frame 97 every 7: none", Made().empty());
	// FIX AircraftTrailerNoDelay: a SpawnDelay of 0 leaves no trailer (the
	// executable divides by zero there).
	if constexpr (Fixes::Enabled) {
		Arm(r);
		r.Type.Trailer = r.Trailer;
		r.Type.SpawnDelay = 0;
		Run(r);
		Check("SpawnDelay 0: no trailer", Made().empty());
	}
	Arm(r);
	Unsorted::CurrentFrame = 98;
	r.Type.SpawnDelay = 7;
	Run(r);
	Check("no Trailer: none", Made().empty());
}

// ---- Leaving the map, the invalid cell, the next mission, the round ------

void TestLeaving(Rig & r)
{
	RectangleStruct const visible = MapClass::Instance.VisibleRect;
	// VisibleRect.Y 5: (5, 5) is out of the usable area (x + y must exceed
	// 4 + 10) but on the map's diamond.
	struct Case
	{
		char const * label;
		int y;
		CoordStruct at;
		bool flyBy;
		bool flyBack;
		bool leaving;
		bool removed;
	};
	Case const cases[] = {
		{"out of the usable area, leaving: removed", 5, Centre(5, 5), false, false, true, true},
		{"out of the usable area, not leaving: kept", 5, Centre(5, 5), false, false, false, false},
		{"out of the usable area, FlyBy, leaving: kept (on the map)", 5, Centre(5, 5), true, false, true, false},
		{"out of the usable area, FlyBack, leaving: kept (on the map)", 5, Centre(5, 5), false, true, true, false},
		{"in the usable area, leaving: kept", -2, Centre(5, 5), false, false, true, false},
		{"off the map, FlyBy, leaving: removed", -2, Centre(0, 0), true, false, true, true},
		{"off the map, FlyBy, not leaving: kept", -2, Centre(0, 0), true, false, false, false},
	};
	for (Case const & one : cases) {
		Arm(r);
		MapClass::Instance.VisibleRect.Y = one.y;
		r.Air.Location = one.at;
		r.Type.FlyBy = one.flyBy;
		r.Type.FlyBack = one.flyBack;
		r.Air.Leaving = one.leaving;
		r.Air.ShouldLoseAmmo = true;
		Run(r);
		MapClass::Instance.VisibleRect = visible;
		Check(one.label, one.removed ? (r.Air.Log == "|;U;" && r.Air.ShouldLoseAmmo)
			: (r.Air.Log == "|;" && !r.Air.ShouldLoseAmmo));
	}
}

void TestRest(Rig & r)
{
	// The invalid cell as the destination, or as the target: let go.
	Arm(r);
	r.Air.Destination = &MapClass::InvalidCell;
	Run(r);
	Check("the invalid cell as the destination: no destination, no target, idle", r.Air.Log == "|;D-1;T-;I01;"
		&& r.Air.Destination == nullptr);
	Arm(r);
	r.Air.Target = &MapClass::InvalidCell;
	Run(r);
	Check("the invalid cell as the target: the same", r.Air.Log == "|;D-1;T-;I01;" && r.Air.Target == nullptr);

	// Ready for the next mission: it starts.
	Arm(r);
	r.Air.Ready = true;
	Run(r);
	Check("ready: NextMission", r.Air.Log == "|;N;");

	// A spent round comes off once the attack is over.
	Arm(r);
	r.Air.ShouldLoseAmmo = true;
	Run(r);
	Check("ShouldLoseAmmo in Guard: one round less, the flag down", r.Air.Ammo == 2 && !r.Air.ShouldLoseAmmo);
	Arm(r);
	r.Air.ShouldLoseAmmo = true;
	r.Air.CurrentMission = Mission::Attack;
	Run(r);
	Check("ShouldLoseAmmo in Attack: kept", r.Air.Ammo == 3 && r.Air.ShouldLoseAmmo);
}

// ---- Smoke ---------------------------------------------------------------

// The frame with the scenario's generator at `seed`; whether exactly one
// draw was made.
bool SmokeRun(Rig & r, unsigned seed, int health, int height, bool active = false)
{
	Arm(r);
	ScenarioClass::Instance->Random = Randomizer(seed);
	r.Air.Health = health;
	r.Air.EstimatedHealth = health;
	r.Air.Height = height;
	if (active) {
		RunActive(r);
	} else {
		Run(r);
	}
	Randomizer twin(seed);
	twin.RandomRanged(0, 99);
	return SameState(ScenarioClass::Instance->Random, twin);
}

void TestSmoke(Rig & r)
{
	unsigned const low = SeedFor(0, 99, [](int draw) { return draw < 10; });
	unsigned const middle = SeedFor(0, 99, [](int draw) { return draw >= 10 && draw < 80; });

	// FIX AircraftSmokeNoType: without an SGRYSMK1 type the animation gets
	// none (it removes itself at once); the executable reads the word
	// before AnimTypeClass's array.
	bool drew = false;
	if constexpr (Fixes::Enabled) {
		drew = SmokeRun(r, low, 20, 100);
		bool typed = false;
		for (AnimClass * const anim : Made()) {
			typed = typed || anim->Type != nullptr;
		}
		Check("no SGRYSMK1 type: one draw, no typed animation", drew && !typed);
		Clean();
	}

	r.Smoke = new AnimTypeClass("SGRYSMK1"); // never deleted
	// 20 of 200 (0.1, below 0.25), in the air: a draw under 10 smokes.
	drew = SmokeRun(r, low, 20, 100, true);
	std::vector<AnimClass *> made = Made();
	Check("red, in the air, a draw under 10: SGRYSMK1 where the aircraft is", drew && made.size() == 1
		&& made[0]->Type == r.Smoke && made[0]->LoopDelay == 0 && made[0]->Location.X == 5 * 256 + 128
		&& made[0]->Location.Y == 5 * 256 + 128);
	Clean();
	drew = SmokeRun(r, middle, 20, 100);
	Check("red, a draw from 10 to 79: no smoke", drew && Made().empty());
	// No health left: 80 in 100.
	drew = SmokeRun(r, middle, 0, 100);
	made = Made();
	Check("no health, a draw from 10 to 79: smoke", drew && made.size() == 1 && made[0]->Type == r.Smoke);
	Clean();
	// Not in the air, or not below ConditionRed: no draw.
	SmokeRun(r, low, 20, 0);
	Check("on the ground: no draw, no smoke", SameState(ScenarioClass::Instance->Random, Randomizer(low)) && Made().empty());
	SmokeRun(r, low, 50, 100);
	Check("at ConditionRed (50 of 200): no draw", SameState(ScenarioClass::Instance->Random, Randomizer(low))
		&& Made().empty());
}

// ---- A Carryall's cargo --------------------------------------------------

void TestCarryall(Rig & r)
{
	Arm(r);
	r.Type.Carryall = true;
	r.Air.Passengers.NumPassengers = 1;
	r.Air.Passengers.FirstPassenger = &r.Cargo;
	r.Air.SecondaryFacing.DesiredFacing = Dir(0x4000);
	r.Air.SecondaryFacing.StartFacing = Dir(0x2000);
	r.Air.SecondaryFacing.ROT = Dir(0x100);
	r.Air.PrimaryFacing.DesiredFacing = Dir(0x7000);
	r.Cargo.PrimaryFacing.DesiredFacing = Dir(0x1111);
	r.Cargo.SecondaryFacing.DesiredFacing = Dir(0x2222);
	r.Cargo.Location = Centre(9, 9);
	Run(r);
	Check("Carryall: both of the cargo's facings are the aircraft's second one",
		r.Cargo.PrimaryFacing.DesiredFacing.Raw == 0x4000 && r.Cargo.PrimaryFacing.StartFacing.Raw == 0x2000
			&& r.Cargo.PrimaryFacing.ROT.Raw == 0x100 && r.Cargo.SecondaryFacing.DesiredFacing.Raw == 0x4000
			&& r.Cargo.SecondaryFacing.ROT.Raw == 0x100);
	Check("Carryall: the cargo is where the aircraft is", r.Cargo.Location.X == r.Air.Location.X
		&& r.Cargo.Location.Y == r.Air.Location.Y && r.Cargo.Location.Z == r.Air.Location.Z);
	// Not a Carryall: the cargo stays as it is.
	Arm(r);
	r.Air.Passengers.NumPassengers = 1;
	r.Air.Passengers.FirstPassenger = &r.Cargo;
	r.Cargo.PrimaryFacing.DesiredFacing = Dir(0x1111);
	r.Cargo.Location = Centre(9, 9);
	Run(r);
	Check("not a Carryall: the cargo untouched", r.Cargo.PrimaryFacing.DesiredFacing.Raw == 0x1111
		&& r.Cargo.Location.X == 9 * 256 + 128);
	r.Air.Passengers.NumPassengers = 0;
	r.Air.Passengers.FirstPassenger = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft types die announcing themselves to the rules
	world = new World;
	Rig & rig = *new Rig; // never deleted
	rig.Sparkle = new AnimTypeClass("W20LSPARK"); // never deleted
	rig.Wake = new AnimTypeClass("W20LWAKE");     // never deleted
	rig.Trailer = new AnimTypeClass("W20LTRAIL"); // never deleted
	TestLock(rig);
	TestWarp(rig);
	TestTargets(rig);
	TestAirToAir(rig);
	TestSinking(rig);
	TestTrailer(rig);
	TestLeaving(rig);
	TestRest(rig);
	TestSmoke(rig);
	TestCarryall(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
