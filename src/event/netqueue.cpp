// The network side of the event queue (event/netqueue.h), wave 19a
// (network pass).

#include "event/netqueue.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "pending/seams_upper.h"
#include "platform/postmessage.h"
#include "platform/stricmp.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/globalpackettype.h"
#include "session/netsharechat.h"
#include "session/netsharehouses.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "tactical/tacticalclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <vector>

// gamemd 0x646DC0 NetQueue::Timings initializer (?)
// Each record's first word -1 and the other five 0; no exit routine.
NetQueue::PlayerTiming NetQueue::Timings[7] = {{-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {-1}}; // 0xAFA358
unsigned short NetQueue::MySent = 0;
// gamemd 0x648340 NetQueue::CrcWait exit routine (?)
// A bare return: the timer has nothing to destroy.
CDTimerClass NetQueue::CrcWait;
bool NetQueue::CrcWaitMade = false;
unsigned NetQueue::SyncKey = 0;
int NetQueue::RunFrames[8] = {};
int NetQueue::RunCounts[8] = {};
unsigned char NetQueue::RunCache[8][0x280] = {};
int NetQueue::unknown_B04884 = 0;
int NetQueue::unknown_B04888 = 0;
bool NetQueue::unknown_B0488C = false;
bool NetQueue::unknown_B0488D = false;
bool NetQueue::unknown_B04878 = false;
void * NetQueue::AbortDialog = nullptr;               // 0xAC6658
int NetQueue::AbortDialogResult = 0;                  // 0xB04468
bool NetQueue::MouseWasCaptured = false;              // 0xB04470
bool NetQueue::TacticalWasActive = false;             // 0xB04894
int NetQueue::SecondsShown = 0;                       // 0xB04898
int NetQueue::LastKickTime = 0;                       // 0xB0489C
int NetQueue::WaitTicks = 0;                          // 0xAFA418
// gamemd 0x646D20 NetQueue::WaitTimings initializer (?)
// Each record's first word -1 and the other five 0; no exit routine.
NetQueue::PlayerTiming NetQueue::WaitTimings[7] = {{-1}, {-1}, {-1}, {-1}, {-1}, {-1}, {-1}}; // 0xAFA278

// The executable's table (read from its data at 0x837340).
NetQueue::WaitTimes NetQueue::Waits[6] = {
	{0, 0, 0, 0},
	{120, 900, 420, 3600},
	{120, 900, 420, 3600},
	{60, 900, 420, 2400},
	{120, 1800, 720, 7200},
	{0, 0, 0, 0},
};

// The executable's table (read from its data at 0x8208EC).
unsigned char const NetQueue::EventSizes[47] = {
	0x00, 0x05, 0x05, 0x04, 0x17, 0x18, 0x05, 0x05, 0x00, 0x05, 0x05, 0x10, 0x00, 0x04, 0x0C, 0x0C,
	0x0C, 0x05, 0x08, 0x00, 0x10, 0x05, 0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x07, 0x00, 0x0A, 0x04,
	0x05, 0x02, 0x00, 0x04, 0x04, 0x68, 0x40, 0x00, 0x04, 0x05, 0x0A, 0x00, 0x05, 0x04, 0x0C,
};

namespace {

bool Is_IPX(void * manager)
{
	return manager == &IPXManagerClass::Instance;
}

void Put32(unsigned char * at, std::uint32_t value)
{
	std::memcpy(at, &value, 4);
}

void Put16(unsigned char * at, std::uint16_t value)
{
	std::memcpy(at, &value, 2);
}

std::int32_t Get32(unsigned char const * at)
{
	std::int32_t value = 0;
	std::memcpy(&value, at, 4);
	return value;
}

// The frame `ahead` frames on; under CommProtocol 2 rounded up to a
// multiple of FrameSendRate (unsigned division: a rate of 0 divides by
// zero).
unsigned Frame_Ahead(int ahead)
{
	unsigned const frame = static_cast<unsigned>(Unsorted::CurrentFrame); // 0xA8ED84
	if (SessionClass::Instance.CommProtocol == 2) { // 0xA8B24C
		unsigned const rate = static_cast<unsigned>(Game::Network::FrameSendRate); // 0xA8B554
		if constexpr (Fixes::Enabled) {
			// FIX NetFrameAheadZeroRate: the executable divides by
			// FrameSendRate unchecked (0: a divide fault); this answers
			// frame 0 then.
			if (rate == 0) {
				return 0;
			}
		}
		return ((rate + static_cast<unsigned>(ahead) + frame - 1) / rate) * rate;
	}
	return static_cast<unsigned>(ahead) + frame;
}

unsigned char Player_Index()
{
	return static_cast<unsigned char>(HouseClass::CurrentPlayer->ArrayIndex); // 0xA83D4C, +0x30
}

std::uint16_t Get16(unsigned char const * at)
{
	std::uint16_t value = 0;
	std::memcpy(&value, at, 2);
	return value;
}

// The source file name the string table lookups pass (0x8374A0).
char const QueueSource[] = "D:\\ra2mdpost\\Queue.CPP";

// The empty wide string at 0x887734 and the space at 0x82083C.
WideChar const EmptyText[] = u"";
WideChar const SpaceText[] = u" ";

// swprintf (0x7CA564) into `out`, whose size the executable does not pass.
void Format(WideChar * out, std::size_t capacity, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, capacity, format, args);
	va_end(args);
}

// wcscpy (0x7CA489) and wcscat (0x7CA45F) into `out`, bounded by its
// `capacity` (the executable's are not).
void Copy_Text(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t length = 0;
	while (text != nullptr && text[length] != 0 && length + 1 < capacity) {
		out[length] = text[length];
		++length;
	}
	out[length] = 0;
}

void Append_Text(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t length = 0;
	while (length + 1 < capacity && out[length] != 0) {
		++length;
	}
	while (text != nullptr && *text != 0 && length + 1 < capacity) {
		out[length++] = *text++;
	}
	out[length] = 0;
}

// A CDTimerClass on the system clock (SystemTimer::GetTime) as the wait
// keeps them, its construction and assignment inlined: started now with
// `ticks` to run.
void Start_System_Timer(CDTimerClass & timer, int ticks)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = ticks;
}

// The inlined test of such a timer: its time is up (GetSystemTimeLeft's
// arithmetic answers 0).
bool System_Timer_Expired(CDTimerClass const & timer)
{
	return timer.GetSystemTimeLeft() == 0;
}

// InputManagerClass::Check (0x54F000) on the object at 0x87F770, read
// unchecked (the executable always has the object while a game runs; see
// FIX NetQueueNoInputManager in Wait_For_Players).
void Check_Input()
{
	if constexpr (Fixes::Enabled) {
		if (InputManagerClass::Instance == nullptr) {
			return;
		}
	}
	InputManagerClass::Instance->Check();
}

// In an Internet game the global channel's route turned on again
// (IPXManagerClass::Global_Route_On, 0x543090, in line at each use).
void Route_On_Online()
{
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		IPXManagerClass::Instance.Global_Route_On(); // 0xA8E9C0
	}
}

// The abort box closed when it is up (the code every exit of the wait
// holds in line once the box was shown): the dialog of template 0xEA
// (UI::FindDialog), the mouse taken back when it was captured as the box
// opened (slot 6), the box closed (UI::CloseDialog, result 0), the
// battlefield's TacticalActive as it was, the sidebar redrawn and, while
// the battlefield is active, the map rendered. The mouse is read
// unchecked (see FIX NetQueueAbortBoxNoMouse in Wait_For_Players).
void Close_Abort_Box()
{
	void * const dialog = UI::FindDialog(0xEA); // 0x775940
	if (dialog == nullptr) {
		return;
	}
	bool mouse = true;
	if constexpr (Fixes::Enabled) {
		mouse = WWMouseClass::Instance != nullptr;
	}
	if (NetQueue::MouseWasCaptured && mouse) { // 0xB04470; 0x887640
		WWMouseClass::Instance->CaptureMouse();
	}
	UI::CloseDialog(dialog, 0); // 0x7757E0
	Unsorted::TacticalActive = NetQueue::TacticalWasActive; // 0xA8E378 from 0xB04894
	MapClass::Instance.RedrawSidebar(2); // 0x4F42F0
	if (Unsorted::TacticalActive) {
		MapClass::Instance.Render(); // 0x4F4480
	}
}

// EventClass::MegaMissionTargets' entry `index` of run slot `slot`, the
// flat index the executable computes (slot * 128 + index), unchecked: a
// slot byte or house index out of range, or a run past 128, reads and
// writes the memory around the table (see FIX UnpackMegaMissionSlotBound
// in Unpack_Packet: null there).
EventTarget * Run_Target(int slot, int index)
{
	int const flat = slot * 128 + index;
	if constexpr (Fixes::Enabled) {
		if (flat < 0 || flat >= 64 * 128) {
			return nullptr;
		}
	}
	return &EventClass::MegaMissionTargets[0][0] + flat;
}

// EventClass::MegaMissionTargetNum's entry of run slot `slot`, unchecked
// as Run_Target's (see FIX UnpackMegaMissionSlotBound, null outside the 64).
unsigned * Run_Count(int slot)
{
	if constexpr (Fixes::Enabled) {
		if (slot < 0 || slot >= 64) {
			return nullptr;
		}
	}
	return &EventClass::MegaMissionTargetNum[slot];
}

// The data bytes of event kind `type` (EventSizes), unchecked: kinds 47
// and above read past the 47-byte table (see FIX UnpackEventSizeBound in
// Unpack_Packet: 0 there).
int Event_Size(unsigned char type)
{
	if constexpr (Fixes::Enabled) {
		if (type >= sizeof(NetQueue::EventSizes)) {
			return 0;
		}
	}
	return NetQueue::EventSizes[type];
}

} // namespace

void NetQueue::Manager_Service(void * manager)
{
	if (Is_IPX(manager)) {
		IPXManagerClass::Instance.Service();
	} else {
		NullModemClass::Instance.Service();
	}
}

int NetQueue::Manager_Send(void * manager, void const * buf, int buflen, int ack_req, int id)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.Send_Private_Message(buf, buflen, ack_req, id);
	}
	return NullModemClass::Instance.Send_Private_Message(buf, buflen, ack_req, id);
}

int NetQueue::Manager_Get_Private_Message(void * manager, void * buf, int * buflen, int * id)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.Get_Private_Message(buf, buflen, id);
	}
	return NullModemClass::Instance.Get_Private_Message(buf, buflen, id);
}

int NetQueue::Manager_Num_Connections(void * manager)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.Num_Connections();
	}
	return NullModemClass::Instance.Num_Connections();
}

