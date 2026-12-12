// Library Alpha 7's [UISettings] (RockPatch CE, Use_UISettings.htm) and the
// third campaign button's key from 1.08 on
// (Adding_a_third_Campaign_Button.htm): the templates
// src/library/alpha7ui.cpp gives UI::GetResource (the skirmish menu's
// multi-engineer box, the single player menu's campaign button and the
// campaign menu's list button hidden), the box's RA2MD.INI state, and the
// keys Alpha 3's campaign menu and Alpha 5's slider read.
//
// Expected values from the help ("All tags have default value no", the
// box "in multiplayer dialog box", the button "disabled"/"hidden", "NOTE:
// Rock Patch before RPCE were using ThirdCampaignButton=yes into the
// [General] section") and the modelled places in docs/LIBRARIES.md.
#include "w10a_world.h"

#include "core/basicstructures.h"
#include "ini/cciniclass.h"
#include "library/alpha3.h"
#include "library/alpha5.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "platform/window.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using W10a::World;

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A DLGTEMPLATEEX written the way the resource compiler lays it out.
struct Writer
{
	std::vector<unsigned char> Bytes;
	unsigned Count = 0;

	void Word(unsigned value)
	{
		Bytes.push_back(static_cast<unsigned char>(value));
		Bytes.push_back(static_cast<unsigned char>(value >> 8));
	}
	void Dword(unsigned value)
	{
		Word(value & 0xFFFF);
		Word(value >> 16);
	}
	void Text(char const * text)
	{
		for (char const * c = text; *c != '\0'; ++c) {
			Word(static_cast<unsigned char>(*c));
		}
		Word(0);
	}
	void Align()
	{
		while (Bytes.size() % 4 != 0) {
			Bytes.push_back(0);
		}
	}
	void Head()
	{
		Word(1);
		Word(0xFFFF);
		Dword(0);          // helpID
		Dword(0);          // exStyle
		Dword(0x40000040); // style: WS_CHILD | DS_SETFONT
		Word(0);           // the count, set by Done
		Word(0);
		Word(0);
		Word(533);
		Word(369);
		Word(0);  // no menu
		Word(0);  // the default class
		Text(""); // no title
		Word(8);  // point size
		Word(400);
		Bytes.push_back(0);
		Bytes.push_back(1);
		Text("MS Sans Serif");
	}
	void Item(unsigned id, int x, int y, int cx, int cy, unsigned style, unsigned klass, char const * title)
	{
		Align();
		Dword(0);
		Dword(0);
		Dword(style);
		Word(static_cast<unsigned>(x) & 0xFFFF);
		Word(static_cast<unsigned>(y) & 0xFFFF);
		Word(static_cast<unsigned>(cx) & 0xFFFF);
		Word(static_cast<unsigned>(cy) & 0xFFFF);
		Dword(id);
		Word(0xFFFF);
		Word(klass);
		Text(title);
		Word(0); // no extra bytes
		++Count;
	}
	std::vector<unsigned char> Done()
	{
		Bytes[0x10] = static_cast<unsigned char>(Count);
		Bytes[0x11] = static_cast<unsigned char>(Count >> 8);
		Bytes.resize(0x2000, 0); // the parse may look up to 8,192 bytes on
		return Bytes;
	}
};

