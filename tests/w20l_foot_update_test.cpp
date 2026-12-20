// FootClass::Update (wave 20b, lower range): one logic frame of a foot,
// called by its qualified name on the wave 10a world's fake vehicle after
// TechnoClass's frame (real; the vehicle is set up so it does nothing, as
// in tests/w18u_technoupdate_test.cpp). Covered: a death in TechnoClass's
// frame, the radiation damage (and a death by it), a BalloonHover type
// joining the playfield, the sight renewal (slots 291 and 290 recorded,
// the shroud pass of RevealArea3 seen in the cells' pictures, the timer
// and its clock word), the EnteredOrOverflownBy event of the cell's tag
// (a semi-persistent tag lets the cell go), the locomotor's Process (and a
// death in it), the walk and idle frames, the move sound and its delay,
// the falling, sinking and crashing sounds (sounds with a handle seen in
// the move sound's handle, voices as events of the sound system), the
// scatter every 64th frame, a piggy-back locomotor ending its ride,
// EnterQueued and the parasite's frame. Expected values by hand from the
// pseudocode and the disassembly of 0x4DA530; the move sound's pick is
// replayed from a twin of the global generator.
// VERIFIES 0x4DA530
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "audio/audiocontroller.h"
#include "audio/audiolist.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "parasite/parasiteclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <initializer_list>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

// A vehicle whose height in the air (slot 21) and covering (slot 172) the
// test sets, and whose sight calls (slots 291 and 290), scatters (slot 93)
// and radiation damage (slot 91, the recorder, optionally fatal) are
// recorded.
struct Subject : Vehicle
{
	bool IsInAir() const override { return Air; }
	bool vt_entry_2B0() const override { return Covered; }
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		Log += std::string("48C ") + (outerRingsOnly ? "1" : "0") + (unused ? "1" : "0") + (forHouse ? "1" : "0")
			+ (house == nullptr ? "-" : "h") + ";";
	}
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		Log += std::string("sight ") + (outerRingsOnly ? "1" : "0") + (unused ? "1" : "0") + (forHouse ? "1" : "0")
			+ (house == nullptr ? "-" : "h") + std::to_string(range) + ";";
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		DamageState const state = Vehicle::ReceiveDamage(damage, distance, warhead, attacker, ignoreDefenses,
			preventPassengerEscape, attackingHouse);
		if (DieOfDamage) {
			IsAlive = false;
		}
		return state;
	}
	bool Air = false;
	bool Covered = false;
	bool DieOfDamage = false;
	std::string Log;
	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterMission = false;
	bool LastScatterDestination = true;
};

// A locomotor that is moving when the test says so and counts Process;
// it can kill the object it moves.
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

int ridesGone = 0;

// A piggy-back locomotor over `Under`: QueryInterface answers it for
// IPiggyback with one more reference; whether the ride may end is the
// test's.
struct Ride : Legs, IPiggyback
{
	~Ride() override { ++ridesGone; }
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) override
	{
		if (out != nullptr && Platform_SameId(interfaceId, LocomotionClass::IID_IPiggyback)) {
			*out = static_cast<IPiggyback *>(this);
			AddRef();
			return 0;
		}
		return Legs::QueryInterface(interfaceId, out);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return LocomotionClass::AddRef(); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return LocomotionClass::Release(); }
	long OPENYR_SYSTEM_CALL Begin_Piggyback(ILocomotion * pointer) override
	{
		Under = pointer;
		return 0;
	}
	long OPENYR_SYSTEM_CALL End_Piggyback(ILocomotion ** pointer) override
	{
		++Ends;
		*pointer = Under;
		Under = nullptr;
		return 0;
	}
	bool OPENYR_SYSTEM_CALL Is_Ok_To_End() override
	{
		++OkAsked;
		return OkToEnd;
	}
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID * classId) override
	{
		(void)classId;
		return 0;
	}
	bool OPENYR_SYSTEM_CALL Is_Piggybacking() override { return Under != nullptr; }
	ILocomotion * Under = nullptr;
	bool OkToEnd = false;
	int OkAsked = 0;
	int Ends = 0;
};

// A parasite whose frame (slot 23) counts.
struct Probe : ParasiteClass
{
	using ParasiteClass::ParasiteClass;
	void Update() override { ++Updates; }
	int Updates = 0;
};

struct Rig
{
	HouseClass House;
	HouseClass Enemy;
	HouseTypeClass Country;
	UnitTypeClass Type;
	UnitTypeClass OtherType;
	Subject Unit;
	Subject Victim;
	Legs Loco;
	WarheadTypeClass Warhead;
};

// A frame on which no periodic step of either frame runs: bit 2 clear
// (TechnoClass's estimated health), not a multiple of 16 (fire errors,
// the tag event), 100 or 1000; its low six bits are not all set (the
// scatter), and it is not a multiple of the walk rate 3.
constexpr int QuietFrame = 97;