int NetQueue::Manager_Connection_ID(void * manager, int index)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.Connection_ID(index);
	}
	return NullModemClass::Instance.Connection_ID(index);
}

int NetQueue::Manager_Connection_Index(void * manager, int id)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.Connection_Index(id);
	}
	return NullModemClass::Instance.Connection_Index(id);
}

void NetQueue::Manager_Reset_Response_Time(void * manager, bool reset)
{
	if (Is_IPX(manager)) {
		IPXManagerClass::Instance.Reset_Response_Time(reset);
	} else {
		NullModemClass::Instance.Reset_Response_Time(reset);
	}
}

unsigned NetQueue::Manager_Response_Time(void * manager)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.ResponseTime();
	}
	return NullModemClass::Instance.Response_Time();
}

void NetQueue::Manager_Set_Timing(void * manager, int retrydelta, int maxretries, int timeout, bool global)
{
	if (Is_IPX(manager)) {
		IPXManagerClass::Instance.SetTiming(retrydelta, maxretries, timeout, global);
	} else {
		NullModemClass::Instance.Set_Timing(retrydelta, maxretries, timeout, global);
	}
}

// gamemd 0x64A000 NetQueue::Send_FrameSync(ConnManClass *, unsigned short) (?)
void NetQueue::Send_FrameSync(void * manager, int mySent)
{
	unsigned char event[sizeof(EventClass)] = {}; // zeroed whole (rep stos)
	event[0] = static_cast<unsigned char>(EventType::FrameSync); // 0x19
	Put32(event + 0x03, Frame_Ahead(Game::Network::MaxAhead)); // Frame; 0xA8B550
	event[0x02] = Player_Index();                              // HouseIndex
	Put32(event + 0x07, SyncKey);                              // 0xA8E7A8
	Put16(event + 0x0B, static_cast<std::uint16_t>(mySent));
	event[0x0D] = static_cast<unsigned char>(Game::Network::MaxAhead);
	Manager_Send(manager, event, 0x0E, 0, -1); // slot 2
	// "Sent FrameSync only packet" to the compiled-out log (0x4068E0).
	++Game::Network::FrameSyncCount; // 0xB0487C
}

// gamemd 0x649CA0 NetQueue::Send_Packets(ConnManClass *, char *, int, int, unsigned short) (?)
//
// OutList's events go out in packets of the manager's (slot 2, every player:
// id -1), the manager served (slot 1) after each. A packet starts with a
// FrameInfo header of 14 bytes: the kind, the player's house index, the
// frame `maxAhead` on (Frame_Ahead's rounding), the frame's check value
// (EventClass::CurrentFrameCRC) at +0x07, `mySent` (a word) at +0x0B and
// `maxAhead` (a byte) at +0x0D; the header's byte +0x01 is left as the
// buffer held it. The most events to take, the budget, is OutList's count
// (read once) but no more than 0x2000 less DoList's. A packet asks for an
// acknowledgement when the budget is not spent, OutList holds events and
// MPlayerCount is not 1, or when events went into it.
// - CommProtocol 0: the events follow the header whole, from 0x6F (the
//   header is a whole event's room): while OutList holds events and fewer
//   than the budget were taken, the event at its head, while it fits in
//   `maxlen` with what is in (signed), gets the frame `maxAhead` on (not
//   rounded), the player's house index and its IsExecuted bit cleared, is
//   appended to DoList with the time (unless DoList holds 0x4000: then the
//   packet ends), copied in and taken off OutList. An AddPlayer event is
//   followed by the data its pointer names (the length at +0x0B). The
//   count of this protocol stays 0 (quirk kept: the budget is not spent,
//   the answer is 0).
// - CommProtocol 1 or 2: Build_Send_Packet from 14 (it counts).
// - Any other: a packet of no bytes.
// The packets go on while OutList holds events, no more than it held, and
// budget is left. The commands counted.
int NetQueue::Send_Packets(void * manager, char * buffer, int maxlen, int maxAhead, int mySent)
{
	EventQueue<128> & out = EventClass::OutList;     // 0xA802C8
	EventQueue<0x4000> & done = EventClass::DoList;  // 0x8B41F8
	SessionClass const & session = SessionClass::Instance;
	unsigned char * const packet = reinterpret_cast<unsigned char *>(buffer);
	int const start = out.Count;
	int budget = start;
	if (budget > 0x2000 - done.Count) {
		budget = 0x2000 - done.Count;
	}
	int total = 0;
	for (;;) {
		int ack = budget != 0 && out.Count != 0 && session.MPlayerCount != 1 ? 1 : 0; // 0xA8B54C
		int count = 0;
		packet[0x00] = static_cast<unsigned char>(EventType::FrameInfo); // 0x1C
		Put32(packet + 0x03, Frame_Ahead(maxAhead));
		packet[0x02] = Player_Index();
		Put32(packet + 0x07, EventClass::CurrentFrameCRC); // 0xAC51FC
		Put16(packet + 0x0B, static_cast<std::uint16_t>(mySent));
		packet[0x0D] = static_cast<unsigned char>(maxAhead);
		int const protocol = session.CommProtocol;
		int offset = protocol != 0 ? 0x0E : 0x6F;
		if (protocol == 0) {
			if (out.Count != 0) {
				for (int taken = 0; taken < budget;) {
					unsigned char * const event = out.List[out.Head];
					int const extra = event[0] == static_cast<unsigned char>(EventType::AddPlayer) ? Get32(event + 0x0B) : 0;
					if (extra + 0x6F + offset > maxlen) {
						break;
					}
					Put32(event + 0x03, static_cast<unsigned>(Unsorted::CurrentFrame + maxAhead));
					event[0x02] = Player_Index();
					event[0x01] &= 0xFE; // IsExecuted
					if (done.Count >= 0x4000) {
						break;
					}
					done.Add(*reinterpret_cast<EventClass const *>(event)); // inlined; the time is now's
					std::memcpy(packet + offset, event, sizeof(EventClass));
					offset += 0x6F;
					if (event[0] == static_cast<unsigned char>(EventType::AddPlayer)) {
						// Modelling: the data is in the memory the event's
						// 32-bit pointer (+0x07) names, which the 64-bit
						// build cannot keep there (no converted code makes
						// an AddPlayer event): its room is counted and left
						// as the buffer held it.
						offset += Get32(event + 0x0B);
					}
					++taken;
					// The count is not 0 here; the head moves on and an empty
					// OutList ends the packet.
					out.Head = (out.Head + 1) & 0x7F;
					if (--out.Count == 0) {
						break;
					}
				}
			}
		} else if (protocol > 0 && protocol <= 2) {
			offset = Build_Send_Packet(buffer, maxlen, maxAhead, offset, budget, &count); // 0x64B660
		} else {
			offset = 0;
		}
		budget -= count;
		total += count;
		if (count != 0) {
			// "Send_Packets - created packet with %d commands on frame %d"
			// to the compiled-out log.
			ack = 1;
		}
		Manager_Send(manager, buffer, offset, ack, -1); // slot 2
		++Game::Network::FrameSyncCount;                // 0xB0487C
		Manager_Service(manager);                       // slot 1
		// Quirk kept: under CommProtocol 0 with DoList holding more than
		// 0x2000 the budget is negative, nothing is taken and the packets
		// go on for ever, as in the executable.
		if (out.Count == 0 || out.Count > start || budget == 0) {
			break;
		}
	}
	// "Send_Packets - added total of %d commands on frame %d" when any.
	return total;
}

// gamemd 0x64B4D0 NetQueue::Run_Cache(unsigned char *, int *, unsigned char *, unsigned char const *, bool) (?)
bool NetQueue::Run_Cache(unsigned char * run, int * offset, unsigned char * first, unsigned char const * rest, bool save)
{
	unsigned const orders = *run;
	if (orders > 1) {
		for (int slot = 0; slot < 8; ++slot) {
			if (orders != static_cast<unsigned>(RunCounts[slot])) { // 0xAFA338
				continue;
			}
			// repe cmpsb: the first Whom, then the others.
			if (std::memcmp(RunCache[slot], first, 5) != 0
				|| std::memcmp(RunCache[slot] + 5, rest, orders * 5 - 5) != 0) {
				continue;
			}
			if (!save) {
				return true;
			}
			*offset += 5 - static_cast<int>(orders) * 5;
			*run = 0;
			first[6] = static_cast<unsigned char>(slot);
			return true;
		}
	}
	if (!save || orders <= 1) {
		return false;
	}
	int chosen = -1;
	int oldest = -1;
	for (int slot = 0; slot < 8; ++slot) {
		if (RunFrames[slot] == 0) { // 0xAFA42C
			chosen = slot;
			break;
		}
		int const age = Unsorted::CurrentFrame - RunFrames[slot];
		if (age > oldest) {
			oldest = age;
			chosen = slot;
		}
	}
	if (chosen == -1) {
		chosen = 0;
	}
	// "Compress: Saving new megamission run of %d in slot %d" to the
	// compiled-out log.
	RunFrames[chosen] = Unsorted::CurrentFrame;
	std::memcpy(RunCache[chosen], first, 5); // 0xAC5230
	std::memcpy(RunCache[chosen] + 5, rest, orders * 5 - 5);
	RunCounts[chosen] = static_cast<int>(orders);
	first[6] = static_cast<unsigned char>(chosen);
	return false;
}

