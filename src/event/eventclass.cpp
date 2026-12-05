#include "event/eventclass.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildinglight/buildinglightclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "empulse/empulseclass.h"
#include "factory/factoryclass.h"
#include "game/buildinfo.h"
#include "game/debugpages.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/versionclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ipx/ipxaddressclass.h"
#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "lighting/lightsourceclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "platform/cpu.h"
#include "runtime/comerror.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "smudge/smudgetypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "trigger/tactionclass.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "tube/tubeclass.h"
#include "types/tiberiumclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmessagebox.h"
#include "target/targetclass.h"
#include "house/houseclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "winsock/winsockinterfaceclass.h"
#include "runtime/pending.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>

// The executable's table at 0x82091C, in EventType order.
char const * const EventClass::EventNames[47] = {
	"EMPTY", "POWERON", "POWEROFF", "ALLY", "MEGAMISSION", "MEGAMISSION_F", "IDLE", "SCATTER",
	"DESTRUCT", "DEPLOY", "DETONATE", "PLACE", "OPTIONS", "GAMESPEED", "PRODUCE", "SUSPEND",
	"ABANDON", "PRIMARY", "SPECIAL_PLACE", "EXIT", "ANIMATION", "REPAIR", "SELL", "SELLCELL",
	"SPECIAL", "FRAMESYNC", "MESSAGE", "RESPONSE_TIME", "FRAMEINFO", "SAVEGAME", "ARCHIVE", "ADDPLAYER",
	"TIMING", "PROCESS_TIME", "PAGEUSER", "REMOVEPLAYER", "LATENCYFUDGE", "MEGAFRAMEINFO", "PACKETTIMING", "ABOUTTOEXIT",
	"FALLBACKHOST", "ADDRESSCHANGE", "PLANCONNECT", "PLANCOMMIT", "PLANNODEDELETE", "ALLCHEER", "ABANDON_ALL",
};

// 0xA802C8 (see the header). The initializer zeroes Count, Head, Tail and
// each event's first byte; the rest is zero storage as well.
// gamemd 0x4E7EA0 EventClass::OutList initializer (?)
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

// gamemd 0x646F70 EventClass::QueueMegaMissionF(Mission, TargetClass const &, TargetClass, TargetClass const &, SpeedType, int) (?)
bool EventClass::QueueMegaMissionF(Mission mission, TargetClass const & target, TargetClass whom,
	TargetClass const & destination, int speed, int maxSpeed)
{
	EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, whom, static_cast<unsigned char>(mission), target,
		destination, speed, maxSpeed); // 0xA83D4C, +0x30; 0x4C68E0
	return OutList.Add(event); // inlined: 0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54
}

// Wave 18a (foundation pass): DoList and the frame's event steps.

// 0x8B41F8 (see the header); its initializer as OutList's.
// gamemd 0x4E7ED0 EventClass::DoList initializer (?)
EventQueue<0x4000> EventClass::DoList;

// gamemd 0x652540 QueueClass<EventClass, 128>::Next()
template int EventQueue<128>::Next();

// gamemd 0x652070 EventClass::Print_Late() const (?)
// (?) no caller in the executable.
void EventClass::Print_Late() const
{
	// Eight lines through the compiled-out log (0x4068E0, a no-op in this
	// build), so nothing is done: "Packet received too late!\n" (0x837F24),
	// "--------- Event data: -------------------\n" (0x837EF8), "Type:
	// %s\n" with EventNames[Type] (0x82091C, read for any Type, past the
	// table from 47 on), "Frame:      %d\n" with Frame, "ID:         %d\n"
	// with HouseIndex (signed), "MaxAhead=%d\n" (0xA8B550), "Frame=%d\n"
	// (0xA8ED84) and "FrameSendRate=%d\n" (0xA8B554).
}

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

namespace {

// The sync file of Print_CRCs_Current_Player. The executable opens it in
// the C runtime's text mode ("wt", 0x81D988), which writes each line feed
// as a carriage return and a line feed (the build line's own "\r\n"
// becomes "\r\r\n"). Here the file is opened in binary and that
// translation done on the way out, so its bytes are the executable's (as
// Print_CRCs_All_Players does, event/eventcrcprint.cpp).
class PlayerSyncFile
{
public:
	explicit PlayerSyncFile(std::FILE * file) : File(file) {}