// The vehicle at (5, 5) at full health, owned by a computer house in a
// campaign, on the ground, standing, nothing targeted, the targeting,
// mission and sight timers running; radiation every frame on cells with
// none.
void Arm(Rig & r)
{
	Unsorted::CurrentFrame = QuietFrame;
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass & rules = *RulesClass::Instance;
	rules.RadApplicationDelay = 1;
	rules.RadLevelFactor = 0.25;
	rules.RadLevelMax = 500;
	rules.RadSiteWarhead = &r.Warhead;
	rules.SinkingSound = -1;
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
	r.Type.ImmuneToRadiation = false;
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
	r.OtherType.Strength = 100;

	Subject & u = r.Unit;
	u.Type = &r.Type;
	u.Owner = &r.House;
	u.Locomotor = &r.Loco;
	r.Loco.Link_To_Object(&u); // the destination asked of it (radar tracking) is the unit's place
	r.Loco.Moving = false;
	r.Loco.Processes = 0;
	r.Loco.Kill = nullptr;
	Place(u, Centre(5, 5));
	u.Health = 200;
	u.EstimatedHealth = 200;
	u.Target = nullptr;
	u.Destination = nullptr;
	u.Team = nullptr;
	u.Berzerk = false;
	u.CurrentMission = Mission::Guard;
	u.QueuedMission = Mission::None;
	u.TargetingTimer.Start(1000);
	u.UpdateTimer.Start(1000);
	u.SightTimer.Start(1000);
	u.Veterancy.Veterancy = 0.0f;
	u.CurrentRanking = 2;
	u.Flashing.DurationRemaining = 0;
	u.DrainingMe = nullptr;
	u.DrainTarget = nullptr;
	u.EMPLockRemaining = 0;
	u.CloakState = 0;
	u.ShouldLoseTargetNow = 0;
	u.ErrorScripted = false;
	u.SameZone = true;
	u.CloseEnough = true;

	u.Air = false;
	u.Covered = false;
	u.DieOfDamage = false;
	u.Log.clear();
	u.Scatters = 0;
	u.DamagesReceived = 0;
	u.Height = 0;
	u.OnBridge = false;
	u.IsInPlayfield = true;
	u.LastSightRange = 0;
	u.LastSightHeight = 0;
	u.unknown_bool_6B3 = true;
	u.IonRippleBump = true;
	u.WalkedFramesSoFar = 0;
	u.IsMoveSoundPlaying = false;
	u.MoveSoundDelay = 0;
	u.IsFallingDown = false;
	u.WasFallingDown = false;
	u.IsABomb = false;
	u.IsSinking = false;
	u.WasSinkingAlready = false;
	u.IsCrashing = false;
	u.WasCrashingAlready = false;
	u.DirectRockerLinkedUnit = nullptr;
	u.IsAttackedByLocomotor = false;
	u.BeingWarpedOut = false;
	u.WarpingOut = false;
	u.QueueUpToEnter = nullptr;
	u.ParasiteEatingMe = nullptr;
	u.Deployed = false;
	u.MoveSoundAudioController.EventType = nullptr;

	r.Victim.Type = &r.OtherType;
	r.Victim.Owner = &r.Enemy;
	Place(r.Victim, Centre(6, 5));
	r.Victim.DrainingMe = nullptr;
	MapClass::Instance.GetCellAt(CellStruct{5, 5})->CloakedByHouses = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).RadLevel = 0.0;
			world->At(x, y).AttachedTag = nullptr;
			world->At(x, y).AltFlags = 0; // unmapped: the shroud sounds are silent
		}
	}
}

void Run(Rig & r)
{
	r.Unit.FootClass::Update();
}

// Falling, high above the ground and off the map's lists: TechnoClass's
// frame (MissionClass::Update, ObjectClass::Update) lands an object only
// at height 0, and moves an object off the map without marking it.
void Fall(Rig & r)
{
	r.Unit.IsFallingDown = true;
	r.Unit.Height = 500;
	r.Unit.IsOnMap = false;
}

// ---- The start: TechnoClass's frame, a death there ----------------------

void TestDeadAfterTechno(Rig & r)
{
	Arm(r);
	r.Unit.IsAlive = false;
	Run(r);
	Check("dead after TechnoClass's frame: nothing more (+0x6B3 kept, no Process, +0x6B4 kept)",
		r.Unit.unknown_bool_6B3 && r.Loco.Processes == 0 && r.Unit.IonRippleBump);

	Arm(r);
	Run(r);
	Check("a quiet frame: +0x6B3 and +0x6B4 cleared, Process once, nothing else",
		!r.Unit.unknown_bool_6B3 && !r.Unit.IonRippleBump && r.Loco.Processes == 1 && r.Unit.DamagesReceived == 0
			&& r.Unit.Log.empty() && r.Unit.Scatters == 0 && r.Unit.WalkedFramesSoFar == 0 && !r.Unit.IsMoveSoundPlaying
			&& r.Unit.MoveSoundDelay == 0);
}

// ---- Radiation -----------------------------------------------------------

