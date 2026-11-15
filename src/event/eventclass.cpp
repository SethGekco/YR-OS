#include "event/eventclass.h"

#include "game/debugpages.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "ipx/ipxaddressclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/wwmessagebox.h"
#include "target/targetclass.h"
#include "house/houseclass.h"
#include "runtime/pending.h"

// The executable's table at 0x82091C, in EventType order.
char const * const EventClass::EventNames[47] = {
	"EMPTY", "POWERON", "POWEROFF", "ALLY", "MEGAMISSION", "MEGAMISSION_F", "IDLE", "SCATTER",
	"DESTRUCT", "DEPLOY", "DETONATE", "PLACE", "OPTIONS", "GAMESPEED", "PRODUCE", "SUSPEND",
	"ABANDON", "PRIMARY", "SPECIAL_PLACE", "EXIT", "ANIMATION", "REPAIR", "SELL", "SELLCELL",
	"SPECIAL", "FRAMESYNC", "MESSAGE", "RESPONSE_TIME", "FRAMEINFO", "SAVEGAME", "ARCHIVE", "ADDPLAYER",
	"TIMING", "PROCESS_TIME", "PAGEUSER", "REMOVEPLAYER", "LATENCYFUDGE", "MEGAFRAMEINFO", "PACKETTIMING", "ABOUTTOEXIT",
	"FALLBACKHOST", "ADDRESSCHANGE", "PLANCONNECT", "PLANCOMMIT", "PLANNODEDELETE", "ALLCHEER", "ABANDON_ALL",
};

// 0xA802C8 (see the header).
EventQueue<128> EventClass::OutList;

unsigned EventClass::CurrentFrameCRC = 0; // 0xAC51FC
unsigned EventClass::LatestFramesCRC[256] = {}; // 0xB04474

namespace {

// What every constructor does with the house: a valid index is stored (as a
// byte) with the kind; a negative one makes an Empty event for house -1 and
// stores nothing else. Both stamp the current frame. Returns whether the
// event's data is to be filled.
bool Begin(EventClass & event, int houseIndex, EventType type)
{
	// Each constructor first prints "Adding event %s" with the kind's name
	// through the compiled-out log (0x4068E0, a no-op in this build).
	if (houseIndex >= 0) {
		event.HouseIndex = static_cast<char>(houseIndex);
		event.Type = type;
		event.Frame = static_cast<unsigned int>(Unsorted::CurrentFrame);
		return true;
	}
	event.HouseIndex = -1;
	event.Type = EventType::Empty;
	event.Frame = static_cast<unsigned int>(Unsorted::CurrentFrame);
	return false;
}

EventTarget Copy(TargetClass const & target)
{
	return EventTarget{target.m_ID, target.m_RTTI};
}

} // namespace

// gamemd 0x4C66C0 EventClass::EventClass(int, EventType)
EventClass::EventClass(int houseIndex, EventType type)
{
	Begin(*this, houseIndex, type);
}

// gamemd 0x4C65A0 EventClass::EventClass(int, int)
EventClass::EventClass(int houseIndex, int specialFlags)
{
	if (Begin(*this, houseIndex, EventType::Special)) {
		Special.SpecialFlags = specialFlags;
	}
}

// gamemd 0x4C6C50 EventClass::EventClass(int, void*, char)
EventClass::EventClass(int houseIndex, IPXAddressClass const * address, char playerID)
{
	if (Begin(*this, houseIndex, EventType::AddressChange)) {
		// The network number lands in the house index's stack slot, unused;
		// the node in an eight-byte local, of which four are kept.
		unsigned char network[4];
		unsigned char node[8] = {};
		address->Get(network, node); // 0x53EDA0
		std::memcpy(&AddressChange.Address, node, 4); // +0x08
		AddressChange.PlayerID = playerID;            // +0x07
	}
}

