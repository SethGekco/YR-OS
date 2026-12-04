// The small functions wave 25b's lower-range fork converted (the
// co-operative campaign, the CD list, the dialog helpers, the check list,
// the graphic menu): the check list's marks, the menu's names, items and
// lookups, the setup dialog's accept marks, the campaign's hex digits,
// name decoding and players' choices, the score screens' line sorts and
// their plain destructors, the dialog helpers' row and choice lookups
// (an unknown control is row -1: the first free choice), the CD list's
// constructor and destructor and the CD drive manager's destructor (both
// destructors pin their Instance's exit routines, 0x479700 and 0x4E8110). Expected values by hand from the
// disassembly. The lists are `*new` and never deleted.
// VERIFIES 0x488450
// VERIFIES 0x488480
// VERIFIES 0x4F2680
// VERIFIES 0x4F2800
// VERIFIES 0x4F2690
// VERIFIES 0x4F26E0
// VERIFIES 0x4F2770
// VERIFIES 0x46D400
// VERIFIES 0x46D430
// VERIFIES 0x46D460
// VERIFIES 0x46D480
// VERIFIES 0x46D490
// VERIFIES 0x49B450
// VERIFIES 0x49B540
// VERIFIES 0x49D0C0
// VERIFIES 0x49D0F0
// VERIFIES 0x46DC90
// VERIFIES 0x46DC50
// VERIFIES 0x471400
// VERIFIES 0x46D350
// VERIFIES 0x470C30
// VERIFIES 0x4E5B40
// VERIFIES 0x4E3380
// VERIFIES 0x4E3440
// VERIFIES 0x4E44E0
// VERIFIES 0x4E5000
// VERIFIES 0x479710
// VERIFIES 0x479730
// VERIFIES 0x479700
// VERIFIES 0x4E6140
// VERIFIES 0x4E8110
#include "bitfont/bitfont.h"
#include "cddrive/cd.h"
#include "cddrive/cddrivemanagerclass.h"
#include "coopcamp/campscore.h"
#include "coopcamp/coopcampaignclass.h"
#include "coopcamp/coopcampdialog.h"
#include "graphicmenu/graphicmenu.h"
#include "graphics/shpstruct.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/checklistclass.h"
#include "ui/gdlgsupp.h"
#include "ui/netshare.h"

#include <climits>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// --- the check list ------------------------------------------------------------

SHPStruct upShape{0, 8, 6, 1};
SHPStruct downShape{0, 10, 5, 1};

void TestCheckList()
{
	// The list's line height comes from the game font (4 high: lines of 3).
	static BitFont font;
	font.LineHeight = 4;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;

	CheckListClass & empty = *new CheckListClass(3, 0, 0, 60, 31, 0, &upShape, &downShape);
	empty.NeedsRedraw = false;
	empty.SetChecked(0, true);
	Check("check list: no lines, nothing", !empty.IsChecked(0) && !empty.NeedsRedraw);

	CheckListClass & check = *new CheckListClass(4, 0, 0, 60, 31, 0, &upShape, &downShape);
	check.AddItem(u"one");
	check.AddItem(u"two");
	check.AddItem(u"three");
	check.NeedsRedraw = false;
	check.SetChecked(1, true);
	Check("check list: line 1 checked and redrawn", check.IsChecked(1) && !check.IsChecked(0) && !check.IsChecked(2)
		&& check.NeedsRedraw);
	check.NeedsRedraw = false;
	check.SetChecked(1, true);
	Check("check list: the same mark, no redraw", check.IsChecked(1) && !check.NeedsRedraw);
	check.SetChecked(1, false);
	Check("check list: unchecked, redrawn", !check.IsChecked(1) && check.NeedsRedraw);
	// ListClass::GetItem (0x557AC0) answers the last line past the count.
	check.SetChecked(9, true);
	Check("check list: past the count, the last line", check.IsChecked(2) && check.IsChecked(9) && !check.IsChecked(0));
	BitFont::Instance = savedFont;
}

// --- the graphic menu ---------------------------------------------------------

