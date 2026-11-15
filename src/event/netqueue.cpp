// The network side of the event queue (event/netqueue.h), wave 19a
// (network pass).

#include "event/netqueue.h"

#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "platform/time.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"

#include <cstdint>
#include <cstring>

NetQueue::PlayerTiming NetQueue::Timings[7] = {};
unsigned short NetQueue::MySent = 0;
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

// The executable's table (read from its data at 0x837340).
NetQueue::WaitTimes const NetQueue::Waits[6] = {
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
// multiple of FrameSendRate (unsigned division; a rate of 0 divides by
// zero in the executable, here it gives 0).
unsigned Frame_Ahead(int ahead)
{
	unsigned const frame = static_cast<unsigned>(Unsorted::CurrentFrame); // 0xA8ED84
	if (SessionClass::Instance.CommProtocol == 2) { // 0xA8B24C
		unsigned const rate = static_cast<unsigned>(Game::Network::FrameSendRate); // 0xA8B554
		if (rate == 0) {
			return 0;
		}
		return ((rate + static_cast<unsigned>(ahead) + frame - 1) / rate) * rate;
	}
	return static_cast<unsigned>(ahead) + frame;
}

unsigned char Player_Index()
{
	return static_cast<unsigned char>(HouseClass::CurrentPlayer->ArrayIndex); // 0xA83D4C, +0x30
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

int NetQueue::Manager_Num_Connections(void * manager)
{
	if (Is_IPX(manager)) {
		return IPXManagerClass::Instance.Num_Connections();
	}
	return NullModemClass::Instance.Num_Connections();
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
						// Deliberate: the data is in the memory the event's
						// 32-bit pointer (+0x07) names, which nothing here
						// has (no converted code makes an AddPlayer event):
						// its room is counted and left as the buffer held it.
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
				// Deliberate: the data is in the memory the event's 32-bit
				// pointer (+0x07) names, which nothing here has (no
				// converted code makes an AddPlayer event): its room is
				// counted and left as the buffer held it.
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

// pending 0x648710 NetQueue::Wait_For_Players(int, ConnManClass *, int, int, int, char *, unsigned short, PlayerTiming *) (?)
int NetQueue::Wait_For_Players(int first, void * manager, int syncInterval, int timeout, int abortDelay, char * buffer,
	int mySent, PlayerTiming * timings)
{
	return Pending::Call<int>(0x648710, first, manager, syncInterval, timeout, abortDelay, buffer, mySent, timings);
}

// gamemd 0x646D70 NetQueue::Route_Off_Online() (?)
void NetQueue::Route_Off_Online()
{
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238
		IPXManagerClass::Instance.Global_Route_Off(); // 0xA8E9C0; 0x543080 (a jump)
	}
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