void TestRadiation(Rig & r)
{
	CellClass & cell = world->At(5, 5);

	// RadApplicationDelay 10 on frame 1000: level 150 x 0.25 = 37.5, cut
	// to 37, from the RadSiteWarhead, distance 0, no attacker, defences
	// kept, passengers kept in, no house.
	Arm(r);
	RulesClass::Instance->RadApplicationDelay = 10;
	Unsorted::CurrentFrame = 1000;
	cell.RadLevel = 150.0;
	Run(r);
	Check("radiation: 37 from the RadSiteWarhead", r.Unit.DamagesReceived == 1 && r.Unit.LastDamage == 37
		&& r.Unit.LastDamageDistance == 0 && r.Unit.LastDamageWarhead == &r.Warhead
		&& r.Unit.LastDamageAttacker == nullptr && !r.Unit.LastDamageIgnoredDefenses
		&& r.Unit.LastDamagePreventedEscape && r.Unit.LastDamageHouse == nullptr);
	Check("radiation: alive, the frame goes on", r.Loco.Processes == 1 && !r.Unit.IonRippleBump);

	// The level is capped at RadLevelMax: 100 x 0.25 = 25.
	Arm(r);
	RulesClass::Instance->RadApplicationDelay = 10;
	RulesClass::Instance->RadLevelMax = 100;
	Unsorted::CurrentFrame = 1000;
	cell.RadLevel = 150.0;
	Run(r);
	Check("radiation: capped at RadLevelMax", r.Unit.DamagesReceived == 1 && r.Unit.LastDamage == 25);

	struct Case
	{
		char const * label;
		void (*set)(Rig &);
	};
	Case const cases[] = {
		{"radiation: not on a frame off the delay", [](Rig &) { Unsorted::CurrentFrame = 1001; }},
		{"radiation: not for an ImmuneToRadiation type", [](Rig & rig) { rig.Type.ImmuneToRadiation = true; }},
		{"radiation: not in the air", [](Rig & rig) { rig.Unit.Air = true; }},
		{"radiation: not in limbo", [](Rig & rig) { rig.Unit.InLimbo = true; }},
		{"radiation: nothing for level 0", [](Rig &) { world->At(5, 5).RadLevel = 0.0; }},
	};
	for (Case const & one : cases) {
		Arm(r);
		RulesClass::Instance->RadApplicationDelay = 10;
		Unsorted::CurrentFrame = 1000;
		cell.RadLevel = 150.0;
		one.set(r);
		Run(r);
		CheckIs(one.label, r.Unit.DamagesReceived, 0);
	}
	if constexpr (Fixes::Enabled) {
		// FIX FootUpdateZeroRate: the executable divides by zero.
		Arm(r);
		RulesClass::Instance->RadApplicationDelay = 0;
		Unsorted::CurrentFrame = 1000;
		cell.RadLevel = 150.0;
		Run(r);
		CheckIs("radiation: a RadApplicationDelay of 0 is never due", r.Unit.DamagesReceived, 0);
	}

	// A death by radiation ends the frame.
	Arm(r);
	RulesClass::Instance->RadApplicationDelay = 10;
	Unsorted::CurrentFrame = 1000;
	cell.RadLevel = 150.0;
	r.Unit.DieOfDamage = true;
	Run(r);
	Check("radiation: a death ends the frame (+0x6B3 cleared before, no Process, +0x6B4 kept)",
		r.Unit.DamagesReceived == 1 && !r.Unit.unknown_bool_6B3 && r.Loco.Processes == 0 && r.Unit.IonRippleBump);
	r.Unit.IsAlive = true;
	cell.RadLevel = 0.0;
}

// ---- The playfield -------------------------------------------------------

void TestPlayfield(Rig & r)
{
	Arm(r);
	r.Unit.IsInPlayfield = false;
	r.Type.BalloonHover = true;
	Run(r);
	Check("BalloonHover: in the usable area, into the playfield", r.Unit.IsInPlayfield);

	Arm(r);
	r.Unit.IsInPlayfield = false;
	Run(r);
	Check("not BalloonHover: stays out", !r.Unit.IsInPlayfield);

	// (0, 0) is outside the W10a world's usable area (x + y must exceed
	// MapRect.Width + 2 VisibleRect.Y = 0).
	Arm(r);
	r.Unit.IsInPlayfield = false;
	r.Type.BalloonHover = true;
	r.Unit.Location = Centre(0, 0);
	Run(r);
	Check("BalloonHover outside the usable area: stays out", !r.Unit.IsInPlayfield);
}

// ---- The sight -----------------------------------------------------------

// The cells the shroud pass may change get picture 100 and no shroud
// flags (GetOcclusion then answers -2).
void Mark()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags = 0;
			world->At(x, y).Visibility = 100;
		}
	}
}

void ArmSight(Rig & r)
{
	Arm(r);
	r.Loco.Moving = true;
	r.Unit.Air = true;
	HouseClass::CurrentPlayer = &r.House;
	r.Unit.SightTimer.StartTime = -1;
	r.Unit.SightTimer.Clock = 0;
	r.Unit.SightTimer.TimeLeft = 0;
	r.Unit.LastSightRange = 5;
	r.Unit.LastSightHeight = 0;
	r.Type.WalkRate = 2; // 97 is no walk frame
	Mark();
}