// gamemd 0x64B660 NetQueue::Build_Send_Packet(char *, int, int, int, int, int *) (?)
//
// OutList's events from its head, while fewer than `budget` were taken,
// each written after `offset` as its kind (a byte) and its data
// (EventSizes; ResponseTime's byte from +0x0D; AddPlayer's length and then
// the data its pointer names), once the whole of it fits in `maxlen`
// (signed). Each event first gets the frame `maxAhead` on (Frame_Ahead's
// rounding), the player's house index and its IsExecuted bit cleared, and
// is appended to DoList with the time OutList had for it (unless DoList
// holds 0x4000: then the packet ends). MegaMission orders that follow one
// another with the same mission, target and destination (not compared:
// Follow and the planning flag) make a run: the kind, a count byte, the
// first order's data (23 bytes), then the other orders' Whoms (5 bytes
// each). A run ends at a different order (another MegaMission starts a
// new run), when the packet is full (the order that did not fit left
// out), at the last event to take, or early when it matches a run in the
// cache (Run_Cache, not saving; the next order starts a new run); a run
// that ends is saved (Run_Cache): one the cache holds is sent as its
// first order with a count of 0 and the slot in its spare byte. The
// event taken off OutList; the count taken.
int NetQueue::Build_Send_Packet(char * buffer, int maxlen, int maxAhead, int offset, int budget, int * count)
{
	EventQueue<128> & out = EventClass::OutList;    // 0xA802C8
	EventQueue<0x4000> & done = EventClass::DoList; // 0x8B41F8
	unsigned char * const packet = reinterpret_cast<unsigned char *>(buffer);
	unsigned char const megaMission = static_cast<unsigned char>(EventType::MegaMission);
	unsigned char previous[sizeof(EventClass)] = {}; // the event put in last (zeroed: rep stos)
	int taken = 0;
	unsigned char * runCount = nullptr; // the run's count byte in the packet
	unsigned char run = 0;
	bool continuing = false; // this order is one more Whom of the run
	bool repeat = false;     // the run matched the cache early
	unsigned char * first = nullptr;
	unsigned char * rest = nullptr;
	// "Frame %d: Building Send_Packet" to the compiled-out log (when
	// 0xA8ED74 is set, as for every log line below).
	if (out.Count != 0) {
		while (taken < budget) {
			unsigned char * const event = out.List[out.Head];
			unsigned char const type = event[0];
			int size = EventSizes[type];
			int need = type == static_cast<unsigned char>(EventType::AddPlayer) ? Get32(event + 0x0B) + size + 1 : size + 1;
			if (previous[0] == megaMission) {
				if (type == megaMission) {
					if (!repeat && event[0x0C] == previous[0x0C]                       // Mission
						&& event[0x12] == previous[0x12] && Get32(event + 0x0E) == Get32(previous + 0x0E)  // Target
						&& event[0x17] == previous[0x17] && Get32(event + 0x13) == Get32(previous + 0x13)) { // Destination
						// "adding Whom %x Mission %s Target %x" to the log
						// (the mission's name from 0x5B3950 only for it).
						size = 5;
						++run;
						need = 5;
						continuing = true;
					} else {
						// "New MEGAMISSION run", "Compress: New megamission
						// run - ending run of %d".
						Run_Cache(&run, &offset, first, rest, true);
						++need;
						continuing = false;
						*runCount = run;
						run = 1;
						runCount = packet + offset + 1;
					}
				} else {
					// "Compress: Non megamission event - ending run of %d".
					Run_Cache(&run, &offset, first, rest, true);
					*runCount = run;
					runCount = nullptr;
					continuing = false;
					run = 0;
				}
			} else if (type == megaMission) {
				// "New MEGAMISSION run".
				++need;
				run = 1;
				continuing = false;
				runCount = packet + offset + 1;
			}
			repeat = false;
			if (need + offset > maxlen) {
				if (type == megaMission && continuing) {
					// "Compress: Out of buffer space at run of %d".
					--run;
					Run_Cache(&run, &offset, first, rest, true);
					*runCount = run;
				}
				break;
			}
			Put32(event + 0x03, Frame_Ahead(maxAhead));
			event[0x02] = Player_Index();
			event[0x01] &= 0xFE; // IsExecuted
			if (done.Count >= 0x4000) {
				break;
			}
			// QueueClass::Add inlined, with OutList's time (0xA83A54).
			std::memcpy(done.List[done.Tail], event, sizeof(EventClass));
			done.Timings[done.Tail] = out.Timings[out.Head];
			done.Tail = (done.Tail + 1) & 0x3FFF;
			++done.Count;
			if (type == megaMission) {
				*runCount = run;
				if (continuing) {
					std::memcpy(packet + offset, event + 0x07, size); // the Whom
					offset += size;
					if (out.Count == 1 || taken == budget - 1) {
						// "Compress: Ended megamission run at %d".
						Run_Cache(&run, &offset, first, rest, true);
						*runCount = run;
					} else if (Run_Cache(&run, &offset, first, rest, false)) {
						// "Compress: Found early repeat megamission run at %d".
						repeat = true;
						*runCount = run;
					}
				} else {
					packet[offset] = megaMission;
					first = packet + offset + 2;
					std::memcpy(first, event + 0x07, size);
					rest = first + size;
					offset += size + 2;
				}
			} else if (type == static_cast<unsigned char>(EventType::ResponseTime)) {
				packet[offset] = type;
				std::memcpy(packet + offset + 1, event + 0x0D, size);
				offset += size + 1;
			} else if (type == static_cast<unsigned char>(EventType::AddPlayer)) {
				packet[offset] = type;
				std::memcpy(packet + offset + 1, event + 0x0B, size); // the length
				offset += size + 1;
				// Modelling: the data is in the memory the event's 32-bit
				// pointer (+0x07) names, which the 64-bit build cannot keep
				// there (no converted code makes an AddPlayer event): its
				// room is counted and left as the buffer held it.
				offset += Get32(event + 0x0B);
			} else {
				packet[offset] = type;
				std::memcpy(packet + offset + 1, event + 0x07, size);
				offset += size + 1;
			}
			++taken;
			std::memcpy(previous, event, sizeof(previous));
			if (out.Count == 0) {
				break;
			}
			out.Head = (out.Head + 1) & 0x7F;
			if (--out.Count == 0) {
				break;
			}
		}
	}
	*count = taken;
	return offset;
}

namespace {

// The IM_STILL_HERE packet of the wait (command 0x27, 0x5B bytes, zero
// but for its fields): the first node's name narrowed at +4 (strncpy,
// 0x14), the player's house index at +0x2F and the route server's address
// with this computer's port (RouteServer::OwnPort) at +0x33, sent through
// the global channel (no acknowledgement) to every node but the first
// whose house is not the player's, to its address and port
// (SessionClass::Ports); the channel's route turned off first and the
// game's callback after.
void Send_Still_Here()
{
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	ipx.Global_Route_Off(); // 0x543080
	// "Time to send IM_STILL_HERE packets" to the compiled-out log.
	unsigned char packet[0x5B] = {};
	Put32(packet, 0x27);
	std::strncpy(reinterpret_cast<char *>(packet + 4), WideToCharRing(NodeNameType::Array.Items[0]->Name), 0x14); // 0xA8DA78
	Put32(packet + 0x2F, static_cast<std::uint32_t>(HouseClass::CurrentPlayer->ArrayIndex));
	IPXAddressClass address = RouteServer::Address; // 0xA8DBA4
	address.SetPort(static_cast<unsigned short>(RouteServer::OwnPort)); // 0xA8DBBC; 0x53F200
	static_assert(sizeof(IPXAddressClass) == 12);
	std::memcpy(packet + 0x33, &address, sizeof(address));
	for (int i = 1; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84, read each turn
		NodeNameType const * const node = NodeNameType::Array.Items[i];
		if (node->HouseIndex != HouseClass::CurrentPlayer->ArrayIndex) { // +0x6F
			// SessionClass::Ports holds eight; a ninth node's port is read
			// past the array (see FIX StillHerePortBound in Wait_For_Players).
			unsigned short port = 0;
			if (!Fixes::Enabled || i < 8) {
				port = SessionClass::Instance.Ports[i]; // 0xA8E2B2
			}
			ipx.Send_Global_Message(packet, 0x5B, 0, reinterpret_cast<IPXAddressClass const *>(node->Address), port, 0); // +0x28
		}
	}
	Game::CallBack(); // 0x48D080
}

} // namespace

