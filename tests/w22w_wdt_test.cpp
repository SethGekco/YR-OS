// The World Domination Tour pieces (wave 22w): the vector cursors (index
// inside the vector's Count, unsigned; stepped by one), the reference
// pointers' getters (the pointee), the tour state's global and the quick
// lobby choice WOL::Choose_Best_Lobby. Outside the tour: the lobby tried
// last (Lob_41_<LobbyNumber>) when it has room, else the first quick lobby
// with room (its number then LobbyNumber), else with `full` the least
// crowded of the full ones; -1 with none. In the tour (GameMode 4,
// unknown_0C 3) the territory's name, read from WDTMAPMD.INI (written in
// the test's own directory; there is no WDT.MIX here) under [Europe] or
// [NorthAmerica] as the state's +0x14 says, picks the lobbies by their
// LobbyNames, and a copy of it is kept. The state's destructor (0x76AFC0)
// is real since wave 22u (pinned in w22u_wdtstate_test); a derived probe
// counts that the delete ran. Expected values by hand from the pseudocode
// and the disassembly.
// VERIFIES 0x76F020
// VERIFIES 0x76F070
// VERIFIES 0x76F080
// VERIFIES 0x76F090
// VERIFIES 0x76F0B0
// VERIFIES 0x76F0C0
// VERIFIES 0x76F0E0
// VERIFIES 0x76F0F0
// VERIFIES 0x76F100
// VERIFIES 0x76F120
// VERIFIES 0x76F140
// VERIFIES 0x76F160
// VERIFIES 0x76F170
// VERIFIES 0x76F180
// VERIFIES 0x76F190
// VERIFIES 0x76F1A0
// VERIFIES 0x76F1B0
// VERIFIES 0x7B0210
// VERIFIES 0x788180
#include "game/globals.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "wol/channelusers.h"
#include "wol/lists.h"
#include "wol/wdt.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

// The opaque tour map: only its address matters.
struct MapStandIn : RefCounted
{
};

// The option's two pure slots (named Value and Text since wave 23b, when
// the option classes were converted) answer nothing that matters here.
struct GameOptionStandIn : WorldDominationTour::GameOption
{
	int Value(rc_ptr<WDTTerritory> const &) const override { return 0; }
	WideWstring Text(rc_ptr<WDTTerritory> const &, WideWstring const & prefix) const override { return prefix; }
};

void TestCursors()
{
	DynamicVectorClass<MSSfxEntry *> sounds;
	sounds.Count = 3;
	SfxCursor cursor(&sounds, 2);
	Check("sfx: built", cursor.Vector == &sounds && cursor.Index == 2);
	Check("sfx: 2 of 3 valid", cursor.IsValid());
	cursor.Next();
	Check("sfx: 3 of 3 not", !cursor.IsValid() && cursor.Index == 3);
	cursor.Previous();
	cursor.Previous();
	Check("sfx: stepped back", cursor.Index == 1 && cursor.IsValid());
	// A negative Count compares as a huge one.
	sounds.Count = -1;
	cursor.Index = 1000;
	Check("sfx: negative count, unsigned", cursor.IsValid());
	// Index 0 stepped back wraps to the top of the unsigned range.
	sounds.Count = 3;
	cursor.Index = 0;
	cursor.Previous();
	Check("sfx: below 0 wraps", cursor.Index == 0xFFFFFFFFu && !cursor.IsValid());
	sounds.Count = 0;

	// A vector of reference pointers is not built here (its bodies need
	// rc_ptr's copy and compare, not converted): the cursor reads only the
	// Count, so zeroed storage of the vector's shape stands in.
	using Territories = DynamicVectorClass<rc_ptr<WorldDominationTour::Territory>>;
	alignas(Territories) static unsigned char raw[sizeof(Territories)] = {};
	auto & territories = *reinterpret_cast<Territories *>(raw);
	territories.Count = 1;
	auto * heap = new TerritoryCursor(&territories, 0);
	Check("territory: built", heap->Vector == &territories && heap->Index == 0 && heap->IsValid());
	heap->Next();
	Check("territory: next out", heap->Index == 1 && !heap->IsValid());
	heap->Previous();
	Check("territory: back", heap->Index == 0 && heap->IsValid());
	delete heap; // the deleting destructor (0x76F120)
	territories.Count = 0;

	DynamicVectorClass<MSAnim *> anims;
	anims.Count = 2;
	struct Anim : AnimCursor
	{
		Anim(DynamicVectorClass<MSAnim *> * vector) : AnimCursor(vector, 0)
		{
		}
	};
	AnimCursor * walker = new Anim(&anims);
	Check("anim: index 0 valid", walker->IsValid());
	walker->Next();
	walker->Next();
	Check("anim: index 2 of 2 not", walker->Index == 2 && !walker->IsValid());
	walker->Previous();
	Check("anim: back to 1", walker->Index == 1 && walker->IsValid());
	delete walker; // 0x76F140
	anims.Count = 0;
}

