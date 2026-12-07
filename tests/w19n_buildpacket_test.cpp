// The compressed packets of a network game (wave 19a, network pass):
// NetQueue::Build_Send_Packet 0x64B660 and its MegaMission run cache
// NetQueue::Run_Cache 0x64B4D0. The player at this computer is house 1;
// the events go from OutList into a packet after a 14-byte header (the
// buffer filled with 0xEE first, to show what is left as it was) and onto
// DoList. Expected values by hand from the disassembly.
// VERIFIES 0x64B660
// VERIFIES 0x64B4D0
#include "event/eventclass.h"
#include "event/netqueue.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned char Buffer[600];
int Count = 0;

std::uint32_t Word32(unsigned char const * at)
{
	std::uint32_t value = 0;
	std::memcpy(&value, at, 4);
	return value;
}

EventClass Make(EventType type)
{
	EventClass event(0, type);
	std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
	event.Frame = 3;
	return event;
}

// A MegaMission order for Whom `whom`: mission 5, target 0xABC (kind 3),
// destination 0xDEF (kind 4), follow `follow`; its spare byte 0x99.
EventClass Order(int whom, int target = 0xABC, int follow = 0x55)
{
	EventClass event = Make(EventType::MegaMission);
	event.MegaMission.Whom = EventTarget{whom, 0x0F};
	event.MegaMission.Mission = 5;
	event.MegaMission._gap_ = static_cast<char>(0x99);
	event.MegaMission.Target = EventTarget{target, 3};
	event.MegaMission.Destination = EventTarget{0xDEF, 4};
	event.MegaMission.Follow = EventTarget{follow, 2};
	return event;
}

void Fill_Out(std::vector<EventClass> const & events)
{
	EventQueue<128> & out = EventClass::OutList;
	out.Count = out.Head = out.Tail = 0;
	for (EventClass const & event : events) {
		out.Add(event);
	}
	for (int i = 0; i < 128; ++i) {
		out.Timings[i] = 100 + i;
	}
}

void Fresh()
{
	SessionClass::Instance.CommProtocol = 1;
	Game::Network::FrameSendRate = 4;
	Unsorted::CurrentFrame = 50;
	EventQueue<0x4000> & done = EventClass::DoList;
	done.Count = done.Head = done.Tail = 0;
	std::memset(NetQueue::RunFrames, 0, sizeof(NetQueue::RunFrames));
	std::memset(NetQueue::RunCounts, 0, sizeof(NetQueue::RunCounts));
	std::memset(NetQueue::RunCache, 0, sizeof(NetQueue::RunCache));
	std::memset(Buffer, 0xEE, sizeof(Buffer));
	Count = -1;
}

int Build(int maxlen, int budget)
{
	return NetQueue::Build_Send_Packet(reinterpret_cast<char *>(Buffer), maxlen, 8, 14, budget, &Count);
}

bool All(unsigned char const * at, int length, unsigned char value)
{
	for (int i = 0; i < length; ++i) {
		if (at[i] != value) {
			return false;
		}
	}
	return true;
}

// The five bytes of a Whom.
bool Is_Whom(unsigned char const * at, int whom)
{
	return static_cast<int>(Word32(at)) == whom && at[4] == 0x0F;
}