// An item on the columns [Low, High) that handles one key.
class ZoneItem : public GraphicMenuItem
{
public:
	ZoneItem(int id, int low, int high, unsigned key) : GraphicMenuItem(id), Low(low), High(high), Key(key) {}
	bool Handles_Key(unsigned key) override { return key == Key; }
	bool Contains(Point2D const & point) override { return point.X >= Low && point.X < High; }
	int Low;
	int High;
	unsigned Key;
};

void TestMenu()
{
	GraphicMenu & menu = *new GraphicMenu; // never deleted: its destructor fills the screen surfaces
	menu.Set_Theme(Wstring("Peace"));
	menu.Set_Background_Name(Wstring("Back.PCX"));
	Check("menu: the names", menu.ThemeName == "Peace" && menu.BackgroundName == "Back.PCX");

	Check("menu: no items, none found", menu.Item_At(Point2D{1, 1}) == nullptr && menu.Item_For_Key('a') == nullptr);

	auto * const a = new ZoneItem(1, 0, 10, 'a');
	auto * const b = new ZoneItem(2, 5, 20, 'b');
	auto * const c = new ZoneItem(3, 30, 40, 'a');
	menu.Add_Item(a);
	menu.Add_Item(b);
	menu.Add_Item(c);
	Check("menu: three items appended", menu.Items.Count == 3 && menu.Items.Items[0] == a && menu.Items.Items[2] == c);
	Check("menu: the first item at a point", menu.Item_At(Point2D{7, 0}) == a && menu.Item_At(Point2D{15, 0}) == b
		&& menu.Item_At(Point2D{35, 0}) == c && menu.Item_At(Point2D{25, 0}) == nullptr);
	Check("menu: the first item for a key", menu.Item_For_Key('a') == a && menu.Item_For_Key('b') == b
		&& menu.Item_For_Key('z') == nullptr);

	// The in-line AddItem: a full list that may not grow drops the item.
	GraphicMenu & lent = *new GraphicMenu;
	static GraphicMenuItem * room[2] = {a, b};
	lent.Items.Items = room;
	lent.Items.Capacity = 2;
	lent.Items.Count = 2;
	lent.Items.IsAllocated = false;
	lent.Add_Item(c);
	Check("menu: a full lent list, dropped", lent.Items.Count == 2 && lent.Items.Items == room);
	GraphicMenu & fixed = *new GraphicMenu;
	fixed.Items.CapacityIncrement = 0;
	fixed.Add_Item(c);
	Check("menu: no growth, dropped", fixed.Items.Count == 0 && fixed.Items.Items == nullptr);
	lent.Items.Count = 1;
	lent.Add_Item(c);
	Check("menu: room in the lent list", lent.Items.Count == 2 && room[1] == c);
}

// --- the setup dialog's accept marks -------------------------------------------

bool Marks(char const (&expected)[9])
{
	for (int row = 0; row < 8; ++row) {
		if (CoopCampaignDialog::Accepted[row] != (expected[row] == '1')) {
			return false;
		}
	}
	return true;
}