// gamemd 0x648710 NetQueue::Wait_For_Players(int, ConnManClass *, int, int, int, char *, unsigned short, PlayerTiming *) (?)
//
// Six countdowns on the system clock start: the FrameSync interval, the
// timeout, the abort delay, the progress resend (180), the stall window
// (300) and the round-trip clock (only its StartTime is read). Two more
// the function sets up from the timeout (twice and half of it) are never
// read. Each record's LastTime becomes timeGetTime() (read once), for as
// many records as the manager has connections (slot 4, asked again each
// time round). Then, until an exit:
// - The input is checked. When the interval is up, it starts again and a
//   FrameSync is sent (Send_FrameSync); in an Internet game over the
//   route server, IM_STILL_HERE packets (Send_Still_Here) follow.
// - Between frames, an expired stall window starts again (300). In the
//   first wait, when the resend countdown is up in a modem game or over
//   the route server, the progress goes out again (SessionClass::
//   SetProgress: 200 on a random map, else 100; the route turned off in
//   an Internet game first) and the countdown starts again (180).
// - The manager is served (slot 1).
// - When the timeout is up: the route is turned off in an Internet game.
//   WaitTicks becomes the clock's ticks since the round-trip clock
//   started, and WaitTimings a copy of the records. The first time, the
//   abort box opens (template 0xEA, Abort_Dialog_Proc, not shown yet). The
//   battlefield goes inactive (its TacticalActive kept), AbortDialogResult
//   is -1 and the box's DWL_USER points at it. The box is registered
//   (UI::RegisterWindow), shown and sent 0x4A9 (0, 1); a captured mouse
//   is released, and the mouse shown. An AbortDialogResult of 2 (Abort)
//   ends the wait. When the box is new or the seconds left on the abort
//   countdown (its time left / 60, signed) changed, item 0x650 shows
//   TXT_TIME_ALLOWED with them, and the box is repainted (WM_PAINT posted)
//   on even seconds. For a new box the session's kept packets are freed,
//   the kick votes cleared, and the list (item 0x651) filled. In the first
//   wait it gets TXT_WAITING_FOR_CONNECTIONS; between frames it gets
//   TXT_RECONNECTING_TO with the name of the player heard from least
//   recently (the IPX connection's in a LAN or Internet game, else the
//   second node's), then the help lines of the mode. Then a kept packet,
//   if any, is a kick vote (Vote_Kick: the voter at +0x33, the target at
//   +0x2F) and is freed. A player with as many votes as the nodes less one
//   is kicked (Kick_Player, flag 1); when that player is this computer's,
//   every other player is kicked instead (flag 0). The box counts as up.
// - When the abort countdown is up: in the first wait the wait ends (7);
//   between frames Can_Continue decides (7 when it cannot), and when it
//   can, the sidebar and map are redrawn and the three countdowns start
//   again.
// - Up to 64 packets are read (slot 3). A modem game's are looked at
//   first (Process_Serial). 4 serves the manager, starts the three
//   countdowns again and reads on. 5 counts one more ready player in the
//   first wait and stops the reading. 6 goes on when Can_Continue lets it
//   (redraw, the countdowns again; else 7). Anything else nonzero stops
//   the reading. The packet is taken in (Process_Receive_Packet): 1
//   counts a ready player, 2 and 3 end the wait with it, and the manager
//   is served.
// - The first wait ends well (0) once as many players are ready as there
//   are connections. Between frames it ends well when MPlayerCount is 1,
//   or when no player sent fewer commands than it announced (unknown_08
//   below unknown_04, unsigned) and the frame is less than the least
//   frame heard plus MaxAhead. Otherwise the stalls are counted, once per
//   wait (or every time round while the debug panel is drawn:
//   EnableMPDebug, DrawMPDebugStats, a turn done, and something to show
//   or nothing shown yet). The player behind (the first with the least
//   frame, unless the frame is within MaxAhead of it) gets a
//   FrameSyncStalls, drawn as a yellow mark. A player short of commands
//   (the first) gets a CommandCoundStalls, drawn as a red mark. The quirk
//   is kept: it is counted on the player behind, or on
//   SessionClass::ProcessFrames, the word before MPStats, when none is.
// - The game's callback runs. Between frames, with no special dialog and
//   no box, the map's input is taken (GetInputAndUpdate, KeyboardProcess),
//   the battlefield updated (slot 23) and the map rendered.
// Every exit closes the box when it was up (Close_Abort_Box). In an
// Internet game it turns the route on again, and the exits for a player
// gone or a full queue send NET_PORT_UNREACHABLE (Send_Port_Unreachable).
// Abort ends with 9 when unknown_B04878 is set, else 8. A good end resets
// WOL's ping counts when the box was up and there are connections, and
// clears the debug marks when they were drawn. Named by behavior.
int NetQueue::Wait_For_Players(int first, void * manager, int syncInterval, int timeout, int abortDelay, char * buffer,
	int mySent, PlayerTiming * timings)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	Surface * const primary = DSurface::Primary;     // 0x887308, read once
	bool debugShown = false;                          // esp+0x13
	CDTimerClass syncTimer;                           // esp+0x24
	CDTimerClass timeoutTimer;                        // esp+0x3C
	CDTimerClass abortTimer;                          // esp+0x30
	CDTimerClass roundTrip;                           // esp+0x70, StartTime only
	CDTimerClass progressTimer;                       // esp+0x50
	CDTimerClass stallTimer;                          // esp+0x78
	Start_System_Timer(syncTimer, syncInterval);
	Start_System_Timer(timeoutTimer, timeout);
	Start_System_Timer(abortTimer, abortDelay);
	roundTrip.StartTime = static_cast<int>(SystemTimer::GetTime());
	Start_System_Timer(progressTimer, 180);
	Start_System_Timer(stallTimer, 300);
	int dialogUp = 0; // esp+0x14
	int answered = 0; // esp+0x48
	int frames = 0;   // esp+0x6C
	unsigned const now = Platform_TimeGetTime(); // 0x7E1530
	for (int i = 0; i < Manager_Num_Connections(manager); ++i) {
		timings[i].LastTime = now;
	}
	WWMouseClass * const & mouse = WWMouseClass::Instance; // 0x887640, read at each use
	// FIX NetQueueNoInputManager: the executable checks the input through
	// InputManagerClass::Instance unchecked (a fault without one; the game
	// always has it); this checks nothing without one (Check_Input).
	// FIX NetQueueAbortBoxNoMouse: the executable calls the mouse's slots
	// through WWMouseClass::Instance unchecked when the box opens, on Abort
	// and when the box closes (a fault without one); this skips them.
	// FIX StillHerePortBound: the executable reads a ninth node's port past
	// SessionClass::Ports' eight (the data after it, which C++ cannot
	// reproduce); this sends to port 0 (Send_Still_Here).

	for (;;) {
		Check_Input();
		if (System_Timer_Expired(syncTimer)) {
			Start_System_Timer(syncTimer, syncInterval);
			Send_FrameSync(manager, mySent); // 0x64A000
			if (session.GameMode == 4 && Game::Network::UseRouteServer) { // 0xA8DBA0
				Send_Still_Here();
			}
		}
		if (first == 0 && System_Timer_Expired(stallTimer)) {
			Start_System_Timer(stallTimer, 300);
		}
		if (first != 0 && System_Timer_Expired(progressTimer)
			&& (session.GameMode == 1 || session.GameMode == 2 || Game::Network::UseRouteServer)) {
			// "Resending progress message" to the compiled-out log.
			Route_Off_Online();
			session.SetProgress(ScenarioClass::Instance->IsRandom ? 200 : 100); // 0xA8B230, +0x34BD; 0x69AE90
			Start_System_Timer(progressTimer, 180);
		}
		Manager_Service(manager); // slot 1

		if (System_Timer_Expired(timeoutTimer)) {
			Route_Off_Online();
			bool const showDialog = dialogUp == 0;
			bool const notFirst = first == 0;
			int const count = Manager_Num_Connections(manager);
			WaitTicks = static_cast<int>(SystemTimer::GetTime()) - roundTrip.StartTime; // 0xAFA418
			for (int i = 0; i < count; ++i) {
				if constexpr (Fixes::Enabled) {
					// FIX WaitTimingsBound: the executable copies as many
					// records as there are connections into the seven of
					// WaitTimings, unbounded (past them into the globals
					// after it); this stops at seven.
					if (i >= 7) {
						break;
					}
				}
				WaitTimings[i] = timings[i]; // 0xAFA278
			}
			if (showDialog) {
				TacticalWasActive = Unsorted::TacticalActive; // 0xB04894 from 0xA8E378
				Unsorted::TacticalActive = false;
				AbortDialogResult = -1; // 0xB04468
				AbortDialog = UI::OpenDialog(Game::hInstance, 0xEA, Game::hWnd, &Abort_Dialog_Proc, false); // 0x775700; 0xAC6658
				if (AbortDialog != nullptr) {
					Platform::Set_Window_Long(AbortDialog, 8, reinterpret_cast<std::intptr_t>(&AbortDialogResult)); // 0x7E1470; DWL_USER
					UI::RegisterWindow(AbortDialog, 0xEA); // 0x622820
					Platform::Show_Window(AbortDialog, 1); // 0x7E1498; SW_SHOWNORMAL
					Platform::Send_Message(AbortDialog, 0x4A9, 0, 1); // 0x7E14A4
					// The mouse unchecked (FIX NetQueueAbortBoxNoMouse, as above).
					if ((!Fixes::Enabled || mouse != nullptr)) {
						MouseWasCaptured = mouse->IsCaptured(); // slot 7; 0xB04470
						if (MouseWasCaptured) {
							mouse->ReleaseMouse(); // slot 5
						}
						mouse->ShowCursor(); // slot 4
					}
				}
			}
			if (AbortDialogResult == 2) {
				// Abort: the box closed here, then as at every exit.
				UI::CloseDialog(AbortDialog, 0); // 0x7757E0
				if (MouseWasCaptured && (!Fixes::Enabled || mouse != nullptr)) { // FIX NetQueueAbortBoxNoMouse (as above)
					mouse->CaptureMouse(); // slot 6
				}
				Unsorted::TacticalActive = TacticalWasActive;
				MapClass::Instance.RedrawSidebar(2);
				if (dialogUp != 0) {
					Close_Abort_Box();
				}
				Route_On_Online();
				Send_Port_Unreachable(); // 0x6523A0
				return unknown_B04878 ? 9 : 8; // 0xB04878
			}
			int const seconds = abortTimer.GetSystemTimeLeft() / 60; // 0x4F1B20; signed
			if (showDialog || seconds != SecondsShown) {
				SecondsShown = seconds; // 0xB04898
				WideChar text[512] = {}; // esp+0x168, 0x400 bytes up to the next local
				if (void * const item = Platform::Get_Dialog_Item(AbortDialog, 0x650)) { // 0x7E14A8
					Format(text, 512, StringTable::LoadString("TXT_TIME_ALLOWED", nullptr, QueueSource, 0xF0D), SecondsShown);
					Platform::Send_Message(item, 0x4B2, 0, reinterpret_cast<std::intptr_t>(text));
				}
				if ((SecondsShown & 1) == 0) {
					Platform::Post_Message(AbortDialog, 0xF, 0, 0); // 0x7E14AC; WM_PAINT
				}
				if (showDialog) {
					DynamicVectorClass<GlobalPacketType *> & packets = session.unknown_vector_8F0; // 0xA8BB28
					while (packets.Count != 0) {
						::operator delete(packets.Items[0]); // 0x7C8B3D
						packets.RemoveItem(0); // 0x652560
					}
					for (int & votes : session.unknown_908) { // 0xA8BB40
						votes = 0;
					}
					for (int & voter : session.unknown_928) { // 0xA8BB60
						voter = -1;
					}
					if (void * const list = Platform::Get_Dialog_Item(AbortDialog, 0x651)) {
						if (notFirst) {
							int slot = 0;
							int least = 0x7FFFFFFF;
							for (int i = 0; i < count; ++i) {
								if (timings[i].unknown_00 < least) {
									least = timings[i].unknown_00;
									slot = i;
								}
							}
							if (session.GameMode == 3 || session.GameMode == 4) {
								IPXManagerClass & ipx = IPXManagerClass::Instance;
								Format(text, 512, StringTable::LoadString("TXT_RECONNECTING_TO", nullptr, QueueSource, 0xF44),
									ipx.Connection_Name(ipx.Connection_ID(slot))); // 0x540FA0, 0x540FC0
							} else {
								// The second node's name, read unchecked (with fewer
								// than two nodes, the list's word past its count).
								WideChar const * name = nullptr;
								if constexpr (Fixes::Enabled) {
									// FIX ReconnectSecondNode: the executable reads
									// the second entry of NodeNameType::Array with
									// fewer than two nodes (a stale pointer or
									// garbage C++ cannot reproduce); this names no
									// one (an empty text).
									name = NodeNameType::Array.Count > 1 ? NodeNameType::Array.Items[1]->Name : EmptyText;
								} else {
									name = NodeNameType::Array.Items[1]->Name; // 0xA8DA78 + 4
								}
								Format(text, 512, StringTable::LoadString("TXT_RECONNECTING_TO", nullptr, QueueSource, 0xF4A), name);
							}
							NetShare::List_Add_Text(-1, text, list); // 0x5E2820
							NetShare::List_Add_Text(-1, EmptyText, list);
							if (session.GameMode == 4) {
								Copy_Text(text, 512, StringTable::LoadString("TXT_RECONNECT_HELP3", nullptr, QueueSource, 0xF58));
								Append_Text(text, 512, SpaceText);
								Append_Text(text, 512, StringTable::LoadString("TXT_RECONNECT_HELP3B", nullptr, QueueSource, 0xF5A));
								Append_Text(text, 512, SpaceText);
								Append_Text(text, 512, StringTable::LoadString("TXT_RECONNECT_HELP3C", nullptr, QueueSource, 0xF5C));
								NetShare::List_Add_Text(-1, text, list);
								NetShare::List_Add_Text(-1, EmptyText, list);
							}
							if (session.GameMode == 4 || session.GameMode == 3) {
								Copy_Text(text, 512, StringTable::LoadString("TXT_RECONNECT_HELP2", nullptr, QueueSource, 0xF63));
								Append_Text(text, 512, SpaceText);
								if (session.GameMode == 4) {
									Append_Text(text, 512, StringTable::LoadString("TXT_RECONNECT_HELP2B", nullptr, QueueSource, 0xF67));
								} else if (session.GameMode == 3) {
									Append_Text(text, 512, StringTable::LoadString("TXT_RECONNECT_HELP4", nullptr, QueueSource, 0xF69));
								}
								NetShare::List_Add_Text(-1, text, list);
								NetShare::List_Add_Text(-1, EmptyText, list);
							}
							NetShare::List_Add_Text(-1, EmptyText, list);
							NetShare::List_Add_Text(-1, StringTable::LoadString("TXT_RECONNECT_HELP5", nullptr, QueueSource, 0xF73), list);
							NetShare::List_Add_Text(-1, StringTable::LoadString("TXT_RECONNECT_HELP1", nullptr, QueueSource, 0xF78), list);
							NetShare::List_Add_Text(-1, EmptyText, list);
						} else {
							Format(text, 512, StringTable::LoadString("TXT_WAITING_FOR_CONNECTIONS", nullptr, QueueSource, 0xF7B));
							NetShare::List_Add_Text(-1, text, list);
						}
					}
				}
			}
			DynamicVectorClass<GlobalPacketType *> & packets = session.unknown_vector_8F0;
			if (packets.Count > 0) {
				unsigned char const * const vote = reinterpret_cast<unsigned char const *>(packets.Items[0]);
				Vote_Kick(Get32(vote + 0x33), Get32(vote + 0x2F)); // 0x64AD10
				::operator delete(packets.Items[0]);
				packets.RemoveItem(0);
			}
			for (int i = 0; i < NodeNameType::Array.Count; ++i) { // the count read each turn
				int const house = NodeNameType::Array.Items[i]->HouseIndex; // +0x6F
				// The votes of the node's house, read unchecked (0xA8BB40).
				int votes = 0;
				if constexpr (Fixes::Enabled) {
					// FIX KickVotesHouseBound: the executable reads the
					// votes of a house index outside the eight rows past
					// the array (data C++ cannot reproduce); this counts 0.
					votes = house >= 0 && house < 8 ? session.unknown_908[house] : 0;
				} else {
					votes = session.unknown_908[house];
				}
				if (votes < NodeNameType::Array.Count - 1) {
					continue;
				}
				// "Kicking player %s from the game due to %d votes".
				if (i != 0) {
					Kick_Player(manager, Manager_Connection_Index(manager, house), timings, 1); // slot 6; 0x64B240
					continue;
				}
				// "Outvoted player is me!": the others go instead.
				for (int j = 1; j < NodeNameType::Array.Count; ++j) {
					Kick_Player(manager, Manager_Connection_Index(manager, NodeNameType::Array.Items[j]->HouseIndex), timings, 0);
				}
				break;
			}
			dialogUp = 1;
		}

		if (System_Timer_Expired(abortTimer)) {
			if (first != 0) {
				if (dialogUp != 0) {
					Close_Abort_Box();
				}
				Send_Port_Unreachable();
				Route_On_Online();
				return 7;
			}
			if (!Can_Continue(manager, timings)) { // 0x64B410
				if (dialogUp != 0) {
					Close_Abort_Box();
				}
				Route_On_Online();
				return 7;
			}
			MapClass::Instance.RedrawSidebar(2);
			MapClass::Instance.Render();
			Start_System_Timer(syncTimer, syncInterval);
			Start_System_Timer(timeoutTimer, timeout);
			Start_System_Timer(abortTimer, abortDelay);
		}

		for (int reads = 1;; ++reads) { // esp+0x1C
			int length = 0; // esp+0xAC
			int id = 0;     // esp+0xA8
			if (Manager_Get_Private_Message(manager, buffer, &length, &id) == 0) { // slot 3
				break;
			}
			Check_Input();
			bool take = true;
			bool stop = false;
			if (session.GameMode == 1 || session.GameMode == 2) {
				int const serial = Process_Serial(buffer, first); // 0x64A630
				if (serial == 4) {
					Manager_Service(manager);
					Start_System_Timer(syncTimer, syncInterval);
					Start_System_Timer(timeoutTimer, timeout);
					Start_System_Timer(abortTimer, abortDelay);
					take = false;
				} else if (serial == 5) {
					if (first != 0) {
						++answered;
					}
					stop = true;
				} else if (serial == 6) {
					if (!Can_Continue(manager, timings)) {
						if (dialogUp != 0) {
							Close_Abort_Box();
						}
						Route_On_Online();
						Send_Port_Unreachable();
						return 7;
					}
					MapClass::Instance.RedrawSidebar(2);
					MapClass::Instance.Render();
					Start_System_Timer(syncTimer, syncInterval);
					Start_System_Timer(timeoutTimer, timeout);
					Start_System_Timer(abortTimer, abortDelay);
				} else if (serial != 0) {
					stop = true;
				}
			}
			if (stop) {
				break;
			}
			if (take) {
				int const taken = Process_Receive_Packet(manager, buffer, id, length, timings, &roundTrip); // 0x64A0C0
				if (taken == 1) {
					++answered;
				} else if (taken == 2 || taken == 3) {
					if (dialogUp != 0) {
						Close_Abort_Box();
					}
					Route_On_Online();
					if (taken == 3) {
						Send_Port_Unreachable();
					}
					return taken;
				}
				Manager_Service(manager);
			}
			if (reads >= 64) {
				break;
			}
		}

		bool done = false;
		bool counted = true; // the stalls looked at this time round
		if (dialogUp != 0) {
			Manager_Num_Connections(manager); // asked, the answer unused
		}
		if (first != 0) {
			done = answered >= Manager_Num_Connections(manager);
			counted = false;
		} else {
			int const maxAhead = Game::Network::MaxAhead; // 0xA8B550
			if (session.MPlayerCount == 1) { // 0xA8B54C
				done = true;
			} else {
				int behind = -1;
				int least = Unsorted::CurrentFrame + 1000;
				for (int i = 0; i < Manager_Num_Connections(manager); ++i) {
					if (timings[i].unknown_00 < least) {
						least = timings[i].unknown_00;
						behind = i;
					}
				}
				int shortOne = -1;
				for (int i = 0; i < Manager_Num_Connections(manager); ++i) {
					if (static_cast<unsigned>(timings[i].unknown_08) < static_cast<unsigned>(timings[i].unknown_04)) {
						shortOne = i;
						break;
					}
				}
				if (shortOne == -1 && Unsorted::CurrentFrame < least + maxAhead) {
					done = true;
				} else {
					if (Unsorted::CurrentFrame < least + maxAhead) {
						behind = -1;
					}
					bool const drawing = Unsorted::EnableMPDebug && Unsorted::DrawMPDebugStats; // 0xA8B8B4, 0xA8B8B5
					if (drawing && frames > 0 && !(debugShown && behind == -1 && shortOne == -1)) {
						Unsorted::DrawMPDebugInfo(); // 0x55F1E0
					} else if (debugShown) {
						counted = false;
					}
					if (counted) {
						bool inside = true;
						if constexpr (Fixes::Enabled) {
							// FIX FrameSyncStallBound: the executable counts
							// the stalls of a player behind past MPStats'
							// eight (in the memory after it); this does not
							// count them.
							inside = behind < 8;
						}
						if (behind != -1 && inside) {
							if (Unsorted::EnableMPDebug && Unsorted::DrawMPDebugStats && primary != nullptr) {
								RectangleStruct const mark((behind * 5 + 5) * 20, 400, 35, 3);
								primary->FillRect(mark, Drawing::RGB_To_Int(255, 255, 40)); // slot 5
							}
							++session.MPStats[behind].FrameSyncStalls; // 0xA8B5C8
						}
						if (shortOne != -1) {
							if (Unsorted::EnableMPDebug && Unsorted::DrawMPDebugStats && primary != nullptr) {
								RectangleStruct const mark(shortOne * 100 + 0x8C, 400, 40, 3);
								primary->FillRect(mark, Drawing::RGB_To_Int(255, 40, 40));
							}
							// Quirk kept: indexed by the player behind; with none,
							// the word before MPStats (ProcessFrames).
							if (behind == -1) {
								++session.ProcessFrames; // 0xA8B564
							} else if (inside) { // FIX FrameSyncStallBound (as above)
								++session.MPStats[behind].CommandCoundStalls; // 0xA8B5CC
							}
						}
						debugShown = true;
					}
				}
			}
		}
		if (done) {
			if (dialogUp != 0) {
				Close_Abort_Box();
				if (Manager_Num_Connections(manager) > 0) {
					WOL::PingsAsked = 0;    // 0xB77780
					WOL::PingsAnswered = 0; // 0xB77CE0
				}
			}
			if (debugShown && Unsorted::EnableMPDebug && Unsorted::DrawMPDebugStats && primary != nullptr) {
				RectangleStruct const panel(100, 400, 0x21C, 4);
				primary->FillRect(panel, 0);
			}
			Route_On_Online();
			return 0;
		}

		Game::CallBack(); // 0x48D080
		if (first == 0 && Game::SpecialDialog == 0 && dialogUp == 0) { // 0xA8EDA0
			unsigned key = 0;
			int x = 0;
			int y = 0;
			DisplayClass::Instance.GetInputAndUpdate(key, x, y); // 0x4F4320
			Game::KeyboardProcess(key);                          // 0x55DEE0
			TacticalClass::Instance->Update();                   // slot 23; 0x887324
			MapClass::Instance.Render();
		}
		++frames;
	}
}