void TestSight(Rig & r)
{
	// The height as recorded: the rings from LastSightRange - 3 = 2 to
	// LastSightRange + 3 = 8: (5, 5) and (6, 5) keep their pictures,
	// (8, 5), three cells away, is recomputed.
	ArmSight(r);
	Run(r);
	Check("sight: the record taken back, then laid anew", r.Unit.Log == "48C 000-;sight 000-0;");
	Check("sight: from ring 2 out", world->At(5, 5).Visibility == 100 && world->At(6, 5).Visibility == 100
		&& world->At(8, 5).Visibility == -2);
	Check("sight: the timer started for 15 frames, its clock word the position's Y",
		r.Unit.SightTimer.StartTime == QuietFrame && r.Unit.SightTimer.Clock == 5 * 256 + 128
			&& r.Unit.SightTimer.TimeLeft == 15);
	CheckIs("sight: the height recorded", r.Unit.LastSightHeight, 0);

	// The height changed: from the middle out, the new height recorded.
	ArmSight(r);
	r.Unit.Height = 300;
	Run(r);
	Check("sight, the height changed: from the middle", r.Unit.Log == "48C 000-;sight 000-0;"
		&& world->At(5, 5).Visibility == -2 && world->At(6, 5).Visibility == -2 && world->At(8, 5).Visibility == -2);
	CheckIs("sight, the height changed: recorded", r.Unit.LastSightHeight, 300);

	// The timer ran out exactly: renewed.
	ArmSight(r);
	r.Unit.SightTimer.StartTime = QuietFrame - 15;
	r.Unit.SightTimer.TimeLeft = 15;
	Run(r);
	Check("sight: a timer just run out", r.Unit.Log == "48C 000-;sight 000-0;" && r.Unit.SightTimer.StartTime == QuietFrame);

	// An ally of the player's house.
	ArmSight(r);
	HouseClass::CurrentPlayer = &r.Enemy;
	r.House.Allies = 1u << 1;
	Run(r);
	Check("sight: an ally of the player's", r.Unit.Log == "48C 000-;sight 000-0;");

	struct Case
	{
		char const * label;
		void (*set)(Rig &);
	};
	Case const cases[] = {
		{"sight: not while the timer runs",
			[](Rig & rig) {
				rig.Unit.SightTimer.StartTime = QuietFrame - 14;
				rig.Unit.SightTimer.TimeLeft = 15;
			}},
		{"sight: not standing", [](Rig & rig) { rig.Loco.Moving = false; }},
		{"sight: not on the ground", [](Rig & rig) { rig.Unit.Air = false; }},
		{"sight: not for a house the player is not allied with",
			[](Rig & rig) { HouseClass::CurrentPlayer = &rig.Enemy; }},
		{"sight: not without a player", [](Rig &) { HouseClass::CurrentPlayer = nullptr; }},
	};
	for (Case const & one : cases) {
		ArmSight(r);
		one.set(r);
		Run(r);
		Check(one.label, r.Unit.Log.empty() && world->At(8, 5).Visibility == 100 && world->At(5, 5).Visibility == 100);
	}
	if constexpr (Fixes::Enabled) {
		// FIX FootUpdateNoLocomotor: the executable raises E_POINTER.
		ArmSight(r);
		r.Unit.Locomotor = nullptr;
		Run(r);
		Check("sight: not without a locomotor",
			r.Unit.Log.empty() && world->At(8, 5).Visibility == 100 && world->At(5, 5).Visibility == 100);
	}
	r.Unit.Locomotor = &r.Loco;
	r.House.Allies = 0;
	HouseClass::CurrentPlayer = nullptr;
}

// ---- The cell's tag ------------------------------------------------------

struct TagRig
{
	TagRig()
	{
		Event->EventKind = 0x3B;
		Event->Value = -1;
		TriggerType->FirstEvent = Event;
		Trigger->Type = TriggerType;
		Trigger->Enabled = true;
		TagType->Persistence = 1; // semi-persistent: a second instance lets go
		Tag->Type = TagType;
		Tag->FirstTrigger = Trigger;
	}
	// Never deleted (the type destructors delete their chains).
	TEventClass * Event = new TEventClass;
	TriggerTypeClass * TriggerType = new TriggerTypeClass;
	TriggerClass * Trigger = new TriggerClass;
	TagTypeClass * TagType = new TagTypeClass;
	TagClass * Tag = new TagClass;
};

void TestTag(Rig & r)
{
	TagRig & t = *new TagRig; // never deleted
	auto const arm = [&](int frame) {
		Arm(r);
		Unsorted::CurrentFrame = frame;
		r.Unit.Air = true;
		t.Event->House = nullptr;
		t.Trigger->OccuredEvents = 0;
		t.Tag->InstanceCount = 2;
		t.Tag->IsExecuting = false;
		world->At(5, 5).AttachedTag = t.Tag;
	};

	// Frame 96 (a multiple of 16), in the air: the tag hears 0x3B of the
	// vehicle (the event takes its owner) at (5, 5), which it lets go.
	arm(96);
	Run(r);
	Check("tag: EnteredOrOverflownBy of the vehicle", t.Event->House == &r.House);
	Check("tag: the vehicle's cell let go", world->At(5, 5).AttachedTag == nullptr && t.Tag->InstanceCount == 1);

	arm(97);
	Run(r);
	Check("tag: not on a frame off 16", t.Event->House == nullptr && world->At(5, 5).AttachedTag == t.Tag);

	arm(96);
	r.Unit.Air = false;
	Run(r);
	Check("tag: not on the ground", t.Event->House == nullptr && world->At(5, 5).AttachedTag == t.Tag);

	world->At(5, 5).AttachedTag = nullptr;
}

// ---- The locomotor and the walk frames ----------------------------------

void TestProcess(Rig & r)
{
	struct Case
	{
		char const * label;
		void (*set)(Rig &);
		int processes;
	};
	Case const cases[] = {
		{"Process: sinking, not", [](Rig & rig) { rig.Unit.IsSinking = rig.Unit.WasSinkingAlready = true; }, 0},
		{"Process: falling, not",
			[](Rig & rig) {
				Fall(rig);
				rig.Unit.WasFallingDown = true;
			},
			0},
		{"Process: held by a rocker, not", [](Rig & rig) { rig.Unit.DirectRockerLinkedUnit = &rig.Victim; }, 0},
		{"Process: held by a rocker, a Pushy type, yes",
			[](Rig & rig) {
				rig.Unit.DirectRockerLinkedUnit = &rig.Victim;
				rig.Type.Pushy = true;
			},
			1},
		{"Process: in limbo, not", [](Rig & rig) { rig.Unit.InLimbo = true; }, 0},
	};
	for (Case const & one : cases) {
		Arm(r);
		one.set(r);
		Run(r);
		CheckIs(one.label, r.Loco.Processes, one.processes);
	}

	// A death in Process ends the frame.
	Arm(r);
	r.Loco.Moving = true;
	r.Loco.Kill = &r.Unit;
	Unsorted::CurrentFrame = 99;
	Run(r);
	Check("Process: a death ends the frame", r.Loco.Processes == 1 && r.Unit.WalkedFramesSoFar == 0
		&& r.Unit.IonRippleBump && !r.Unit.IsMoveSoundPlaying);
	r.Unit.IsAlive = true;
	r.Loco.Kill = nullptr;
}

