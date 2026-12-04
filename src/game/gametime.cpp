#include "game/gametime.h"

#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/versionclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "packet/packetclass.h"
#include "pending/seams_upper.h"
#include "platform/byteorder.h"
#include "platform/cpu.h"
#include "platform/ddraw.h"
#include "platform/file.h"
#include "platform/systeminfo.h"
#include "runtime/debuglog.h"
#include "runtime/systemtimer.h"
#include "session/playerprofile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/stricmp.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <utility>
#include <vector>

namespace Game {

// gamemd 0x6C6AD0 Game::GameStartTime initializer (?)
// gamemd 0x6C6AF0 Game::GameStartTime exit routine (?)
// The system timer's reading at start-up (the word beside it, the clock
// object, is not written); its exit routine 0x6C6AF0 is a lone ret.
unsigned GameStartTime = SystemTimer::GetTime();
unsigned GameStartTimeHigh = 0;
unsigned GameDuration = 0;
bool GameRunning = false;
bool StatisticsSent = false;

// gamemd 0x6C87F0 Game::RegisterGameStartTime()
void RegisterGameStartTime()
{
	GameStartTime = SystemTimer::GetTime();
	// The original copies an uninitialized stack word into the next
	// global; nothing reads it, so it is left as it is here.
	GameRunning = true;
}

// gamemd 0x6C8820 Game::RegisterGameEndTime()
void RegisterGameEndTime()
{
	unsigned const now = SystemTimer::GetTime();
	GameRunning = false;
	GameDuration = now - GameStartTime;
}

// gamemd 0x6C6B40 Game::KeptResultsQueue initializer (?)
// gamemd 0x6C6B60 Game::KeptResultsQueue exit routine (?)
// Count, Capacity and Items zeroed; the exit routine 0x6C6B60 zeroes Count
// and frees the block (operator delete 0x7C8B3D): the list's destructor.
KeptResultsList KeptResultsQueue; // 0xB0BD50
int StatisticsPacketSize = 0;      // 0xB0BD90

namespace {

// A block for `count` kept results, zeroed (the grow path's rep stos; the
// shrink path leaves its new block as it comes: zeroed here too, nothing
// reads past Count). operator new (0x7C8E17).
KeptResults * New_Results_Block(int count)
{
	std::size_t const bytes = static_cast<std::size_t>(count) * sizeof(KeptResults);
	void * const block = ::operator new(bytes);
	std::memset(block, 0, bytes);
	return static_cast<KeptResults *>(block);
}

// The first entry removed (Drop_First_Results' body, inlined in
// Send_First_Results too): the rest moved up (memcpy 0x7CA090, which
// moves overlapping blocks correctly in this runtime) and Count less one.
// The executable moves from index 0, or from Count - 1 for a Count below 1
// (nothing makes one): the size is then 0 and nothing moves, but Count
// still goes one lower.
void Remove_First(KeptResultsList & list)
{
	if (list.Count >= 1) {
		std::memmove(&list.Items[0], &list.Items[1], static_cast<std::size_t>(list.Count - 1) * sizeof(KeptResults));
	}
	--list.Count;
}

// A KeptResults as the executable has it on the stack: Tries and Size 0,
// the bytes as they come (see FIX KeptResultsStackBytes in
// Send_First_Results). Freed with ::operator delete.
KeptResults * Stack_Results()
{
	auto * const results = static_cast<KeptResults *>(::operator new(sizeof(KeptResults)));
	results->Tries = 0;
	results->Size = 0;
	if constexpr (Fixes::Enabled) {
		std::memset(results->Data, 0, sizeof(results->Data)); // FIX KeptResultsStackBytes
	}
	return results;
}

// A field's tag: the four characters with the '?' (the fourth) made the
// player's digit. The executable writes the digit into its own tag
// strings (0x841F40 ...). Modelling: local copies here (the same bytes go
// into the packet; nothing else reads those strings).
struct Tag
{
	char Text[5];
	Tag(char const * text, char digit)
	{
		std::memcpy(Text, text, 4);
		Text[3] = digit;
		Text[4] = '\0';
	}
};

// The counters of `tracker` (in network order by now) as a raw field: the
// bytes up to the last counter that is not 0.
FieldClass * Counters_Field(char const * tag, UnitTrackerClass const & tracker)
{
	int const used = Used_Count(tracker.GetArray(), tracker.UnitCount); // 0x7490C0, +0x800; 0x6C87D0's loop, in line
	return new FieldClass(tag, tracker.GetArray(), used * 4); // 0x4CB830
}

} // namespace

// gamemd 0x6C6B00 KeptResults::Copy(KeptResults const &) (?)
KeptResults & KeptResults::Copy(KeptResults const & other)
{
	Tries = other.Tries;
	Size = other.Size;
	if (Size > 0x8000) {
		Size = 0;
		return *this;
	}
	std::memcpy(Data, other.Data, static_cast<std::size_t>(Size));
	return *this;
}

// gamemd 0x6C8870 KeptResultsList::Shrink() (?)
bool KeptResultsList::Shrink()
{
	if (Count * 3 > Capacity) {
		return false;
	}
	int size = Capacity / 2; // cdq; sub; sar: toward zero
	if (size < 10) {
		size = 10;
	}
	if (size >= Capacity) {
		return false;
	}
	KeptResults * const block = New_Results_Block(size);
	if (Items != nullptr) {
		std::memcpy(block, Items, static_cast<std::size_t>(Count) * sizeof(KeptResults)); // rep movs
	}
	::operator delete(Items); // 0x7C8B3D
	Items = block;
	Capacity = size;
	return true;
}

// gamemd 0x6C8900 KeptResultsList::Grow() (?)
bool KeptResultsList::Grow()
{
	if (Count < Capacity) {
		return false;
	}
	int size = Count * 2;
	if (size < 10) {
		size = 10;
	}
	KeptResults * const block = New_Results_Block(size);
	if (Items != nullptr) {
		std::memcpy(block, Items, static_cast<std::size_t>(Count) * sizeof(KeptResults)); // rep movs
	}
	::operator delete(Items); // 0x7C8B3D
	Capacity = size;
	Items = block;
	return true;
}

// gamemd 0x6C6B80 Game::Keep_Results(void const *, int) (?)
// gamemd 0x6C6C60 Game::Keep_Results(void const *, int) (?) (no function starts there: part of 0x6C6B80)
// (?) no caller in the executable. Its bytes 0x6C6C60 .. 0x6C6C66 are the
// ledger row 0x6C6C60 (a mid-function split, not a function).
void Keep_Results(void const * data, int size)
{
	if (size > 0x8000 || data == nullptr || size < 1) {
		return;
	}
	// The entry on the stack: Tries 0, the length and the bytes, the rest
	// as the stack has it (FIX KeptResultsStackBytes, as in
	// Send_First_Results, zeroes it).
	KeptResults * const entry = Stack_Results();
	entry->Size = size;
	std::memcpy(entry->Data, data, static_cast<std::size_t>(size));
	// The vector's add inlined: at Count, the block grown first when full
	// (twice Count, at least 10, zeroed, the elements copied, the old
	// block freed). The insert's second growth check (Grow when the new
	// Capacity is still not above Count) and its move of the later
	// elements (none: the index is Count) have nothing to do.
	KeptResultsList & queue = KeptResultsQueue; // 0xB0BD50
	int const at = queue.Count;
	if (queue.Count >= queue.Capacity) {
		int grown = queue.Count * 2;
		if (grown < 10) {
			grown = 10;
		}
		KeptResults * const block = New_Results_Block(grown);
		if (queue.Items != nullptr) {
			std::memcpy(block, queue.Items, static_cast<std::size_t>(queue.Count) * sizeof(KeptResults));
		}
		::operator delete(queue.Items); // 0x7C8B3D
		queue.Items = block;
		queue.Capacity = grown;
		if (queue.Count >= grown) {
			queue.Grow(); // 0x6C8900
		}
	}
	std::memcpy(&queue.Items[at], entry, sizeof(KeptResults)); // rep movsd, 0x2002 words
	++queue.Count;
	::operator delete(entry);
}

// gamemd 0x6C87D0 Game::Used_Count(int const *, int) (?)
// (?) no caller in the executable.
int Used_Count(int const * words, int count)
{
	int used = 0;
	for (int i = 0; i < count; ++i) {
		if (words[i] != 0) {
			used = i + 1;
		}
	}
	return used;
}

// gamemd 0x6C6D00 Game::Drop_First_Results() (?)
void Drop_First_Results()
{
	KeptResultsList & queue = KeptResultsQueue; // 0xB0BD50
	if (queue.Count == 0) {
		return;
	}
	Remove_First(queue);
	if (queue.Count * 3 <= queue.Capacity) {
		queue.Shrink(); // inlined in the executable
	}
}

// gamemd 0x6C6DE0 Game::Send_First_Results() (?)
void Send_First_Results()
{
	KeptResultsList & queue = KeptResultsQueue; // 0xB0BD50
	// A local copy of the first entry (0x8008 bytes on the stack; Tries
	// and Size 0 to start with, the bytes as the stack has them; written
	// back whole below).
	// FIX KeptResultsStackBytes: the executable keeps a results entry on
	// the stack with only Tries and Size set and copies all 0x8008 bytes
	// into the queue, so the bytes past Size are stack garbage C++ cannot
	// reproduce (the default leaves them uninitialized); this zeroes them.
	KeptResults * const first = Stack_Results();
	if (queue.Count == 0) {
		::operator delete(first);
		return;
	}
	if (queue.Count > 0) {
		first->Copy(queue.Items[0]);
	}
	while (first->Size < 1 || first->Tries > 10) {
		if (queue.Count == 0) {
			::operator delete(first);
			return;
		}
		Remove_First(queue);
		if (queue.Count * 3 <= queue.Capacity) {
			queue.Shrink();
		}
		if (queue.Count == 0) {
			::operator delete(first);
			return;
		}
		if (queue.Count > 0) {
			// The copy inlined: a size above 0x8000 becomes 0 (then
			// dropped too).
			first->Tries = queue.Items[0].Tries;
			first->Size = queue.Items[0].Size;
			if (first->Size > 0x8000) {
				first->Size = 0;
			} else {
				std::memcpy(first->Data, queue.Items[0].Data, static_cast<std::size_t>(first->Size));
			}
		}
	}
	if (WOL::NetUtil != nullptr) { // 0xAC1170
		WOL::NetUtil->RequestGameresSend(WOL::GameresHost, WOL::GameresPort, first->Data, first->Size); // slot 3
		++first->Tries;
		if (queue.Count != 0 && queue.Count > 0) {
			std::memcpy(&queue.Items[0], first, sizeof(KeptResults)); // rep movsd, 0x2002 words
		}
	}
	::operator delete(first);
}

// gamemd 0x6C6F50 Game::SendStatisticsPacket()
void SendStatisticsPacket(bool flag)
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	PacketClass packet;
	if (HouseClass::Observer != nullptr && HouseClass::CurrentPlayer == HouseClass::Observer) { // 0xAC1198, 0xA83D4C
		return;
	}
	Debug::Log("Sending game results.  SawCompletion=%d\n", static_cast<int>(session.SawCompletion)); // 0x84212C; 0xA8B8C1
	bool const worldDomination = session.GameMode == 4 && session.unknown_0C == 3; // 0xA8B238, 0xA8B244