// gamemd 0x652110 NetQueue::Update_Player_Frame(PlayerTiming *, int) (?)
void NetQueue::Update_Player_Frame(PlayerTiming * timings, int slot)
{
	if (SessionClass::Instance.GameMode != 4) { // 0xA8B238
		Game::Network::PlayerFrames[slot] = 0; // 0xA8DB7C
		return;
	}
	PlayerTiming const & record = timings[slot];
	unsigned response = 0;
	if (Game::Network::UseRouteServer) { // 0xA8DBA0
		// fild RequestedFPS, fild (unsigned, as 64 bits) FrameSendRate,
		// fdivp, fdivr by -60.0f (0x7F02A4), _ftol. Either at 0 makes an
		// infinite or undefined quotient whose _ftol keeps 0 (the x87's
		// indefinite or -0): 0 here.
		int step = 0;
		int const fps = Game::Network::RequestedFPS;                            // 0xA8B558
		unsigned const rate = static_cast<unsigned>(Game::Network::FrameSendRate); // 0xA8B554
		if (fps != 0 && rate != 0) {
			step = FPU::Ftol(FPU::Chop_Divide(-60.0, FPU::Chop_Divide(static_cast<double>(fps), static_cast<double>(rate))));
		}
		response = (record.Response >> 1) - static_cast<unsigned>(step / 2) + (Game::Network::RouteResponse >> 1); // 0xA8E2D4
	} else {
		response = IPXManagerClass::Instance.Connection_Response(slot) >> 1; // 0x5424A0
	}
	unsigned const frames = FPSCounter::CurrentFrameRate * response / 60; // 0xABCD44
	Game::Network::PlayerFrames[slot] = static_cast<int>(static_cast<unsigned>(Unsorted::CurrentFrame) - frames) - record.unknown_00;
}