void TestPlain()
{
	// Ally (1 + 4), ResponseTime (1 + its byte +0x0D), AddPlayer (1 + its
	// length, then the length's room, not written), Sell (1 + 5).
	Fresh();
	EventClass ally = Make(EventType::Ally);
	ally.DataBuffer[0] = 0x11;
	EventClass response = Make(EventType::ResponseTime);
	std::memset(response.DataBuffer, 0x77, 6);
	response.DataBuffer[6] = 0x5A; // +0x0D
	EventClass add = Make(EventType::AddPlayer);
	add.AddPlayer.Pointer = 0x1234;
	add.DataBuffer[4] = 3; // +0x0B, the length
	EventClass sell = Make(EventType::Sell);
	sell.DataBuffer[0] = 0x33;
	sell.DataBuffer[4] = 0x44;
	Fill_Out({ally, response, add, sell});
	EventClass::OutList.List[2][1] = 0x03;
	int const offset = Build(500, 4);
	Check("plain: the offset and count", offset == 35 && Count == 4);
	Check("plain: the header left", All(Buffer, 14, 0xEE));
	Check("plain: Ally", Buffer[14] == 3 && Buffer[15] == 0x11 && All(Buffer + 16, 3, 0));
	Check("plain: ResponseTime", Buffer[19] == 0x1B && Buffer[20] == 0x5A);
	Check("plain: AddPlayer", Buffer[21] == 0x1F && Word32(Buffer + 22) == 3 && All(Buffer + 26, 3, 0xEE));
	Check("plain: Sell", Buffer[29] == 0x16 && Buffer[30] == 0x33 && Buffer[34] == 0x44 && Buffer[35] == 0xEE);
	EventQueue<0x4000> const & done = EventClass::DoList;
	Check("plain: DoList", done.Count == 4 && done.Tail == 4 && done[0].Type == EventType::Ally && done[0].Frame == 58
		&& done[0].HouseIndex == 1 && done[2].Type == EventType::AddPlayer && done.List[2][1] == 0x02
		&& done[3].DataBuffer[0] == 0x33);
	Check("plain: DoList keeps OutList's times", done.Timings[0] == 100 && done.Timings[3] == 103);
	Check("plain: OutList emptied", EventClass::OutList.Count == 0 && EventClass::OutList.Head == 4);

	// Protocol 2: the frame rounded up to the send rate (60); a rate of 0
	// divides by zero in the executable (FIX NetFrameAheadZeroRate: 0).
	Fresh();
	SessionClass::Instance.CommProtocol = 2;
	Fill_Out({ally});
	Build(500, 1);
	Check("protocol 2: rounded", done[0].Frame == 60);
	if constexpr (Fixes::Enabled) {
		Fresh();
		SessionClass::Instance.CommProtocol = 2;
		Game::Network::FrameSendRate = 0;
		Fill_Out({ally});
		Build(500, 1);
		Check("protocol 2, rate 0 (fixed)", done[0].Frame == 0);
	}

	// The budget: two of four.
	Fresh();
	Fill_Out({ally, response, add, sell});
	Check("budget: two", Build(500, 2) == 21 && Count == 2 && EventClass::OutList.Count == 2
		&& EventClass::OutList.Head == 2 && done.Count == 2);

	// The packet's length: 24 bytes hold Ally (19) and ResponseTime (21),
	// not AddPlayer (29); its frame not set.
	Fresh();
	Fill_Out({ally, response, add, sell});
	Check("length: two", Build(24, 4) == 21 && Count == 2 && EventClass::OutList.Count == 2
		&& EventClass::OutList[2].Frame == 3);
	// Then AddPlayer to 22 and Sell to exactly 28; one byte less leaves
	// Sell out.
	Check("length: exact", Build(28, 4) == 28 && Count == 2);
	Fresh();
	Fill_Out({add, sell});
	Check("length: one short", Build(27, 4) == 22 && Count == 1);

	// DoList full: the event gets its frame (quirk) and stays.
	Fresh();
	EventClass::DoList.Count = 0x4000;
	Fill_Out({ally});
	Check("DoList full", Build(500, 1) == 14 && Count == 0 && EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Frame == 58 && EventClass::OutList[0].HouseIndex == 1);
	EventClass::DoList.Count = 0;

	// Nothing to send.
	Fresh();
	Fill_Out({});
	Check("empty", Build(500, 0) == 14 && Count == 0 && Buffer[14] == 0xEE);
}