void TestAccepts()
{
	using namespace CoopCampaignDialog;
	Reset_Accepts(3);
	Check("accepts: all set, the first three cleared", Marks("00011111"));
	Reset_Accepts(0);
	Check("accepts: all set", Marks("11111111") && All_Accepted());
	Reset_Accepts(-2);
	Check("accepts: a negative count, all set", Marks("11111111"));
	if constexpr (Fixes::Enabled) {
		Reset_Accepts(20);
		Check("FIX accepts: a count past 8, the eight cleared", Marks("00000000"));
	}

	Reset_Accepts(0);
	Set_Accepted(5, false);
	Check("accepts: row 5 cleared", Marks("11111011") && !Is_Accepted(5) && Is_Accepted(4) && !All_Accepted());
	Set_Accepted(5, true);
	Set_Accepted(7, false);
	Check("accepts: the last row cleared", !All_Accepted() && !Is_Accepted(7));
	Set_Accepted(7, true);
	Check("accepts: all again", All_Accepted());
	if constexpr (Fixes::Enabled) {
		Set_Accepted(8, false);
		Set_Accepted(-1, false);
		Check("FIX accepts: rows outside, nothing", Marks("11111111") && !Is_Accepted(8) && !Is_Accepted(-1));
	}

	static NodeNameType player;
	static NodeNameType other;
	static NodeNameType open;
	NodeNameType * const openSlot = NetShare::OpenSlot;
	NetShare::OpenSlot = &open;
	NodeNameType *(&rows)[8] = SessionClass::Instance.PlayerRowNodes;
	NodeNameType * const saved[8] = {rows[0], rows[1], rows[2], rows[3], rows[4], rows[5], rows[6], rows[7]};
	NodeNameType * const pattern[8] = {&player, nullptr, &open, &other, nullptr, nullptr, nullptr, &player};
	for (int row = 0; row < 8; ++row) {
		rows[row] = pattern[row];
	}
	Reset_Accepts(0);
	Clear_Player_Accepts();
	Check("accepts: the players' rows cleared", Marks("01101110"));
	for (int row = 0; row < 8; ++row) {
		rows[row] = saved[row];
	}
	NetShare::OpenSlot = openSlot;
}

// --- the campaign's names and choices -----------------------------------------

void TestCampaign()
{
	Check("hex: digits", CoopCampaignClass::HexValue('0') == 0 && CoopCampaignClass::HexValue('9') == 9);
	Check("hex: letters", CoopCampaignClass::HexValue('a') == 10 && CoopCampaignClass::HexValue('f') == 15
		&& CoopCampaignClass::HexValue('A') == 10 && CoopCampaignClass::HexValue('F') == 15);
	Check("hex: the neighbours, 0", CoopCampaignClass::HexValue('/') == 0 && CoopCampaignClass::HexValue(':') == 0
		&& CoopCampaignClass::HexValue('`') == 0 && CoopCampaignClass::HexValue('g') == 0
		&& CoopCampaignClass::HexValue('@') == 0 && CoopCampaignClass::HexValue('G') == 0
		&& CoopCampaignClass::HexValue(static_cast<char>(0xB0)) == 0);

	auto Decodes = [](char const * text, char const * expected) {
		char * const out = CoopCampaignClass::DecodeName(text);
		return out == CoopCampaignClass::DecodedName && std::strcmp(out, expected) == 0;
	};
	Check("decode: plain", Decodes("Alice", "Alice"));
	Check("decode: a space", Decodes("AB=20C", "AB C"));
	Check("decode: both cases", Decodes("=4a=4A", "JJ"));
	Check("decode: a trailing =", Decodes("x=", "x"));
	Check("decode: one digit", Decodes("=4", "\x04"));
	Check("decode: a bad digit is 0", Decodes("=g1", "\x01"));
	Check("decode: empty", Decodes("", "") && Decodes("=", ""));

	CoopCampaignClass coop;
	int house = 11;
	int color = 12;
	Check("choices: none before a campaign", !coop.GetPlayer1Choices(&house, &color)
		&& !coop.GetPlayer2Choices(&house, &color) && house == 11 && color == 12);
	coop.IsSet = true;
	coop.Player1House = 3;
	coop.Player1Color = 5;
	coop.Player2House = 1;
	coop.Player2Color = 7;
	Check("choices: player 1", coop.GetPlayer1Choices(&house, &color) && house == 3 && color == 5);
	Check("choices: player 2", coop.GetPlayer2Choices(&house, &color) && house == 1 && color == 7);
}

// --- the score screens ---------------------------------------------------------

