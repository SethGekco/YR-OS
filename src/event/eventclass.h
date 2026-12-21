#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "library/library.h"
#include "library/performance.h"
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

// A cell and a point as an event carries them: CellStruct's and Point2D's
// layouts without their constructors, which a union member may not have.
// Each is filled from the full type member by member and read back as one
// the same way, as the executable copies them (two word moves each way
// for a cell: the SellCell constructor 0x4C6650, Execute's Place event).
struct EventCell
{
	short X; // +0x00
	short Y; // +0x02

	EventCell & operator=(CellStruct const & cell)
	{
		X = cell.X;
		Y = cell.Y;
		return *this;
	}
	operator CellStruct() const { return CellStruct(X, Y); }
};

struct EventPoint
{
	int X; // +0x00
	int Y; // +0x04

	EventPoint & operator=(Point2D const & point)
	{
		X = point.X;
		Y = point.Y;
		return *this;
	}
	operator Point2D() const { return Point2D(X, Y); }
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

	// (?) 0x4C6570: a number within the frame: 0 (and the counter set to
	// 1) when Unsorted::CurrentFrame is not SequenceFrame, else the
	// counter, which then counts one more (a byte, wrapping). Nothing
	// writes SequenceFrame, so on any frame but -1 the answer is always 0.
	// Nothing calls it. Named by behavior.
	static unsigned char Next_Sequence();
	// (?) The frame Next_Sequence compares with (0x8209D8, -1 in the
	// executable's data; nothing writes it) and its counter (0x8A39FC).
	// Named by behavior.
	static int SequenceFrame;
	static unsigned char SequenceCounter;

	// YRpp's name (wave 18a): the frames' check values (CurrentFrameCRC) by
	// frame slot, the frame & 0xFF; the playback of a recording
	// (Game::Process_Events) and the network event code keep them.
	static unsigned LatestFramesCRC[256]; // 0xB04474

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

	// (?) The same with a speed (0x646F70; named by a word at 0x843084): a
	// MegaMission_F event (0x4C68E0) of the current player's house for
	// `whom` with `mission`, `target`, `destination`, `speed` and
	// `maxSpeed`, added to OutList (in line: false when it holds 128, else
	// the event in the next slot, its time (timeGetTime) beside it, true).
	// A __fastcall (`mission` in ECX, `target` in EDX, `whom` by value and
	// the rest on the stack). Named by behavior.
	static bool QueueMegaMissionF(Mission mission, TargetClass const & target, TargetClass whom,
		TargetClass const & destination, int speed, int maxSpeed);

	// Wave 18a (foundation pass): the events to execute and the frame's
	// event steps.

	// The events every player's orders end up in, to be executed on their
	// Frame (a QueueClass<EventClass, 0x4000>; the executable's own debug
	// texts call it "DoList"): Count at 0x8B41F8, Head 0x8B41FC, Tail
	// 0x8B4200, the events from 0x8B4204, their times from 0xA70204.
	static EventQueue<0x4000> DoList;

	// (?) This event put in front of DoList (a __thiscall on the event):
	// its Frame becomes the next frame (under CommProtocol 2 the first
	// multiple of Game::Network::FrameSendRate above the current frame
	// instead, unsigned division), then the copy goes
	// before Head with the time (timeGetTime) unless DoList is full. A full
	// list in a network game (GameMode neither 0 nor 5) ends the game: an
	// Internet game notes its end time (Game::RegisterGameEndTime) first,
	// the session counts itself Suspended while the message box
	// TXT_QUEUE_FULL with the button TXT_OK is up (WWMessageBox::Process),
	// then the session's LoadGame and SaveGame words are cleared,
	// Game::IsActive cleared, the debug window hidden when there is one
	// (Game::Network::DebugView: DebugPages::Hide), and an Internet game
	// sets Game::Network::AbnormalEnd, the session's SawCompletion and
	// OutOfSync, notes the end time again and sends the statistics
	// (Game::SendStatisticsPacket(false), a seam); then the dialog frame's art is
	// loaded (OwnerDraw::LoadFrame) and the display mode switched
	// (ScenarioClass::ToggleDisplayMode(false)). A full list in a campaign
	// or skirmish drops the event. Called on the planned events
	// (Planning::Queue_Taken_Packets). Named by behavior.
	void Queue_Front();

	// (?) The report of an event that came too late, to the debug print
	// (0x4068E0, empty in this build): "Packet received too late!", a
	// rule, the event's Type by name (EventNames), its Frame and
	// HouseIndex (signed), then Game::Network::MaxAhead,
	// Unsorted::CurrentFrame and Game::Network::FrameSendRate. Nothing is
	// written. No caller in the executable. Named by behavior.
	void Print_Late() const;