void TestWalk(Rig & r)
{
	struct Case
	{
		char const * label;
		int frame;
		void (*set)(Rig &);
		int walked;
	};
	Case const cases[] = {
		{"walk: moving, on a WalkRate frame", 99, [](Rig & rig) { rig.Loco.Moving = true; }, 1},
		{"walk: moving, off the WalkRate", 97, [](Rig & rig) { rig.Loco.Moving = true; }, 0},
		{"walk: moving, phasing in", 99,
			[](Rig & rig) {
				rig.Loco.Moving = true;
				rig.Unit.WarpingOut = true;
			},
			0},
		{"walk: moving, being warped out", 99,
			[](Rig & rig) {
				rig.Loco.Moving = true;
				rig.Unit.BeingWarpedOut = true;
			},
			0},
		{"walk: moving, held by a magnetron", 99,
			[](Rig & rig) {
				rig.Loco.Moving = true;
				rig.Unit.IsAttackedByLocomotor = true;
			},
			0},
		{"walk: standing, no IdleRate", 99, [](Rig &) {}, 0},
		{"idle: standing, on an IdleRate frame", 100, [](Rig & rig) { rig.Type.IdleRate = 5; }, 1},
		{"idle: standing, off the IdleRate", 99, [](Rig & rig) { rig.Type.IdleRate = 5; }, 0},
		{"idle: moving, no idle frame", 100,
			[](Rig & rig) {
				rig.Type.IdleRate = 5;
				rig.Loco.Moving = true;
			},
			0},
		{"idle: held by a magnetron", 100,
			[](Rig & rig) {
				rig.Type.IdleRate = 5;
				rig.Unit.IsAttackedByLocomotor = true;
			},
			0},
		// A target for a HoverAttack type: walk frames while standing.
		{"walk: HoverAttack with a target", 99,
			[](Rig & rig) {
				rig.Type.HoverAttack = true;
				rig.Unit.Target = &rig.Victim;
				rig.Unit.Destination = &rig.Victim;
			},
			1},
		{"walk: HoverAttack with a target, deployed", 99,
			[](Rig & rig) {
				rig.Type.HoverAttack = true;
				rig.Unit.Target = &rig.Victim;
				rig.Unit.Destination = &rig.Victim;
				rig.Unit.Deployed = true;
			},
			0},
		{"walk: HoverAttack without a target", 99, [](Rig & rig) { rig.Type.HoverAttack = true; }, 0},
		{"walk: a target without HoverAttack", 99,
			[](Rig & rig) {
				rig.Unit.Target = &rig.Victim;
				rig.Unit.Destination = &rig.Victim;
			},
			0},
		// Moving but phasing in: the HoverAttack test decides, then the
		// warp stops the step.
		{"walk: HoverAttack, moving and phasing in", 99,
			[](Rig & rig) {
				rig.Loco.Moving = true;
				rig.Unit.WarpingOut = true;
				rig.Type.HoverAttack = true;
				rig.Unit.Target = &rig.Victim;
				rig.Unit.Destination = &rig.Victim;
			},
			0},
		// A lifted DeployToLand type: every frame.
		{"DeployToLand: lifted, any frame", 97,
			[](Rig & rig) {
				rig.Type.DeployToLand = true;
				rig.Unit.Height = 100;
			},
			1},
		{"DeployToLand: on the ground, not", 97, [](Rig & rig) { rig.Type.DeployToLand = true; }, 0},
		{"DeployToLand: lifted, being warped out", 97,
			[](Rig & rig) {
				rig.Type.DeployToLand = true;
				rig.Unit.Height = 100;
				rig.Unit.BeingWarpedOut = true;
			},
			0},
	};
	for (Case const & one : cases) {
		Arm(r);
		Unsorted::CurrentFrame = one.frame;
		one.set(r);
		Run(r);
		CheckIs(one.label, r.Unit.WalkedFramesSoFar, one.walked);
	}
	if constexpr (Fixes::Enabled) {
		// FIX FootUpdateZeroRate: the executable divides by zero.
		Arm(r);
		Unsorted::CurrentFrame = 99;
		r.Loco.Moving = true;
		r.Type.WalkRate = 0;
		Run(r);
		CheckIs("walk: a WalkRate of 0 is never due", r.Unit.WalkedFramesSoFar, 0);
		// FIX FootUpdateNoLocomotor: the executable raises E_POINTER (at the
		// sight check); this skips Process and the count.
		Arm(r);
		Unsorted::CurrentFrame = 100;
		r.Type.IdleRate = 5;
		r.Unit.Locomotor = nullptr;
		Run(r);
		CheckIs("walk: no locomotor, nothing counted", r.Unit.WalkedFramesSoFar, 0);
		r.Unit.Locomotor = &r.Loco;
	}
}

// ---- The sounds ----------------------------------------------------------