void TestScores()
{
	CampaignScoreType low{};
	CampaignScoreType high{};
	low.Score[0] = INT_MIN;
	high.Score[0] = INT_MAX;
	CampaignScoreType * const pLow = &low;
	CampaignScoreType * const pHigh = &high;
	Check("compare: higher first", CampaignScoreClass::Compare_Lines(&pLow, &pHigh) == 1
		&& CampaignScoreClass::Compare_Lines(&pHigh, &pLow) == -1
		&& CampaignScoreClass::Compare_Lines(&pLow, &pLow) == 0);

	SessionClass & session = SessionClass::Instance;
	int const count = session.ScoreCount;
	session.Scores[0].Score[0] = 4;
	session.Scores[1].Score[0] = 9;
	session.Scores[2].Score[0] = 6;
	session.ScoreCount = 3;
	CampaignScoreClass::Sort_Lines();
	Check("score lines: sorted by score", CampaignScoreClass::Lines[0] == &session.Scores[1]
		&& CampaignScoreClass::Lines[1] == &session.Scores[2] && CampaignScoreClass::Lines[2] == &session.Scores[0]);
	session.ScoreCount = 1;
	session.Scores[0].Score[0] = 1;
	CampaignScoreClass::Lines[1] = nullptr;
	CampaignScoreClass::Sort_Lines();
	Check("score lines: one line, set", CampaignScoreClass::Lines[0] == &session.Scores[0]
		&& CampaignScoreClass::Lines[1] == nullptr);
	session.ScoreCount = 0;
	CampaignScoreClass::Lines[0] = &high;
	CampaignScoreClass::Sort_Lines();
	Check("score lines: none, untouched", CampaignScoreClass::Lines[0] == &high);
	session.ScoreCount = count;

	CampaignScoreType a{};
	CampaignScoreType b{};
	CampaignScoreType c{};
	a.Score[0] = 1;
	b.Score[0] = 7;
	c.Score[0] = 3;
	CampaignEndScoreClass::Lines[0] = &a;
	CampaignEndScoreClass::Lines[1] = &b;
	CampaignEndScoreClass::Lines[2] = &c;
	int const listCount = CampaignEndScoreClass::ListCount;
	CampaignEndScoreClass::ListCount = 2;
	CampaignEndScoreClass::Sort_Lines();
	Check("end lines: two sorted", CampaignEndScoreClass::Lines[0] == &b && CampaignEndScoreClass::Lines[1] == &a
		&& CampaignEndScoreClass::Lines[2] == &c);
	CampaignEndScoreClass::ListCount = 3;
	CampaignEndScoreClass::Sort_Lines();
	Check("end lines: three sorted", CampaignEndScoreClass::Lines[0] == &b && CampaignEndScoreClass::Lines[1] == &c
		&& CampaignEndScoreClass::Lines[2] == &a);
	CampaignEndScoreClass::Lines[0] = &a;
	CampaignEndScoreClass::Lines[1] = &b;
	CampaignEndScoreClass::ListCount = 1;
	CampaignEndScoreClass::Sort_Lines();
	Check("end lines: one, untouched", CampaignEndScoreClass::Lines[0] == &a && CampaignEndScoreClass::Lines[1] == &b);
	CampaignEndScoreClass::ListCount = listCount;

	// The plain destructors (0x46D350, 0x470C30) only put their vtable
	// back: called in place, the statics the constructors set stay.
	alignas(CampaignScoreClass) static unsigned char scoreRoom[sizeof(CampaignScoreClass)];
	auto * const score = new (scoreRoom) CampaignScoreClass;
	score->~CampaignScoreClass();
	alignas(CampaignEndScoreClass) static unsigned char endRoom[sizeof(CampaignEndScoreClass)];
	auto * const end = new (endRoom) CampaignEndScoreClass;
	end->~CampaignEndScoreClass();
	Check("score screens: the destructors keep the statics", CampaignEndScoreClass::unknown_89E008 == -1
		&& CampaignEndScoreClass::ListCount == 0);
}

// --- the team choices and the CD list ------------------------------------------