	// (?) The executed (IsExecuted) and the late (Frame below the current
	// frame) events taken off the front of DoList, up to the first that is
	// neither. Named by behavior.
	static void Drop_Done();

	// (?) The frame's events recorded (RecordingFlag 1): unless the frame
	// is 0 in a network game, the count of DoList's events of this frame
	// that are not executed, then each of them (0x6F bytes), written to
	// SessionClass::RecordFile (CCFileClass::WriteBytes; the answers are
	// not looked at). Named by behavior.
	static void Record_Frame();

	// (?) An Options event (EventType 0xC) of the player's house
	// (HouseClass::CurrentPlayer's ArrayIndex) queued on OutList, unless the
	// house has won, lost or is out (IsWinner, IsLoser, IsGameOver);
	// whether it was queued (not when OutList holds 128). A __fastcall
	// without arguments; Game::KeyboardProcess calls it for Escape. Named
	// by behavior.
	static bool Queue_Options();

	// (?) A PageUser event (EventType 0x22) of the player's house queued on
	// OutList, unless the house has won, lost or is out, as Queue_Options
	// does; whether it was queued. A __fastcall without arguments; the
	// keyboard command at 0x537E50 calls it. Named by behavior.
	static bool Queue_PageUser();

	// (?) The player's leaving queued on OutList: an Exit event (EventType
	// 0x13) of the player's house (HouseClass::CurrentPlayer's ArrayIndex;
	// no check of won or lost), or an AboutToExit (0x27) in an Internet game
	// (GameMode 4) through the route server (Game::Network::UseRouteServer)
	// with more than two lobby nodes when this computer is the host
	// (SessionClass::Am_I_Master(nullptr)); whether it was queued (not when
	// OutList holds 128). Game::ShowSpecialDialog calls it (three times).
	// Named by behavior.
	static bool Queue_Exit();

	// YRpp's name (?): the events of DoList due this frame executed (wave
	// 19a); 0 when the game cannot go on (out of sync), else 1. A
	// __fastcall whose ECX and EDX (the callers pass the player count and a
	// house index) the body never reads, then three stack words: the
	// connection manager (Game::Process_Network_Events passes the IPX
	// manager in a LAN or Internet game, the null-modem one otherwise;
	// Process_Events none), a frame countdown before which the FrameInfo
	// events are not compared, and the per-connection records (0x18 bytes
	// each; both at 0xAFA450 and 0xAFA358 from Process_Network_Events, null
	// from Process_Events). The steps, DoList's count read once:
	// - the events due inside the timing window (TimingFrame ..
	//   TimingDeferFrame, exclusive, signed) but FrameInfo move to its end;
	//   the leaving host's Exit events inside the session's window (+0x30A0
	//   .. +0x30A4, the host +0x30A8) to its end, the window closed once
	//   the game is past it;
	// - for each human house (IsHumanPlayer or IsInPlayerControl), its
	//   events due (Frame up to the current frame) and not executed, in
	//   order. A late one (Frame below) in a network game (GameMode neither
	//   0 nor 5), FrameInfo aside, is skipped (the manager's count asked).
	//   Exit: the leaving house (the first with the index) marked
	//   IsGiverUpper; when one side is left (NetShare::Count_Sides without
	//   it) an Internet game whose statistics are not sent notes
	//   SawCompletion and its end time and sends them; one whose player at
	//   this computer quit sends them too; a house with no human left
	//   (NetShare::Count_Human_Players) is out (MarkGameOver). Exit,
	//   Options and PageUser execute for this computer's player only; an
	//   Exit of another player ends its connection (Destroy_Null_Connection
	//   in a modem game; in a LAN or Internet game, when the manager has a
	//   connection for the house's index, the records after it move up and
	//   Destroy_Connection), and while a recording plays back (RecordingFlag
	//   2) the house becomes a computer house ("Computer", TXT_COMPUTER,
	//   the rules' highest IQ, the computer houses allied, one player
	//   fewer). FrameInfo: when the countdown is over, an event of the
	//   current frame whose CRC is not LatestFramesCRC of its frame less its
	//   Delay prints the sync dump (Print_CRCs_All_Players for the 256
	//   slots under Game::EnableMPSyncDebug, else Print_CRCs_Current_Player),
	//   puts up TXT_OUT_OF_SYNC with TXT_STOP while the session counts
	//   itself Suspended and answers 0. MegaMission events go to
	//   MegaMissionList (dropped when full); every other kind executes.
	//   Each event done (and each FrameInfo looked at) is marked executed;
	//   Game::Network::LastEventAge takes the time since the queued event's
	//   own;
	// - after each house's events, MegaMissionList's runs of two or more
	//   orders with the same mission, target and destination are grouped
	//   (Group_MegaMissions), then every order is executed and taken off.
	// Named by YRpp's comment on the CRC printers.
	static int Execute_DoList(int players, int houseIndex, void * connections, void * table1, void * table2);