// The sound system started with a pool of events; the sounds with a handle
// are shroud sounds (silent on the unmapped cells here: the handle only
// keeps the type), the voices global ones (each makes an event).
struct Sounds
{
	Sounds()
	{
		AudioController::SystemStarted = 1;
		AudioEventTag::Enabled = 1;
		AudioEventTag::Ready = 1;
		AudioEventTag::List.InitHead();
		AudioEventTag::Pool = AudioPoolTag::Create(64, sizeof(AudioEventTag));
		AudioEventTag::Count = 0;
		AudioEventTag::Peak = 0;
		AudioEventTag::NextStamp = 1;
		AudioEventClassTag::List.InitHead();
		First = VocClass::Array.Count;
		char const * const names[] = {"Move0", "Move1", "Sink", "RulesSink", "Crash", "Falls", "Sinks", "Crashes"};
		for (int i = 0; i < 8; ++i) {
			VocClass * const voc = new VocClass(names[i]); // never deleted
			voc->EventClass->Type = i >= Falls ? AudioEventClassTag::TypeGlobal : AudioEventClassTag::TypeShroud;
		}
		VocClass::VoicesEnabled = true;
	}
	~Sounds()
	{
		VocClass::VoicesEnabled = false;
		AudioPoolTag::Destroy(AudioEventTag::Pool);
		AudioEventTag::Pool = nullptr;
		AudioEventTag::List.InitHead();
		AudioEventTag::Count = 0;
		AudioEventTag::Ready = 0;
		AudioController::SystemStarted = 0;
	}
	enum { Move0, Move1, Sink, RulesSink, Crash, Falls, Sinks, Crashes };
	int Voc(int which) const { return First + which; }
	AudioEventClassTag * Class(int which) const { return VocClass::Array.Items[First + which]->EventClass; }
	// The newest event (the end of the list), null for none.
	static AudioEventTag * Newest()
	{
		AudioListNode * const last = AudioEventTag::List.Prev;
		return last == &AudioEventTag::List ? nullptr : static_cast<AudioEventTag *>(last);
	}
	int First = 0;
};

bool SameRandom(Randomizer const & left, Randomizer const & right)
{
	return left.Next1 == right.Next1 && left.Next2 == right.Next2
		&& std::memcmp(left.Table, right.Table, sizeof left.Table) == 0;
}

void TestMoveSound(Rig & r, Sounds const & s)
{
	auto const arm = [&]() {
		Arm(r);
		r.Type.MoveSound.AddItem(s.Voc(Sounds::Move0));
		r.Type.MoveSound.AddItem(s.Voc(Sounds::Move1));
		r.Unit.MoveSoundAudioController.EventType = nullptr;
	};

	// Moving, nothing playing: one of the two by the global generator's
	// next draw (unsigned, modulo 2), kept for 3 frames.
	arm();
	r.Loco.Moving = true;
	Randomizer twin = Randomizer::Global;
	unsigned const pick = static_cast<unsigned>(twin.Random()) % 2u;
	int const events = AudioEventTag::Count;
	Run(r);
	Check("move sound: one draw of the global generator", SameRandom(twin, Randomizer::Global));
	Check("move sound: the pick on the move sound's handle, silent here", r.Unit.IsMoveSoundPlaying
		&& r.Unit.MoveSoundDelay == 3 && r.Unit.MoveSoundAudioController.EventType == s.Class(pick == 0 ? Sounds::Move0 : Sounds::Move1)
		&& AudioEventTag::Count == events);

	// Still moving: nothing new, 3 again.
	r.Unit.MoveSoundDelay = 1;
	Randomizer const kept = Randomizer::Global;
	Run(r);
	Check("move sound: playing, no new draw, 3 frames again",
		SameRandom(kept, Randomizer::Global) && r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 3);

	// Standing: three frames counted down, then the loop ends.
	r.Loco.Moving = false;
	Run(r);
	Check("move sound: standing, 2 left", r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 2);
	Run(r);
	Run(r);
	Check("move sound: standing, 0 left", r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 0);
	Run(r);
	Check("move sound: ended", !r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 0);
	Run(r);
	Check("move sound: stays ended", !r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 0);

	// A frame counted without the locomotor moving (a lifted DeployToLand
	// type) starts it too.
	arm();
	r.Type.DeployToLand = true;
	r.Unit.Height = 100;
	Run(r);
	Check("move sound: a counted frame starts it", r.Unit.WalkedFramesSoFar == 1 && r.Unit.IsMoveSoundPlaying
		&& r.Unit.MoveSoundDelay == 3);

	// No sounds listed: only the delay.
	Arm(r);
	r.Loco.Moving = true;
	Randomizer const none = Randomizer::Global;
	Run(r);
	Check("move sound: none listed, the delay only", !r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 3
		&& SameRandom(none, Randomizer::Global));

	// Falling or crashing ends a playing sound at once; a Pushy type held
	// by a rocker counts down.
	arm();
	r.Loco.Moving = true;
	r.Unit.IsMoveSoundPlaying = true;
	r.Unit.MoveSoundDelay = 3;
	Fall(r);
	r.Unit.WasFallingDown = true;
	Run(r);
	Check("move sound: falling ends it at once", !r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 0);

	arm();
	r.Loco.Moving = true;
	r.Unit.IsMoveSoundPlaying = true;
	r.Unit.MoveSoundDelay = 3;
	r.Unit.IsCrashing = r.Unit.WasCrashingAlready = true;
	Run(r);
	Check("move sound: crashing ends it at once", !r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 0);

	arm();
	r.Loco.Moving = true;
	r.Unit.IsMoveSoundPlaying = true;
	r.Unit.MoveSoundDelay = 3;
	r.Unit.DirectRockerLinkedUnit = &r.Victim;
	r.Type.Pushy = true;
	Run(r);
	Check("move sound: a Pushy type held by a rocker counts down", r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 2);

	// A rocker holding a type that is not Pushy: no Process, no count, but
	// the locomotor still moves: the sound goes on.
	arm();
	r.Loco.Moving = true;
	r.Unit.IsMoveSoundPlaying = true;
	r.Unit.MoveSoundDelay = 1;
	r.Unit.DirectRockerLinkedUnit = &r.Victim;
	Run(r);
	Check("move sound: a rocker on a type that is not Pushy, still moving", r.Loco.Processes == 0
		&& r.Unit.IsMoveSoundPlaying && r.Unit.MoveSoundDelay == 3);
}

