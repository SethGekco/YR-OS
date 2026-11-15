// A modem game's lost connection (wave 19a, network pass:
// SessionClass::Destroy_Null_Connection 0x5F0180): three houses, "alpha"
// (the player, human), "beta" and "gamma" (human players at the other end
// of the cable) and the node names of the two others. Nothing when one
// player is left or the house is a computer one; otherwise the line for
// the error (0 "left", 1 "lost"; -1 shuts the null-modem connection down,
// no line), the house's node name deleted, the house handed to the
// computer (the seam 0x50A5C0, answered here) and, when the count drops to
// one, the "just you" line. The lines go in the colour of the house's
// country for MessageDelay minutes (0.5 here: 450 frames). Expected values
// by hand from the disassembly.
// VERIFIES 0x5F0180
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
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

HouseClass * Houses[3] = {};
std::vector<HouseClass *> Handed; // the houses given to the computer (0x50A5C0)

// A font with a glyph for a .. z and the space, as tests/w18m_housedefeat_test.cpp.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 4] = {4, 0, 0, 0, 3, 0, 0, 0};
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

// The string table: the three labels the function asks for.
void Load_Strings()
{
	static char const * const labels[3] = {"TXT_CONNECTION_LOST", "TXT_JUST_YOU_AND_ME", "TXT_LEFT_GAME"};
	static char16_t const * const texts[3] = {u"%s lost", u"just you", u"%s left"};
	StringTable::Labels = new CSFLabel[3]{};
	StringTable::Values = new WideChar *[3];
	StringTable::ExtraValues = new char *[3];
	for (int i = 0; i < 3; ++i) {
		std::strcpy(StringTable::Labels[i].Name, labels[i]);
		StringTable::Labels[i].NumValues = 1;
		StringTable::Labels[i].FirstValueIndex = i;
		std::size_t length = 0;
		while (texts[i][length] != 0) {
			++length;
		}
		StringTable::Values[i] = new WideChar[length + 1];
		for (std::size_t c = 0; c <= length; ++c) {
			StringTable::Values[i][c] = texts[i][c];
		}
		StringTable::ExtraValues[i] = nullptr;
	}
	StringTable::LabelCount = 3;
	StringTable::ValueCount = 3;
	StringTable::IsLoaded = true;
}

void Copy(WideChar * out, char16_t const * name)
{
	for (int i = 0;; ++i) {
		out[i] = name[i];
		if (name[i] == 0) {
			break;
		}
	}
}

bool Same(WideChar const * text, char16_t const * expected)
{
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (expected[i] == 0) {
			return true;
		}
	}
}

std::vector<TextLabelClass *> Lines()
{
	std::vector<TextLabelClass *> lines;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		lines.push_back(static_cast<TextLabelClass *>(label));
	}
	return lines;
}

void Clear_Messages()
{
	MessageListClass::Instance.Init(10, 20, 4, 100, 0, 5, 5, 0, 0, 0, 2000);
}

void Add_Node(char16_t const * name)
{
	NodeNameType * const node = new NodeNameType();
	Copy(node->Name, name);
	NodeNameType::Array.AddItem(node);
}

bool Node_Names(std::vector<char16_t const *> const & names)
{
	if (NodeNameType::Array.Count != static_cast<int>(names.size())) {
		return false;
	}
	for (int i = 0; i < NodeNameType::Array.Count; ++i) {
		if (!Same(NodeNameType::Array.Items[i]->Name, names[static_cast<std::size_t>(i)])) {
			return false;
		}
	}
	return true;
}

void TestNothing()
{
	SessionClass & session = SessionClass::Instance;
	Clear_Messages();
	Handed.clear();
	session.MPlayerCount = 1;
	SessionClass::Destroy_Null_Connection(1, 0);
	Check("one player: nothing", Lines().empty() && Handed.empty() && session.MPlayerCount == 1);

	session.MPlayerCount = 3;
	Houses[2]->IsHumanPlayer = false;
	SessionClass::Destroy_Null_Connection(2, 1);
	Check("a computer house: nothing", Lines().empty() && Handed.empty() && session.MPlayerCount == 3
		&& Node_Names({u"beta", u"gamma"}));
	Houses[2]->IsHumanPlayer = true;
}