	// YRpp MegaMissionList (a QueueClass<EventClass, 256>): the MegaMission
	// events of the house being executed, kept by Execute_DoList for the
	// grouping. Count at 0xA83ED0, Head 0xA83ED4, Tail 0xA83ED8, the events
	// from 0xA83EDC, their times from 0xA8ADDC. LIBRARY Performance
	// UnitLimit= (YR OS): 8,192 in YR OS's own build, as many kept as the
	// plugin allows (256 without it, or in a network game).
	static EventQueue<Library::Points ? 0x2000 : 0x100> MegaMissionList;

	// YRpp's names (wave 19a): the receiving side of the MegaMission run
	// cache (NetQueue::Run_Cache is the sending side's), by the sending
	// player's house index times 8 plus the slot: the orders of each run
	// and their Whoms. The counts are 0 when the queue starts over.
	static unsigned MegaMissionTargetNum[8 * 8];          // 0xAC50FC
	static EventTarget MegaMissionTargets[8 * 8][128];    // 0xAFA468

	// (?) The `count` MegaMission orders of MegaMissionList from `start`
	// (counted from its Head) that share a mission, a target and a cell
	// destination (not the zero cell 0xAC6640, not off the map) spread
	// over the cells around that destination: their foot units out of the
	// tunnels, ordered by their distance from the one nearest their
	// average place, which keeps the destination; each other one steps
	// from the destination away from that unit's cell toward its own goal
	// (GetDestination), a cell at a time, at most six, for a cell in the
	// destination's zone not handed out yet (marked 0x8000 meanwhile), at
	// most two levels off and free to enter; units on one cell share one.
	// Their orders' destinations are rewritten. A __fastcall. Named by
	// behavior.
	static void Group_MegaMissions(int start, int count);

	// (?) The first of MegaMissionList's orders from `start` to `start` +
	// `span` (both counted from its Head, the bound signed) given by
	// `whom` (its RTTI compared first, then its ID) sent to `destination`
	// instead (its five bytes copied). Group_MegaMissions does the same in
	// line. A __fastcall (`start` in ECX, `span` in EDX). No caller in the
	// executable. Named by behavior.
	static void Redirect_MegaMission(int start, int span, TargetClass whom, TargetClass const * destination);

	// YRpp's names: the out-of-sync dumps; `event` is the event that showed
	// the difference (null from the playback). __fastcall.
	// The player's SYNC file (not converted; a wave 18a seam).
	static void Print_CRCs_Current_Player(EventClass * event);
	// Frame slot `frameSlot`'s sync log (Game::SyncLog) written to
	// "SYNC<p>_<sss>.TXT" in the working directory ("SYNC%01d_%03d.TXT": the
	// player's house index, the slot), in the runtime's text mode (each
	// line feed written as CR LF); nothing when it cannot be opened. The
	// lines: "RA2 Sync"; the product version (Product_Version_Text) and
	// VersionClass's Version_Name; the build (BuildInfo); the processor
	// (Game::Processor_Name, MMX from Game::IdentifyProcessor, CPU::Vendor);
	// the frame count, the average frame rate (0 before a second was
	// counted), MaxMaxAhead, LatencyFudge, the game speed, FrameSendRate;
	// the record's frame and the slot; this computer's addresses (the
	// network interface's slots 18 and 19, when there is one); per named
	// connection (SessionClass::MPStats) its name, address and statistics;
	// all 256 LatestFramesCRC values (this slot's marked "  *****"); the
	// house lines that have a house; per house the infantry, then units,
	// aircraft and buildings it owns (quirk kept: only the houses before
	// the last line's index); the five display layers' and the logic
	// list's objects with their kinds, types and owners; the record's
	// random number; with an event, its kind, frame, house (in hex, sign
	// extended), and FrameInfo's CRC, command count and delay.
	static void Print_CRCs_All_Players(int frameSlot, EventClass * event);

	// (?) The frames of a timing change (wave 19a): a Timing event that
	// raised MaxAhead or FrameSendRate sets TimingFrame to its Frame and
	// TimingDeferFrame to the first frame the new rates allow (the event's
	// frame and MaxAhead rounded up to a multiple of its FrameSendRate);
	// one that raised neither clears both. Execute_DoList moves the events
	// due between the two to TimingDeferFrame. Named by behavior.
	static int TimingFrame;      // 0xA8B1F8
	static int TimingDeferFrame; // 0xA8B1DC

	// (?) A copy of the scenario's special flags (0xA8E960) that a Special
	// event sets with ScenarioClass::SpecialFlags; the recording code (not
	// converted) writes and reads it. Named by behavior.
	static unsigned SpecialFlags;

