#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "mission/missioncontrolclass.h"
#include "platform/time.h"

#include <cstring>

class IPXAddressClass;
class TargetClass;
template<int Size>
struct EventQueue;

// The kinds of network/replay events (YRpp EventType); the values index
// EventClass::EventNames.
enum class EventType : unsigned char
{
	Empty = 0x0,
	PowerOn = 0x1,
	PowerOff = 0x2,
	Ally = 0x3,
	MegaMission = 0x4,
	MegaMissionF = 0x5,
	Idle = 0x6,
	Scatter = 0x7,
	Destruct = 0x8,
	Deploy = 0x9,
	Detonate = 0xA,
	Place = 0xB,
	Options = 0xC,
	GameSpeed = 0xD,
	Produce = 0xE,
	Suspend = 0xF,
	Abandon = 0x10,
	Primary = 0x11,
	SpecialPlace = 0x12,
	Exit = 0x13,
	Animation = 0x14,
	Repair = 0x15,
	Sell = 0x16,
	SellCell = 0x17,
	Special = 0x18,
	FrameSync = 0x19,
	Message = 0x1A,
	ResponseTime = 0x1B,
	FrameInfo = 0x1C,
	SaveGame = 0x1D,
	Archive = 0x1E,
	AddPlayer = 0x1F,
	Timing = 0x20,
	ProcessTime = 0x21,
	PageUser = 0x22,
	RemovePlayer = 0x23,
	LatencyFudge = 0x24,
	MegaFrameInfo = 0x25,
	PacketTiming = 0x26,
	AboutToExit = 0x27,
	FallbackHost = 0x28,
	AddressChange = 0x29,
	PlanConnect = 0x2A,
	PlanCommit = 0x2B,
	PlanNodeDelete = 0x2C,
	AllCheer = 0x2D,
	AbandonAll = 0x2E,
	Count = 47,
};

#pragma pack(push, 1)

// The five bytes of a TargetClass as an event carries them (the id and the
// kind, TargetClass.h). TargetClass itself has no default constructor, so
// the union below holds this plain copy of its layout.
struct EventTarget
{
	int ID;             // +0x00
	unsigned char RTTI; // +0x04
};

// One order a player gives, queued and sent to every player so that all
// machines execute it on the same frame (YRpp EventClass.h): 111 bytes, a
// header of seven and a union of 104 for the event's data. The constructors
// are the executable's; each fills one member of the union. A negative
// house index makes an Empty event for house -1 instead (quirk kept: the
// data is then left as the memory held it).
class EventClass
{
public:
	// The event kind names ("EMPTY", "POWERON", ...), the table at
	// 0x82091C the constructors print (through the compiled-out log).
	static char const * const EventNames[47];

	// The events this computer has made and not sent yet (YRpp
	// EventClass::OutList, a QueueClass<EventClass, 128>): Count at
	// 0xA802C8, Head 0xA802CC, Tail 0xA802D0, the events from 0xA802D4,
	// their times from 0xA83A54.
	static EventQueue<128> OutList;

	// YRpp EventClass::CurrentFrameCRC: the checksum of the frame being
	// played, which the sync log (Game::LogFrameCRC) keeps.
	static unsigned CurrentFrameCRC; // 0xAC51FC

	// (?) `event` (taken by value, 0x70 bytes on the stack) with the
	// current frame as its Frame, queued on OutList (QueueClass::Add,
	// inlined); whether it was queued (not when OutList holds 128).
	// Named by behavior. Called by Planning::QueuePlannedEvent (0x637DD0)
	// and the planning code.
	static bool QueueStamped(EventClass event);

	// (?) A MegaMission event of the current player's house
	// (HouseClass::CurrentPlayer's ArrayIndex) for `whom` with `mission`,
	// `target` and `destination`, queued on OutList; whether it was. Its
	// Follow target is `whom`'s ID with the kind 0 (none), as the
	// executable builds it. A __fastcall (mission in ECX, `target` in EDX,
	// `whom` by value and `destination` on the stack). Named by behavior.
	static bool QueueMegaMission(Mission mission, TargetClass const & target, TargetClass whom,
		TargetClass const & destination);

	// Empty, type only.
	EventClass(int houseIndex, EventType type);
	// Special: the scenario flags word.
	EventClass(int houseIndex, int specialFlags);
	// A target: PowerOn, PowerOff, Idle, Scatter, Deploy, Detonate, Primary,
	// Repair, Sell, ... (`rtti` is the kind byte of the TargetClass).
	EventClass(int houseIndex, EventType type, int id, int rtti);
	// SellCell.
	EventClass(int houseIndex, EventType type, CellStruct const & cell);
	// One word: Ally (the house allied with), GameSpeed (the speed),
	// RemovePlayer and FallbackHost (a player's id).
	EventClass(int houseIndex, EventType type, int value);
	// Archive, PlanConnect: two targets.
	EventClass(int houseIndex, EventType type, TargetClass const & source, TargetClass const & destination);
	// Animation. YRpp types the third argument HouseClass *; the executable
	// stores the word as given, and the callers pass a house index.
	EventClass(int houseIndex, int animIndex, int animHouseIndex, Point2D const & location);
	// MegaMission.
	EventClass(int houseIndex, TargetClass const & whom, unsigned char mission, TargetClass const & target,
		TargetClass const & destination, TargetClass const & follow);
	// MegaMission_F.
	EventClass(int houseIndex, TargetClass const & whom, unsigned char mission, TargetClass const & target,
		TargetClass const & destination, int speed, int maxSpeed);
	// Produce, Suspend, Abandon: a type, its heap index and the naval flag.
	EventClass(int houseIndex, EventType type, int rttiType, int heapID, int isNaval);
	// Place with no heap id (YRpp: Unknown_LongLong): heap id -1, not naval.
	EventClass(int houseIndex, EventType type, AbstractType rttiType, CellStruct const & cell);
	// Place without the naval flag (YRpp: Unknown_Tuple).
	EventClass(int houseIndex, EventType type, AbstractType rttiType, int heapID, CellStruct const & cell);
	// Place.
	EventClass(int houseIndex, EventType type, AbstractType rttiType, int heapID, int isNaval, CellStruct const & cell);
	// SpecialPlace: a superweapon index and where.
	EventClass(int houseIndex, EventType type, int id, CellStruct const & cell);
	// A type and an id, no naval flag (YRpp: "Specific?").
	EventClass(int houseIndex, EventType type, AbstractType rttiType, int id);
	// AddressChange: a player's new address. YRpp types `address` void *
	// (an IP address class); it is the IPXAddressClass whose network number
	// and node are read (IPXAddressClass::Get), and the first four bytes
	// of the node (the IP address over UDP) are kept.
	EventClass(int houseIndex, IPXAddressClass const * address, char playerID);

