// Library Alpha 7's menu colours past the eight
// (RockPatch_Docs_Customizing_the_Dropdown_Colors.htm) and its animation
// Palette= naming the file.

#include "w10a_world.h"

#include "color/colorscheme.h"
#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/gdlgsupp.h"

#include <cstdint>
#include <cstdio>
#include <map>
#include <vector>

using namespace W10a;

namespace {

struct Item
{
	std::intptr_t Data = 0;
	std::intptr_t Color = 0;
};

struct Combo
{
	std::vector<Item> Items;
	std::intptr_t Selected = -1;
	bool Visible = true;
};

std::map<int, Combo> combos;
void * const Dialog = reinterpret_cast<void *>(static_cast<std::uintptr_t>(0xD1A0));

Combo & ComboOf(void * window)
{
	return combos[static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x10000)];
}

void * ItemHandler(void * dialog, int id)
{
	return dialog == Dialog ? reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id)) : nullptr;
}

int ShowHandler(void * window, int command)
{
	Combo & combo = ComboOf(window);
	bool const was = combo.Visible;
	combo.Visible = command != 0;
	return was ? 1 : 0;
}

std::intptr_t SendHandler(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	Combo & combo = ComboOf(window);
	switch (message) {
	case 0x14B:
		combo.Items.clear();
		combo.Selected = -1;
		return 0;
	case 0x4C2:
		combo.Items.push_back(Item{});
		return static_cast<std::intptr_t>(combo.Items.size() - 1);
	case 0x151:
		combo.Items.at(wParam).Data = lParam;
		return 0;
	case 0x498:
		combo.Items.at(wParam).Color = lParam;
		return 0;
	case 0x14E:
		combo.Selected = static_cast<std::intptr_t>(wParam);
		return 0;
	case 0x146:
		return static_cast<std::intptr_t>(combo.Items.size());
	case 0x147:
		return combo.Selected;
	case 0x150:
		return wParam < combo.Items.size() ? combo.Items[wParam].Data : -1;
	default:
		return 0;
	}
}

std::vector<std::intptr_t> DataOf(int id)
{
	std::vector<std::intptr_t> data;
	for (Item const & item : combos[id].Items) {
		data.push_back(item.Data);
	}
	return data;
}

void WriteColors(CCINIClass & ini, bool extra)
{
	ini.WriteString("MenuColors", "1", "221,226,13");
	ini.WriteString("MenuColors", "2", "255,25,25");
	ini.WriteString("MenuColors", "3", "42,116,226");
	ini.WriteString("MenuColors", "4", "62,209,46");
	ini.WriteString("MenuColors", "5", "255,160,25");
	ini.WriteString("MenuColors", "6", "50,215,230");
	ini.WriteString("MenuColors", "7", "149,40,189");
	ini.WriteString("MenuColors", "8", "255,154,235");
	if (extra) {
		ini.WriteString("MenuColors", "9", "128,128,128");
		ini.WriteString("MenuColors", "10", "1,2,3");
		ini.WriteString("MenuColors", "11", "4,5,6");
		ini.WriteString("MenuColors", "13", "7,8,9"); // after a gap: not read
	}
}

// [MenuColors] 9 the observer's, 10 on the colours 9 on (as many as are
// given in a row), in series 7 only.
void TestRead()
{
	int const observer = GDlgSupp::ColorValues[8];
	CCINIClass ini;
	WriteColors(ini, true);
	int value = 0;
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_General(&ini);
	Check("alpha6: no colours past the eight", !Library::Alpha7::Extended()
		&& !Library::Alpha7::Extra_Color_Value(9, &value) && GDlgSupp::ColorValues[8] == observer);
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_General(&ini);
	Check("alpha7: 9 the observer's", GDlgSupp::ColorValues[8] == 0x808080);
	Check("alpha7: 10 and 11 the colours 9 and 10, 13 after the gap not",
		Library::Alpha7::Extra_Colors() == 2 && Library::Alpha7::Extra_Color_Value(9, &value) && value == 0x030201
		&& Library::Alpha7::Extra_Color_Value(10, &value) && value == 0x060504
		&& !Library::Alpha7::Extra_Color_Value(11, &value));
	CCINIClass map;
	map.WriteString("General", "Name", "x");
	Library::Read_General(&map);
	Check("an ini without [MenuColors] keeps them", Library::Alpha7::Extra_Colors() == 2);
	CCINIClass eight;
	WriteColors(eight, false);
	Library::Read_General(&eight);
	Check("eight entries: none past the eight, the observer's kept", !Library::Alpha7::Extended()
		&& GDlgSupp::ColorValues[8] == 0x808080);
	Library::Clear();
	Check("cleared: the observer's back", GDlgSupp::ColorValues[8] == observer && !Library::Alpha7::Extended());
}

