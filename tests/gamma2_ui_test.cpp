// Library Gamma 2 (Ares 0.2): the interface. DebugKeysEnabled= and
// TXT_COMMAND_DISABLED, the Dump AI Base Plan command, blank country texts,
// the start-up notice, time-stamped screenshots and ares.mix's strings.

#include "w10a_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "command/commandclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace W10a;

namespace {

bool SameText(char16_t const * left, char16_t const * right)
{
	if (left == nullptr || right == nullptr) {
		return false;
	}
	for (; *left != 0 && *left == *right; ++left, ++right) {
	}
	return *left == *right;
}

bool Has_Command(char const * name)
{
	for (int i = 0; i < CommandClass::Array.Count; ++i) {
		if (std::strcmp(CommandClass::Array.Items[i]->GetName(), name) == 0) {
			return true;
		}
	}
	return false;
}

void TestStrings()
{
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: its three, not 0.2's", Library::Gamma1::Default_String("GUI:UrbanAreas") != nullptr
		&& Library::Gamma1::Default_String("TXT_COMMAND_DISABLED") == nullptr);
	Check("gamma1: its notice", SameText(Library::Gamma1::Start_Notice(),
		u"Gamma 1 (Ares 0.1) is active. This is a test version."));
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: the thirteen", Library::Gamma1::Default_String("Name:Desert") != nullptr
		&& SameText(Library::Gamma1::Default_String("txt_command_disabled"), u"The %s command is not available.")
		&& SameText(Library::Gamma1::Default_String("STT:PlayerColorCharcoal"), u"Choose this to be dark grey.")
		&& SameText(Library::Gamma1::Default_String("GUI:PlayMission"), u"Play"));
	Check("gamma2: its notice", SameText(Library::Gamma1::Start_Notice(), u"Gamma 2 (Ares 0.2) is active."));
	Library::Clear();
	Check("cleared: none", Library::Gamma1::Default_String("GUI:PlayMission") == nullptr
		&& Library::Gamma1::Start_Notice() == nullptr);
}

void TestScreenshots()
{
	char name[0x40];
	Library::Clear(); // a clear drops a test's stamp
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: numbered", Library::Gamma1::Screenshot_Name(name, sizeof name, 2)
		&& std::strcmp(name, "SCRN0002.bmp") == 0);
	Library::Select(Library::Id::Gamma2);
	Library::Gamma1::Set_Stamp("20261213-120000");
	Check("gamma2: the stamp", Library::Gamma1::Screenshot_Name(name, sizeof name, 0)
		&& std::strcmp(name, "SCRN.20261213-120000.bmp") == 0);
	Check("gamma2: taken, a number after it", Library::Gamma1::Screenshot_Name(name, sizeof name, 3)
		&& std::strcmp(name, "SCRN.20261213-120000.3.bmp") == 0);
	Library::Clear();
	Check("cleared: gamemd's", !Library::Gamma1::Screenshot_Name(name, sizeof name, 0));
	Library::Gamma1::Set_Stamp(nullptr);
}

void TestBlank()
{
	Library::Clear();
	Check("gamemd: darkened", !Library::Gamma2::Blank_Text(u"") && !Library::Gamma2::Blank_Text(nullptr));
	Library::Select(Library::Id::Gamma2);
	Check("gamma2: empty, none or blanks", Library::Gamma2::Blank_Text(u"") && Library::Gamma2::Blank_Text(nullptr)
		&& Library::Gamma2::Blank_Text(u"  \t "));
	Check("gamma2: a text is darkened", !Library::Gamma2::Blank_Text(u" Brief "));
	Library::Clear();
}

void TestDebugKeys()
{
	// A font whose every character is glyph 1, 4 pixels wide, and an empty
	// string table (the label answered by Gamma 2's default).
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[32] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static CSFLabel noLabel{};
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedCount = StringTable::LabelCount;
	StringTable::Labels = &noLabel;
	StringTable::LabelCount = 0;
	MessageListClass & list = MessageListClass::Instance;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);

	CCINIClass rules;
	rules.WriteString("GlobalControls", "DebugKeysEnabled", "no");
	CCINIClass map;
	map.WriteString("GlobalControls", "DebugKeysEnabled", "no");
	CCINIClass * const oldRules = CCINIClass::INI_Rules;
	CCINIClass::INI_Rules = &rules;

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_General(&map);
	Check("a map's key: not read", !Library::Gamma2::Debug_Key_Refused(u"Map Snapshot")
		&& list.MessageList == nullptr);
	Library::Read_General(&rules);
	Check("refused", Library::Gamma2::Debug_Key_Refused(u"Map Snapshot"));
	TextLabelClass const * line = list.MessageList;
	Check("the message, the command named", line != nullptr
		&& SameText(line->Text, u"The Map Snapshot command is not available."));
	int const white = ColorScheme::FindIndex("White", 0x35);
	int const grey = ColorScheme::FindIndex("LightGrey", 0x35);
	int const expected = white >= 0 ? white : (grey >= 0 ? grey : 0);
	Check("white, as a message", line != nullptr && line->ColorSchemeIndex == expected
		&& line->Style == (0x4046u | 0x8000u));

	// The commands themselves: refused, nothing else done.
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	HouseTypeClass country;
	HouseClass player;
	player.Type = &country;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	player.IsHumanPlayer = true;
	Library::Gamma1::Assume_Control();
	Check("AI control refused: still the player's", player.IsControlledByHuman() && list.MessageList != nullptr);
	HouseClass::CurrentPlayer = oldPlayer;

	Library::Gamma1::Set_Stamp(nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: never refused", !Library::Gamma2::Debug_Key_Refused(u"Map Snapshot"));
	Library::Select(Library::Id::Gamma2);
	Check("cleared: yes again", !Library::Gamma2::Debug_Key_Refused(u"Map Snapshot"));
	rules.WriteString("GlobalControls", "DebugKeysEnabled", "yes");
	Library::Read_General(&rules);
	Check("yes: allowed", !Library::Gamma2::Debug_Key_Refused(u"Dump Type Data"));

	// The command list: the base plan dump with Gamma 2 only.
	int const before = CommandClass::Array.Count;
	Library::Gamma1::Add_Commands();
	// Without -AI-CONTROL no AI control (gamma2_switches_test).
	Check("gamma2: four commands, the base plan's among them", CommandClass::Array.Count == before + 4
		&& Has_Command("AresDumpAIBasePlan") && !Has_Command("AresAIControl"));
	while (CommandClass::Array.Count > before) {
		CommandClass * const made = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete made;
	}
	Library::Select(Library::Id::Gamma1);
	Library::Gamma1::Add_Commands();
	Check("gamma1: four", CommandClass::Array.Count == before + 4 && !Has_Command("AresDumpAIBasePlan"));
	while (CommandClass::Array.Count > before) {
		CommandClass * const made = CommandClass::Array.Items[CommandClass::Array.Count - 1];
		CommandClass::Array.RemoveItem(CommandClass::Array.Count - 1);
		delete made;
	}

	Library::Clear();
	CCINIClass::INI_Rules = oldRules;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedCount;
	BitFont::Instance = savedFont;
}

} // namespace

int main()
{
	static World world;
	TestStrings();
	TestScreenshots();
	TestBlank();
	TestDebugKeys();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