	packet.AddField(new FieldClass("IDNO", static_cast<unsigned long>(WOL::WOLGameID))); // 0xB779D4
	unsigned long sku = static_cast<unsigned long>(WOL::ResultsSKU); // 0xB77D6C
	if (worldDomination) {
		packet.AddField(new FieldClass("WDTT", static_cast<long>(session.unknown_08))); // 0xA8B240
		if (!flag) {
			sku = static_cast<unsigned long>(WOL::GameStockKeepingUnit); // 0xB73814
		}
	}
	packet.AddField(new FieldClass("GSKU", sku));
	packet.AddField(new FieldClass("TRNY", static_cast<unsigned long>(WOL::Tournament))); // 0xB779C4
	if (worldDomination && flag) {
		WOL::Tournament = 0;
	}
	packet.AddField(new FieldClass("OOSY", static_cast<unsigned char>(session.OutOfSync == 1)));     // 0xA8B8C2
	packet.AddField(new FieldClass("FINI", static_cast<unsigned char>(session.SawCompletion == 1))); // 0xA8B8C1
	packet.AddField(new FieldClass("DURA", static_cast<unsigned long>(GameDuration / 60)));           // 0xB0BD48, unsigned
	// The options: SessionClass::Config's bytes (Unsorted::Crates,
	// SWAllowed, BuildOffAlly and MCVRedeploy in game/globals.h are the
	// same bytes in the executable; MERGE).
	GameOptionsType const & options = session.Config;
	packet.AddField(new FieldClass("CRED", static_cast<unsigned long>(options.Money)));              // 0xA8B25C
	packet.AddField(new FieldClass("SHRT", static_cast<unsigned long>(options.ShortGame ? 1 : 0)));  // 0xA8B262
	packet.AddField(new FieldClass("SUPR", static_cast<unsigned long>(options.SWAllowed ? 1 : 0)));  // 0xA8B263
	packet.AddField(new FieldClass("MODE", static_cast<unsigned long>(options.MPModeIndex)));        // 0xA8B250
	unsigned const buildOffAlly = options.BuildOffAlly == 1 ? 1u : 0u; // 0xA8B264
	unsigned const redeploy = options.MCVRedeploy == 1 ? 1u : 0u;      // 0xA8B320
	packet.AddField(new FieldClass("BAMR", static_cast<unsigned long>(buildOffAlly * 2 + redeploy)));
	packet.AddField(new FieldClass("BASE", static_cast<unsigned char>(options.Bases ? 1 : 0)));      // 0xA8B258
	packet.AddField(new FieldClass("CRAT", static_cast<unsigned long>(options.Crates ? 1 : 0)));     // 0xA8B261
	packet.AddField(new FieldClass("AIPL", static_cast<unsigned long>(options.AIPlayers)));          // 0xA8B274
	packet.AddField(new FieldClass("UNIT", static_cast<unsigned long>(options.UnitCount)));          // 0xA8B270
	packet.AddField(new FieldClass("SCEN", static_cast<char const *>(session.ScenarioFilename)));    // 0xA8B8E0
	packet.AddField(new FieldClass("PNGS", static_cast<unsigned long>(WOL::PingsAsked)));            // 0xB77780
	packet.AddField(new FieldClass("PNGR", static_cast<unsigned long>(WOL::PingsAnswered)));         // 0xB77CE0