void TestStateSounds(Rig & r, Sounds const & s)
{
	// Falling: a bomb says VoiceFalling once, when the fall starts.
	Arm(r);
	r.Type.VoiceFalling = s.Voc(Sounds::Falls);
	Fall(r);
	r.Unit.IsABomb = true;
	int events = AudioEventTag::Count;
	Run(r);
	Check("falling: a bomb's VoiceFalling", AudioEventTag::Count == events + 1 && Sounds::Newest()->Type == s.Class(Sounds::Falls)
		&& r.Unit.WasFallingDown);
	events = AudioEventTag::Count;
	Run(r);
	CheckIs("falling: once", AudioEventTag::Count, events);

	Arm(r);
	r.Type.VoiceFalling = s.Voc(Sounds::Falls);
	Fall(r);
	events = AudioEventTag::Count;
	Run(r);
	Check("falling: not a bomb, silent", AudioEventTag::Count == events && r.Unit.WasFallingDown);

	Arm(r);
	Fall(r);
	r.Unit.IsABomb = true;
	Run(r);
	Check("falling: no VoiceFalling, silent", AudioEventTag::Count == events && r.Unit.WasFallingDown);

	Arm(r);
	r.Type.VoiceFalling = s.Voc(Sounds::Falls);
	r.Unit.WasFallingDown = true;
	r.Unit.IsABomb = true;
	Run(r);
	Check("falling: landed, silent", AudioEventTag::Count == events && !r.Unit.WasFallingDown);

	// Sinking: VoiceSinking, then the type's SinkingSound on the move
	// sound's handle, else the rules'.
	Arm(r);
	r.Type.VoiceSinking = s.Voc(Sounds::Sinks);
	r.Type.SinkingSound = s.Voc(Sounds::Sink);
	RulesClass::Instance->SinkingSound = s.Voc(Sounds::RulesSink);
	r.Unit.MoveSoundAudioController.EventType = nullptr;
	r.Unit.IsSinking = true;
	events = AudioEventTag::Count;
	Run(r);
	Check("sinking: VoiceSinking, the type's SinkingSound on the handle", AudioEventTag::Count == events + 1
		&& Sounds::Newest()->Type == s.Class(Sounds::Sinks) && r.Unit.MoveSoundAudioController.EventType == s.Class(Sounds::Sink)
		&& r.Unit.WasSinkingAlready);
	events = AudioEventTag::Count;
	r.Unit.MoveSoundAudioController.EventType = nullptr;
	Run(r);
	Check("sinking: once", AudioEventTag::Count == events && r.Unit.MoveSoundAudioController.EventType == nullptr);

	Arm(r);
	RulesClass::Instance->SinkingSound = s.Voc(Sounds::RulesSink);
	r.Unit.MoveSoundAudioController.EventType = nullptr;
	r.Unit.IsSinking = true;
	Run(r);
	Check("sinking: no voice; the rules' SinkingSound", AudioEventTag::Count == events
		&& r.Unit.MoveSoundAudioController.EventType == s.Class(Sounds::RulesSink));

	Arm(r);
	r.Unit.MoveSoundAudioController.EventType = nullptr;
	r.Unit.IsSinking = true;
	Run(r);
	Check("sinking: nothing to play", AudioEventTag::Count == events && r.Unit.MoveSoundAudioController.EventType == nullptr
		&& r.Unit.WasSinkingAlready);

	Arm(r);
	r.Unit.WasSinkingAlready = true;
	Run(r);
	Check("sinking: over", !r.Unit.WasSinkingAlready && AudioEventTag::Count == events);

	// Crashing: VoiceCrashing for the player's own foot, CrashingSound on
	// the handle.
	Arm(r);
	r.Type.VoiceCrashing = s.Voc(Sounds::Crashes);
	r.Type.CrashingSound = s.Voc(Sounds::Crash);
	r.House.IsHumanPlayer = true; // a campaign: controlled by the player
	r.Unit.MoveSoundAudioController.EventType = nullptr;
	r.Unit.IsCrashing = true;
	Run(r);
	Check("crashing: the player's VoiceCrashing, CrashingSound on the handle", AudioEventTag::Count == events + 1
		&& Sounds::Newest()->Type == s.Class(Sounds::Crashes)
		&& r.Unit.MoveSoundAudioController.EventType == s.Class(Sounds::Crash) && r.Unit.WasCrashingAlready);
	events = AudioEventTag::Count;

	Arm(r);
	r.Type.VoiceCrashing = s.Voc(Sounds::Crashes);
	r.Type.CrashingSound = s.Voc(Sounds::Crash);
	r.Unit.MoveSoundAudioController.EventType = nullptr;
	r.Unit.IsCrashing = true;
	Run(r);
	Check("crashing: a computer's, no voice", AudioEventTag::Count == events
		&& r.Unit.MoveSoundAudioController.EventType == s.Class(Sounds::Crash) && r.Unit.WasCrashingAlready);

	// Let fall by an IsLocomotor= warhead (manipulated): gamemd says and
	// plays both; LIBRARY Delta6 (Phobos 0.5's fix) neither.
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Arm(r);
		r.Type.VoiceCrashing = s.Voc(Sounds::Crashes);
		r.Type.CrashingSound = s.Voc(Sounds::Crash);
		r.House.IsHumanPlayer = true;
		r.Unit.MoveSoundAudioController.EventType = nullptr;
		r.Unit.IsCrashing = true;
		r.Unit.IsBeingManipulated = true;
		Library::Select(id);
		Run(r);
		Library::Clear();
		bool const delta6 = id == Library::Id::Delta6;
		Check(delta6 ? "crashing, dropped, delta6: silent" : "crashing, dropped, delta5: the voice and the sound",
			AudioEventTag::Count == events + (delta6 ? 0 : 1)
			&& (r.Unit.MoveSoundAudioController.EventType == (delta6 ? nullptr : s.Class(Sounds::Crash)))
			&& r.Unit.WasCrashingAlready);
		events = AudioEventTag::Count;
		r.Unit.IsBeingManipulated = false;
		r.House.IsHumanPlayer = false;
	}

	Arm(r);
	r.Unit.WasCrashingAlready = true;
	Run(r);
	Check("crashing: over", !r.Unit.WasCrashingAlready && AudioEventTag::Count == events);
	RulesClass::Instance->SinkingSound = -1;
}