void TestLeft()
{
	SessionClass & session = SessionClass::Instance;
	Clear_Messages();
	Handed.clear();
	session.MPlayerCount = 3;
	SessionClass::Destroy_Null_Connection(1, 0);
	std::vector<TextLabelClass *> const lines = Lines();
	Check("left: one line", lines.size() == 1);
	if (lines.size() == 1) {
		Check("left: the text", Same(lines[0]->Text, u"beta left"));
		Check("left: the country's colour", lines[0]->ColorSchemeIndex == 9);
		// 1000 on the stopwatch plus 0.5 minutes of 900 frames.
		Check("left: the deadline", reinterpret_cast<std::intptr_t>(lines[0]->UserData1) == 1450);
	}
	Check("left: the node name gone", Node_Names({u"gamma"}));
	Check("left: the house to the computer", Handed.size() == 1 && Handed[0] == Houses[1]);
	Check("left: one player fewer", session.MPlayerCount == 2);
}

void TestLost()
{
	SessionClass & session = SessionClass::Instance;
	Clear_Messages();
	Handed.clear();
	session.MPlayerCount = 2;
	SessionClass::Destroy_Null_Connection(2, 1);
	std::vector<TextLabelClass *> const lines = Lines();
	Check("lost, the last one: two lines", lines.size() == 2);
	if (lines.size() == 2) {
		Check("lost: the text", Same(lines[0]->Text, u"gamma lost"));
		Check("lost: just the two of us", Same(lines[1]->Text, u"just you") && lines[1]->ColorSchemeIndex == 9);
	}
	Check("lost: the node name gone", Node_Names({}));
	Check("lost: the house to the computer", Handed.size() == 1 && Handed[0] == Houses[2]);
	Check("lost: one player left", session.MPlayerCount == 1);
}

void TestShutdown()
{
	SessionClass & session = SessionClass::Instance;
	Add_Node(u"beta");
	Add_Node(u"gamma");
	Clear_Messages();
	Handed.clear();
	session.MPlayerCount = 3;
	NullModemClass::Instance.SerialBuffer = static_cast<char *>(::operator new(16));
	SessionClass::Destroy_Null_Connection(1, -1);
	Check("-1: the connection shut down", NullModemClass::Instance.SerialBuffer == nullptr);
	Check("-1: no line", Lines().empty());
	Check("-1: the node name gone, the house handed over", Node_Names({u"gamma"}) && Handed.size() == 1
		&& Handed[0] == Houses[1] && session.MPlayerCount == 2);

	// Another error: no line, the rest as for the others.
	Handed.clear();
	SessionClass::Destroy_Null_Connection(2, 7);
	Check("7: no line but the last one", Lines().size() == 1 && Same(Lines()[0]->Text, u"just you"));
	Check("7: handed over", Handed.size() == 1 && Handed[0] == Houses[2] && session.MPlayerCount == 1
		&& Node_Names({}));
}

} // namespace

int main()
{
	Pending::Handler computer{0x50A5C0, [](HouseClass * house) { Handed.push_back(house); }};
	static RulesClass rules;
	rules.MessageDelay = 0.5;
	RulesClass::Instance = &rules;
	static BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	Load_Strings();
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 1000;

	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	country->ColorSchemeIndex = 9;
	char16_t const * const names[3] = {u"alpha", u"beta", u"gamma"};
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = country;
		Houses[i]->ColorSchemeIndex = 5 + i; // not the colour used
		Houses[i]->IsHumanPlayer = true;
		Copy(Houses[i]->UIName, names[i]);
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = Houses[0];
	Add_Node(u"beta");
	Add_Node(u"gamma");

	TestNothing();
	TestLeft();
	TestLost();
	TestShutdown();

	Clear_Messages();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass::Instance = nullptr;
	BitFont::Instance = nullptr;
	SessionClass::Instance.MPlayerCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
