// Library Gamma 2 (Ares 0.2): Customizable Campaign Buttons and the
// Campaign List (uimd.ini [UISettings] CampaignX=, CampaignX.Image=,
// .Palette=, .Subline=, .Tooltip=, CampaignList=, ShowDebugCampaigns=;
// battlemd.ini [Battle] HoverSound=, Summary=): the campaign menu's
// template, places, pictures, tooltips, sounds and list
// (src/library/gamma2campaign.cpp).
//
// Expected values from the pages (customizablecampaignbuttons.txt,
// campaignlist.txt: the defaults, the triangle and its upside-down form,
// four left to right and top to bottom, the list without debug battles)
// and the modelled layout in docs/LIBRARIES.md.
#include "library/gamma2campaign.h"
#include "library/library.h"

#include "audio/audiocontroller.h"
#include "audio/vocclass.h"
#include "campaign/campaignclass.h"
#include "core/basicstructures.h"
#include "ini/cciniclass.h"
#include "platform/postmessage.h"
#include "platform/window.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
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

// A DLGTEMPLATEEX written the way the resource compiler lays it out.
struct Writer
{
	std::vector<unsigned char> Bytes;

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
		Word(0);
	}
};

// The menu as gamemd's resource has it (dialog 148: its thirteen
// controls), `own` adding a control of the given id.
std::vector<unsigned char> Menu(unsigned own = 0)
{
	Writer w;
	w.Word(1);
	w.Word(0xFFFF);
	w.Dword(0);
	w.Dword(0);
	w.Dword(0x40000040);
	w.Word(own != 0 ? 14 : 13);
	w.Word(0);
	w.Word(0);
	w.Word(533);
	w.Word(369);
	w.Word(0);
	w.Word(0);
	w.Text("");
	w.Word(8);
	w.Word(400);
	w.Bytes.push_back(0);
	w.Bytes.push_back(1);
	w.Text("MS Sans Serif");
	w.Item(0x455, 421, 151, 107, 98, 0x50000151, 0x83, "");
	w.Item(0x40E, 425, 122, 108, 23, 0x5000000B, 0x80, "GUI:Load");
	w.Item(0x50F, 137, 140, 140, 14, 0x50000018, 0x84, "Slider3");
	w.Item(0x71E, 137, 167, 75, 12, 0x50000200, 0x82, "GUI:Difficulty");
	w.Item(0x670, 203, 167, 75, 12, 0x50000202, 0x82, "GUI:Harder");
	w.Item(0x686, 425, 253, 108, 23, 0x5000000B, 0x80, "GUI:Back");
	w.Item(0x694, 425, 1, 108, 10, 0x50020001, 0x82, "GUI:CampaignMenu");
	w.Item(0x6EA, 125, 34, 174, 87, 0x50000007, 0x82, "");
	w.Item(0x6EC, 125, 216, 173, 86, 0x50000007, 0x82, "");
	w.Item(0x695, 8, 354, 303, 12, 0x50000200, 0x82, "GUI:Blank");
	w.Item(0x71C, 449, 29, 61, 33, 0x50000007, 0x82, "");
	w.Item(0x7A7, 4, 123, 415, 13, 0x50000001, 0x82, "");
	w.Item(0x7A8, 3, 304, 420, 13, 0x50000001, 0x82, "");
	if (own != 0) {
		w.Item(own, 1, 2, 3, 4, 0x50000007, 0x82, "");
	}
	w.Bytes.resize(0x1000, 0); // the parse may look up to 4,096 bytes on
	return w.Bytes;
}

struct Control
{
	unsigned Id;
	int X, Y, Width, Height;
	unsigned Style;
	unsigned Class;
};