unsigned Word(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

std::size_t Skip(unsigned char const * base, std::size_t at, std::string * text = nullptr)
{
	unsigned const first = Word(base + at);
	if (first == 0) {
		return at + 2;
	}
	if (first == 0xFFFF) {
		return at + 4;
	}
	while (Word(base + at) != 0) {
		if (text != nullptr) {
			*text += static_cast<char>(Word(base + at));
		}
		at += 2;
	}
	return at + 2;
}

struct Control
{
	unsigned Id;
	int X, Y, Width, Height;
	unsigned Style;
	unsigned Class;
	std::string Title;
};

// The controls of a DLGTEMPLATEEX with a font.
std::vector<Control> Controls(void const * dialog)
{
	auto const * const b = static_cast<unsigned char const *>(dialog);
	unsigned const count = Word(b + 0x10);
	std::size_t at = Skip(b, Skip(b, Skip(b, 0x1A)));
	at = Skip(b, at + 6);
	std::vector<Control> out;
	for (unsigned i = 0; i < count; ++i) {
		at = (at + 3) & ~std::size_t{3};
		Control c{};
		c.Style = Word(b + at + 8) | Word(b + at + 10) << 16;
		c.X = static_cast<short>(Word(b + at + 0x0C));
		c.Y = static_cast<short>(Word(b + at + 0x0E));
		c.Width = static_cast<short>(Word(b + at + 0x10));
		c.Height = static_cast<short>(Word(b + at + 0x12));
		c.Id = Word(b + at + 0x14) | Word(b + at + 0x16) << 16;
		c.Class = Word(b + at + 0x1A);
		at = Skip(b, Skip(b, at + 0x18), &c.Title);
		at += 2 + Word(b + at);
		out.push_back(c);
	}
	return out;
}

Control const * Find(std::vector<Control> const & controls, unsigned id)
{
	for (Control const & c : controls) {
		if (c.Id == id) {
			return &c;
		}
	}
	return nullptr;
}

unsigned const Visible = 0x10000000;
unsigned const Disabled = 0x08000000;

// The single player menu (0x100) as gamemd's resource has it.
std::vector<unsigned char> Single_Player()
{
	Writer w;
	w.Head();
	w.Item(0x694, 425, 1, 108, 10, 0x50020001, 0x82, "GUI:SinglePlayerMenu");
	w.Item(0x688, 425, 122, 108, 23, 0x5000000B, 0x80, "GUI:NewCampaign");
	w.Item(0x689, 425, 149, 108, 23, 0x5000000B, 0x80, "GUI:LoadSavedGame");
	w.Item(0x579, 425, 176, 108, 23, 0x5000000B, 0x80, "GUI:Skirmish");
	w.Item(0x686, 425, 346, 108, 23, 0x5000000B, 0x80, "GUI:MainMenu");
	return w.Done();
}

// The campaign menu (0x94): the controls the changes touch and a few
// they leave.
std::vector<unsigned char> Campaign_Menu()
{
	Writer w;
	w.Head();
	w.Item(0x455, 421, 151, 107, 98, 0x50000151, 0x83, "");
	w.Item(0x40E, 425, 122, 108, 23, 0x5000000B, 0x80, "GUI:Load");
	w.Item(0x50F, 137, 140, 140, 14, 0x50000018, 0x84, "Slider3");
	w.Item(0x71E, 137, 167, 75, 12, 0x50000200, 0x82, "GUI:Difficulty");
	w.Item(0x670, 203, 167, 75, 12, 0x50000202, 0x82, "GUI:Harder");
	w.Item(0x686, 425, 253, 108, 23, 0x5000000B, 0x80, "GUI:Back");
	w.Item(0x6EA, 125, 34, 174, 87, 0x50000007, 0x82, "");
	w.Item(0x6EC, 125, 216, 173, 86, 0x50000007, 0x82, "");
	w.Item(0x7A7, 4, 123, 415, 13, 0x50000001, 0x82, "");
	w.Item(0x7A8, 3, 304, 420, 13, 0x50000001, 0x82, "");
	return w.Done();
}

// The skirmish menu (0x102): its check box column and the units row (the
// row Alpha 5's slider copies); `own` adds a 0x551 of its own.
std::vector<unsigned char> Skirmish(bool own = false)
{
	Writer w;
	w.Head();
	w.Item(0x54E, 48, 176, 100, 10, 0x50000003, 0x80, "GUI:ShortGame");
	w.Item(0x693, 48, 193, 100, 10, 0x50000003, 0x80, "GUI:MCVRepacks");
	w.Item(0x696, 48, 210, 100, 10, 0x50000003, 0x80, "GUI:CratesAppear");
	w.Item(0x69A, 48, 228, 103, 10, 0x50000003, 0x80, "GUI:SuperWeaponsAllowed");
	w.Item(0x69C, 201, 210, 60, 10, 0x50000000, 0x82, "GUI:UnitCount");
	w.Item(0x50C, 269, 210, 85, 13, 0x50000018, 0x84, "Slider1");
	if (own) {
		w.Item(0x551, 1, 2, 3, 4, 0x50000003, 0x80, "GUI:MultiEngineer");
	}
	return w.Done();
}

// A dialog with the box (0x551) only, its check state BoxChecked.
int Box = 0;
bool BoxChecked = false;

void * Box_Item(void *, int id)
{
	return id == 0x551 ? &Box : nullptr;
}

void * No_Item(void *, int)
{
	return nullptr;
}

std::intptr_t Box_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t)
{
	if (window != &Box) {
		return 0;
	}
	if (message == 0xF1) { // BM_SETCHECK
		BoxChecked = wParam == 1;
	}
	return message == 0xF0 && BoxChecked ? 1 : 0; // BM_GETCHECK
}