	// fprintf (0x7CA7D8).
	__attribute__((format(printf, 2, 3))) void Print(char const * format, ...)
	{
		va_list args;
		va_start(args, format);
		va_list again;
		va_copy(again, args);
		int const length = std::vsnprintf(nullptr, 0, format, args);
		va_end(args);
		if (length > 0) {
			std::string text(static_cast<std::size_t>(length) + 1, '\0');
			std::vsnprintf(text.data(), text.size(), format, again);
			text.resize(static_cast<std::size_t>(length));
			std::string bytes;
			bytes.reserve(text.size() * 2);
			for (char const c : text) {
				if (c == '\n') {
					bytes += '\r';
				}
				bytes += c;
			}
			std::fwrite(bytes.data(), 1, bytes.size(), File);
		}
		va_end(again);
	}

private:
	std::FILE * File;
};

// A facing as the dump prints and hashes it: Current()'s value (0x4C93D0)
// to eight bits, rounded: ((raw >> 7) + 1) >> 1, the low byte.
int Facing_Byte(FacingClass const & facing)
{
	DirStruct const direction = facing.Current();
	return static_cast<int>((((static_cast<unsigned>(direction.Raw) >> 7) + 1) >> 1) & 0xFF);
}

// A position in tenths of a lepton: X / 10 + (Y / 10 << 16), the divisions
// toward zero (imul 0x66666667).
unsigned Tenths(CoordStruct const & where)
{
	return static_cast<unsigned>(where.X / 10) + (static_cast<unsigned>(where.Y / 10) << 16);
}

// The running value of the dump (EventClass::CurrentFrameCRC, 0xAC51FC):
// rotated left by one, then `value` added.
void Mix(unsigned value)
{
	unsigned const crc = EventClass::CurrentFrameCRC;
	EventClass::CurrentFrameCRC = ((crc << 1) | (crc >> 31)) + value;
}

// A techno's target or navigation target as the dump names it: the kind's
// name (0x40DCB0 on slot 11) and the X and Y of its coordinates (slot 18,
// asked twice); "None" (0x8373A4) and zeros without one.
struct Aim
{
	char const * Name = "None";
	int X = 0;
	int Y = 0;
};

Aim Aim_Of(AbstractClass const * target)
{
	Aim aim;
	if (target != nullptr) {
		CoordStruct coords;
		aim.X = target->GetCoords(&coords)->X;
		aim.Y = target->GetCoords(&coords)->Y;
		aim.Name = AbstractClass::GetRTTIName(target->WhatAmI());
	}
	return aim;
}

// An animation whose id (the IRTTITypeInfo's Fetch_ID, slot 4 of the
// interface at +0x4) is -2 is left out of the layers, the logic list and
// the animation table.
bool Is_Left_Out(AbstractClass const * object)
{
	return object->WhatAmI() == AbstractType::Anim && object->Fetch_ID() == -2;
}

// "Object %d: %x " and the running value for one object of a layer or of
// the logic list: its Location (+0x9C) in tenths, plus its kind.
void Print_Object_Head(PlayerSyncFile & out, int index, ObjectClass const * object)
{
	Mix(Tenths(object->Location) + static_cast<unsigned>(object->WhatAmI()));
	out.Print("Object %d: %x ", index, Tenths(object->Location)); // 0x838AC4
}

// One CRC table: the heading, then each object's ComputeCRC (slot 13) into
// one engine that runs on through the table, printed by index. The
// executable passes the 12-byte engine to fprintf by value, so "%08x"
// reads its first word, the CRC field as it stands (not the value
// operator() would answer with bytes staged). The engine is made zeroed
// for the table (operator new of 12 bytes) and deleted after it.
template<typename T>
void Print_Table(PlayerSyncFile & out, char const * heading, T * const * items, int count, bool skipLeftOut = false)
{
	out.Print("%s", heading);
	out.Print("Index     CRC\n");                                      // 0x838828
	out.Print("~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~\n");     // 0x8387F8
	CRCEngine engine;
	for (int i = 0; i < count; ++i) {
		AbstractClass const * const object = items[i];
		if (skipLeftOut && Is_Left_Out(object)) {
			continue;
		}
		object->ComputeCRC(engine);
		unsigned crc;
		static_assert(sizeof(CRCEngine) == 12 && std::is_trivially_copyable_v<CRCEngine>);
		std::memcpy(&crc, &engine, sizeof(crc));
		out.Print("%05d      %08x\n", i, crc); // 0x8387E8
	}
}

template<typename T>
void Print_Table(PlayerSyncFile & out, char const * heading, DynamicVectorClass<T *> const & array, bool skipLeftOut = false)
{
	Print_Table(out, heading, array.Items, array.Count, skipLeftOut);
}

} // namespace