void TestPointers()
{
	GameOptionStandIn option;
	rc_ptr<WorldDominationTour::GameOption> optionPointer;
	optionPointer.Pointer = &option;
	Check("game option pointer", optionPointer.operator->() == &option);
	WorldDominationTour::Territory territory;
	rc_ptr<WorldDominationTour::Territory> territoryPointer;
	territoryPointer.Pointer = &territory;
	Check("territory pointer", territoryPointer.operator->() == &territory);
	MapStandIn map;
	rc_ptr<WorldDominationTour::Map> mapPointer;
	mapPointer.Pointer = &map;
	Check("map pointer: the same address",
		static_cast<void *>(mapPointer.operator->()) == static_cast<void *>(static_cast<RefCounted *>(&map)));
	optionPointer.Pointer = nullptr;
	territoryPointer.Pointer = nullptr;
	mapPointer.Pointer = nullptr;
	Check("the state's global", WOL::Current_WDT_State() == &WOL::CurrentWDTState);
}

WOL::TChannel Lobby(char const * name, int users)
{
	WOL::TChannel channel;
	std::strcpy(channel.name, name);
	channel.currentUsers = users;
	return channel;
}

void TestChooseOutsideTour()
{
	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.unknown_0C = 0;
	WOL::TChannel lobbies[4] = {Lobby("Lob_41_0", 30), Lobby("Lob_41_2", 5), Lobby("#other", 0), Lobby("Lob_41_3", 28)};
	WOL::LobbyChannels.Items = lobbies;
	WOL::LobbyChannels.Count = 4;
	WOL::LobbyChannels.Capacity = 4;

	// The lobby tried last, crowded or not without `full`.
	WOL::LobbyNumber = 0;
	Check("last tried: place 0", WOL::Choose_Best_Lobby(false) == 0 && WOL::LobbyNumber == 0);
	// With `full` it is passed over (30 users): the first with room,
	// Lob_41_2, whose number is kept.
	Check("full: the first with room", WOL::Choose_Best_Lobby(true) == 1 && WOL::LobbyNumber == 2);
	// Now Lob_41_2 is the one tried last.
	Check("full: then the last tried", WOL::Choose_Best_Lobby(true) == 1 && WOL::LobbyNumber == 2);
	// 25 users is room, 26 is not.
	lobbies[1].currentUsers = 25;
	Check("25 users: room", WOL::Choose_Best_Lobby(true) == 1);
	lobbies[1].currentUsers = 26;
	// No lobby with room: the least crowded full one (26 below 28 and 30),
	// its number taken.
	WOL::LobbyNumber = 9;
	Check("all full: the least crowded", WOL::Choose_Best_Lobby(true) == 1 && WOL::LobbyNumber == 2);
	// Ties keep the first (only fewer users replace it).
	lobbies[0].currentUsers = 26;
	WOL::LobbyNumber = 9;
	Check("all full: a tie keeps the first", WOL::Choose_Best_Lobby(true) == 0 && WOL::LobbyNumber == 0);
	// Not tried last and no `full`: the first quick lobby, whatever its
	// users; "#other" is not one.
	WOL::LobbyNumber = 9;
	Check("no full: the first quick lobby", WOL::Choose_Best_Lobby(false) == 0 && WOL::LobbyNumber == 0);
	// A number of two digits is read whole.
	std::strcpy(lobbies[0].name, "Lob_41_12");
	lobbies[0].currentUsers = 3;
	WOL::LobbyNumber = 9;
	Check("number 12", WOL::Choose_Best_Lobby(false) == 0 && WOL::LobbyNumber == 12);
	// Tried last by its full name: Lob_41_1 does not match Lob_41_12.
	WOL::LobbyNumber = 1;
	Check("Lob_41_1 is not Lob_41_12", WOL::Choose_Best_Lobby(false) == 0 && WOL::LobbyNumber == 12);
	// None listed: -1, the number kept.
	WOL::LobbyChannels.Count = 0;
	WOL::LobbyNumber = 4;
	Check("none: -1", WOL::Choose_Best_Lobby(true) == -1 && WOL::LobbyNumber == 4);
	// No quick lobby at all: -1.
	WOL::TChannel others[1] = {Lobby("#chat", 1)};
	WOL::LobbyChannels.Items = others;
	WOL::LobbyChannels.Count = 1;
	Check("no quick lobby: -1", WOL::Choose_Best_Lobby(false) == -1 && WOL::LobbyNumber == 4);

	WOL::LobbyChannels.Items = nullptr;
	WOL::LobbyChannels.Count = 0;
	WOL::LobbyChannels.Capacity = 0;
}