void Select(Library::Id id, CCINIClass & rules)
{
	Library::Clear();
	Library::Select(id);
	Library::Read_General(&rules);
}

// The third button's key: 1.06 and 1.07 none, from 1.08 [General]
// ThirdCampaignButton, from CE [UISettings] ShowThirdButton.
void TestThirdButtonKey()
{
	std::vector<unsigned char> const menu = Campaign_Menu();
	RectangleStruct rect{};
	CCINIClass none;
	CCINIClass general;
	general.WriteString("General", "ThirdCampaignButton", "yes");
	CCINIClass settings;
	settings.WriteString("UISettings", "ShowThirdButton", "yes");
	Select(Library::Id::Alpha4, none);
	Check("alpha4: moved without a key", Library::Alpha3::Dialog_Template(0x94, menu.data()) != nullptr
		&& Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EA, 800, &rect));
	Select(Library::Id::Alpha5, none);
	Check("alpha5 without the key: gamemd's menu", Library::Alpha3::Dialog_Template(0x94, menu.data()) == nullptr
		&& !Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EA, 800, &rect));
	Select(Library::Id::Alpha5, settings);
	Check("alpha5: [UISettings] not read", Library::Alpha3::Dialog_Template(0x94, menu.data()) == nullptr);
	Select(Library::Id::Alpha6, general);
	Check("alpha6 with [General] ThirdCampaignButton: moved",
		Library::Alpha3::Dialog_Template(0x94, menu.data()) != nullptr
		&& Library::Alpha3::Campaign_Control_Rect(0x94, 0x6EA, 800, &rect));
	Select(Library::Id::Alpha7, general);
	Check("alpha7: [General] ThirdCampaignButton not read",
		Library::Alpha3::Dialog_Template(0x94, menu.data()) == nullptr);
	Select(Library::Id::Alpha7, settings);
	Check("alpha7 with [UISettings] ShowThirdButton: moved",
		Library::Alpha3::Dialog_Template(0x94, menu.data()) != nullptr);
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Check("cleared: the key forgotten", Library::Alpha3::Dialog_Template(0x94, menu.data()) == nullptr);
	Library::Clear();
}

// ShowTechLevelSlider moved to [UISettings].
void TestSliderKey()
{
	CCINIClass general;
	general.WriteString("General", "ShowTechLevelSlider", "yes");
	CCINIClass settings;
	settings.WriteString("UISettings", "ShowTechLevelSlider", "yes");
	Select(Library::Id::Alpha7, general);
	Check("alpha7: [General] ShowTechLevelSlider not read", !Library::Alpha5::Slider_Shown());
	Select(Library::Id::Alpha7, settings);
	Check("alpha7: [UISettings] ShowTechLevelSlider", Library::Alpha5::Slider_Shown());
	Select(Library::Id::Alpha6, settings);
	Check("alpha6: [UISettings] not read", !Library::Alpha5::Slider_Shown());
	Library::Clear();
}