// gamemd 0x64DEA0 EventClass::Print_CRCs_Current_Player(EventClass*)
void EventClass::Print_CRCs_Current_Player(EventClass * event)
{
	char filename[0x200];
	std::sprintf(filename, "SYNC%01d.TXT", HouseClass::CurrentPlayer->ArrayIndex); // 0x7C8EF4; 0x838EB0; 0xA83D4C, +0x30
	// Debug::Log "Writing sync data to file %s\n" (0x838E90): compiled out.
	DebugPage * const page = DebugPages::Page(4); // 0x5BC450
	// The page is cleared and its cursor set unchecked (0x5BC180 makes
	// the pages at start-up in the executable).
	bool clear = true;
	if constexpr (Fixes::Enabled) {
		// FIX SyncPageMissing: the executable clears the debug page and sets
		// its cursor through the table's entry unchecked (a fault when the
		// pages were not made); this leaves a missing page alone.
		clear = page != nullptr;
	}
	if (clear) {
		page->Clear();          // 0x5BCC90
		page->Set_Cursor(0, 0); // 0x5BCC40
	}
	std::FILE * const file = std::fopen(filename, "wb"); // 0x7CA845, "wt": see PlayerSyncFile
	if (file == nullptr) {
		// GetLastError (0x7E1200) for Debug::Log's "Error - failed to open
		// sync file for writing. Error code %d - %s\n" (0x838E4C):
		// compiled out.
		return;
	}
	PlayerSyncFile out(file);
	out.Print("RA2 Sync\n");                                                     // 0x838E40
	out.Print("\nVersion %s\n", Product_Version_Text());                         // 0x838E30; 0x74FDC0
	out.Print("Internal Version %s\n", VersionClass::Instance.Version_Name());   // 0x838E18; 0xA8ECE0
	char date[0x80];
	date[0] = '\0';
	BuildInfo::Date(date, 0x80); // left empty when the time cannot be converted
	// Not cleared, as in the executable: a builder text of 32 characters
	// (strncpy leaves it unterminated) runs on into the stack's bytes.
	char builder[0x80];
	if constexpr (Fixes::Enabled) {
		// FIX SyncBuilderUnterminated: the executable's buffer is not
		// cleared, so a builder text of 32 characters reads on into stack
		// garbage C++ cannot reproduce; this zeroes it first.
		std::memset(builder, 0, sizeof(builder));
	}
	char number[0x80];
	char const * const by = BuildInfo::Builder_Name(builder, 0x80);
	char const * const build = BuildInfo::Number_Text(number, 0x80);
	out.Print("Release Build: %s by %s - %s\r\n", build, by, date); // 0x821F0C
	int family = 5; // overwritten
	bool hasMMX = false;
	Game::IdentifyProcessor(&family, &hasMMX, nullptr, 0); // 0x4E6150
	char const * const mmx = hasMMX ? "Yes" : "No";         // 0x821F08, 0x821F04
	out.Print("CPU %s, MMX %s, Vendor: %s\r\n", Game::Processor_Name(), mmx, CPU::Vendor); // 0x821EE4; 0x4E62B0; 0x84E865
	out.Print("Frames: %d\n", Unsorted::CurrentFrame); // 0x81D970; 0xA8ED84
	unsigned const seconds = FPSCounter::TotalTimeElapsed; // 0xABCD4C
	out.Print("Average FPS: %d\n", static_cast<int>(seconds == 0 ? 0 : FPSCounter::TotalFramesElapsed / seconds)); // 0xABCD48
	out.Print("Max MaxAhead: %d\n", SessionClass::Instance.MaxMaxAhead);         // 0x81D948; 0xA8B568
	out.Print("Latency setting: %d\n", Game::Network::LatencyFudge);            // 0x81D930; 0xA8DB9C
	out.Print("Game speed setting: %d\n", GameOptionsClass::Instance.GameSpeed); // 0x81D918; 0xA8EB60
	out.Print("FrameSendRate: %d\n", Game::Network::FrameSendRate);             // 0x838E04; 0xA8B554

	// This computer's addresses (the count asked again each round).
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		for (int i = 0; i < WinsockInterfaceClass::Instance->Slot_18(); ++i) { // slot 18 (+0x48)
			unsigned char const * const address = WinsockInterfaceClass::Instance->Slot_19(i); // slot 19 (+0x4C)
			if (address != nullptr) {
				out.Print("Local address: %d.%d.%d.%d\n", address[0], address[1], address[2], address[3]); // 0x81D8FC
			}
		}
	}

	// The connections' statistics, those with a name.
	for (SessionClass::MPStatsType const & stats : SessionClass::Instance.MPStats) { // 0xA8B574, 0x68 each
		if (stats.Name[0] == '\0') {
			continue;
		}
		unsigned char network[4];
		unsigned char node[6];
		stats.Address.Get(network, node); // 0x53EDA0; +0x5C
		// The name printed as it is: a name filling its field reads on into
		// the address without a terminator.
		if constexpr (Fixes::Enabled) {
			// FIX SyncStatsNameUnterminated: the executable prints a name
			// that fills its 64 bytes on into the fields after it; this
			// cuts it at the field.
			out.Print("\nName: %s\n", std::string(stats.Name, strnlen(stats.Name, sizeof(stats.Name))).c_str());
		} else {
			out.Print("\nName: %s\n", stats.Name); // 0x81D8F0
		}
		out.Print("Address: %d.%d.%d.%d\n", node[0], node[1], node[2], node[3]);  // 0x838DEC
		out.Print("Max avg round trip: %d\n", stats.MaxAvgRoundTrip);    // 0x81D8C8; +0x50
		out.Print("Max round trip: %d\n", stats.MaxRoundTrip);           // 0x81D8B4; +0x40
		out.Print("Resends: %d\n", stats.Resends);                       // 0x81D8A4; +0x44
		out.Print("Frame sync stalls: %d\n", stats.FrameSyncStalls);     // 0x81D88C; +0x54
		out.Print("Command cound stalls: %d\n", stats.CommandCoundStalls); // 0x81D870; +0x58
		out.Print("Lost: %d\n", stats.Lost);                             // 0x81D864; +0x48
		out.Print("Percent lost: %d\n", stats.PercentLost);              // 0x81D850; +0x4C
	}

	// Every frame slot's check value.
	for (int i = 0; i < 256; ++i) {
		out.Print("CRC[%d]=%x\n", i, EventClass::LatestFramesCRC[i]); // 0x838DE0; 0xB04474
	}

	// The players. The running value is cleared for each and printed on
	// the debug page as it is (0).
	out.Print("\n---Player Details---\n"); // 0x838DC8
	for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
		EventClass::CurrentFrameCRC = 0;
		HouseClass const * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		out.Print("%s: IsHuman:%d  Color:%s  ID:%d  HouseType:%s  Edge:%d  Startallies:%d  Startspot:%d "
				  "Visionary:%d MapIsClear:%d\n",
			WideToCharRing(house->UIName),                                   // 0x7350C0; +0x1602A
			static_cast<unsigned char>(house->IsHumanPlayer),                // +0x1EC
			ColorScheme::Array.Items[house->ColorSchemeIndex]->ID,           // 0xB054D4; +0x16054; +0x304
			house->ArrayIndex,                                               // +0x30
			HouseTypeClass::Array.Items[house->Type->TypeIndex]->Name,       // 0xA83C9C; +0x34, +0xB4; +0x64
			house->Edge,                                                     // +0x577C
			house->Team,                                                     // +0x1605C
			house->StartPoint,                                               // +0x16058
			static_cast<unsigned char>(house->Visionary),                    // +0x240
			static_cast<unsigned char>(house->MapIsClear));                  // +0x241; 0x838D54
		DebugPage::Printf(page, "House %s:%x\n", house->Type->ID, static_cast<int>(EventClass::CurrentFrameCRC)); // 0x5BD1F0; 0x838D44
	}

	// The technos by house, kind after kind; each house's running value
	// mixes its technos' positions and facings and goes to the debug page.
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		EventClass::CurrentFrameCRC = 0;
		out.Print("-------------------- %s (%d) Infantry -------------------\n", house->Type->ID, house->ArrayIndex); // 0x838D08
		for (int j = 0; j < InfantryClass::Array.Count; ++j) { // 0xA83DE8
			InfantryClass * const infantry = InfantryClass::Array.Items[j];
			if (infantry->Owner != house) { // +0x21C
				continue;
			}
			Mix(Tenths(infantry->Location) + static_cast<unsigned>(Facing_Byte(infantry->PrimaryFacing))); // +0x9C; +0x388
			Aim const target = Aim_Of(infantry->Target);         // +0x2B4
			Aim const navigation = Aim_Of(infantry->Destination); // +0x5A4
			int const facing = Facing_Byte(infantry->PrimaryFacing);
			InfantryTypeClass const * const type = infantry->Type; // +0x6C0
			// fild of SpeedPercentage * 256.0 (0x7E1710), truncated
			// (0x7C5F00).
			int const speed = static_cast<int>(static_cast<long long>(infantry->SpeedPercentage * 256.0)); // +0x578
			int const mission = static_cast<int>(infantry->GetCurrentMission()); // slot 97
			CoordStruct coords;
			int const y = infantry->GetCoords(&coords)->Y; // slot 18
			int const x = infantry->GetCoords(&coords)->X;
			out.Print("COORD:%d,%d  Facing:%d  Mission:%d  Type:%d(%s)  TarCom:%s(%d,%d)  Speed:%d  NavCom:%s(%d,%d)\n",
				x, y, facing, mission, type->ArrayIndex, type->ID, target.Name, target.X, target.Y, speed,
				navigation.Name, navigation.X, navigation.Y); // 0x838CA8; +0xDF8, +0x24
		}
		DebugPage::Printf(page, "%s Infantry:%x\n", house->Type->ID, static_cast<int>(EventClass::CurrentFrameCRC)); // 0x838C98
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		EventClass::CurrentFrameCRC = 0;
		out.Print("-------------------- %s (%d) Units -------------------\n", house->Type->ID, house->ArrayIndex); // 0x838C60
		for (int j = 0; j < UnitClass::Array.Count; ++j) { // 0x8B4108
			UnitClass * const unit = UnitClass::Array.Items[j];
			if (unit->Owner != house) {
				continue;
			}
			Mix(Tenths(unit->Location) + static_cast<unsigned>(Facing_Byte(unit->PrimaryFacing))
				+ static_cast<unsigned>(Facing_Byte(unit->SecondaryFacing))); // +0x388, +0x3A0
			Aim const target = Aim_Of(unit->Target);
			Aim const navigation = Aim_Of(unit->Destination);
			// The locomotor (+0x674) through its holder: a missing one raises
			// a COM error (0x7DC720 with E_POINTER) at the first read.
			LocomotionClass * const locomotor = unit->Locomotor;
			if constexpr (Fixes::Enabled) {
				// FIX SyncUnitNoLocomotor: the executable raises E_POINTER
				// (0x7DC720) for a unit without a locomotor, which ends the
				// game; this prints its three values as 0.
			} else if (locomotor == nullptr) {
				ComSupport::Issue_Error(ComSupport::PointerError);
			}
			int const facing2 = Facing_Byte(unit->SecondaryFacing);
			int const facing = Facing_Byte(unit->PrimaryFacing);
			int const accumulated = locomotor != nullptr ? locomotor->Get_Speed_Accum() : 0; // ILocomotion slot 49
			int const trackIndex = locomotor != nullptr ? locomotor->Get_Track_Index() : 0;  // slot 48
			int const track = locomotor != nullptr ? locomotor->Get_Track_Number() : 0;      // slot 47
			UnitTypeClass const * const type = unit->Type; // +0x6C4
			int const mission = static_cast<int>(unit->GetCurrentMission());
			CoordStruct coords;
			int const y = unit->GetCoords(&coords)->Y;
			int const x = unit->GetCoords(&coords)->X;
			out.Print("COORD:%d,%d  Facing:%d  Facing2:%d  Mission:%d  Type:%d(%s)  TarCom:%s(%d,%d)  "
					  "NavCom:%s(%d,%d)  TrkNum:%d  TrkInd:%d  SpdAcc:%d\n",
				x, y, facing, facing2, mission, type->ArrayIndex, type->ID, target.Name, target.X, target.Y,
				navigation.Name, navigation.X, navigation.Y, track, trackIndex, accumulated); // 0x838BDC
		}
		DebugPage::Printf(page, "%s Units:%x\n", house->Type->ID, static_cast<int>(EventClass::CurrentFrameCRC)); // 0x838BCC
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		EventClass::CurrentFrameCRC = 0;
		out.Print("-------------------- %s (%d) Buildings -------------------\n", house->Type->ID, house->ArrayIndex); // 0x838B90
		for (int j = 0; j < BuildingClass::Array.Count; ++j) { // 0xA8EB40
			BuildingClass * const building = BuildingClass::Array.Items[j];
			if (building->Owner != house) {
				continue;
			}
			Mix(Tenths(building->Location) + static_cast<unsigned>(Facing_Byte(building->PrimaryFacing)));
			Aim const target = Aim_Of(building->Target);
			int const facing = Facing_Byte(building->PrimaryFacing);
			BuildingTypeClass const * const type = building->Type; // +0x520
			int const mission = static_cast<int>(building->GetCurrentMission());
			CoordStruct coords;
			int const y = building->GetCoords(&coords)->Y;
			int const x = building->GetCoords(&coords)->X;
			out.Print("COORD:%d,%d  Facing:%d  Mission:%d  Type:%d(%s)  TarCom:%s(%d,%d)\n", x, y, facing, mission,
				type->ArrayIndex, type->ID, target.Name, target.X, target.Y); // 0x838B4C
		}
		DebugPage::Printf(page, "%s Buildings:%x\n", house->Type->ID, static_cast<int>(EventClass::CurrentFrameCRC)); // 0x838B38
	}
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		EventClass::CurrentFrameCRC = 0;
		out.Print("-------------------- %s (%d) Aircraft -------------------\n", house->Type->ID, house->ArrayIndex); // 0x838AFC
		for (int j = 0; j < AircraftClass::Array.Count; ++j) { // 0xA8E390
			AircraftClass * const aircraft = AircraftClass::Array.Items[j];
			if (aircraft->Owner != house) {
				continue;
			}
			Mix(Tenths(aircraft->Location) + static_cast<unsigned>(Facing_Byte(aircraft->PrimaryFacing)));
			Aim const target = Aim_Of(aircraft->Target);
			int const facing = Facing_Byte(aircraft->PrimaryFacing);
			AircraftTypeClass const * const type = aircraft->Type; // +0x6C4
			int const mission = static_cast<int>(aircraft->GetCurrentMission());
			CoordStruct coords;
			int const y = aircraft->GetCoords(&coords)->Y;
			int const x = aircraft->GetCoords(&coords)->X;
			out.Print("COORD:%d,%d  Facing:%d  Mission:%d  Type:%d(%s)  TarCom:%s(%d,%d)\n", x, y, facing, mission,
				type->ArrayIndex, type->ID, target.Name, target.X, target.Y); // 0x838B4C
		}
		DebugPage::Printf(page, "%s Aircraft:%x\n", house->Type->ID, static_cast<int>(EventClass::CurrentFrameCRC)); // 0x838AEC
	}

	// The five display layers (0x8A0360, 0x18 each), one running value.
	EventClass::CurrentFrameCRC = 0;
	for (int layer = 0; layer < 5; ++layer) {
		out.Print(">>>> MAP LAYER %d <<<<\n", layer); // 0x838AD4
		LayerClass const & objects = LayerArray[layer];
		for (int i = 0; i < objects.Count; ++i) {
			ObjectClass const * const object = objects.Items[i];
			if (Is_Left_Out(object)) {
				continue;
			}
			Print_Object_Head(out, i, object);
			AbstractType const kind = object->WhatAmI();
			if (kind == AbstractType::Wave || kind == AbstractType::BuildingLight) { // 0x2B, 0x13: no type
				out.Print("%s\t(Type:%d) ", AbstractClass::GetRTTIName(object->WhatAmI()), 0); // 0x40DCB0; 0x838AA0
			} else {
				char const * const id = object->GetType()->ID; // slot 34; +0x24
				int const index = object->GetType()->GetArrayIndex(); // slot 16
				out.Print("%s\t(Type:%d(%s)) ", AbstractClass::GetRTTIName(object->WhatAmI()), index, id); // 0x838AB0
			}
			HouseClass const * const owner = object->GetOwningHouse(); // slot 15
			if (owner == nullptr) {
				out.Print("Owner: NONE\n"); // 0x838A80
			} else {
				out.Print("Owner: %s(%d)\n", owner->Type->ID, owner->ArrayIndex); // 0x838A90
			}
		}
	}
	DebugPage::Printf(page, "Map Layers:%x  \n", static_cast<int>(EventClass::CurrentFrameCRC)); // 0x838A6C

	// The logic list (LogicClass, 0x87F778), its own running value.
	EventClass::CurrentFrameCRC = 0;
	out.Print(">>>> LOGIC LAYER <<<<\n"); // 0x838A54
	for (int i = 0; i < LogicClass::Instance.Count; ++i) {
		ObjectClass const * const object = LogicClass::Instance.Items[i];
		if (Is_Left_Out(object)) {
			continue;
		}
		Print_Object_Head(out, i, object);
		char const * label = nullptr; // a kind not named here prints no type
		switch (object->WhatAmI()) {
		case AbstractType::Aircraft: label = "Aircraft  (Type:%d(%s)) "; break; // 0x838A38
		case AbstractType::Anim: label = "Anim      (Type:%d(%s)) "; break;     // 0x838A1C
		case AbstractType::Building: label = "Building  (Type:%d(%s)) "; break; // 0x838A00
		case AbstractType::Bullet: label = "Bullet    (Type:%d(%s)) "; break;   // 0x8389E4
		case AbstractType::Infantry: label = "Infantry  (Type:%d(%s)) "; break; // 0x8389C8
		case AbstractType::Overlay: label = "Overlay   (Type:%d(%s)) "; break;  // 0x8389AC
		case AbstractType::Smudge: label = "Smudge    (Type:%d(%s)) "; break;   // 0x838990
		case AbstractType::Terrain: label = "Terrain   (Type:%d(%s)) "; break;  // 0x838974
		case AbstractType::Unit: label = "Unit      (Type:%d(%s)) "; break;     // 0x838958
		default: break;
		}
		if (label != nullptr) {
			char const * const id = object->GetType()->ID;
			int const index = object->GetType()->GetArrayIndex();
			out.Print(label, index, id);
		}
		HouseClass const * const owner = object->GetOwningHouse();
		if (owner == nullptr) {
			out.Print("Owner: NONE\n"); // 0x838A80
		} else {
			out.Print("Owner: %s\n", owner->Type->ID); // 0x83894C
		}
	}
	DebugPage::Printf(page, "Logic:%x  \n", static_cast<int>(EventClass::CurrentFrameCRC)); // 0x838940

	// Quirk kept: the dump draws a number from the scenario's generator
	// (+0x218, 0x65C780), so writing it changes the game's random sequence.
	int const random = ScenarioClass::Instance->Random.Random(); // 0xA8B230
	DebugPage::Printf(page, "Random Number:%x  \n", random); // 0x83892C
	out.Print("\nRandom Number:%d\n", random);                             // 0x838918
	DebugPage::Printf(page, "My Frame:%d  \n", Unsorted::CurrentFrame); // 0x838908
	out.Print("My Frame:%d\n", Unsorted::CurrentFrame);                               // 0x8388F8

	if (event != nullptr) {
		out.Print("Offending event:\n");                                         // 0x8388E4
		out.Print("Type:         %d\n", static_cast<int>(event->Type));          // 0x8388D0; +0x00
		out.Print("Frame:        %d\n", static_cast<int>(event->Frame));         // 0x8388BC; +0x03
		out.Print("ID:           %x\n", static_cast<unsigned>(static_cast<int>(event->HouseIndex))); // 0x8388A8; +0x02, movsx
		unsigned const crc = event->FrameInfo.CRC;
		unsigned short const commands = event->FrameInfo.CommandCount;
		unsigned char const delay = event->FrameInfo.Delay;
		out.Print("CRC:          %x\n", crc);           // 0x838894; +0x07
		out.Print("CommandCount: %d\n", commands);      // 0x838880; +0x0B
		out.Print("Delay:        %d\n", delay);         // 0x83886C; +0x0D
	}

	// The objects' and types' check values, table by table (the headings
	// at 0x838838 .. 0x837FA8, in the executable's order).
	Print_Table(out, "\n\n*************** House Type CRCs**************\n\n", HouseTypeClass::Array);
	Print_Table(out, "\n\n*************** House CRCs*******************\n\n", HouseClass::ArrayItems, HouseClass::ArrayCount);
	Print_Table(out, "\n\n*************** Unit Type CRCs**************\n\n", UnitTypeClass::Array);
	Print_Table(out, "\n\n*************** Unit CRCs**************\n\n", UnitClass::Array);
	Print_Table(out, "\n\n*************** Infantry Type CRCs**************\n\n", InfantryTypeClass::Array);
	Print_Table(out, "\n\n*************** Infantry CRCs**************\n\n", InfantryClass::Array);
	Print_Table(out, "\n\n*************** BuildingType CRCs**************\n\n", BuildingTypeClass::Array);
	Print_Table(out, "\n\n*************** Building CRCs**************\n\n", BuildingClass::Array);
	Print_Table(out, "\n\n*************** Aircraft Type CRCs**************\n\n", AircraftTypeClass::Array);
	Print_Table(out, "\n\n*************** Aircraft CRCs**************\n\n", AircraftClass::Array);
	Print_Table(out, "\n\n*************** Anim CRCs**************\n\n", AnimClass::Array, true);
	Print_Table(out, "\n\n*************** Anim Type CRCs**************\n\n", AnimTypeClass::Array);
	Print_Table(out, "\n\n*************** Task Force CRCs**************\n\n", TaskForceClass::Array);
	Print_Table(out, "\n\n*************** Team Type CRCs**************\n\n", TeamTypeClass::Array);
	Print_Table(out, "\n\n*************** Team CRCs**************\n\n", TeamClass::Array);
	Print_Table(out, "\n\n*************** Script Type CRCs**************\n\n", ScriptTypeClass::Array);
	Print_Table(out, "\n\n*************** Script CRCs**************\n\n", ScriptClass::Array);
	Print_Table(out, "\n\n*************** Tag Type CRCs**************\n\n", TagTypeClass::Array);
	Print_Table(out, "\n\n*************** Tag CRCs**************\n\n", TagClass::Array);
	Print_Table(out, "\n\n*************** Trigger Type CRCs**************\n\n", TriggerTypeClass::Array);
	Print_Table(out, "\n\n*************** Trigger CRCs**************\n\n", TriggerClass::Array);
	Print_Table(out, "\n\n*************** Action CRCs**************\n\n", TActionClass::Array);
	Print_Table(out, "\n\n*************** Event CRCs**************\n\n", TEventClass::Array);
	Print_Table(out, "\n\n*************** Factory CRCs**************\n\n", FactoryClass::Array);
	Print_Table(out, "\n\n*************** Voxel Anim Type CRCs**************\n\n", VoxelAnimTypeClass::Array);
	Print_Table(out, "\n\n*************** Voxel Anim CRCs**************\n\n", VoxelAnimClass::Array);
	Print_Table(out, "\n\n*************** Warhead CRCs**************\n\n", WarheadTypeClass::Array);
	Print_Table(out, "\n\n*************** Weapon CRCs**************\n\n", WeaponTypeClass::Array);
	Print_Table(out, "\n\n*************** Particle Type CRCs**************\n\n", ParticleTypeClass::Array);
	Print_Table(out, "\n\n*************** Particle CRCs**************\n\n", ParticleClass::Array);
	Print_Table(out, "\n\n*************** Particle System CRCs**************\n\n", ParticleSystemClass::Array);
	Print_Table(out, "\n\n*************** Particle System Type CRCs**************\n\n", ParticleSystemTypeClass::Array);
	Print_Table(out, "\n\n*************** Bullet Type's**************\n\n", BulletTypeClass::Array);
	Print_Table(out, "\n\n*************** Bullet CRCs**************\n\n", BulletClass::Array);
	Print_Table(out, "\n\n*************** Waypoint Path CRCs**************\n\n", WaypointPathClass::Array);
	Print_Table(out, "\n\n*************** Smudge Type CRCs**************\n\n", SmudgeTypeClass::Array);
	Print_Table(out, "\n\n*************** Overlay Type CRCs**************\n\n", OverlayTypeClass::Array);
	Print_Table(out, "\n\n*************** Light Source CRCs**************\n\n", LightSourceClass::Array);
	Print_Table(out, "\n\n*************** Building Light CRCs**************\n\n", BuildingLightClass::Array);
	Print_Table(out, "\n\n*************** Tube CRCs**************\n\n", TubeClass::Array);
	Print_Table(out, "\n\n*************** Sides CRCs**************\n\n", SideClass::Array);
	Print_Table(out, "\n\n*************** Tiberium CRCs**************\n\n", TiberiumClass::Array);
	Print_Table(out, "\n\n*************** Em Pulse CRCs**************\n\n", EMPulseClass::Array);
	std::fclose(file); // 0x7CA75B
}

// EventClass::Print_CRCs_All_Players (0x6516F0): event/eventcrcprint.cpp.

int EventClass::SequenceFrame = -1;               // 0x8209D8
unsigned char EventClass::SequenceCounter = 0;    // 0x8A39FC

// gamemd 0x4C6570 EventClass::Next_Sequence() (?)
unsigned char EventClass::Next_Sequence()
{
	if (Unsorted::CurrentFrame != SequenceFrame) { // 0xA8ED84
		SequenceCounter = 1;
		return 0;
	}
	return SequenceCounter++;
}