// gamemd 0x4C65E0 EventClass::EventClass(int, EventType, int, int)
EventClass::EventClass(int houseIndex, EventType type, int id, int rtti)
{
	if (Begin(*this, houseIndex, type)) {
		Target.Whom.ID = id;
		Target.Whom.RTTI = static_cast<unsigned char>(rtti); // only the low byte is stored
	}
}

// gamemd 0x4C6650 EventClass::EventClass(int, EventType, const CellStruct&)
EventClass::EventClass(int houseIndex, EventType type, CellStruct const & cell)
{
	if (Begin(*this, houseIndex, type)) {
		SellCell.Location = cell;
	}
}

// gamemd 0x4C6720 EventClass::EventClass(int, EventType, int)
EventClass::EventClass(int houseIndex, EventType type, int value)
{
	if (Begin(*this, houseIndex, type)) {
		Ally.HouseID = value; // +0x07
	}
}

// gamemd 0x4C6780 EventClass::EventClass(int, EventType, TargetClass, TargetClass)
EventClass::EventClass(int houseIndex, EventType type, TargetClass const & source, TargetClass const & destination)
{
	if (Begin(*this, houseIndex, type)) {
		Archive.Whom1 = Copy(source);
		Archive.Whom2 = Copy(destination);
	}
}

// gamemd 0x4C6800 EventClass::EventClass(int, int, HouseClass*, const CellStruct&)
EventClass::EventClass(int houseIndex, int animIndex, int animHouseIndex, Point2D const & location)
{
	// Always an Animation event. The last argument is copied as two words
	// (eight bytes), so it is a Point2D here rather than YRpp's CellStruct.
	if (Begin(*this, houseIndex, EventType::Animation)) {
		Animation.AnimID = animIndex;
		Animation.HouseID = animHouseIndex;
		Animation.Location = location;
	}
}

// gamemd 0x4C6860 EventClass::EventClass(int, TargetClass, Mission, TargetClass, TargetClass, TargetClass)
EventClass::EventClass(int houseIndex, TargetClass const & whom, unsigned char mission, TargetClass const & target,
	TargetClass const & destination, TargetClass const & follow)
{
	// No log line for this one.
	if (Begin(*this, houseIndex, EventType::MegaMission)) {
		MegaMission.IsPlanningEvent = false;
		MegaMission.Whom = Copy(whom);
		MegaMission.Mission = mission;
		// The byte between Mission and Target (+0x0D) is not written.
		MegaMission.Target = Copy(target);
		MegaMission.Destination = Copy(destination);
		MegaMission.Follow = Copy(follow);
	}
}

// gamemd 0x4C68E0 EventClass::EventClass(int, TargetClass, Mission, TargetClass, TargetClass, SpeedType, int)
EventClass::EventClass(int houseIndex, TargetClass const & whom, unsigned char mission, TargetClass const & target,
	TargetClass const & destination, int speed, int maxSpeed)
{
	if (Begin(*this, houseIndex, EventType::MegaMissionF)) {
		MegaMissionF.Whom = Copy(whom);
		MegaMissionF.Mission = mission;
		MegaMissionF.Target = Copy(target);
		MegaMissionF.MaxSpeed = maxSpeed;
		MegaMissionF.Destination = Copy(destination);
		MegaMissionF.Speed = speed;
	}
}

// gamemd 0x4C6970 EventClass::EventClass(int, EventType, int, int, BOOL)
EventClass::EventClass(int houseIndex, EventType type, int rttiType, int heapID, int isNaval)
{
	if (Begin(*this, houseIndex, type)) {
		Produce.RTTIType = rttiType;
		Produce.HeapID = heapID;
		Produce.IsNaval = isNaval;
	}
}

// gamemd 0x4C69E0 EventClass::EventClass(int, EventType, int, const int&)
EventClass::EventClass(int houseIndex, EventType type, AbstractType rttiType, CellStruct const & cell)
{
	// YRpp's "Unknown_LongLong": a Place layout whose heap id is -1 (four
	// 0xFF bytes) and whose naval flag is 0, the cell copied as two words.
	if (Begin(*this, houseIndex, type)) {
		Place.RTTIType = static_cast<int>(rttiType);
		Place.HeapID = -1;
		Place.IsNaval = 0;
		Place.Location = cell;
	}
}