void TestHiddenButtons()
{
	std::vector<unsigned char> const single = Single_Player();
	std::vector<unsigned char> const campaign = Campaign_Menu();
	CCINIClass rules;
	rules.WriteString("UISettings", "HideCampaignButton", "yes");
	rules.WriteString("UISettings", "HideSelectCampaignsBtn", "yes");
	Select(Library::Id::Alpha6, rules);
	Check("alpha6: the keys not read", Library::Alpha7::Dialog_Template(0x100, single.data()) == nullptr
		&& Library::Alpha7::Dialog_Template(0x94, campaign.data()) == nullptr);
	CCINIClass none;
	Select(Library::Id::Alpha7, none);
	Check("alpha7 without the keys: as they are", Library::Alpha7::Dialog_Template(0x100, single.data()) == nullptr
		&& Library::Alpha7::Dialog_Template(0x94, campaign.data()) == nullptr
		&& Library::Alpha7::Dialog_Template(0x102, Skirmish().data()) == nullptr);
	Select(Library::Id::Alpha7, rules);
	Check("other dialogs as they are", Library::Alpha7::Dialog_Template(0x101, single.data()) == nullptr);
	void const * const built = Library::Alpha7::Dialog_Template(0x100, single.data());
	std::vector<Control> const items = built != nullptr ? Controls(built) : std::vector<Control>();
	Control const * const button = Find(items, 0x688);
	Control const * const load = Find(items, 0x689);
	Check("HideCampaignButton: the campaign button hidden and disabled", items.size() == 5 && button != nullptr
		&& (button->Style & Visible) == 0 && (button->Style & Disabled) != 0
		&& (button->Style & ~(Visible | Disabled)) == 0x4000000B && button->Title == "GUI:NewCampaign");
	Check("the others as they are", load != nullptr && load->Style == 0x5000000B && load->Y == 149
		&& Find(items, 0x686) != nullptr && Find(items, 0x686)->Style == 0x5000000B);
	void const * const menu = Library::Alpha7::Dialog_Template(0x94, campaign.data());
	std::vector<Control> const listed = menu != nullptr ? Controls(menu) : std::vector<Control>();
	Control const * const list = Find(listed, 0x40E);
	Check("HideSelectCampaignsBtn: the list button hidden", listed.size() == 10 && list != nullptr
		&& (list->Style & Visible) == 0 && (list->Style & Disabled) != 0);
	Check("the list itself shown", Find(listed, 0x455) != nullptr && Find(listed, 0x455)->Style == 0x50000151);

	// On the third button's menu (Alpha 3's template, the key given).
	rules.WriteString("UISettings", "ShowThirdButton", "yes");
	Select(Library::Id::Alpha7, rules);
	void const * const moved = Library::Alpha3::Dialog_Template(0x94, campaign.data());
	void const * const both = moved != nullptr ? Library::Alpha7::Dialog_Template(0x94, moved) : nullptr;
	std::vector<Control> const after = both != nullptr ? Controls(both) : std::vector<Control>();
	Check("on the moved menu: moved and hidden", Find(after, 0x6EC) != nullptr && Find(after, 0x6EC)->Y == 105
		&& Find(after, 0x40E) != nullptr && (Find(after, 0x40E)->Style & Visible) == 0);
	Library::Clear();
}

