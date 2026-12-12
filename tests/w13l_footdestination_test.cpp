// VERIFIES 0x4D94B0
// FootClass::SetDestination (slot 288), run by its qualified name on fakes
// whose own slot 288 is a recorder. Expected states worked out by hand
// from the disassembly.
#include "fakes.h"

#include "game/globals.h"
#include "locomotion/locomotionclass.h"
#include "particle/particlesystemclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A locomotor that records its moves and stops, answers the hover
// locomotor's class id when asked to, and notes the owner's path-delay
// timer when it is told to move.
class Loco : public FakeLocomotion
{
public:
	Loco() { RefCount = 1; } // the holder's reference
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = Hover ? ClassID{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}}
					: ClassID{0x4A582741u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
		return 0;
	}
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		MovedTo = to;
		if (Owner != nullptr) {
			DelayWhenMoved = Owner->PathDelayTimer.TimeLeft;
		}
	}
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	bool Hover = false;
	FootClass * Owner = nullptr;
	int Moves = 0;
	int Stops = 0;
	CoordStruct MovedTo{0, 0, 0};
	int DelayWhenMoved = -1;
};

// A particle system that counts being told to go.
class Fire : public ParticleSystemClass
{
public:
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
	void UnInit() override { ++Gone; }
	int Gone = 0;
};

// A foot of the given kind with its own locomotor; everything the call
// writes is set to something else first.
struct Rig
{
	explicit Rig(AbstractType kind = AbstractType::Unit) : Foot(kind)
	{
		Foot.Locomotor = &Locomotor;
		Locomotor.Owner = &Foot;
		Foot.unknown_5A0 = &Other;
		Foot.IsWaitingBlockagePath = true;
		Foot.BlockagePathTimer.StartTime = 3;
		Foot.BlockagePathTimer.TimeLeft = 99;
		Foot.PathDelayTimer.StartTime = 4;
		Foot.PathDelayTimer.TimeLeft = 77;
	}
	~Rig() { Foot.Locomotor = nullptr; }
	// The end of every call that gets past the first checks.
	bool Ended() const
	{
		return Foot.unknown_5A0 == nullptr && !Foot.IsWaitingBlockagePath
			&& Foot.BlockagePathTimer.StartTime == Unsorted::CurrentFrame
			&& Foot.BlockagePathTimer.TimeLeft == 60 // RulesClass::BlockagePathDelay +0x1768, the constructor's 60
			&& Foot.PathDelayTimer.StartTime == Unsorted::CurrentFrame && Foot.PathDelayTimer.TimeLeft == 0;
	}
	Loco Locomotor;
	FakeFoot Foot;
	FakeTechno Other;
};

} // namespace