	EventType Type = EventType::Empty; // +0x00
	bool IsExecuted = false;           // +0x01  no constructor sets it
	char HouseIndex = -1;              // +0x02  -1 for no valid house
	unsigned int Frame = 0;            // +0x03  the frame to execute on

	// The layouts of the union below (YRpp names each after its event; an
	// anonymous union cannot define them itself).
	// PowerOn, PowerOff, Idle, Scatter, Deploy, Detonate, Primary, Repair
	// and Sell all carry one target.
	struct TARGET
	{
		EventTarget Whom; // +0x07
	};
	struct ALLY
	{
		int HouseID; // +0x07
	};
	struct MEGAMISSION
	{
		EventTarget Whom;        // +0x07
		unsigned char Mission;   // +0x0C
		char _gap_;              // +0x0D
		EventTarget Target;      // +0x0E
		EventTarget Destination; // +0x13
		EventTarget Follow;      // +0x18
		bool IsPlanningEvent;    // +0x1D
	};
	struct MEGAMISSION_F
	{
		EventTarget Whom;        // +0x07
		unsigned char Mission;   // +0x0C
		EventTarget Target;      // +0x0D
		EventTarget Destination; // +0x12
		int Speed;               // +0x17
		int MaxSpeed;            // +0x1B
	};
	struct PLACE
	{
		int RTTIType;        // +0x07
		int HeapID;          // +0x0B
		int IsNaval;         // +0x0F
		CellStruct Location; // +0x13
	};
	// Produce, Suspend and Abandon share this layout.
	struct PRODUCE
	{
		int RTTIType; // +0x07
		int HeapID;   // +0x0B
		int IsNaval;  // +0x0F
	};
	struct SPECIAL_PLACE
	{
		int ID;              // +0x07
		CellStruct Location; // +0x0B
	};
	struct ANIMATION
	{
		int AnimID;       // +0x07
		int HouseID;      // +0x0B
		Point2D Location; // +0x0F
	};
	struct SELLCELL
	{
		CellStruct Location; // +0x07
	};
	struct SPECIAL
	{
		int SpecialFlags; // +0x07  YRpp: ScenarioFlags
	};
	struct ADDRESSCHANGE
	{
		char PlayerID;        // +0x07
		unsigned int Address; // +0x08  the node's first four bytes
	};
	// Archive and PlanConnect: two targets.
	struct ARCHIVE
	{
		EventTarget Whom1; // +0x07
		EventTarget Whom2; // +0x0C
	};

	union
	{
		char DataBuffer[104];
		TARGET Target;
		ALLY Ally;
		MEGAMISSION MegaMission;
		MEGAMISSION_F MegaMissionF;
		PLACE Place;
		PRODUCE Produce;
		SPECIAL_PLACE SpecialPlace;
		ANIMATION Animation;
		SELLCELL SellCell;
		SPECIAL Special;
		ARCHIVE Archive;
		ADDRESSCHANGE AddressChange;
	};
};

#pragma pack(pop)

static_assert(sizeof(EventClass) == 111);
static_assert(sizeof(EventTarget) == 5);

// A ring of `Size` events with the time each was queued (YRpp
// QueueClass<EventClass, Size>; Size is a power of two). The events are kept
// as their bytes, as the executable copies them (rep movs).
template<int Size>
struct EventQueue
{
	int Count = 0;                                // +0x00
	int Head = 0;                                 // +0x04  the oldest event
	int Tail = 0;                                 // +0x08  where the next one goes
	unsigned char List[Size][sizeof(EventClass)]; // +0x0C
	unsigned Timings[Size];                       // +0x0C + Size * 0x6F  timeGetTime() when queued

	// The event at `index` of the ring.
	EventClass const & operator[](int index) const { return *reinterpret_cast<EventClass const *>(List[index]); }

	// Queues a copy of `event` at the tail with the time, unless the queue
	// holds Size events already; whether it was queued. (YRpp
	// QueueClass::Add; every caller has it inlined.)
	bool Add(EventClass const & event)
	{
		if (Count >= Size) {
			return false;
		}
		std::memcpy(List[Tail], &event, sizeof(EventClass));
		Timings[Tail] = Platform_TimeGetTime();
		Tail = (Tail + 1) & (Size - 1);
		++Count;
		return true;
	}
};