void TestEngineerBox()
{
	CCINIClass rules;
	rules.WriteString("UISettings", "ShowMultiEngineerBox", "yes");
	Select(Library::Id::Alpha6, rules);
	Check("alpha6: no box", Library::Alpha7::Dialog_Template(0x102, Skirmish().data()) == nullptr);
	Select(Library::Id::Alpha7, rules);
	std::vector<unsigned char> const menu = Skirmish();
	void const * const built = Library::Alpha7::Dialog_Template(0x102, menu.data());
	std::vector<Control> const items = built != nullptr ? Controls(built) : std::vector<Control>();
	Control const * const box = Find(items, 0x551);
	Check("ShowMultiEngineerBox: the box added last", items.size() == 7 && items[6].Id == 0x551);
	Check("in the check box column at 244, the repacks box's size and style", box != nullptr && box->X == 48
		&& box->Y == 244 && box->Width == 100 && box->Height == 10 && box->Style == 0x50000003
		&& box->Class == 0x80 && box->Title == "GUI:MultiEngineer");
	Check("the menu's own as they are", Find(items, 0x693) != nullptr && Find(items, 0x693)->Y == 193
		&& Find(items, 0x693)->Title == "GUI:MCVRepacks");
	Check("a menu with its own box: as it is",
		Library::Alpha7::Dialog_Template(0x102, Skirmish(true).data()) == nullptr);

	// With Alpha 5's slider row (its template first, as UI::GetResource).
	rules.WriteString("UISettings", "ShowTechLevelSlider", "yes");
	Select(Library::Id::Alpha7, rules);
	void const * const sliders = Library::Alpha5::Dialog_Template(0x102, menu.data());
	void const * const both = sliders != nullptr ? Library::Alpha7::Dialog_Template(0x102, sliders) : nullptr;
	std::vector<Control> const after = both != nullptr ? Controls(both) : std::vector<Control>();
	Check("with the tech level row: both", after.size() == 9 && Find(after, 0x7F0) != nullptr
		&& Find(after, 0x7F1) != nullptr && Find(after, 0x551) != nullptr);

	// The state: [Skirmish] only, written while the box shows.
	CCINIClass settings;
	settings.WriteString("Skirmish", "MultiEngineer", "yes");
	settings.WriteString("MultiPlayer", "MultiEngineer", "no");
	Library::Alpha7::Read_Engineer_Box(&settings, "Skirmish");
	Library::Alpha7::Read_Engineer_Box(&settings, "MultiPlayer");
	CCINIClass saved;
	Library::Alpha7::Write_Engineer_Box(&saved, "MultiPlayer");
	Library::Alpha7::Write_Engineer_Box(&saved, "Skirmish");
	char value[8];
	Check("kept in [Skirmish]", saved.ReadBool("Skirmish", "MultiEngineer", false)
		&& saved.ReadString("MultiPlayer", "MultiEngineer", "", value, sizeof(value)) == 0);
	// The dialog: the box checked as kept, its choice into the switch.
	Platform::DialogItemHandler = Box_Item;
	Platform::SendMessageHandler = Box_Message;
	BoxChecked = false;
	int dialog = 0;
	Library::Alpha7::Prepare_Engineer_Box(&dialog);
	Check("prepared: checked as kept", BoxChecked);
	BoxChecked = false;
	bool engineer = true;
	Library::Alpha7::Apply_Engineer_Box(&dialog, engineer);
	Check("unchecked: no multi engineer", !engineer);
	BoxChecked = true;
	Library::Alpha7::Apply_Engineer_Box(&dialog, engineer);
	Check("checked: multi engineer", engineer);
	Platform::DialogItemHandler = No_Item;
	engineer = false;
	Library::Alpha7::Apply_Engineer_Box(&dialog, engineer);
	Check("no box in the dialog: the switch as gamemd leaves it", !engineer);
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Library::Clear();
	CCINIClass none;
	Library::Alpha7::Write_Engineer_Box(&none, "Skirmish");
	Check("cleared: nothing written", none.ReadString("Skirmish", "MultiEngineer", "", value, sizeof(value)) == 0);
}

} // namespace

int main()
{
	static World world;
	TestThirdButtonKey();
	TestSliderKey();
	TestHiddenButtons();
	TestEngineerBox();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