	// (?) This event carried out (5,220 bytes; a __fastcall on the event).
	// See the body for each kind; in short: the house is the house of
	// HouseIndex (HouseClass::ArrayItems, read for every kind); the
	// object kinds (PowerOn, PowerOff, MegaMission, Idle, Scatter, Deploy,
	// Detonate, Primary, Repair, Sell, Archive) first let the object's
	// planning tokens go (TechnoClass::ClearPlanningTokens, with the event
	// only for MegaMission) and act only on a live object; the production
	// kinds go to the house's production; Exit asks the game to end
	// (ExitRequested); SaveGame saves "SAVEGAME.NET"; the network kinds
	// (Timing, ProcessTime, ResponseTime, LatencyFudge, RemovePlayer,
	// AboutToExit, FallbackHost, AddressChange) change the session. The
	// kinds 25, 26, 28, 37 and 38 (FrameSync, Message, FrameInfo,
	// MegaFrameInfo, PacketTiming) and any kind beyond 46 do nothing.
	// Execute_DoList calls it for each event due. Named by behavior.
	void Execute();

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
		EventCell Location; // +0x13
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
		EventCell Location;  // +0x0B
	};
	struct ANIMATION
	{
		int AnimID;       // +0x07
		int HouseID;      // +0x0B
		EventPoint Location; // +0x0F
	};
	struct SELLCELL
	{
		EventCell Location; // +0x07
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
	// FrameInfo: the sender's check value of a frame (YRpp's names, wave
	// 18a).
	struct FRAMEINFO
	{
		unsigned CRC;                // +0x07
		unsigned short CommandCount; // +0x0B
		unsigned char Delay;         // +0x0D
	};
	// Archive and PlanConnect: two targets.
	struct ARCHIVE
	{
		EventTarget Whom1; // +0x07
		EventTarget Whom2; // +0x0C
	};
	// The one-word events (YRpp's names; wave 19a): the game speed, the
	// house to remove, the latency fudge, the fallback host.
	struct GAMESPEED
	{
		int GameSpeed; // +0x07
	};
	struct REMOVEPLAYER
	{
		int HouseID; // +0x07
	};
	struct LATENCYFUDGE
	{
		int LatencyFudge; // +0x07
	};
	struct FALLBACKHOST
	{
		int FallbackHost; // +0x07
	};
	// AddPlayer: a pointer of the sending computer's memory (YRpp
	// unknownPointer), 32 bits in the executable.
	struct ADDPLAYER
	{
		int Pointer; // +0x07
	};
	// Timing: the rates the game is to run at (YRpp's names).
	struct TIMING
	{
		unsigned short RequestedFPS; // +0x07
		unsigned short MaxAhead;     // +0x09
		unsigned char FrameSendRate; // +0x0B
	};
	// ProcessTime: a player's time per frame (YRpp's name).
	struct PROCESSTIME
	{
		unsigned short Time; // +0x07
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
		FRAMEINFO FrameInfo;
		GAMESPEED GameSpeed;
		REMOVEPLAYER RemovePlayer;
		LATENCYFUDGE LatencyFudge;
		FALLBACKHOST FallbackHost;
		ADDPLAYER AddPlayer;
		TIMING Timing;
		PROCESSTIME ProcessTime;
	};
};

#pragma pack(pop)

static_assert(sizeof(EventClass) == 111);
static_assert(sizeof(EventTarget) == 5);
static_assert(sizeof(EventCell) == 4 && sizeof(EventPoint) == 8);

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
	// QueueClass::Add. OutList's copy is 0x4F1AA0, called three times by
	// the dialog code at 0x4F13F0 .. 0x4F167A; every other caller has it
	// inlined. The count is compared signed, Count < Size.)
	// gamemd 0x4F1AA0 EventQueue<128>::Add(EventClass const &)
	bool Add(EventClass const & event)
	{
		// LIBRARY Performance UnitLimit= (YR OS): a full OutList in a
		// skirmish or campaign hands its events to DoList first.
		if (Count >= Size && !(Library::Points && Size == 128 && Library::Performance::Out_List_Full(this))) {
			return false;
		}
		std::memcpy(List[Tail], &event, sizeof(EventClass));
		Timings[Tail] = Platform_TimeGetTime();
		Tail = (Tail + 1) & (Size - 1);
		++Count;
		return true;
	}

	// The event at the head taken off (Head moves on, Count less one) when
	// there is one; the count left (YRpp QueueClass::Next). OutList's copy
	// is 0x652540; every other caller has it inlined.
	int Next()
	{
		if (Count != 0) {
			Head = (Head + 1) & (Size - 1);
			--Count;
		}
		return Count;
	}
};