// The colour combos offer the colours past the eight after them; a row
// holds one as the eight.
void TestCombos()
{
	CCINIClass ini;
	WriteColors(ini, true);
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_General(&ini);
	SessionClass::Instance.GameMode = 0; // every row a plain colour combo
	GDlgSupp::InitColorChoices();
	GDlgSupp::FillColorCombo(Dialog, 0x524); // row 3
	Check("random, the eight, then 9 and 10", DataOf(0x524) == std::vector<std::intptr_t>{-2, 0, 1, 2, 3, 4, 5, 6, 7, 9, 10}
		&& combos[0x524].Items[10].Color == 0x060504);
	GDlgSupp::SelectColor(Dialog, 0x524, 10);
	Check("selected: row 3 holds 10", GDlgSupp::RowColorChoice(0x524) == 10 && GDlgSupp::ColorTaken(10)
		&& !GDlgSupp::ColorTaken(9));
	Check("selected: its item", combos[0x524].Selected == 10);
	Check("gone from another row", DataOf(0x525) == std::vector<std::intptr_t>{-2, 0, 1, 2, 3, 4, 5, 6, 7, 9});
	GDlgSupp::SelectColor(Dialog, 0x524, 2);
	Check("another choice frees it", GDlgSupp::RowColorChoice(0x524) == 2 && !GDlgSupp::ColorTaken(10));
	std::vector<std::intptr_t> const row4 = DataOf(0x525);
	combos[0x525].Selected = -1;
	for (std::size_t item = 0; item < row4.size(); ++item) {
		if (row4[item] == 9) {
			combos[0x525].Selected = static_cast<std::intptr_t>(item); // row 4 picks colour 9
		}
	}
	GDlgSupp::TakeSelectedColor(Dialog, 0x525);
	Check("taken from the combo", GDlgSupp::RowColorChoice(0x525) == 9 && GDlgSupp::ColorTaken(9));
	Check("named by the help's labels", GDlgSupp::ColorName(9) != nullptr && GDlgSupp::ColorName(10) != nullptr
		&& GDlgSupp::ColorName(11) == nullptr);
	Library::Clear();
	GDlgSupp::InitColorChoices();
	GDlgSupp::FillColorCombo(Dialog, 0x524);
	Check("cleared: the eight", DataOf(0x524) == std::vector<std::intptr_t>{-2, 0, 1, 2, 3, 4, 5, 6, 7});
}

// The help's remap table: colour n the [Colors] entry it gives, its scheme
// the entry's second (2 * entry + 1).
void TestSchemes()
{
	for (int index = 0; index < 40; ++index) {
		ColorScheme::Array.AddItem(nullptr);
	}
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Check("alpha6: gamemd's", PlayerColorToColorScheme(8) == 5 && PlayerColorToColorScheme(-2) == 5
		&& PlayerColorToColorScheme(9) == 9 && PlayerColorToColorScheme(1) == 11);
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	bool same = true;
	for (int color = 0; color < 8; ++color) {
		same = same && PlayerColorToColorScheme(color) == PlayerColorToColorSchemeLUT[color];
	}
	Check("alpha7: the eight as gamemd's", same);
	Check("alpha7: MP08 00, MP09 02, MP15 16", PlayerColorToColorScheme(8) == 1 && PlayerColorToColorScheme(-2) == 1
		&& PlayerColorToColorScheme(9) == 5 && PlayerColorToColorScheme(15) == 33);
	Check("alpha7: past 15 as given", PlayerColorToColorScheme(16) == 16 && PlayerColorToColorScheme(-1) == -1);
	ColorScheme::Array.Clear();
	for (int index = 0; index < 20; ++index) {
		ColorScheme::Array.AddItem(nullptr);
	}
	Check("alpha7: a [Colors] list too short: gamemd's", PlayerColorToColorScheme(15) == 15
		&& PlayerColorToColorScheme(9) == 5);
	ColorScheme::Array.Clear();
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	Platform::DialogItemHandler = ItemHandler;
	Platform::ShowWindowHandler = ShowHandler;
	Platform::SendMessageHandler = SendHandler;
	TestRead();
	TestCombos();
	TestSchemes();
	Platform::DialogItemHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