// gamemd 0x6523A0 NetQueue::Send_Port_Unreachable() (?)
void NetQueue::Send_Port_Unreachable()
{
	// "Sending NET_PORT_UNREACHABLE packets" to the compiled-out log.
	if (SessionClass::Instance.GameMode != 4) {
		return;
	}
	IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
	ipx.Global_Route_Off();
	int const queued = ipx.Global_Num_Send(); // 0x5422D0
	OwnerTalkClass & talk = OwnerTalkClass::Instance; // 0xB052D0
	for (int i = 0; i < talk.Connections.Count; ++i) { // 0xB052E0, read each turn
		// The packet's 0x2F bytes zeroed; the name strcpy'd into the stack
		// buffer behind (0x1C4 bytes), of which 0x2B go out.
		unsigned char packet[0x1C8] = {};
		Put32(packet, 0x2F);
		std::strncpy(reinterpret_cast<char *>(packet + 4), WideToCharRing(NodeNameType::Array.Items[0]->Name), sizeof(packet) - 5);
		char const * const name = talk.Name_At(i); // 0x6643E0
		if (name != nullptr && Platform_Stricmp(name, WideToCharRing(NodeNameType::Array.Items[0]->Name)) != 0) { // 0x7C8D20
			// "Sending NET_PORT_UNREACHABLE to %s".
			IPXAddressClass const address = *talk.Address_Of(name); // 0x6642A0
			ipx.Send_Global_Message(packet, 0x2F, 1, &address, talk.Port_Of(name), 0); // 0x664390; 0x5410F0
		}
	}
	// Up to 300 ticks for the queue to drain to what it held before.
	int const start = static_cast<int>(SystemTimer::GetTime());
	while (queued < ipx.Global_Num_Send()) {
		int left = 300;
		if (start != -1) {
			int const elapsed = static_cast<int>(SystemTimer::GetTime()) - start;
			if (elapsed > 299) {
				break;
			}
			left = 300 - elapsed;
		}
		if (left == 0) {
			break;
		}
		Game::CallBack();
	}
	if (SessionClass::Instance.GameMode == 4) {
		ipx.Global_Route_On(); // 0x543090
	}
}

// gamemd 0x64BDD0 NetQueue::Unpack_Packet(unsigned char *, int) (?)
//
// The packet is read from its start as compressed events (Build_Send_
// Packet's form). One event is built up (0x6F bytes, zeroed once): its
// frame and house come only from a FrameInfo header (+2, +3; 6 bytes), and
// its data bytes are cleared for each event. A FrameSync takes the bytes
// of the size in hand and one (the first time 14), and the size goes back
// to 13. A MegaMission's count byte (+1) is read first. Each event's kind
// and data follow (EventSizes): ResponseTime's into +0x0D, AddPlayer's
// length into +0x0B and its data behind (not kept, see below), the others
// into +0x07. A MegaMission run (count 2 or more) is saved in run slot
// (the order's spare byte +0x0D, signed) plus eight times the packet's
// house (+2, signed): its first Whom, then each further Whom (5 bytes
// each), every order appended as it is read. A count of 0 replays the
// slot's saved run (EventClass::MegaMissionTargetNum orders; quirk kept:
// a saved run of one adds two orders and passes 6 more bytes). Each event
// is appended to DoList with the time (-1 when it is full); the bytes
// left are counted down and the next event needs its size and one (a
// MegaMission one more) to be left. The number appended.
int NetQueue::Unpack_Packet(unsigned char * packet, int length)
{
	EventQueue<0x4000> & done = EventClass::DoList; // 0x8B41F8
	unsigned char const megaMission = static_cast<unsigned char>(EventType::MegaMission);
	unsigned char event[sizeof(EventClass)] = {}; // esp+0x3C
	int const house = static_cast<signed char>(packet[2]);
	int left = length;   // esp+0x14
	int added = 0;       // esp+0x18
	unsigned char run = 0; // esp+0x13
	int size = 13;
	int position = 0;
	if (static_cast<unsigned>(length) < 14) {
		return 0;
	}
	EventClass const & built = *reinterpret_cast<EventClass const *>(event);
	// FIX UnpackMegaMissionSlotBound: the executable reads and writes the
	// MegaMission run tables at slot * 128 + index unchecked (a slot byte
	// or house index out of range, or a run past 128, reaches the memory
	// around them); this keeps nothing outside them (Run_Target, Run_Count).
	// FIX UnpackEventSizeBound: the executable reads the size of kinds 47
	// and above past the 47-byte EventSizes table; this takes 0 (Event_Size).
	for (;;) {
		unsigned char const type = packet[position];
		if (type == static_cast<unsigned char>(EventType::FrameSync)) {
			left -= size + 1;
			position += size + 1;
			size = 13;
		} else {
			if (type == static_cast<unsigned char>(EventType::FrameInfo)) {
				event[2] = packet[position + 2];
				std::memcpy(event + 3, packet + position + 3, 4);
				position += 6;
				left -= 6;
			} else if (type == megaMission) {
				run = packet[position + 1];
				++position;
				--left;
			}
			std::memset(event + 7, 0, sizeof(event) - 7);
			event[0] = type;
			size = Event_Size(type);
			int advance = size; // esp+0x20
			unsigned char const * const data = packet + position + 1;
			if (type == megaMission) {
				std::memcpy(event + 7, data, size);
				if (run > 1) {
					// "Decoding new MEGAMISSION".
					position += size + 1;
					left -= size + 1;
					advance = 5;
					int const slot = static_cast<signed char>(event[0x0D]) + house * 8;
					if (EventTarget * const target = Run_Target(slot, 0)) {
						target->ID = Get32(event + 7);
						target->RTTI = event[0x0B];
					}
					int index = 1;
					if (unsigned * const runCount = Run_Count(slot)) {
						*runCount = 1;
					}
					unsigned char const * whom = packet + position;
					for (;;) {
						if (done.Count >= 0x4000) {
							return -1;
						}
						done.Add(built);
						++added;
						int const id = Get32(whom);
						unsigned char const rtti = whom[4];
						if (EventTarget * const target = Run_Target(slot, index)) {
							target->ID = id;
							target->RTTI = rtti;
						}
						Put32(event + 7, static_cast<std::uint32_t>(id));
						event[0x0B] = rtti;
						--run;
						++index;
						if (unsigned * const runCount = Run_Count(slot)) {
							*runCount = static_cast<unsigned>(index);
						}
						if (run == 1) {
							// "Got new unit list for player %d with %d units in
							// slot %d".
							advance = 4;
							break;
						}
						whom += 5;
						position += 5;
						left -= 5;
						if (run == 0) {
							break;
						}
					}
				} else if (run == 0) {
					position += size + 1;
					left -= size + 1;
					advance = 5;
					int const slot = static_cast<signed char>(event[0x0D]) + house * 8;
					unsigned * const runCount = Run_Count(slot);
					run = static_cast<unsigned char>(runCount != nullptr ? *runCount : 0);
					EventTarget const * target = Run_Target(slot, 0);
					Put32(event + 7, static_cast<std::uint32_t>(target != nullptr ? target->ID : 0));
					event[0x0B] = target != nullptr ? target->RTTI : 0;
					if (run != 0) {
						for (int index = 1;; ++index) {
							if (done.Count >= 0x4000) {
								return -1;
							}
							done.Add(built);
							++added;
							target = Run_Target(slot, index);
							Put32(event + 7, static_cast<std::uint32_t>(target != nullptr ? target->ID : 0));
							event[0x0B] = target != nullptr ? target->RTTI : 0;
							--run;
							if (run == 1) {
								// "Used old unit list in slot %d - %d bytes saved".
								advance = -1;
								break;
							}
							if (run == 0) {
								break;
							}
						}
					}
				}
			} else if (type == static_cast<unsigned char>(EventType::ResponseTime)) {
				std::memcpy(event + 0x0D, data, size);
			} else if (type == static_cast<unsigned char>(EventType::AddPlayer)) {
				std::memcpy(event + 0x0B, data, size); // the length
				int const extra = Get32(event + 0x0B);
				// Modelling: the data (behind the length) goes into a new
				// block whose 32-bit pointer the event keeps at +0x07; the
				// 64-bit build cannot keep the pointer there and nothing
				// converted reads the data, so the word stays 0 and the
				// bytes are only passed.
				position += extra;
				left -= extra;
			} else {
				std::memcpy(event + 7, data, size);
			}
			// "Empty event being added to queue" when the event has no frame
			// or kind.
			if (done.Count >= 0x4000) {
				// (An AddPlayer event's data block is freed here.)
				return -1;
			}
			done.Add(built);
			++added;
			position += advance + 1;
			left -= advance + 1;
			if (left == 0) {
				return added;
			}
			unsigned char const next = packet[position];
			size = Event_Size(next) + (next == megaMission ? 1 : 0);
		}
		// The executable's test is unsigned: a length that runs past the
		// packet (an AddPlayer length larger than the bytes left) reads on
		// past the packet's end.
		if constexpr (Fixes::Enabled) {
			// FIX UnpackPacketPastEnd: the executable's unsigned count lets
			// a length past the packet's end read on beyond it; this ends
			// the packet there.
			if (left < 0) {
				return added;
			}
		}
		if (static_cast<unsigned>(left) < static_cast<unsigned>(size + 1)) {
			return added;
		}
	}
}

