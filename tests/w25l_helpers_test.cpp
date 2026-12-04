// Small members of 0x401000..0x4FFFFF that no caller reaches (wave 25b,
// lower range): the beacon's flag setters and its two empty bodies, the
// transition timer's state setters, the air strike's member count and
// dissolve, the capture manager's one-node test, the buffer's duplicate,
// copy and variant constructors and its free without clearing. Expected values by hand
// from the disassembly.
// VERIFIES 0x430580
// VERIFIES 0x4305E0
// VERIFIES 0x430600
// VERIFIES 0x430610
// VERIFIES 0x4A52D0
// VERIFIES 0x4A52E0
// VERIFIES 0x41DC60
// VERIFIES 0x41DD10
// VERIFIES 0x4722E0
// VERIFIES 0x43AD40
// VERIFIES 0x43AD80
// VERIFIES 0x43ADF0
// VERIFIES 0x43AEB0
// VERIFIES 0x43AEF0
// VERIFIES 0x43AF10
// VERIFIES 0x43AF20
#include "w12a_typerules.h"

#include "airstrike/airstrikeclass.h"
#include "beacon/beaconclass.h"
#include "capture/capturemanagerclass.h"
#include "game/globals.h"
#include "runtime/buffer.h"
#include "timer/transitiontimer.h"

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

void TestBeacon()
{
	BeaconClass beacon;
	beacon.Bitfield = 0xF1;
	beacon.SetSelected(true);
	Check("beacon: selected set, the rest kept", beacon.Bitfield == 0xF3);
	beacon.SetSelected(false);
	Check("beacon: selected cleared", beacon.Bitfield == 0xF1);
	beacon.Bitfield = 0xFF;
	beacon.ClearHasHouse();
	Check("beacon: HasHouse cleared", beacon.Bitfield == 0xFE);
	beacon.Ignore7(1, 2, 3, 4, 5, 6, 7);
	beacon.Nothing();
	Check("beacon: the empty bodies change nothing", beacon.Bitfield == 0xFE && beacon.HouseID == 0);
}

void TestTransition()
{
	TransitionTimer timer;
	timer.State1 = true;
	timer.State2 = false;
	timer.Rate2 = 9;
	timer.SetStates01();
	Check("transition: 01", !timer.State1 && timer.State2 && timer.Rate2 == 9);
	timer.State1 = true;
	timer.SetStates00();
	Check("transition: 00", !timer.State1 && !timer.State2 && timer.Rate2 == 9);
}

void TestAirstrike()
{
	AirstrikeClass & strike = *new AirstrikeClass;
	strike.EliteAirstrikeTeamTypeIndex = 2;
	strike.unknown_34 = 0;
	strike.unknown_bool_3D = true;
	strike.CountMember();
	Check("air strike: one of two, still set", strike.unknown_34 == 1 && strike.unknown_bool_3D);
	strike.CountMember();
	Check("air strike: two of two, cleared", strike.unknown_34 == 2 && !strike.unknown_bool_3D);
	strike.unknown_bool_3D = true;
	strike.CountMember();
	Check("air strike: past the count, cleared", strike.unknown_34 == 3 && !strike.unknown_bool_3D);

	int const frame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 345;
	strike.IsOnMission = true;
	strike.unknown_bool_3D = true;
	strike.Dissolve();
	Check("air strike: dissolved now", strike.TeamDissolveFrame == 345 && !strike.IsOnMission
		&& !strike.unknown_bool_3D);
	Unsorted::CurrentFrame = frame;
}

void TestCapture()
{
	CaptureManagerClass & manager = *new CaptureManagerClass;
	manager.MaxControlNodes = 1;
	Check("capture: one node", manager.IsSingleControl());
	manager.MaxControlNodes = 2;
	Check("capture: two nodes", !manager.IsSingleControl());
	manager.MaxControlNodes = 0;
	Check("capture: none", !manager.IsSingleControl());
}

void TestBuffer()
{
	// 0x43AD40 and 0x43AD80 are Buffer(void *, int)'s instructions.
	unsigned char bytes[4] = {};
	Buffer given(bytes, 4);
	Check("buffer: a block given, not owned", given.Block == bytes && given.Size == 4 && !given.IsAllocated);
	Buffer none(nullptr, 0);
	Check("buffer: no block, size 0: none", none.Block == nullptr && none.Size == 0 && !none.IsAllocated);
	Buffer own(nullptr, 8);
	Check("buffer: no block, size 8: its own", own.Block != nullptr && own.Size == 8 && own.IsAllocated);

	Buffer copy(own);
	Check("buffer: the copy shares the block, not owned", copy.Block == own.Block && copy.Size == 8 && !copy.IsAllocated);

	Buffer empty;
	Check("buffer: the default, empty", empty.Block == nullptr && empty.Size == 0 && !empty.IsAllocated);

	Buffer always;
	always.ConstructAlways(bytes, 3);
	Check("buffer: always, a block given", always.Block == bytes && always.Size == 3 && !always.IsAllocated);
	Buffer always0;
	always0.ConstructAlways(nullptr, 0);
	Check("buffer: always, no block and size 0: allocated anyway", always0.Size == 0 && always0.IsAllocated);

	Buffer allocated;
	allocated.ConstructAllocated(0);
	Check("buffer: allocated, size 0: owned", allocated.Size == 0 && allocated.IsAllocated);

	Buffer freed;
	freed.ConstructAllocated(16);
	void * const block = freed.Block;
	freed.FreeBlock();
	Check("buffer: FreeBlock clears nothing", freed.Block == block && freed.Size == 16 && freed.IsAllocated);
	freed.IsAllocated = false; // freed already: the destructor must not free again
	Buffer lent(bytes, 4);
	lent.FreeBlock();
	Check("buffer: FreeBlock of a lent block", lent.Block == bytes && !lent.IsAllocated);
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestBeacon();
	TestTransition();
	TestAirstrike();
	TestCapture();
	TestBuffer();
	if (failures == 0) {
		std::printf("w25l_helpers: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