void Write(char const * name, char const * text)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

void TestChooseInTour()
{
	::mkdir("w22w_wdt.d", 0755);
	Check("tour: the directory", ::chdir("w22w_wdt.d") == 0);
	Write("WDTMAPMD.INI",
		"[Europe]\r\nTerritory03=EU3\r\n[NorthAmerica]\r\nTerritory03=NA3\r\n"
		"[EU3]\r\nName=Paris\r\n[NA3]\r\nName=Boston\r\n");

	static int destroyed = 0;
	struct Probe : WDTState
	{
		~Probe() override { ++destroyed; }
	};
	auto * const state = new Probe;
	state->Europe = 1;
	WOL::CurrentWDTState.Pointer = state;

	SessionClass::Instance.GameMode = 4;
	SessionClass::Instance.unknown_0C = 3;
	SessionClass::Instance.unknown_08 = 3;
	WOL::TChannel lobbies[2] = {Lobby("Lob_41_0", 2), Lobby("Lob_41_1", 2)};
	WOL::LobbyChannels.Items = lobbies;
	WOL::LobbyChannels.Count = 2;
	WOL::LobbyChannels.Capacity = 2;
	WideChar const berlin[] = u"Berlin";
	WideChar const paris[] = u"Paris";
	WideChar const parisNorth[] = u"Paris North";
	WOL::LobbyNames[0] = berlin;
	WOL::LobbyNames[1] = paris;

	// [Europe] Territory03 = EU3, its Name Paris: the lobby named Paris.
	WOL::LobbyNumber = 0;
	Check("tour: Paris's lobby", WOL::Choose_Best_Lobby(false) == 1 && WOL::LobbyNumber == 0);
	Check("tour: the name kept", Narrow(WOL::WDTTerritoryName) == "Paris");
	// Full (30 users) with `full`: judged by its channel name (not
	// Lob_41_0), then as a candidate: the least crowded territory lobby,
	// its number taken.
	lobbies[1].currentUsers = 30;
	Check("tour full: the candidate", WOL::Choose_Best_Lobby(true) == 1 && WOL::LobbyNumber == 1);
	// Full and named Lob_41_<LobbyNumber>: still no room, the same.
	Check("tour full again", WOL::Choose_Best_Lobby(true) == 1 && WOL::LobbyNumber == 1);
	// The second round goes by the territory's name as a prefix:
	// "Paris North" for Paris, with room.
	lobbies[1].currentUsers = 2;
	WOL::LobbyNames[1] = parisNorth;
	std::strcpy(lobbies[1].name, "Lob_41_7");
	WOL::LobbyNumber = 0;
	Check("tour: Paris North by prefix", WOL::Choose_Best_Lobby(false) == 1 && WOL::LobbyNumber == 7);
	// [NorthAmerica]: Boston, no lobby of that name: -1.
	state->Europe = 0;
	Check("tour: Boston, none", WOL::Choose_Best_Lobby(false) == -1 && Narrow(WOL::WDTTerritoryName) == "Boston");
	// A territory not in the file: the key is its own default section, the
	// name "A territory".
	SessionClass::Instance.unknown_08 = 41;
	Check("tour: unknown territory", WOL::Choose_Best_Lobby(false) == -1
		&& Narrow(WOL::WDTTerritoryName) == "A territory");
	// Past the eight names there is no name: no match (the executable
	// hands a null name to wcscmp: FIX WOLLobbyNamePast).
	WOL::LobbyNames[0] = nullptr;
	WOL::LobbyNames[1] = nullptr;
	if constexpr (Fixes::Enabled) {
		Check("tour: no names", WOL::Choose_Best_Lobby(false) == -1);
	}

	WOL::CurrentWDTState.Pointer = nullptr;
	delete state;
	Check("tour: the state's destructor", destroyed == 1);
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.unknown_0C = 0;
	SessionClass::Instance.unknown_08 = 0;
	WOL::LobbyChannels.Items = nullptr;
	WOL::LobbyChannels.Count = 0;
	WOL::LobbyChannels.Capacity = 0;
	std::remove("WDTMAPMD.INI");
	Check("tour: back out", ::chdir("..") == 0);
	::rmdir("w22w_wdt.d");
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	TestCursors();
	TestPointers();
	TestChooseOutsideTour();
	TestChooseInTour();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