void TestRuns()
{
	EventQueue<0x4000> const & done = EventClass::DoList;
	// A run of four (follow differs: not compared): the kind, the count,
	// the first order's 23 bytes (its spare byte the slot it is saved in,
	// 0), the other three Whoms. Saved at the last event.
	Fresh();
	Fill_Out({Order(0x101, 0xABC, 1), Order(0x102, 0xABC, 2), Order(0x103, 0xABC, 3), Order(0x104, 0xABC, 4)});
	int offset = Build(500, 4);
	Check("run: the offset", offset == 54 && Count == 4);
	Check("run: the first order", Buffer[14] == 4 && Buffer[15] == 4 && Is_Whom(Buffer + 16, 0x101) && Buffer[21] == 5
		&& Buffer[22] == 0 && Word32(Buffer + 23) == 0xABC && Word32(Buffer + 28) == 0xDEF && Word32(Buffer + 33) == 1
		&& Buffer[37] == 2 && Buffer[38] == 0);
	Check("run: the other Whoms", Is_Whom(Buffer + 39, 0x102) && Is_Whom(Buffer + 44, 0x103) && Is_Whom(Buffer + 49, 0x104)
		&& Buffer[54] == 0xEE);
	Check("run: saved", NetQueue::RunFrames[0] == 50 && NetQueue::RunCounts[0] == 4
		&& Is_Whom(NetQueue::RunCache[0], 0x101) && Is_Whom(NetQueue::RunCache[0] + 5, 0x102)
		&& Is_Whom(NetQueue::RunCache[0] + 15, 0x104) && NetQueue::RunCounts[1] == 0);
	Check("run: all on DoList", done.Count == 4 && done[3].MegaMission.Follow.ID == 4 && done[1].Frame == 58);

	// The same run again on frame 60: the cache holds it; its first order
	// with the count 0 and the slot.
	Fresh();
	Fill_Out({Order(0x101), Order(0x102), Order(0x103), Order(0x104)});
	Build(500, 4); // saved on frame 50
	Unsorted::CurrentFrame = 60;
	std::memset(Buffer, 0xEE, sizeof(Buffer));
	Fill_Out({Order(0x101), Order(0x102), Order(0x103), Order(0x104)});
	offset = Build(500, 4);
	Check("cached: the offset", offset == 39 && Count == 4);
	Check("cached: the order", Buffer[14] == 4 && Buffer[15] == 0 && Is_Whom(Buffer + 16, 0x101) && Buffer[22] == 0);
	Check("cached: the slot kept", NetQueue::RunFrames[0] == 50 && NetQueue::RunCounts[0] == 4 && NetQueue::RunCounts[1] == 0);
	Check("cached: all on DoList", done.Count == 8 && done[7].Frame == 68);

	// Five orders, the first four the cached run: it ends early, cached;
	// the fifth starts a run of one.
	Fresh();
	Fill_Out({Order(0x101), Order(0x102), Order(0x103), Order(0x104)});
	Build(500, 4);
	std::memset(Buffer, 0xEE, sizeof(Buffer));
	Fill_Out({Order(0x101), Order(0x102), Order(0x103), Order(0x104), Order(0x200)});
	offset = Build(500, 5);
	Check("early repeat: the offset", offset == 64 && Count == 5);
	Check("early repeat: the cached run", Buffer[15] == 0 && Buffer[22] == 0);
	Check("early repeat: the new run", Buffer[39] == 4 && Buffer[40] == 1 && Is_Whom(Buffer + 41, 0x200)
		&& Buffer[47] == 0x99 && Buffer[64] == 0xEE);

	// Another event ends a run: saved in the first free slot (slot 0 holds
	// the run of four).
	Fresh();
	Fill_Out({Order(0x101), Order(0x102), Order(0x103), Order(0x104)});
	Build(500, 4);
	Unsorted::CurrentFrame = 70;
	std::memset(Buffer, 0xEE, sizeof(Buffer));
	EventClass ally = Make(EventType::Ally);
	ally.DataBuffer[0] = 0x11;
	Fill_Out({Order(0x101), Order(0x102), ally});
	offset = Build(500, 3);
	Check("ended by Ally", offset == 49 && Count == 3 && Buffer[15] == 2 && Buffer[22] == 1 && Is_Whom(Buffer + 39, 0x102)
		&& Buffer[44] == 3 && Buffer[45] == 0x11);
	Check("ended by Ally: slot 1", NetQueue::RunFrames[1] == 70 && NetQueue::RunCounts[1] == 2
		&& Is_Whom(NetQueue::RunCache[1] + 5, 0x102) && NetQueue::RunFrames[0] == 50);

	// A single order: a run of one, not saved.
	Fresh();
	Fill_Out({Order(0x101), ally});
	Check("single", Build(500, 2) == 44 && Buffer[15] == 1 && Buffer[22] == 0x99 && Buffer[39] == 3
		&& NetQueue::RunCounts[0] == 0);

	// Out of room in the run: the order left out, the run of two saved.
	Fresh();
	Fill_Out({Order(0x101), Order(0x102), Order(0x103)});
	offset = Build(46, 3);
	Check("out of room", offset == 44 && Count == 2 && Buffer[15] == 2 && Buffer[22] == 0 && Buffer[44] == 0xEE
		&& NetQueue::RunCounts[0] == 2 && EventClass::OutList.Count == 1 && EventClass::OutList[2].Frame == 3);

	// The budget's last order ends the run: saved.
	Fresh();
	Fill_Out({Order(0x101), Order(0x102), Order(0x103)});
	offset = Build(500, 2);
	Check("budget ends the run", offset == 44 && Count == 2 && Buffer[15] == 2 && NetQueue::RunCounts[0] == 2
		&& EventClass::OutList.Count == 1);

	// A different target starts a new run; the first saved.
	Fresh();
	Fill_Out({Order(0x101), Order(0x102), Order(0x103, 0xBBB)});
	offset = Build(500, 3);
	Check("new run", offset == 69 && Count == 3 && Buffer[15] == 2 && Buffer[22] == 0 && Buffer[44] == 4
		&& Buffer[45] == 1 && Is_Whom(Buffer + 46, 0x103) && Word32(Buffer + 53) == 0xBBB && NetQueue::RunCounts[0] == 2);

	// The new run is not compared with the cache for its first order; a
	// run of one at the packet's end is not saved.
	Check("new run: not saved", NetQueue::RunCounts[1] == 0);
}