// gamemd 0x4C6A60 EventClass::EventClass(int, EventType, int, int, int&)
EventClass::EventClass(int houseIndex, EventType type, AbstractType rttiType, int heapID, CellStruct const & cell)
{
	// YRpp's "Unknown_Tuple": a Place layout with the naval flag 0.
	if (Begin(*this, houseIndex, type)) {
		Place.HeapID = heapID;
		Place.RTTIType = static_cast<int>(rttiType);
		Place.IsNaval = 0;
		Place.Location = cell;
	}
}

// gamemd 0x4C6AE0 EventClass::EventClass(int, EventType, AbstractType, int, int, const CellStruct&)
EventClass::EventClass(int houseIndex, EventType type, AbstractType rttiType, int heapID, int isNaval, CellStruct const & cell)
{
	if (Begin(*this, houseIndex, type)) {
		Place.HeapID = heapID;
		Place.RTTIType = static_cast<int>(rttiType);
		Place.IsNaval = isNaval;
		Place.Location = cell;
	}
}

// gamemd 0x4C6B60 EventClass::EventClass(int, EventType, int, const CellStruct&)
EventClass::EventClass(int houseIndex, EventType type, int id, CellStruct const & cell)
{
	if (Begin(*this, houseIndex, type)) {
		SpecialPlace.ID = id;
		SpecialPlace.Location = cell;
	}
}