	// The players: an array of eight on the stack, written unchecked (a
	// ninth human house runs past it, into the outcomes below).
	// FIX StatisticsPlayersBound: the executable lists the human houses in
	// an array of eight on the stack, unchecked (a ninth writes past it);
	// this lists as many as there are.
	HouseClass * slots[8];
	std::vector<HouseClass *> listed;
	HouseClass ** players = slots;
	unsigned count = 0;
	for (int i = 0; i < HouseClass::ArrayCount; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i];
		if (house->IsHumanPlayer && house != HouseClass::Observer) { // +0x1EC
			if constexpr (Fixes::Enabled) {
				listed.push_back(house);
				players = listed.data();
			} else {
				players[count] = house; // unchecked
			}
			++count;
		}
	}
	for (unsigned pass = 0; pass < count; ++pass) {
		for (unsigned j = 1; j < count - pass; ++j) {
			if (Game_stricmp(players[j - 1]->PlainName, players[j]->PlainName) > 0) { // +0x15FF4; 0x7C8D20
				std::swap(players[j - 1], players[j]);
			}
		}
	}
	if (count > 1) {
		for (unsigned j = 1; j < count; ++j) {
			if (Game_stricmp(players[j]->PlainName, WOL::HostName) == 0) { // 0xB779E0
				std::swap(players[0], players[j]);
			}
		}
	}
	unsigned sender = 0;
	for (unsigned j = 0; j < count; ++j) {
		if (Game_stricmp(players[j]->PlainName, WOL::PlayerName) == 0) { // 0xB77830
			sender = j;
			break;
		}
	}
	packet.AddField(new FieldClass("PLRS", static_cast<unsigned long>(count)));
	packet.AddField(new FieldClass("SPID", static_cast<unsigned long>(sender)));

	if (WOL::Tournament == 1) {
		RefCountPtr held; // rc_ptr<PlayerProfile> (vtable 0x7F3F44)
		PlayerProfile::Load(held, InitialValues::g_b73e40); // 0x778A20; 0xB73E40
		auto * const profile = static_cast<PlayerProfile *>(held.Pointer);
		// The profile is written unchecked.
		bool have = true;
		if constexpr (Fixes::Enabled) {
			// FIX StatisticsNoProfile: the executable counts the outcome
			// in the loaded profile unchecked (through null without one);
			// this changes nothing then.
			have = profile != nullptr;
		}
		if (!flag && have) {
			HouseClass const * const player = HouseClass::CurrentPlayer;
			if (!session.SawCompletion || player->LostConnection /* +0x208 */) {
				profile->Add_Disconnects(1);
			} else if (player->Defeated || player->IsGiverUpper || player->IsResigner) { // +0x1F5, +0x248, +0x247
				profile->Add_Losses(1);
			} else {
				profile->Add_Wins(1);
			}
			profile->Save(InitialValues::g_b73e40); // 0x77A080
		}
	} // ~RefCountPtr, 0x65D460

	std::vector<unsigned> outcomes(count);
	for (unsigned j = 0; j < count; ++j) {
		HouseClass const * const house = players[j];
		if (!session.SawCompletion) {
			outcomes[j] = 8;
		} else if (house->LostConnection) { // +0x208
			outcomes[j] = 2;
		} else if (house->IsGiverUpper || house->IsResigner) { // +0x248, +0x247
			outcomes[j] = 0x210;
		} else if (house->Defeated) {
			outcomes[j] = 0x200;
		} else {
			outcomes[j] = 0x100;
		}
	}

	packet.AddField(new FieldClass("TIME", static_cast<long>(WOL::PlanetWestwoodStartTime))); // 0xB77788
	int const seconds = static_cast<int>(GameDuration) / 60; // signed here (imul)
	if (seconds != 0) {
		packet.AddField(new FieldClass("AFPS", static_cast<unsigned long>(static_cast<unsigned>(Unsorted::CurrentFrame) / static_cast<unsigned>(seconds)))); // 0xA8ED84, div
	} else {
		packet.AddField(new FieldClass("AFPS", 0L));
	}
	packet.AddField(new FieldClass("SPED", static_cast<unsigned long>(GameOptionsClass::Instance.GameSpeed))); // 0xA8EB60
	char version[128];
	std::snprintf(version, sizeof version, "V%s", VersionClass::Instance.Version_Name()); // wsprintfA 0x7E14B0; 0x842070
	packet.AddField(new FieldClass("VERS", static_cast<char const *>(version)));

	// The game's own file and its last-write time.
	char path[0x118];
	Platform::Module_File_Name(path, sizeof path); // GetModuleFileNameA 0x7E11A8, hInstance 0xB732F0
	RawFileClass file(nullptr); // the constructor inlined (vtable 0x7F0904)
	file.FileAccess = FileAccessMode::Read; // +0x08: the inlined one stores 1 (0x65CA80 stores 0); Open sets it again
	file.SetFileName(path);     // 0x65CAC0
	file.Open(FileAccessMode::Read); // 0x65CB50
	if (file.Handle != Platform::InvalidFileHandle) { // +0x14
		unsigned stamp[2];
		if (Platform::File_WriteTime(file.Handle, stamp[0], stamp[1])) { // GetFileTime 0x7E1150
			stamp[0] = Platform_SwapBytes32(stamp[0]); // htonl, WSOCK32 ordinal 8
			stamp[1] = Platform_SwapBytes32(stamp[1]);
			packet.AddField(new FieldClass("DATE", stamp, 8));
		}
	}

	switch (session.unknown_0C) {
	case 1:
		packet.AddField(new FieldClass("BROK", 2UL));
		break;
	case 2:
		packet.AddField(new FieldClass("BROK", 4UL));
		break;
	case 4:
		packet.AddField(new FieldClass("BROK", 1UL));
		break;
	default:
		break;
	}
	if (session.MPGameMode != nullptr) { // 0xA8B23C
		packet.AddField(new FieldClass("ACCO", static_cast<unsigned long>(session.MPGameMode->vt_entry_B8()))); // slot 46
	}

	for (unsigned j = 0; j < count; ++j) {
		HouseClass * const house = players[j];
		char const digit = static_cast<char>(j + '0');
		packet.AddField(new FieldClass(Tag("NAM?", digit).Text, static_cast<char const *>(house->PlainName)));
		packet.AddField(new FieldClass(Tag("IPA?", digit).Text, static_cast<unsigned long>(house->IPAddress))); // +0x200
		packet.AddField(new FieldClass(Tag("CID?", digit).Text, static_cast<unsigned long>(house->TournamentTeamID))); // +0x204
		packet.AddField(new FieldClass(Tag("SID?", digit).Text, static_cast<unsigned long>(house->SideIndex))); // +0x1E8
		int const team = WOL::Tournament == 2 ? house->TournamentTeamID : static_cast<int>(j);
		packet.AddField(new FieldClass(Tag("TID?", digit).Text, static_cast<unsigned long>(team)));
		packet.AddField(new FieldClass(Tag("CMP?", digit).Text, static_cast<unsigned long>(outcomes[j])));
		bool const lost = house->LostConnection && !house->IsResigner; // +0x208, +0x247
		packet.AddField(new FieldClass(Tag("LCN?", digit).Text, static_cast<unsigned char>(lost ? 1 : 0)));
		packet.AddField(new FieldClass(Tag("COL?", digit).Text, static_cast<unsigned long>(house->ColorSchemeIndex))); // +0x16054
		packet.AddField(new FieldClass(Tag("CTY?", digit).Text, static_cast<unsigned long>(house->Type->ArrayIndex))); // +0x34, +0xB8
		packet.AddField(new FieldClass(Tag("CRD?", digit).Text, house->Available_Money())); // IHouse slot 6 (+0x24)

		// What it built.
		house->BuiltInfantryTypes.ToNetworkFormat(); // +0xB30; 0x749100
		house->BuiltUnitTypes.ToNetworkFormat();     // +0x1338
		house->BuiltAircraftTypes.ToNetworkFormat(); // +0x328
		house->BuiltBuildingTypes.ToNetworkFormat(); // +0x1B40
		packet.AddField(Counters_Field(Tag("INB?", digit).Text, house->BuiltInfantryTypes));
		packet.AddField(Counters_Field(Tag("UNB?", digit).Text, house->BuiltUnitTypes));
		packet.AddField(Counters_Field(Tag("PLB?", digit).Text, house->BuiltAircraftTypes));
		packet.AddField(Counters_Field(Tag("BLB?", digit).Text, house->BuiltBuildingTypes));

		// What it has left, counted in the same counters (quirk kept: what
		// it built is lost).
		house->BuiltInfantryTypes.ToPCFormat(); // 0x749150
		house->BuiltUnitTypes.ToPCFormat();
		house->BuiltAircraftTypes.ToPCFormat();
		house->BuiltBuildingTypes.ToPCFormat();
		house->BuiltInfantryTypes.ClearUnitCount(); // 0x7490D0
		house->BuiltAircraftTypes.ClearUnitCount();
		house->BuiltUnitTypes.ClearUnitCount();
		house->BuiltBuildingTypes.ClearUnitCount();
		for (int i = 0; i < UnitClass::Array.Count; ++i) { // 0x8B410C
			UnitClass * const unit = UnitClass::Array.Items[i];
			if (unit->Owner == house) { // +0x21C
				house->BuiltUnitTypes.IncrementUnitCount(unit->Type->ArrayIndex); // +0x6C4, +0xDF8; 0x749020
			}
		}
		for (int i = 0; i < InfantryClass::Array.Count; ++i) { // 0xA83DE8
			InfantryClass * const infantry = InfantryClass::Array.Items[i];
			if (infantry->Owner == house && !infantry->Type->Civilian) { // +0x6C0, +0xEC1
				house->BuiltInfantryTypes.IncrementUnitCount(infantry->Type->ArrayIndex);
			}
		}
		for (int i = 0; i < AircraftClass::Array.Count; ++i) { // 0xA8E390
			AircraftClass * const aircraft = AircraftClass::Array.Items[i];
			if (aircraft->Owner == house) {
				house->BuiltAircraftTypes.IncrementUnitCount(aircraft->Type->ArrayIndex); // +0x6C4
			}
		}
		for (int i = 0; i < house->Buildings.Count; ++i) { // +0x68
			house->BuiltBuildingTypes.IncrementUnitCount(house->Buildings.Items[i]->Type->ArrayIndex); // +0x520
		}
		house->BuiltInfantryTypes.ToNetworkFormat();
		house->BuiltUnitTypes.ToNetworkFormat();
		house->BuiltAircraftTypes.ToNetworkFormat();
		house->BuiltBuildingTypes.ToNetworkFormat();
		packet.AddField(Counters_Field(Tag("INL?", digit).Text, house->BuiltInfantryTypes));
		packet.AddField(Counters_Field(Tag("UNL?", digit).Text, house->BuiltUnitTypes));
		packet.AddField(Counters_Field(Tag("PLL?", digit).Text, house->BuiltAircraftTypes));
		packet.AddField(Counters_Field(Tag("BLL?", digit).Text, house->BuiltBuildingTypes));

		// What it destroyed, captured and collected.
		house->KilledInfantryTypes.ToNetworkFormat(); // +0x2B50
		house->KilledUnitTypes.ToNetworkFormat();     // +0x3358
		house->KilledAircraftTypes.ToNetworkFormat(); // +0x2348
		house->KilledBuildingTypes.ToNetworkFormat(); // +0x3B60
		packet.AddField(Counters_Field(Tag("INK?", digit).Text, house->KilledInfantryTypes));
		packet.AddField(Counters_Field(Tag("UNK?", digit).Text, house->KilledUnitTypes));
		packet.AddField(Counters_Field(Tag("PLK?", digit).Text, house->KilledAircraftTypes));
		packet.AddField(Counters_Field(Tag("BLK?", digit).Text, house->KilledBuildingTypes));
		house->CapturedBuildings.ToNetworkFormat(); // +0x4368
		packet.AddField(Counters_Field(Tag("BLC?", digit).Text, house->CapturedBuildings));
		house->CollectedCrates.ToNetworkFormat(); // +0x4B70
		packet.AddField(Counters_Field(Tag("CRA?", digit).Text, house->CollectedCrates));
		packet.AddField(new FieldClass(Tag("HRV?", digit).Text, static_cast<unsigned long>(house->HarvestedCredits))); // +0x2E0

		// The sending player's computer.
		bool const sending = j == sender;
		if (sending) {
			long const family = static_cast<signed char>(CPU::Family); // 0x84E863, movsx
			packet.AddField(new FieldClass(Tag("CPT?", digit).Text, static_cast<unsigned long>(family)));
			packet.AddField(new FieldClass(Tag("CPS?", digit).Text, static_cast<long>(CPU::Speed()))); // 0x5CAFC0
			packet.AddField(new FieldClass(Tag("MEM?", digit).Text, static_cast<long>(Platform::Total_Physical_Memory()))); // GlobalMemoryStatus 0x7E10D8, dwTotalPhys
		} else {
			packet.AddField(new FieldClass(Tag("CPT?", digit).Text, -1L));
			packet.AddField(new FieldClass(Tag("CPS?", digit).Text, -1L));
			packet.AddField(new FieldClass(Tag("MEM?", digit).Text, -1L));
		}
		if (sending && Platform::DirectDraw != nullptr) { // 0x8A0094
			Platform::DDCaps caps;
			caps.Size = 0x13C;
			if (Platform::DirectDraw->GetCaps(&caps, nullptr) == 0) { // slot 11 (+0x2C)
				// Rounded up to a megabyte.
				long const video = static_cast<long>((caps.VidMemTotal + 0xFFFFFu) & 0xFFF00000u); // +0x3C
				packet.AddField(new FieldClass(Tag("VID?", digit).Text, video));
			}
		} else {
			packet.AddField(new FieldClass(Tag("VID?", digit).Text, -1L));
		}
	}

	char * const form = packet.Create_Comms_Packet(StatisticsPacketSize); // 0x625C00; 0xB0BD90
	if (WOL::NetUtil != nullptr) { // 0xAC1170
		if (flag) {
			WOL::NetUtil->RequestGameresSend(WOL::AltGameresHost, WOL::AltGameresPort,
				reinterpret_cast<unsigned char *>(form), StatisticsPacketSize); // 0xB77CE8, 0xB75F5C
		} else {
			WOL::NetUtil->RequestGameresSend(WOL::GameresHost, WOL::GameresPort,
				reinterpret_cast<unsigned char *>(form), StatisticsPacketSize); // 0xB77930, 0xB76184
		}
	}
	Keep_Results(form, StatisticsPacketSize); // 0x6C6B80's body, in line here
	::operator delete(form); // 0x7C8B3D
	StatisticsSent = true; // 0xA8F900
} // ~RawFileClass 0x65CA00, ~PacketClass 0x625AB0

} // namespace Game