unsigned Word(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

std::size_t Skip(unsigned char const * base, std::size_t at)
{
	unsigned const first = Word(base + at);
	if (first == 0) {
		return at + 2;
	}
	if (first == 0xFFFF) {
		return at + 4;
	}
	while (Word(base + at) != 0) {
		at += 2;
	}
	return at + 2;
}

std::vector<Control> Controls(void const * dialog)
{
	auto const * const b = static_cast<unsigned char const *>(dialog);
	unsigned const count = Word(b + 0x10);
	std::size_t at = 0x1A;
	at = Skip(b, Skip(b, Skip(b, at)));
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
		at = Skip(b, Skip(b, at + 0x18));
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

bool At(std::vector<Control> const & controls, unsigned id, int x, int y, int width, int height)
{
	Control const * const c = Find(controls, id);
	return c != nullptr && c->X == x && c->Y == y && c->Width == width && c->Height == height;
}

bool Pixels(int id, int x, int y, int width, int height)
{
	RectangleStruct rect{-1, -1, -1, -1};
	return Library::Gamma2::Campaign_Control_Rect(0x94, id, 800, &rect) && rect.X == x && rect.Y == y
		&& rect.Width == width && rect.Height == height;
}

// The pictures: files of the test's own names (tests run side by side).
char const * const Third = "G2CAMPTHIRD.SHP";
char const * const Fourth = "G2CAMPFOURTH.SHP";

void Make(char const * name)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		unsigned char const shape[16] = {0, 0, 4, 0, 4, 0, 1, 0};
		std::fwrite(shape, 1, sizeof(shape), file);
		std::fclose(file);
	}
}

// The menu's controls (dummies), and what was sent and posted to them.
int Items[0x800];
std::map<unsigned, std::vector<std::intptr_t>> Sent; // by message: the lParams
std::map<int, std::vector<unsigned>> SentTo;         // by control: the messages
std::vector<int> PostedTo;
int Selected = 0;

void * Item(void *, int id)
{
	return id > 0 && id < 0x800 ? &Items[id] : nullptr;
}

int Id_Of(void * window)
{
	return static_cast<int>(static_cast<int *>(window) - Items);
}