int main()
{
	static RulesClass rules;
	RulesClass::Instance = &rules;
	Unsorted::CurrentFrame = 500;

	FakeTechno place;
	place.Location = CoordStruct{1000, 2000, 30};
	CoordStruct there;
	place.GetDestination(&there, nullptr);

	// A destination: the locomotor moves to it.
	{
		Rig r;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("destination: set", r.Foot.Destination == &place);
		Check("destination: the locomotor moves there", r.Locomotor.Moves == 1 && r.Locomotor.MovedTo == there
			&& r.Locomotor.Stops == 0);
		Check("destination: the path delay is untouched before the move", r.Locomotor.DelayWhenMoved == 77);
		Check("destination: the timers restart", r.Ended());
	}
	// The flag at +0x6AC takes the move's place and is cleared.
	{
		Rig r;
		r.Foot.unknown_bool_6AC = true;
		r.Foot.FootClass::SetDestination(&place, false);
		Check("+0x6AC: no move, the flag cleared", r.Locomotor.Moves == 0 && !r.Foot.unknown_bool_6AC
			&& r.Foot.Destination == &place && r.Ended());
	}
	// Fire particles end.
	{
		Rig r;
		Fire fire;
		r.Foot.FireParticleSystem = &fire;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("fire particles end", fire.Gone == 1 && r.Foot.FireParticleSystem == nullptr);
		r.Foot.FireParticleSystem = &fire;
		r.Foot.FootClass::SetDestination(nullptr, true);
		Check("no destination: fire particles stay", fire.Gone == 1 && r.Foot.FireParticleSystem == &fire);
		r.Foot.FireParticleSystem = nullptr;
	}
	// A hover locomotor whose path delay has run out gets one frame, seen
	// by the move only: the restart at the end overwrites it.
	{
		Rig r;
		r.Locomotor.Hover = true;
		r.Foot.PathDelayTimer.StartTime = 400;
		r.Foot.PathDelayTimer.TimeLeft = 100; // 400 + 100 = 500: run out
		r.Foot.FootClass::SetDestination(&place, true);
		Check("hover, run out: one frame during the move", r.Locomotor.DelayWhenMoved == 1 && r.Ended());
		r.Foot.PathDelayTimer.StartTime = 450;
		r.Foot.PathDelayTimer.TimeLeft = 100; // 50 left
		r.Foot.FootClass::SetDestination(&place, true);
		Check("hover, running: untouched", r.Locomotor.DelayWhenMoved == 100);
		r.Locomotor.Hover = false;
		r.Foot.PathDelayTimer.StartTime = 400;
		r.Foot.PathDelayTimer.TimeLeft = 100;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("not hover, run out: untouched", r.Locomotor.DelayWhenMoved == 100);
	}
	// Held by a magnetron, riding open-topped or in a bunker: no
	// destination taken; only unknown_5A0 is cleared.
	{
		Rig r;
		r.Foot.IsAttackedByLocomotor = true;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("held: no destination", r.Foot.Destination == nullptr && r.Foot.unknown_5A0 == nullptr
			&& r.Locomotor.Moves == 0 && r.Foot.IsWaitingBlockagePath && r.Foot.BlockagePathTimer.TimeLeft == 99);
		r.Foot.IsAttackedByLocomotor = false;
		r.Foot.InOpenToppedTransport = true;
		r.Foot.unknown_5A0 = &r.Other;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("open-topped: no destination", r.Foot.Destination == nullptr && r.Foot.unknown_5A0 == nullptr
			&& r.Locomotor.Moves == 0 && r.Foot.PathDelayTimer.TimeLeft == 77);
		r.Foot.InOpenToppedTransport = false;
		r.Foot.BunkerLinkedItem = &r.Other;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("bunkered: no destination", r.Foot.Destination == nullptr && r.Locomotor.Moves == 0);
		r.Foot.Destination = &r.Other;
		r.Foot.FootClass::SetDestination(nullptr, true);
		Check("bunkered: null is taken", r.Foot.Destination == nullptr && r.Locomotor.Stops == 1 && r.Ended());
		r.Foot.BunkerLinkedItem = nullptr;
	}
	// Held by a magnetron and told to stop: the magnetron drops it.
	{
		Rig r;
		FakeFoot magnetron;
		r.Foot.IsAttackedByLocomotor = true;
		r.Foot.LocomotorSource = &magnetron;
		magnetron.LocomotorTarget = &r.Foot;
		r.Foot.Destination = &place;
		r.Foot.FootClass::SetDestination(nullptr, true);
		Check("dropped: links cut", magnetron.LocomotorTarget == nullptr && r.Foot.LocomotorSource == nullptr
			&& r.Foot.IsLetGoByLocomotor);
		Check("dropped: stops", r.Foot.Destination == nullptr && r.Locomotor.Stops == 1 && r.Ended());
		Rig s;
		s.Foot.LocomotorSource = &magnetron;
		magnetron.LocomotorTarget = &s.Foot;
		s.Foot.FootClass::SetDestination(nullptr, true);
		Check("not held: the links stay", magnetron.LocomotorTarget == &s.Foot && s.Foot.LocomotorSource == &magnetron
			&& !s.Foot.IsLetGoByLocomotor);
		s.Foot.LocomotorSource = nullptr;
		magnetron.LocomotorTarget = nullptr;
	}
	// A magnetron given a destination lets its victim go (0x70FEE0); told
	// to stop, it keeps it.
	{
		Rig r;
		FakeUnit victim;
		victim.LocomotorSource = &r.Foot;
		r.Foot.LocomotorTarget = &victim;
		r.Foot.FootClass::SetDestination(nullptr, true);
		Check("stop: the victim stays held", r.Foot.LocomotorTarget == &victim && victim.DestinationsSet == 0);
		r.Foot.FootClass::SetDestination(&place, true);
		Check("destination: the victim is let go", r.Foot.LocomotorTarget == nullptr && victim.LocomotorSource == nullptr
			&& victim.IsLetGoByLocomotor && victim.DestinationsSet == 2 && victim.LastDestinationSet == nullptr); // on the ground: told twice
		Check("destination: then set", r.Foot.Destination == &place && r.Locomotor.Moves == 1);
	}
	// No destination: the locomotor stops, except for an aircraft
	// attacking (now or next) a target.
	{
		Rig r;
		r.Foot.Destination = &place;
		r.Foot.FootClass::SetDestination(nullptr, true);
		Check("stop", r.Foot.Destination == nullptr && r.Locomotor.Stops == 1 && r.Locomotor.Moves == 0 && r.Ended());

		Rig a(AbstractType::Aircraft);
		a.Foot.Target = &place;
		a.Foot.CurrentMission = Mission::Attack;
		a.Foot.Destination = &place;
		a.Foot.FootClass::SetDestination(nullptr, true);
		Check("aircraft attacking: no stop", a.Foot.Destination == nullptr && a.Locomotor.Stops == 0 && a.Ended());
		a.Foot.CurrentMission = Mission::Move;
		a.Foot.QueuedMission = Mission::Attack;
		a.Foot.FootClass::SetDestination(nullptr, true);
		Check("aircraft about to attack: no stop", a.Locomotor.Stops == 0);
		a.Foot.QueuedMission = Mission::Guard;
		a.Foot.FootClass::SetDestination(nullptr, true);
		Check("aircraft not attacking: stops", a.Locomotor.Stops == 1);
		a.Foot.CurrentMission = Mission::Attack;
		a.Foot.Target = nullptr;
		a.Foot.FootClass::SetDestination(nullptr, true);
		Check("aircraft attacking without a target: stops", a.Locomotor.Stops == 2);

		Rig u(AbstractType::Unit);
		u.Foot.Target = &place;
		u.Foot.CurrentMission = Mission::Attack;
		u.Foot.FootClass::SetDestination(nullptr, true);
		Check("a unit attacking: stops", u.Locomotor.Stops == 1);
	}
	// Without a locomotor the executable raises E_POINTER; FIX
	// FootDestinationNoLocomotor: no move, no stop, the rest.
	if constexpr (Fixes::Enabled) {
		Rig r;
		r.Foot.Locomotor = nullptr;
		r.Foot.FootClass::SetDestination(&place, true);
		Check("no locomotor: destination", r.Foot.Destination == &place && r.Ended());
		r.Foot.FootClass::SetDestination(nullptr, true);
		Check("no locomotor: stop", r.Foot.Destination == nullptr && r.Ended());
	}

	RulesClass::Instance = nullptr;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