// gamemd 0x64A0C0 NetQueue::Process_Receive_Packet(ConnManClass *, char *, int, int, PlayerTiming *, CDTimerClass *) (?)
//
// The sender's record is that of the connection of `id` (slot 6). Over the
// route server, a MegaFrameInfo or PacketTiming packet carries a count
// (+2, signed) of entries from +7 (13 and 8 bytes each). A MegaFrameInfo
// entry (house +0x0B) gives that player's frame (+0 less the byte +0x0A),
// which is kept when newer (Update_Player_Frame, and its command count
// +8 when larger, unsigned), and, unless bit 0 of +0x0C is set, the round
// trip: the clock's ticks since `roundTrip` started. A PacketTiming entry
// (house +0) gives a response time (+2): the player's own becomes
// Game::Network::RouteResponse, another player's its record's Response and
// ConnectionRouteResponse. When its byte +1 is set and this computer is
// the host, a FallbackHost event for that house (unless it is already the
// fallback, SessionClass::unknown_3094) is queued on OutList. The largest
// other response goes to SessionClass::unknown_308C; 0. Any other packet
// gives the sender's frame (+3 less the byte +0x0D), kept when newer (1
// when the record held -1: the player is ready), and its command count
// (+0x0B, unsigned) when larger. A FrameSync then answers 2 when its key
// (+7) is not SyncKey, else records the round trip. The events of any
// other are appended to DoList: compressed (Unpack_Packet) under
// CommProtocol 1 and 2, else whole (0x6F bytes each, while that much is
// left; FrameSyncs passed over, IsExecuted cleared, an AddPlayer's data
// behind it passed). 3 when DoList was full; else the record's unknown_08
// counts the events (a FrameInfo packet's header not counted, the low word
// added).
int NetQueue::Process_Receive_Packet(void * manager, char * packet, int id, int length, PlayerTiming * timings,
	CDTimerClass const * roundTrip)
{
	SessionClass & session = SessionClass::Instance;
	unsigned char * const data = reinterpret_cast<unsigned char *>(packet);
	int result = 0;
	int const slot = Manager_Connection_Index(manager, id); // slot 6
	unsigned char const megaFrameInfo = static_cast<unsigned char>(EventType::MegaFrameInfo);
	if (Game::Network::UseRouteServer && (data[0] == megaFrameInfo || data[0] == static_cast<unsigned char>(EventType::PacketTiming))) {
		int const count = static_cast<signed char>(data[2]);
		// "Received PACKETTIMING packet" / "Received MEGAFRAMEINFO packet";
		// "MEGAFRAMEINFO is part of a pserver port blitz!" for no entries.
		unsigned largest = 0;
		unsigned char const * info = data + 7;   // 13 bytes an entry
		unsigned char const * timing = data + 7; // 8 bytes an entry
		for (int left = count; left > 0; --left, info += 13, timing += 8) {
			if (data[0] == megaFrameInfo) {
				int const other = Manager_Connection_Index(manager, static_cast<signed char>(info[0x0B]));
				if (other == -1) {
					continue;
				}
				PlayerTiming & record = timings[other];
				int const frame = Get32(info) - info[0x0A];
				if (record.unknown_00 < frame) {
					record.unknown_00 = frame;
					Update_Player_Frame(timings, other); // 0x652110
					// "Got MEGAFRAMEINFO frame update from %s. New frame = %d".
					unsigned const sent = Get16(info + 8);
					if (static_cast<unsigned>(record.unknown_04) < sent) {
						record.unknown_04 = static_cast<int>(sent); // "Command count is %d"
					}
				}
				if ((info[0x0C] & 1) == 0) {
					record.RoundTrip = static_cast<int>(SystemTimer::GetTime()) - roundTrip->StartTime;
				}
			} else {
				int const house = static_cast<signed char>(timing[0]);
				if (house == HouseClass::CurrentPlayer->ArrayIndex) {
					Game::Network::RouteResponse = static_cast<unsigned>(Get32(timing + 2)); // 0xA8E2D4
					// "My router response time = %d ms".
					continue;
				}
				int const other = Manager_Connection_Index(manager, house);
				if (other == -1) {
					continue;
				}
				unsigned const response = static_cast<unsigned>(Get32(timing + 2));
				timings[other].Response = response;
				Game::Network::ConnectionRouteResponse[other] = response; // 0xAC5210
				if (largest <= response) {
					largest = response;
				}
				if (timing[1] != 0 && session.Am_I_Master(nullptr) && house != session.unknown_3094) { // 0x697E70; 0xA8E2CC
					EventClass const fallback(HouseClass::CurrentPlayer->ArrayIndex, EventType::FallbackHost, house); // 0x4C6720
					EventClass::OutList.Add(fallback); // in line; the time timeGetTime()'s
				}
			}
		}
		if (count != 0 && largest != 0) {
			session.unknown_308C = static_cast<int>(largest); // 0xA8E2C4
		}
		return result;
	}
	// A sender with no connection slot (-1) takes record -1, the 0x18
	// bytes before the array, as the executable does.
	PlayerTiming scratch{};
	PlayerTiming * recordAt = &timings[slot];
	if constexpr (Fixes::Enabled) {
		// FIX UnknownSenderRecord: the executable reads and writes record
		// -1 (the 0x18 bytes before the records) and PlayerFrames[-1] for a
		// sender with no connection slot; this uses a scratch record and
		// leaves PlayerFrames alone.
		if (slot < 0) {
			recordAt = &scratch;
		}
	}
	PlayerTiming & record = *recordAt;
	int const frame = Get32(data + 3) - data[0x0D];
	if (record.unknown_00 < frame) {
		if (record.unknown_00 == -1) {
			result = 1; // "Player ready"
		}
		record.unknown_00 = frame;
		if (!Fixes::Enabled || slot >= 0) { // FIX UnknownSenderRecord (as above)
			Update_Player_Frame(timings, slot); // 0x652110
		}
	}
	unsigned const sent = Get16(data + 0x0B);
	if (sent > static_cast<unsigned>(record.unknown_04)) {
		record.unknown_04 = static_cast<int>(sent);
	}
	if (data[0] == static_cast<unsigned char>(EventType::FrameSync)) {
		// "Received FRAMESYNC packet from %s. Frame = %d" in a LAN or
		// Internet game.
		if (static_cast<unsigned>(Get32(data + 7)) != SyncKey) { // 0xA8E7A8
			return 2;
		}
		record.RoundTrip = static_cast<int>(SystemTimer::GetTime()) - roundTrip->StartTime;
		return result;
	}
	int added = 0;
	if (session.CommProtocol != 0) { // 0xA8B24C
		added = Unpack_Packet(data, length); // 0x64BDD0
	} else {
		EventQueue<0x4000> & done = EventClass::DoList;
		int offset = 0;
		// The count is unsigned (jb, 0x64A513): an AddPlayer length larger
		// than the packet wraps it and the loop reads on past the
		// packet's end.
		unsigned left = static_cast<unsigned>(length);
		for (;;) {
			if constexpr (Fixes::Enabled) {
				// FIX WholeEventsPastEnd: the executable's unsigned count
				// lets an AddPlayer length past the packet's end read on
				// beyond it; this ends the packet there.
				if (static_cast<int>(left) < 0) {
					break;
				}
			}
			if (left < 0x6F) {
				break;
			}
			unsigned char * const event = data + offset;
			if (event[0] != static_cast<unsigned char>(EventType::FrameSync)) {
				event[1] &= 0xFE; // IsExecuted
				if (event[0] == static_cast<unsigned char>(EventType::AddPlayer)) {
					int const extra = Get32(event + 0x0B);
					// Modelling: the data goes into a new block (copied,
					// quirk, from the packet's +0x6F whatever the event's
					// place) whose 32-bit pointer the event keeps at +0x07;
					// the 64-bit build cannot keep the pointer there and
					// nothing converted reads the data: the word becomes 0.
					Put32(event + 7, 0);
					offset += extra;
					left -= extra;
				}
				if (done.Count >= 0x4000) {
					added = -1;
					break;
				}
				done.Add(*reinterpret_cast<EventClass const *>(event));
				++added;
			}
			offset += 0x6F;
			left -= 0x6F;
		}
	}
	if (added == -1) {
		// "***** Error DOLIST_FULL! ******".
		return 3;
	}
	if (data[0] == static_cast<unsigned char>(EventType::FrameInfo) && added > 0) {
		--added;
	}
	// "Frame %d, Receive packet uncompressed into %d commmands".
	record.unknown_08 += added & 0xFFFF;
	return result;
}

// gamemd 0x64A630 NetQueue::Process_Serial(char *, int) (?)
int NetQueue::Process_Serial(char * packet, int first)
{
	unsigned char const * const data = reinterpret_cast<unsigned char const *>(packet);
	int const command = Get32(data);
	bool const gone = first != 0 ? command == 0x66 : (command == 0x66 || command == 0x69 || command == 0x6A);
	if (gone) {
		SessionClass::Destroy_Null_Connection(static_cast<signed char>(data[0x1D]), 0); // 0x5F0180
		return 5;
	}
	SessionClass & session = SessionClass::Instance;
	if (command == 0x68) {
		// The chat text is the wide string at +0x19 (not aligned), up to its
		// end however long. Modelling: copied whole to an aligned buffer
		// here (the executable hands the packet's own bytes on).
		std::vector<WideChar> text;
		for (int i = 0;; ++i) {
			WideChar character = 0;
			std::memcpy(&character, data + 0x19 + i * 2, 2);
			text.push_back(character);
			if (character == 0) {
				break;
			}
		}
		WideChar const * const message = text.data();
		int const color = data[0x18];
		WideChar const * const name = CharToWideRing(packet + 4); // 0x735120
		int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
		if (MessageListClass::Instance.ConcatMessage(name, color, message, timeout) == 0) { // 0xA8BC60; 0x5D3FC0
			MessageListClass::Instance.AddMessage(CharToWideRing(packet + 4), color, message, color, 0x4046,
				FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)), false); // 0x5D3BA0
			VocClass::PlayGlobal(RulesClass::Instance->IncomingMessage, 0x2000, 1.0f, nullptr); // +0x6AC; 0x750920
		}
		if (message[0] != 0) { // wcslen 0x7CA405
			if constexpr (Fixes::Enabled) {
				// FIX SerialChatMessageBound: the executable wcscpy's the
				// text into LastMessage's 113 units unbounded (a longer one
				// runs on into the session's fields after it); this cuts it
				// to fit.
				Copy_Text(session.LastMessage, sizeof(session.LastMessage) / sizeof(WideChar), message);
			} else {
				std::memcpy(session.LastMessage, message, text.size() * sizeof(WideChar)); // wcscpy 0x7CA489 to 0xA8D112, unbounded
			}
		}
		MapClass::Instance.RedrawSidebar(2);
		return 4;
	}
	if (command == 0x78) {
		if ((session.LANTaunts && session.GameMode == 3) || (session.WOLTaunts && session.GameMode == 4)) { // 0xA8D110, 0xA8D111
			VoxClass::PlayTaunt(data[0x19]); // 0x752B70; CL only
		}
		return 4;
	}
	if ((command >= 100 && command < 109) || (command >= 110 && command <= 116)) {
		return 4;
	}
	if (session.MPlayerCount == 1 || data[0] == 0 || data[0] >= 0x2F) { // 0xA8B54C
		return 4;
	}
	return static_cast<signed char>(data[2]) == HouseClass::CurrentPlayer->ArrayIndex ? 6 : 0;
}