// gamemd 0x4C6BE0 EventClass::EventClass(int, EventType, AbstractType, int)
EventClass::EventClass(int houseIndex, EventType type, AbstractType rttiType, int id)
{
	// Two words, the Produce layout without its naval flag.
	if (Begin(*this, houseIndex, type)) {
		Produce.RTTIType = static_cast<int>(rttiType);
		Produce.HeapID = id;
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for EventClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x63EE30 VectorClass<EventClass *>::~VectorClass() (deleting)
// gamemd 0x63EE80 DynamicVectorClass<EventClass *>::~DynamicVectorClass() (deleting)
template VectorClass<EventClass *>::~VectorClass();
// gamemd 0x63E650 VectorClass<EventClass *>::operator==(VectorClass<EventClass *> const &) const
template bool VectorClass<EventClass *>::operator==(VectorClass<EventClass *> const &) const;
// gamemd 0x63E690 VectorClass<EventClass *>::SetCapacity(int, EventClass * *)
template bool VectorClass<EventClass *>::SetCapacity(int, EventClass * *);
// gamemd 0x63E7D0 DynamicVectorClass<EventClass *>::SetCapacity(int, EventClass * *)
template bool DynamicVectorClass<EventClass *>::SetCapacity(int, EventClass * *);
// gamemd 0x63E740 VectorClass<EventClass *>::Clear()
template void VectorClass<EventClass *>::Clear();
// gamemd 0x63DC80 DynamicVectorClass<EventClass *>::Clear()
template void DynamicVectorClass<EventClass *>::Clear();
// gamemd 0x63E770 VectorClass<EventClass *>::FindItemIndex(EventClass * const &) const
template int VectorClass<EventClass *>::FindItemIndex(EventClass * const &) const;
// gamemd 0x63E8D0 DynamicVectorClass<EventClass *>::FindItemIndex(EventClass * const &) const
template int DynamicVectorClass<EventClass *>::FindItemIndex(EventClass * const &) const;
// gamemd 0x63E7B0 VectorClass<EventClass *>::GetItemIndex(EventClass * const *) const
// gamemd 0x63DCB0 VectorClass<EventClass *>::GetItemIndex(EventClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<EventClass *>::GetItemIndex(EventClass * const *) const;
// gamemd 0x63DCD0 VectorClass<EventClass *>::GetItem(int) const
template EventClass * VectorClass<EventClass *>::GetItem(int) const;

// gamemd 0x6521C0 EventClass::QueueStamped(EventClass) (?)
bool EventClass::QueueStamped(EventClass event)
{
	event.Frame = static_cast<unsigned int>(Unsorted::CurrentFrame); // 0xA8ED84
	return OutList.Add(event); // inlined: 0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54
}

// gamemd 0x646E90 EventClass::QueueMegaMission(Mission, TargetClass const &, TargetClass, TargetClass const &) (?)
bool EventClass::QueueMegaMission(Mission mission, TargetClass const & target, TargetClass whom,
	TargetClass const & destination)
{
	// The follow target is built from `whom`'s ID word and a zero kind
	// byte (the executable reuses the register holding the ID): a target
	// of no kind, whatever its ID.
	TargetClass follow(static_cast<AbstractClass *>(nullptr));
	follow.m_ID = whom.m_ID;
	follow.m_RTTI = 0;
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, whom, static_cast<unsigned char>(mission), target,
		destination, follow); // 0xA83D4C, +0x30; 0x4C6860
	return OutList.Add(event); // inlined
}

// Wave 18a (foundation pass): DoList and the frame's event steps.

// 0x8B41F8 (see the header).
EventQueue<0x4000> EventClass::DoList;

// gamemd 0x652540 QueueClass<EventClass, 128>::Next()
template int EventQueue<128>::Next();

// gamemd 0x652230 EventClass::Queue_Front() (?)
void EventClass::Queue_Front()
{
	SessionClass & session = SessionClass::Instance;
	int const frame = Unsorted::CurrentFrame; // 0xA8ED84
	unsigned next = static_cast<unsigned>(frame + 1);
	if (session.CommProtocol == 2) { // 0xA8B24C
		unsigned const rate = static_cast<unsigned>(Game::Network::FrameSendRate); // 0xA8B554
		next = ((rate + static_cast<unsigned>(frame)) / rate) * rate;
	}
	Frame = next; // +0x03

	if (DoList.Count < 0x4000) { // 0x8B41F8
		DoList.Head = DoList.Head == 0 ? 0x3FFF : DoList.Head - 1; // 0x8B41FC
		std::memcpy(DoList.List[DoList.Head], this, sizeof(EventClass)); // 0x8B4204
		DoList.Timings[DoList.Head] = Platform_TimeGetTime(); // 0x7E1530; 0xA70204
		++DoList.Count;
		return;
	}

	int const mode = session.GameMode; // 0xA8B238
	if (mode == 0 || mode == 5) {
		return;
	}
	if (mode == 4) {
		Game::RegisterGameEndTime(); // 0x6C8820
	}
	++session.Suspended; // 0xA8DAB4
	WWMessageBox box(u" "); // the caption at 0x82083C
	WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, "D:\\ra2mdpost\\Queue.CPP", 0x22AE); // 0x734E60
	WideChar const * const full = StringTable::LoadString("TXT_QUEUE_FULL", nullptr, "D:\\ra2mdpost\\Queue.CPP", 0x22AE);
	box.Process(full, ok, nullptr, nullptr, false); // 0x5D3490
	--session.Suspended;
	session.LoadGame = 0; // 0xA8B8B8
	session.SaveGame = 0; // 0xA8B8BC
	Game::IsActive = false; // 0xA8E9A0
	if (Game::Network::DebugView != 0) { // 0xB04874
		DebugPages::Hide(); // 0x5BC400
	}
	if (session.GameMode == 4) {
		Game::Network::AbnormalEnd = true; // 0xB0BD78
		session.SawCompletion = true;      // 0xA8B8C1
		session.OutOfSync = true;          // 0xA8B8C2
		Game::RegisterGameEndTime();       // 0x6C8820
		Game::SendStatisticsPacket(false); // 0x6C6F50
	}
	OwnerDraw::LoadFrame();                 // 0x72DDB0
	ScenarioClass::ToggleDisplayMode(false); // 0x6842F0
}