void TestChoicesAndDrives()
{
	Check("rows of column E", GDlgSupp::RowOfControlE(0x6DA) == 0 && GDlgSupp::RowOfControlE(0x6DD) == 3
		&& GDlgSupp::RowOfControlE(0x6E1) == 7 && GDlgSupp::RowOfControlE(0x6E2) == -1
		&& GDlgSupp::RowOfControlE(0x6D9) == -1);
	Check("ping ids", GDlgSupp::PingId(0) == 0x754 && GDlgSupp::PingId(4) == 0x758 && GDlgSupp::PingId(7) == 0x75B
		&& GDlgSupp::PingId(8) == -1 && GDlgSupp::PingId(-1) == -1);

	GDlgSupp::Choice const colors[9] = {GDlgSupp::ColorChoices[0], GDlgSupp::ColorChoices[1], GDlgSupp::ColorChoices[2],
		GDlgSupp::ColorChoices[3], GDlgSupp::ColorChoices[4], GDlgSupp::ColorChoices[5], GDlgSupp::ColorChoices[6],
		GDlgSupp::ColorChoices[7], GDlgSupp::ColorChoices[8]};
	GDlgSupp::Choice const starts[9] = {GDlgSupp::StartChoices[0], GDlgSupp::StartChoices[1], GDlgSupp::StartChoices[2],
		GDlgSupp::StartChoices[3], GDlgSupp::StartChoices[4], GDlgSupp::StartChoices[5], GDlgSupp::StartChoices[6],
		GDlgSupp::StartChoices[7], GDlgSupp::StartChoices[8]};
	int const owners[9] = {3, -2, 0, 1, -1, 1, 7, -1, 2};
	for (int i = 0; i < 9; ++i) {
		GDlgSupp::ColorChoices[i].Owner = owners[i];
		GDlgSupp::StartChoices[i].Owner = owners[8 - i];
	}
	Check("colour of a row", GDlgSupp::RowColorChoice(0x6A2) == 2 && GDlgSupp::RowColorChoice(0x522) == 3
		&& GDlgSupp::RowColorChoice(0x528) == 6 && GDlgSupp::RowColorChoice(0x524) == 0
		&& GDlgSupp::RowColorChoice(0x526) == -1);
	Check("colour: an unknown control, the first free one", GDlgSupp::RowColorChoice(0x999) == 4);
	Check("start of a row", GDlgSupp::RowStartChoice(0x6A3) == 6 && GDlgSupp::RowStartChoice(0x6A4) == 3
		&& GDlgSupp::RowStartChoice(0x999) == 1);
	for (int i = 0; i < 9; ++i) {
		GDlgSupp::ColorChoices[i] = colors[i];
		GDlgSupp::StartChoices[i] = starts[i];
	}

	int const owner = GDlgSupp::TeamChoices[2].Owner;
	GDlgSupp::TeamChoices[2].Owner = -1;
	Check("team: free", !GDlgSupp::TeamTaken(2));
	GDlgSupp::TeamChoices[2].Owner = 0;
	Check("team: row 0's", GDlgSupp::TeamTaken(2));
	GDlgSupp::TeamChoices[2].Owner = -2;
	Check("team: closed counts as taken", GDlgSupp::TeamTaken(2));
	GDlgSupp::TeamChoices[2].Owner = owner;

	alignas(CDDriveList) static unsigned char room[sizeof(CDDriveList)];
	std::memset(room, 0xA5, sizeof room);
	auto * const list = new (room) CDDriveList;
	bool zero = true;
	for (int drive : list->Drives) {
		zero = zero && drive == 0;
	}
	Check("CD list: 26 words cleared", zero);
	list->Drives[4] = 9;
	list->~CDDriveList();
	int words[26];
	std::memcpy(words, room, sizeof words);
	Check("CD list: the destructor changes nothing", words[4] == 9 && words[0] == 0);

	alignas(CDDriveManagerClass) static unsigned char managerRoom[sizeof(CDDriveManagerClass)];
	auto * const manager = new (managerRoom) CDDriveManagerClass;
	manager->Count = 3;
	manager->Drives[1] = 7;
	manager->~CDDriveManagerClass();
	unsigned char after[sizeof(CDDriveManagerClass)];
	std::memcpy(after, managerRoom, sizeof after);
	auto const * const kept = reinterpret_cast<CDDriveManagerClass const *>(after);
	Check("CD manager: the destructor changes nothing", kept->Count == 3 && kept->Drives[1] == 7);
}

} // namespace

int main()
{
	TestCheckList();
	TestMenu();
	TestAccepts();
	TestCampaign();
	TestScores();
	TestChoicesAndDrives();
	if (failures == 0) {
		std::printf("w25l_fork: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