// gamemd 0x64AD10 NetQueue::Vote_Kick(int, int) (?)
void NetQueue::Vote_Kick(int voter, int target)
{
	SessionClass & session = SessionClass::Instance;
	// The rows are indexed unchecked: a target outside the eight, or more
	// votes than a row holds, reads and writes past the arrays (the
	// session's fields after them).
	if constexpr (Fixes::Enabled) {
		// FIX VoteKickTargetBound: the executable reads and writes the
		// vote rows of a target outside the eight, and a vote past a
		// row's eight, unbounded; this counts none of them.
		if (target < 0 || target >= 8) {
			return;
		}
	}
	int const votes = session.unknown_908[target]; // 0xA8BB40
	for (int i = 0; i < votes; ++i) {
		if constexpr (Fixes::Enabled) {
			if (target * 8 + i >= 64) { // FIX VoteKickTargetBound (as above)
				break;
			}
		}
		if (session.unknown_928[target * 8 + i] == voter) { // 0xA8BB60
			return;
		}
	}
	if (!Fixes::Enabled || votes + target * 8 < 64) { // FIX VoteKickTargetBound (as above)
		session.unknown_928[votes + target * 8] = voter;
	}
	++session.unknown_908[target];
	if (session.GameMode != 3 && session.GameMode != 4) {
		return;
	}
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	WideChar const * name = ipx.Connection_Name(voter); // 0x540FC0
	if (name == nullptr) {
		name = NodeNameType::Array.Items[0]->Name;
	}
	// "Player %s votes to kick player %s from the game".
	WideChar text[256] = {}; // esp+0, 0x200 bytes
	Format(text, 256, StringTable::LoadString("TXT_RECONNECT_KICK_RECEIVED", nullptr, QueueSource, 0xD9D), name,
		ipx.Connection_Name(target));
	void * const list = Platform::Get_Dialog_Item(UI::GetTopDialog(), 0x651); // 0x775B10; 0x7E14A8
	NetShare::List_Add_Text(-1, text, list); // 0x5E2820
	std::intptr_t lines = Platform::Send_Message(list, 0x18B, 0, 0); // LB_GETCOUNT
	if (lines > 50) {
		Platform::Send_Message(list, 0x182, 0, 0); // LB_DELETESTRING
		--lines;
	}
	Platform::Send_Message(list, 0x197, static_cast<std::uintptr_t>(lines - 1), 0); // LB_SETTOPINDEX
}

// gamemd 0x64B240 NetQueue::Kick_Player(ConnManClass *, int, PlayerTiming *, int) (?)
//
// A kick within a minute (time(), seconds) of the last counts as recent;
// the time is noted. The slot's house (slot 5's ID; nothing for -1) loses
// its connection (LostConnection). When it was the last side against this
// computer's (NetShare::Count_Sides 1) in an Internet game whose
// statistics were not sent, the game's end time is registered, the end is
// abnormal, the session saw its completion unless the kick is recent,
// every human house still in the game loses its connection, and the
// statistics go out (Game::SendStatisticsPacket(false)). With more sides
// and not recent, the house resigned (IsResigner). The records, kick
// votes and voters after the slot move down one (up to the manager's
// connections less one, asked each turn) and the connection is destroyed
// (SessionClass::Destroy_Connection with the low byte of `flag`).
void NetQueue::Kick_Player(void * manager, int slot, PlayerTiming * timings, int flag)
{
	SessionClass & session = SessionClass::Instance;
	bool const recent = static_cast<int>(std::time(nullptr)) - LastKickTime < 60; // 0x7CA67F; 0xB0489C
	LastKickTime = static_cast<int>(std::time(nullptr));
	int const id = Manager_Connection_ID(manager, slot); // slot 5
	// "Kicking player %d from the game - Frame is %d".
	if (id == -1) {
		// "Kick_Player Now bailing - bad house".
		return;
	}
	// The house read unchecked (0xA8022C): an ID outside HouseClass::Array
	// reads past it, and the house is written through.
	HouseClass * house = nullptr;
	bool kicked = true;
	if constexpr (Fixes::Enabled) {
		// FIX KickPlayerHouseBound: the executable reads the house of an ID
		// outside HouseClass::Array past the array and writes through it
		// (a fault for a null one); this leaves such a house alone.
		house = id >= 0 && id < HouseClass::ArrayCount ? HouseClass::ArrayItems[id] : nullptr;
		kicked = house != nullptr;
	} else {
		house = HouseClass::ArrayItems[id];
	}
	if (kicked) {
		house->LostConnection = true; // +0x208
		if (NetShare::Count_Sides(house) == 1 && session.GameMode == 4 && !Game::StatisticsSent) { // 0x5E2BE0; 0xA8F900
			Game::RegisterGameEndTime(); // 0x6C8820
			Game::Network::AbnormalEnd = true; // 0xB0BD78
			if (!recent) {
				session.SawCompletion = true; // 0xA8B8C1
			}
			for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
				HouseClass * const other = HouseClass::ArrayItems[i];
				if (other != nullptr && !other->Defeated && other->IsHumanPlayer) { // +0x1F5, +0x1EC
					other->LostConnection = true; // +0x208
				}
			}
			Game::SendStatisticsPacket(false); // 0x6C6F50
		}
		if (NetShare::Count_Sides(house) > 1 && !recent) {
			house->IsResigner = true; // +0x247
		}
	}
	for (int i = slot; i < Manager_Num_Connections(manager) - 1; ++i) {
		if constexpr (Fixes::Enabled) {
			// FIX KickPlayerRowBound: the executable moves the records and
			// vote rows down for as many connections as the manager
			// answers, past the eight rows when it answers more; this
			// stops at the eighth.
			if (i + 1 >= 8) {
				break;
			}
		}
		timings[i] = timings[i + 1];
		session.unknown_908[i] = session.unknown_908[i + 1];
		std::memcpy(&session.unknown_928[i * 8], &session.unknown_928[(i + 1) * 8], 8 * sizeof(int));
	}
	SessionClass::Destroy_Connection(id, flag & 0xFF); // 0x5DA750
}

// gamemd 0x64B410 NetQueue::Can_Continue(ConnManClass *, PlayerTiming *) (?)
bool NetQueue::Can_Continue(void * manager, PlayerTiming * timings)
{
	SessionClass & session = SessionClass::Instance;
	int const mode = session.GameMode;
	if (mode == 1 || mode == 2) {
		if (Manager_Num_Connections(manager) != 0) {
			++session.Suspended; // 0xA8DAB4
			bool const back = NullModemDialogs::Reconnect(); // 0x5F0120
			--session.Suspended;
			if (!back) {
				return false;
			}
		}
		return true;
	}
	if (mode == 3 || mode == 4) {
		int least = 0x7FFFFFFF;
		int slot = 0;
		for (int i = 0; i < Manager_Num_Connections(manager); ++i) {
			if (timings[i].unknown_00 < least) {
				least = timings[i].unknown_00;
				slot = i;
			}
		}
		Kick_Player(manager, slot, timings, 1);
	}
	return true;
}

// (0x64AE50 Abort_Dialog_Proc, with 0x64AAE0 and 0x64A7B0: event/netabortbox.cpp.)

// The session's packet list (SessionClass::unknown_vector_8F0) as the
// executable holds its RemoveItem: byte for byte the template body of
// runtime/vectorclass.h. Wait_For_Players calls it.
// gamemd 0x652560 DynamicVectorClass<GlobalPacketType *>::RemoveItem(int)
template bool DynamicVectorClass<GlobalPacketType *>::RemoveItem(int);

// gamemd 0x646D70 NetQueue::Route_Off_Online() (?)
void NetQueue::Route_Off_Online()
{
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		IPXManagerClass::Instance.Global_Route_Off(); // 0xA8E9C0; 0x543080 (a jump)
	}
}

// gamemd 0x646D00 NetQueue::PlayerTiming::PlayerTiming() (?)
void NetQueue::PlayerTiming::Construct()
{
	unknown_00 = -1;
	unknown_04 = 0;
	unknown_08 = 0;
	RoundTrip = 0;
	Response = 0;
	LastTime = 0;
}

// gamemd 0x646D50 NetQueue::Route_On_Online() (?)
void NetQueue::Route_On_Online()
{
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		IPXManagerClass::Instance.Global_Route_On(); // 0xA8E9C0; 0x543090 (a jump)
	}
}

// gamemd 0x64AE30 NetQueue::Reset_Stalls() (?)
void NetQueue::Reset_Stalls()
{
	unknown_B04884 = 0;
	unknown_B04888 = 0;
	unknown_B0488C = false;
	unknown_B0488D = false;
	unknown_B04878 = false;
}

// gamemd 0x646DF0 NetQueue::Mark_Heard(int) (?)
void NetQueue::Mark_Heard(int slot)
{
	Timings[slot].LastTime = Platform_TimeGetTime(); // 0x7E1530; 0xAFA36C, 0x18 a slot
}

// gamemd 0x64AC90 NetQueue::Keep_Packet(GlobalPacketType const *) (?)
void NetQueue::Keep_Packet(GlobalPacketType const * packet)
{
	GlobalPacketType * const copy = static_cast<GlobalPacketType *>(::operator new(sizeof(GlobalPacketType))); // 0x7C8E17
	std::memcpy(copy, packet, sizeof(GlobalPacketType)); // 0x71 dwords, a word and a byte
	DynamicVectorClass<GlobalPacketType *> & list = SessionClass::Instance.unknown_vector_8F0; // 0xA8BB28
	if (!list.AddItem(copy)) { // in line: Capacity +0x08, IsAllocated +0x0D, Count +0x10, CapacityIncrement +0x14, slot 2
		// The original loses the copy; it is freed here (nothing else
		// can reach it).
		::operator delete(copy);
	}
}
