// The online game options text (wave 21w, WOL pass): the header (the
// seed, the two game speeds, money, units, the five flags, the mode, the
// campaign difficulty, the packed description, the most players, the
// session's +0x8D0 and +0x8CC, the scenario's file and the +0x8AA text;
// ':'), then the players' part: each node's name, country, colour, start
// and team (Random as -2), and in hexadecimal its row's first four node
// address bytes, firewall word and +0x2FF8 word (0 for a node in no row;
// rows matched by name without case, empty rows skipped under the fixes),
// the last ',' made ':', then "@:" and the eight computer slots. No nodes:
// "@:" at once, and a long file name cut at the caller's 0x208 bytes (both
// under the fixes only: WOLOptionsTextNoNodes, WOLOptionsTextBound).
// The packing 0x7B82E0 is Wstring::PackedFromWide (a seam answered
// "packed" until wave 22w): the expected texts carry its packing of the
// description "Map!".
// Expected values by hand from the disassembly.
// VERIFIES 0x77E430
#include "game/gameoptionsclass.h"
#include "ipx/ipxaddressclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/wstring.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "wol/options.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A check of the text made, which is printed when it differs.
void Check_Text(char const * what, char const * made, std::string const & expected)
{
	if (made != expected) {
		std::printf("FAIL %s\n  made     %s\n  expected %s\n", what, made, expected.c_str());
		++failures;
	}
}

void Name(WideChar * out, char16_t const * name)
{
	std::size_t i = 0;
	for (; name[i] != 0; ++i) {
		out[i] = name[i];
	}
	out[i] = 0;
}

void Set(NodeNameType & node, char16_t const * name, int country, int color, int start, int team)
{
	Name(node.Name, name);
	node.SetCountry(country);
	node.SetColor(color);
	node.SetStartPoint(start);
	node.SetTeam(team);
}

// Slot 0 1, 2, 3, 4, 5; the others no computer (difficulty 0, country and
// colour -1, start 0, allies 0).
std::string const Slots = "1,2,3,4,5,0,-1,-1,0,0,0,-1,-1,0,0,0,-1,-1,0,0,0,-1,-1,0,0,0,-1,-1,0,0,0,-1,-1,0,0,"
	"0,-1,-1,0,0,";

void TestOptions()
{
	Wstring const packing = Wstring::PackedFromWide(WideWstring(u"Map!"));
	std::string const packed = packing.PeekBuffer() != nullptr ? packing.PeekBuffer() : "";
	SessionClass & session = SessionClass::Instance;
	GameOptionsType & config = session.Config;
	Unsorted::Seed = 12345;
	GameOptionsClass::Instance.GameSpeed = 4;
	GameOptionsClass::Instance.CampDifficulty = 1;
	config.GameSpeed = 2;
	config.Money = 10000;
	config.UnitCount = 5;
	config.ShortGame = true;
	config.SWAllowed = false;
	config.BuildOffAlly = true;
	config.MCVRedeploy = true;
	config.Crates = false;
	config.MPModeIndex = 3;
	std::memcpy(config.MapDescription, u"Map!", sizeof(u"Map!"));
	session.ScenarioMaxPlayers = 4;
	session.unknown_8D0 = true;
	session.unknown_8CC = 7;
	std::strcpy(session.ScenarioFilename, "map.yrm");
	for (int slot = 1; slot < 8; ++slot) {
		config.AISlots.Difficulties[slot] = 0;
		config.AISlots.Countries[slot] = -1;
		config.AISlots.Colors[slot] = -1;
		config.AISlots.Starts[slot] = 0;
		config.AISlots.Allies[slot] = 0;
	}
	config.AISlots.Difficulties[0] = 1;
	config.AISlots.Countries[0] = 2;
	config.AISlots.Colors[0] = 3;
	config.AISlots.Starts[0] = 4;
	config.AISlots.Allies[0] = 5;

	// No nodes: the players' part is "@:" and the slots (FIX
	// WOLOptionsTextNoNodes: the executable writes its ':' into the byte
	// before OptionsPlayerText).
	char text[0x208] = {};
	std::string const header = "12345,4,2,10000,5,1,0,1,1,0,3,1," + packed + ",4,1,7,map.yrm,:";
	if constexpr (Fixes::Enabled) {
		WOL::Options_Text(text);
		Check_Text("no nodes", text, header + "@:" + Slots);
		Check_Text("no nodes: the players' part", WOL::OptionsPlayerText, "@:" + Slots);
		Check("the description packed", !packed.empty() && std::string(text).find(packed) != std::string::npos);
	}

	// Three nodes: Me in row 0, Bob in row 2 (its row's node named "BOB"),
	// Cy in no row; row 1 empty.
	NodeNameType me{};
	NodeNameType bob{};
	NodeNameType cy{};
	NodeNameType bobRow{};
	Set(me, u"Me", 1, 2, 3, 0);
	Set(bob, u"Bob", NodeNameType::Random, 5, NodeNameType::Random, 1);
	Set(cy, u"Cy", 0, 0, 0, 0);
	Name(bobRow.Name, u"BOB");
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&bob);
	NodeNameType::Array.AddItem(&cy);
	// Without the fixes every row holds a node (the executable reads an
	// empty row's name through null: FIX WOLOptionsTextNullRow), as the
	// game's open slots do; a name no node has.
	NodeNameType open{};
	Name(open.Name, u"Open");
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = Fixes::Enabled ? nullptr : &open;
	}
	session.PlayerRowNodes[0] = &me;
	session.PlayerRowNodes[2] = &bobRow;
	unsigned char const meNode[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
	std::memcpy(session.unknown_2994[0].NodeAddress, meNode, sizeof(meNode));
	unsigned char const bobNode[6] = {1, 0, 0, 0, 9, 9};
	std::memcpy(session.unknown_2994[2].NodeAddress, bobNode, sizeof(bobNode));
	session.PlayerFirewall[0] = 0xAB;
	session.PlayerFirewall[2] = 0;
	std::memset(text, 0, sizeof(text));
	WOL::Options_Text(text);
	std::string const players = "Me,1,2,3,0,44332211,ab,0,Bob,-2,5,-2,1,1,0,0,Cy,0,0,0,0,0,0,0:@:" + Slots;
	Check_Text("players", text, header + players);
	Check_Text("the players' part kept", WOL::OptionsPlayerText, players);

	// A file name of 0x201 characters: the text cut at 0x207 characters
	// (FIX WOLOptionsTextBound: the executable's sprintf writes past).
	if constexpr (Fixes::Enabled) {
		std::memset(session.ScenarioFilename, 'a', 0x201);
		session.ScenarioFilename[0x201] = 0;
		std::memset(text, 0, sizeof(text));
		WOL::Options_Text(text);
		std::string const start = "12345,4,2,10000,5,1,0,1,1,0,3,1," + packed + ",4,";
		Check("cut at the buffer", std::strlen(text) == 0x207 && std::string(text, start.size()) == start);
	}

	NodeNameType::Array.Clear();
	for (NodeNameType *& node : session.PlayerRowNodes) {
		node = nullptr;
	}
}

} // namespace

int main()
{
	TestOptions();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