void TestCache()
{
	unsigned char first[23] = {};
	unsigned char rest[15] = {};
	for (int i = 0; i < 23; ++i) {
		first[i] = static_cast<unsigned char>(i + 1);
	}
	for (int i = 0; i < 15; ++i) {
		rest[i] = static_cast<unsigned char>(0x40 + i);
	}
	// The slot saved longest ago: CurrentFrame 50 less 10, 5, 30, 40, 50,
	// 60, 70, 80 gives 40, 45, ...: slot 1.
	Fresh();
	int const frames[8] = {10, 5, 30, 40, 50, 60, 70, 80};
	std::memcpy(NetQueue::RunFrames, frames, sizeof(frames));
	unsigned char run = 3;
	int offset = 100;
	Check("save: not found", !NetQueue::Run_Cache(&run, &offset, first, rest, true));
	Check("save: slot 1", first[6] == 1 && NetQueue::RunFrames[1] == 50 && NetQueue::RunCounts[1] == 3
		&& NetQueue::RunCache[1][0] == 1 && NetQueue::RunCache[1][4] == 5 && NetQueue::RunCache[1][5] == 0x40
		&& NetQueue::RunCache[1][14] == 0x49 && NetQueue::RunCache[1][15] == 0 && run == 3 && offset == 100);

	// Found, not saving: nothing changes.
	first[6] = 7;
	Check("look: found", NetQueue::Run_Cache(&run, &offset, first, rest, false));
	Check("look: nothing changed", run == 3 && offset == 100 && first[6] == 7);

	// Found, saving: the Whoms after the first leave the packet.
	Check("save: found", NetQueue::Run_Cache(&run, &offset, first, rest, true));
	Check("save: the reference", run == 0 && offset == 90 && first[6] == 1 && NetQueue::RunFrames[1] == 50);

	// Another count: not the same run. Every slot ahead of the frame: slot 0.
	Fresh();
	for (int & frame : NetQueue::RunFrames) {
		frame = 100;
	}
	NetQueue::RunCounts[3] = 3;
	std::memcpy(NetQueue::RunCache[3], first, 5);
	std::memcpy(NetQueue::RunCache[3] + 5, rest, 10);
	run = 2;
	Check("another count", !NetQueue::Run_Cache(&run, &offset, first, rest, true) && first[6] == 0
		&& NetQueue::RunCounts[0] == 2 && NetQueue::RunFrames[0] == 50);

	// Two slots alike: the first. A different Whom: not found.
	NetQueue::RunCounts[5] = 2;
	std::memcpy(NetQueue::RunCache[5], NetQueue::RunCache[0], 10);
	run = 2;
	Check("the first alike", NetQueue::Run_Cache(&run, &offset, first, rest, false));
	run = 2;
	NetQueue::RunCache[0][7] ^= 1;
	Check("found in slot 5", NetQueue::Run_Cache(&run, &offset, first, rest, true) && first[6] == 5 && run == 0);

	// Runs of one: never looked up or saved.
	Fresh();
	NetQueue::RunCounts[0] = 1;
	std::memcpy(NetQueue::RunCache[0], first, 5);
	run = 1;
	first[6] = 9;
	Check("one: nothing", !NetQueue::Run_Cache(&run, &offset, first, rest, true) && first[6] == 9
		&& NetQueue::RunFrames[0] == 0 && run == 1);
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static RulesClass rules;
	rules.MaxIQLevels = 5;
	RulesClass::Instance = &rules;
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	auto * const player = new HouseClass;      // left alive
	player->ArrayIndex = 1;
	player->Type = country;
	HouseClass::CurrentPlayer = player;

	TestPlain();
	TestRuns();
	TestCache();

	HouseClass::CurrentPlayer = nullptr;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = nullptr;
	EventQueue<0x4000> & done = EventClass::DoList;
	done.Count = done.Head = done.Tail = 0;
	EventQueue<128> & out = EventClass::OutList;
	out.Count = out.Head = out.Tail = 0;
	SessionClass::Instance.CommProtocol = 0;
	Game::Network::FrameSendRate = 0;
	Unsorted::CurrentFrame = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