std::intptr_t Send(void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
{
	Sent[message].push_back(lParam);
	SentTo[Id_Of(window)].push_back(message);
	return message == 0x188 ? Selected : 0; // LB_GETCURSEL
}

int Post(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	if (message == 0x4D7) {
		PostedTo.push_back(Id_Of(window));
	}
	return 1;
}

void Forget()
{
	Sent.clear();
	SentTo.clear();
	PostedTo.clear();
}

bool Got(int id, unsigned message)
{
	for (unsigned const sent : SentTo[id]) {
		if (sent == message) {
			return true;
		}
	}
	return false;
}

void Use(CCINIClass & ui)
{
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Gamma2::Read_Campaign_Buttons(&ui);
}

void TestButtons()
{
	using namespace Library::Gamma2;
	std::vector<unsigned char> const menu = Menu();
	CCINIClass none;

	// Gamma 1: gamemd's menu.
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Read_Campaign_Buttons(&none);
	Check("gamma1: gamemd's menu", Campaign_Template(0x94, menu.data()) == nullptr
		&& Campaign_Button_Slot(0x6EA) == -1 && !Pixels(0x6EA, 0x8D, 0x3A, 0x15C, 0x88)
		&& Campaign_Tooltip(0x94, 0x6EA) == nullptr && Campaign_List_Index(3) == 3);

	// Gamma 2, no keys: gamemd's layout and its two buttons, the third
	// without its picture not shown.
	Use(none);
	Check("defaults: gamemd's template and places", Campaign_Template(0x94, menu.data()) == nullptr
		&& !Pixels(0x6EA, 0x8D, 0x3A, 0x15C, 0x88));
	Check("defaults: the Allied and Soviet buttons", Campaign_Button_Slot(0x6EA) == 0
		&& Campaign_Button_Slot(0x6EC) == 1 && Campaign_Button_Slot(0x6EB) == -1 && Campaign_Button_Slot(0x6ED) == -1
		&& Campaign_Button_Slot(0x455) == -1);
	char const * const allied = Campaign_Button_Battle(0x6EA);
	char const * const soviet = Campaign_Button_Battle(0x6EC);
	Check("defaults: ALL1 and SOV1", allied != nullptr && std::strcmp(allied, "ALL1") == 0 && soviet != nullptr
		&& std::strcmp(soviet, "SOV1") == 0 && Campaign_Button_Battle(0x6EB) == nullptr);
	char const * const tip = Campaign_Tooltip(0x94, 0x6EC);
	Check("defaults: the tooltip is the subline", tip != nullptr && std::strcmp(tip, "STT:SovietCampaignIcon") == 0
		&& Campaign_Tooltip(0x95, 0x6EC) == nullptr);
	Check("defaults: gamemd's pictures and palettes", Campaign_Button_Shape(0x94, 0x6EA) == nullptr
		&& Campaign_Button_Drawer(0x94, 0x6EC) == nullptr);
	AudioController::SystemStarted = 1;
	AudioEventClassTag::List.InitHead();
	VocClass::TrackedList.InitHead();
	VocClass * const select = new VocClass("AlliedCampaignSelect"); // never deleted
	int sound = -5;
	Check("defaults: ALL1's hover sound", Campaign_Button_Sound(0x6EA, &sound) && sound == VocClass::IndexOf(select));
	Check("defaults: SOV1's sound not there", Campaign_Button_Sound(0x6EC, &sound) && sound == -1
		&& !Campaign_Button_Sound(0x6EB, &sound));

	// The second hidden: one button, in the upper row; its label kept.
	CCINIClass one;
	one.WriteString("UISettings", "Campaign2", "no");
	one.WriteString("UISettings", "Campaign1", "XALL");
	one.WriteString("UISettings", "Campaign1.Tooltip", "G2:Tip");
	Use(one);
	void const * const single = Campaign_Template(0x94, menu.data());
	Check("Campaign2=no: a menu given", single != nullptr);
	if (single != nullptr) {
		std::vector<Control> const controls = Controls(single);
		Check("Campaign2=no: eleven controls, the Soviet button and label gone", controls.size() == 11
			&& Find(controls, 0x6EC) == nullptr && Find(controls, 0x7A8) == nullptr);
		Check("Campaign2=no: the first at gamemd's place", At(controls, 0x6EA, 125, 34, 174, 87)
			&& At(controls, 0x7A7, 4, 123, 415, 13) && At(controls, 0x50F, 137, 140, 140, 14));
	}
	char const * const own = Campaign_Button_Battle(0x6EA);
	char const * const ownTip = Campaign_Tooltip(0x94, 0x6EA);
	Check("Campaign1=XALL, its tooltip", own != nullptr && std::strcmp(own, "XALL") == 0 && ownTip != nullptr
		&& std::strcmp(ownTip, "G2:Tip") == 0 && Campaign_Button_Slot(0x6EC) == -1);
	Check("Campaign2=no, 800: the first at gamemd's place", Pixels(0x6EA, 0x8D, 0x3A, 0x15C, 0x88)
		&& Pixels(0x7A7, 10, 0xC6, 0x262, 0x14) && !Pixels(0x50F, 0xB1, 0x109, 0x110, 0x16));
	Check("Campaign2=no, XALL: no hover sound", Campaign_Button_Sound(0x6EA, &sound) && sound == -1);

	// The third with its picture: one above, two below.
	Make(Third);
	CCINIClass three;
	three.WriteString("UISettings", "Campaign3.Image", "g2campthird.shp");
	Use(three);
	void const * const triangle = Campaign_Template(0x94, menu.data());
	std::remove(Third);
	Check("three: a menu given", triangle != nullptr);
	if (triangle != nullptr) {
		std::vector<Control> const controls = Controls(triangle);
		Control const * const button = Find(controls, 0x6EB);
		Check("three: fifteen controls", controls.size() == 15);
		Check("three: the first above", At(controls, 0x6EA, 125, 34, 174, 87) && At(controls, 0x7A7, 4, 123, 415, 13));
		Check("three: the second below on the left", At(controls, 0x6EC, 33, 216, 174, 86)
			&& At(controls, 0x7A8, 4, 304, 205, 13));
		Check("three: the third below on the right", At(controls, 0x6EB, 217, 216, 174, 86)
			&& At(controls, 0x7A9, 213, 304, 205, 13));
		Check("three: the first button's class and style", button != nullptr && button->Class == 0x82
			&& button->Style == 0x50000007);
	}
	char const * const tutorial = Campaign_Button_Battle(0x6EB);
	char const * const tutorialTip = Campaign_Tooltip(0x94, 0x6EB);
	Check("three: TUT1, STT:CampaignAnimTutorial", tutorial != nullptr && std::strcmp(tutorial, "TUT1") == 0
		&& tutorialTip != nullptr && std::strcmp(tutorialTip, "STT:CampaignAnimTutorial") == 0);
	Check("three: its picture, no FSBCLG.PAL", Campaign_Button_Shape(0x94, 0x6EB) != nullptr
		&& Campaign_Button_Drawer(0x94, 0x6EB) == nullptr && Campaign_Button_Shape(0x94, 0x6EA) == nullptr);
	Check("three, 800", Pixels(0x6EA, 0x8D, 0x3A, 0x15C, 0x88) && Pixels(0x6EC, 45, 0x16C, 260, 0x88)
		&& Pixels(0x6EB, 325, 0x16C, 260, 0x88) && Pixels(0x7A9, 320, 0x1F9, 300, 0x14)
		&& Pixels(0x7A8, 10, 0x1F9, 300, 0x14));
	RectangleStruct rect{-1, -1, -1, -1};
	Check("three: under 800, another dialog: none", !Campaign_Control_Rect(0x94, 0x6EB, 640, &rect)
		&& !Campaign_Control_Rect(0x95, 0x6EB, 800, &rect) && rect.X == -1);

	// The start: the sublines, the third lit out and told of.
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::PostMessageHandler = &Post;
	Forget();
	Campaign_Menu_Started(&Items[0]);
	Check("three, start: the three sublines", Got(0x7A7, 0x4B2) && Got(0x7A8, 0x4B2) && Got(0x7A9, 0x4B2)
		&& !Got(0x7AA, 0x4B2));
	Check("three, start: the third lit out and told of", Got(0x6EB, 0x4D5) && Got(0x6EB, 0x4D4)
		&& PostedTo.size() == 1 && PostedTo[0] == 0x6EB);

	// The fourth without the third: two above, one below.
	Make(Fourth);
	CCINIClass upside;
	upside.WriteString("UISettings", "Campaign3", "no");
	upside.WriteString("UISettings", "Campaign3.Image", "g2campthird.shp");
	upside.WriteString("UISettings", "Campaign4", "XFOUR");
	upside.WriteString("UISettings", "Campaign4.Image", "G2CAMPFOURTH.SHP");
	upside.WriteString("UISettings", "Campaign4.Subline", "G2:Four");
	Use(upside);
	void const * const turned = Campaign_Template(0x94, menu.data());
	Check("upside down: a menu given", turned != nullptr);
	if (turned != nullptr) {
		std::vector<Control> const controls = Controls(turned);
		Check("upside down: fifteen controls, no third", controls.size() == 15 && Find(controls, 0x6EB) == nullptr);
		Check("upside down: the first two above", At(controls, 0x6EA, 33, 34, 174, 87) && At(controls, 0x6EC, 217, 34, 174, 87)
			&& At(controls, 0x7A7, 4, 123, 205, 13) && At(controls, 0x7A8, 213, 123, 205, 13));
		Check("upside down: the fourth below", At(controls, 0x6ED, 125, 216, 173, 86) && At(controls, 0x7AA, 3, 304, 420, 13));
	}
	char const * const fourth = Campaign_Button_Battle(0x6ED);
	char const * const fourthTip = Campaign_Tooltip(0x94, 0x6ED);
	Check("upside down: XFOUR, its subline the tooltip", fourth != nullptr && std::strcmp(fourth, "XFOUR") == 0
		&& fourthTip != nullptr && std::strcmp(fourthTip, "G2:Four") == 0 && Campaign_Button_Slot(0x6EB) == -1);
	Check("upside down, 800", Pixels(0x6EA, 45, 0x3A, 260, 0x88) && Pixels(0x6EC, 325, 0x3A, 260, 0x88)
		&& Pixels(0x6ED, 0x8D, 0x16C, 0x15C, 0x88));

	// Four: left to right, top to bottom.
	Make(Third);
	CCINIClass four;
	four.WriteString("UISettings", "Campaign3.Image", "g2campthird.shp");
	four.WriteString("UISettings", "Campaign4", "XFOUR");
	four.WriteString("UISettings", "Campaign4.Image", "G2CAMPFOURTH.SHP");
	Use(four);
	void const * const grid = Campaign_Template(0x94, menu.data());
	std::remove(Third);
	std::remove(Fourth);
	Check("four: a menu given", grid != nullptr);
	if (grid != nullptr) {
		std::vector<Control> const controls = Controls(grid);
		Check("four: seventeen controls", controls.size() == 17);
		Check("four: 1 and 2 above, 3 and 4 below", At(controls, 0x6EA, 33, 34, 174, 87)
			&& At(controls, 0x6EC, 217, 34, 174, 87) && At(controls, 0x6EB, 33, 216, 174, 86)
			&& At(controls, 0x6ED, 217, 216, 174, 86) && At(controls, 0x7AA, 213, 304, 205, 13));
	}
	Check("four: no sublines for the fourth", Campaign_Tooltip(0x94, 0x6ED) == nullptr);

	// A menu with a control of its own there, or not a DLGTEMPLATEEX: as
	// it is.
	std::vector<unsigned char> const ownThird = Menu(0x6EB);
	std::vector<unsigned char> const ownLabel = Menu(0x7AA);
	std::vector<unsigned char> plain = Menu();
	plain[2] = 0;
	plain[3] = 0;
	Check("controls of its own, or not a DLGTEMPLATEEX: as it is", Campaign_Template(0x94, ownThird.data()) == nullptr
		&& Campaign_Template(0x94, ownLabel.data()) == nullptr && Campaign_Template(0x94, plain.data()) == nullptr
		&& Campaign_Template(0x95, menu.data()) == nullptr);

	Library::Clear();
	Check("cleared: gamemd's", Campaign_Button_Slot(0x6EA) == -1 && Campaign_Template(0x94, menu.data()) == nullptr
		&& Campaign_Button_Shape(0x94, 0x6EB) == nullptr);
}

void TestList()
{
	using namespace Library::Gamma2;
	std::vector<unsigned char> const menu = Menu();
	CampaignClass * const first = new CampaignClass("G2CFIRST"); // never deleted
	new CampaignClass("G2CDEBUG"); // never deleted
	CampaignClass * const last = new CampaignClass("G2CLAST"); // never deleted
	int const firstIndex = CampaignClass::FindIndex("G2CFIRST");
	int const debugIndex = CampaignClass::FindIndex("G2CDEBUG");
	int const lastIndex = CampaignClass::FindIndex("G2CLAST");
	CCINIClass battles;
	battles.WriteString("G2CDEBUG", "DebugOnly", "yes");
	battles.WriteString("G2CLAST", "HoverSound", "G2CLASTSOUND");
	battles.WriteString("G2CLAST", "Summary", "G2:LastSummary");
	battles.WriteString("G2CFIRST", "Scenario", "X.MAP");
	VocClass * const lastSound = new VocClass("G2CLASTSOUND"); // never deleted
	Read_Campaign_Keys(&battles);

	CCINIClass list;
	list.WriteString("UISettings", "CampaignList", "yes");
	Use(list);
	void const * const template_ = Campaign_Template(0x94, menu.data());
	Check("list: a menu given", template_ != nullptr);
	if (template_ != nullptr) {
		std::vector<Control> const controls = Controls(template_);
		Check("list: the buttons and sublines gone, the summary added", controls.size() == 10
			&& Find(controls, 0x6EA) == nullptr && Find(controls, 0x6EC) == nullptr && Find(controls, 0x7A7) == nullptr
			&& Find(controls, 0x7A8) == nullptr);
		Check("list: the summary under the slider's labels", At(controls, 0x7AB, 137, 208, 175, 142));
		Check("list: the list over the slider, gamemd's Load button", At(controls, 0x455, 117, 31, 180, 84)
			&& At(controls, 0x50F, 137, 140, 140, 14) && At(controls, 0x71E, 137, 167, 75, 12)
			&& At(controls, 0x40E, 425, 122, 108, 23));
	}
	Check("list, 800: the list, slider and summary", Pixels(0x455, 138, 92, 350, 133)
		&& Pixels(0x50F, 0xB1, 0x109, 0x110, 0x16) && Pixels(0x7AB, 0xB1, 355, 340, 205)
		&& Campaign_Button_Slot(0x6EA) == -1);

	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = &Send;
	Platform::PostMessageHandler = &Post;
	Forget();
	Selected = 0;
	Check("list start: taken", Campaign_List_Start(&Items[0]));
	std::vector<std::intptr_t> const & rows = Sent[0x4CD];
	Check("list start: the battles but the debug one", rows.size() == 2
		&& rows[0] == reinterpret_cast<std::intptr_t>(first->Description)
		&& rows[1] == reinterpret_cast<std::intptr_t>(last->Description) && Got(0x455, 0x186));
	Check("list: each row's campaign", Campaign_List_Index(0) == firstIndex && Campaign_List_Index(1) == lastIndex
		&& Campaign_List_Index(2) == -1 && Campaign_List_Index(-1) == -1);

	// The start and a selection: the summary (none: an empty text), the
	// sound.
	Forget();
	Campaign_Menu_Started(&Items[0]);
	std::vector<std::intptr_t> const & texts = Sent[0x4B2];
	Check("list start: the first's summary, empty", texts.size() == 1 && texts[0] != 0
		&& *reinterpret_cast<WideChar const *>(texts[0]) == 0 && Got(0x7AB, 0x4B2));
	Forget();
	Selected = 1;
	int const sound = Campaign_List_Command(&Items[0], 0x455 | 0x10000);
	Check("list: the last chosen, its sound", sound == VocClass::IndexOf(lastSound));
	Check("list: its summary shown", Sent[0x4B2].size() == 1 && Sent[0x4B2][0] != 0
		&& *reinterpret_cast<WideChar const *>(Sent[0x4B2][0]) != 0);
	Selected = 0;
	Check("list: the first chosen, no sound", Campaign_List_Command(&Items[0], 0x455 | 0x10000) == -1);
	Check("list: another notification or control: none", Campaign_List_Command(&Items[0], 0x455 | 0x20000) == -2
		&& Campaign_List_Command(&Items[0], 0x686) == -2);

	// ShowDebugCampaigns: all three.
	list.WriteString("UISettings", "ShowDebugCampaigns", "yes");
	Use(list);
	Forget();
	Campaign_List_Start(&Items[0]);
	Check("debug shown: three rows", Sent[0x4CD].size() == 3 && Campaign_List_Index(1) == debugIndex);

	// Not chosen: gamemd's list.
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Forget();
	Check("gamma1: gamemd's list", !Campaign_List_Start(&Items[0]) && Sent[0x4CD].empty()
		&& Campaign_List_Command(&Items[0], 0x455 | 0x10000) == -2 && Campaign_List_Index(1) == 1);
	Library::Clear();
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::PostMessageHandler = nullptr;
	// The campaigns kept: their destructor tells the rules, not made here.
}

} // namespace

int main()
{
	TestButtons();
	TestList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