// ---- The scatter ---------------------------------------------------------

void TestScatter(Rig & r)
{
	auto const arm = [&]() {
		Arm(r);
		Unsorted::CurrentFrame = 127; // the low six bits set
		r.Unit.Covered = true;
	};
	arm();
	Run(r);
	Check("scatter: covered on frame 127: no place, the mission ignored, not the destination", r.Unit.Scatters == 1
		&& r.Unit.LastScatter.X == 0 && r.Unit.LastScatter.Y == 0 && r.Unit.LastScatter.Z == 0 && r.Unit.LastScatterMission
		&& !r.Unit.LastScatterDestination);

	struct Case
	{
		char const * label;
		void (*set)(Rig &);
	};
	Case const cases[] = {
		{"scatter: not on frame 126", [](Rig &) { Unsorted::CurrentFrame = 126; }},
		{"scatter: not with a destination", [](Rig & rig) { rig.Unit.Destination = &world->At(7, 7); }},
		{"scatter: not on a bridge", [](Rig & rig) { rig.Unit.OnBridge = true; }},
		{"scatter: not on a slope", [](Rig &) { world->At(5, 5).SlopeIndex = 1; }},
		{"scatter: not uncovered", [](Rig & rig) { rig.Unit.Covered = false; }},
		{"scatter: not above the ground", [](Rig & rig) { rig.Unit.Height = 10; }},
	};
	for (Case const & one : cases) {
		arm();
		one.set(r);
		Run(r);
		CheckIs(one.label, r.Unit.Scatters, 0);
		world->At(5, 5).SlopeIndex = 0;
	}
}

// ---- The piggy-back ride -------------------------------------------------

void TestPiggyback(Rig & r)
{
	// The ride may end: the holder's reference dropped, the one beneath
	// back in the holder, the last reference (the frame's) deletes the
	// ride.
	Legs & under = *new Legs; // never deleted
	Ride * const ride = new Ride;
	ride->Under = &under;
	ride->OkToEnd = true;
	ride->RefCount = 1; // the foot's holder
	Arm(r);
	r.Unit.Locomotor = ride;
	ride->Link_To_Object(&r.Unit);
	under.Link_To_Object(&r.Unit);
	ridesGone = 0;
	Run(r);
	Check("piggyback: ended, the locomotor beneath back", r.Unit.Locomotor == &under && ridesGone == 1);

	// It may not: kept, the reference count as before.
	Ride * const stays = new Ride; // never deleted
	stays->Under = &under;
	stays->RefCount = 1;
	Arm(r);
	r.Unit.Locomotor = stays;
	stays->Link_To_Object(&r.Unit);
	ridesGone = 0;
	Run(r);
	Check("piggyback: may not end, kept", r.Unit.Locomotor == stays && stays->RefCount == 1 && stays->Ends == 0
		&& stays->OkAsked == 1 && stays->Processes == 1 && ridesGone == 0);
	r.Unit.Locomotor = &r.Loco;
}

// ---- The end: EnterQueued and the parasite ------------------------------

void TestEnd(Rig & r)
{
	// EnterQueued: a dead techno queued to be entered is forgotten.
	Arm(r);
	r.Unit.QueueUpToEnter = &r.Victim;
	r.Victim.IsAlive = false;
	Run(r);
	Check("EnterQueued: a dead one forgotten", r.Unit.QueueUpToEnter == nullptr);
	Arm(r);
	r.Unit.QueueUpToEnter = &r.Victim;
	r.Victim.IsAlive = false;
	r.Unit.WarpingOut = true;
	Run(r);
	Check("EnterQueued: not while phasing in", r.Unit.QueueUpToEnter == &r.Victim);
	r.Victim.IsAlive = true;
	r.Unit.QueueUpToEnter = nullptr;

	// The parasite inside runs its frame.
	Vehicle * const drone = new Vehicle; // never deleted
	Probe * const probe = new Probe(drone); // never deleted
	drone->ParasiteImUsing = probe;
	Arm(r);
	r.Unit.ParasiteEatingMe = drone;
	Run(r);
	CheckIs("parasite: its frame", probe->Updates, 1);
	if constexpr (Fixes::Enabled) {
		// FIX FootUpdateParasiteHalf: the executable calls through the null
		// half; this skips the call.
		drone->ParasiteImUsing = nullptr;
		Arm(r);
		r.Unit.ParasiteEatingMe = drone;
		Run(r);
		Check("parasite: no own half, nothing", probe->Updates == 1 && !r.Unit.IonRippleBump);
		r.Unit.ParasiteEatingMe = nullptr;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules
	world = new World;
	Rig & rig = *new Rig; // never deleted
	TestDeadAfterTechno(rig);
	TestRadiation(rig);
	TestPlayfield(rig);
	TestSight(rig);
	TestTag(rig);
	TestProcess(rig);
	TestWalk(rig);
	{
		Sounds sounds;
		TestMoveSound(rig, sounds);
		TestStateSounds(rig, sounds);
	}
	TestScatter(rig);
	TestPiggyback(rig);
	TestEnd(rig);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