// gamemd 0x64D990 EventClass::Drop_Done() (?)
void EventClass::Drop_Done()
{
	int const frame = Unsorted::CurrentFrame; // 0xA8ED84
	while (DoList.Count != 0) {
		EventClass const & head = DoList[DoList.Head];
		if ((reinterpret_cast<unsigned char const *>(&head)[1] & 1) == 0 // IsExecuted, bit 0
			&& frame <= static_cast<int>(head.Frame)) {
			break;
		}
		DoList.Head = (DoList.Head + 1) & 0x3FFF;
		--DoList.Count;
	}
}

// gamemd 0x64D9E0 EventClass::Record_Frame() (?)
void EventClass::Record_Frame()
{
	SessionClass & session = SessionClass::Instance;
	int const frame = Unsorted::CurrentFrame; // 0xA8ED84
	if (frame == 0 && session.GameMode != 0) {
		return;
	}
	auto const matches = [](int index, int now) {
		EventClass const & event = DoList[index & 0x3FFF];
		return static_cast<int>(event.Frame) == now
			&& (reinterpret_cast<unsigned char const *>(&event)[1] & 1) == 0; // IsExecuted, bit 0
	};
	int count = 0;
	for (int i = 0; i < DoList.Count; ++i) {
		if (matches(DoList.Head + i, frame)) {
			++count;
		}
	}
	session.RecordFile.CCFileClass::WriteBytes(&count, 4); // 0x473AE0 on 0xA8D58C
	// The count is read anew each round; the original also counts the
	// local down per event written (nothing reads it).
	for (int i = 0; i < DoList.Count; ++i) {
		if (matches(DoList.Head + i, Unsorted::CurrentFrame)) {
			session.RecordFile.CCFileClass::WriteBytes(DoList.List[(DoList.Head + i) & 0x3FFF], sizeof(EventClass));
		}
	}
}

// gamemd 0x647040 EventClass::Queue_Options() (?)
bool EventClass::Queue_Options()
{
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (player->IsWinner || player->IsLoser || player->IsGameOver) { // +0x1F7, +0x1F8, +0x1F6
		return false;
	}
	EventClass const event(player->ArrayIndex, EventType::Options); // +0x30; 0x4C66C0
	return OutList.Add(event); // inlined
}

// gamemd 0x6470F0 EventClass::Queue_PageUser() (?)
bool EventClass::Queue_PageUser()
{
	HouseClass const * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	if (player->IsWinner || player->IsLoser || player->IsGameOver) { // +0x1F7, +0x1F8, +0x1F6
		return false;
	}
	EventClass const event(player->ArrayIndex, EventType::PageUser); // +0x30; 0x4C66C0
	return OutList.Add(event); // inlined: the copy, timeGetTime, Count and Tail
}

// gamemd 0x6471A0 EventClass::Queue_Exit() (?)
bool EventClass::Queue_Exit()
{
	EventType type = EventType::Exit;
	// The kind's byte is set in a stack dword and the whole dword pushed;
	// the constructor reads the byte.
	if (SessionClass::Instance.GameMode == 4 && Game::Network::UseRouteServer // 0xA8B238; 0xA8DBA0
		&& NodeNameType::Array.Count > 2                                      // 0xA8DA84
		&& SessionClass::Instance.Am_I_Master(nullptr)) {                     // 0x697E70
		type = EventType::AboutToExit;
	}
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, type); // 0xA83D4C, +0x30; 0x4C66C0
	return OutList.Add(event); // inlined
}

// EventClass::Execute_DoList (0x64C380): event/eventdolist.cpp.

// pending 0x64DEA0 EventClass::Print_CRCs_Current_Player(EventClass*)
void EventClass::Print_CRCs_Current_Player(EventClass * event)
{
	Pending::Call<void>(0x64DEA0, event);
}

// EventClass::Print_CRCs_All_Players (0x6516F0): event/eventcrcprint.cpp.
