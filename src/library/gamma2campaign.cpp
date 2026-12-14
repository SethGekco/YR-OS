// Library Gamma 2 (Ares 0.2): "Customizable Campaign Buttons" and
// "Campaign List" (docs/LIBRARIES.md, Gamma 2's UI rows): uimd.ini's
// [UISettings] CampaignX= (X 1 to 4), CampaignX.Image=, .Palette=,
// .Subline=, .Tooltip=, CampaignList=, ShowDebugCampaigns=; battlemd.ini's
// [Battle] HoverSound= and Summary=. The campaign menu's template, places,
// pictures, tooltips, hover sounds and list. See gamma2campaign.h.
// Not game functions: no addresses.
#include "library/gamma2campaign.h"
#include "library/gamma2.h"
#include "library/gamma7.h"

#include "audio/vocclass.h"
#include "campaign/campaignclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "core/basicstructures.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "platform/postmessage.h"
#include "platform/window.h"
#include "text/stricmp.h"
#include "text/stringtable.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace Library {
namespace Gamma2 {

namespace {

int const CampaignDialog = 0x94;
int const ButtonIds[Campaign_Slots] = {0x6EA, 0x6EC, 0x6EB, 0x6ED};
int const LabelIds[Campaign_Slots] = {0x7A7, 0x7A8, 0x7A9, 0x7AA};
int const SummaryId = 0x7AB;
int const ListId = 0x455;
int const SliderId = 0x50F;
int const EasierId = 0x71E;
int const HarderId = 0x670;

char const * const DefaultBattles[Campaign_Slots] = {"ALL1", "SOV1", "TUT1", "no"};
// The first two buttons' pictures and palettes are gamemd's own
// (FSALG/FSASM, FSSLG/FSSSM); the third's palette FSBCLG.PAL.
char const * const DefaultPalettes[Campaign_Slots] = {"", "", "FSBCLG.PAL", ""};
char const * const DefaultSublines[Campaign_Slots] = {"STT:AlliedCampaignIcon", "STT:SovietCampaignIcon",
	"STT:CampaignAnimTutorial", ""};

struct Button
{
	std::string Battle;
	std::string Image;
	std::string Palette;
	std::string Subline;
	std::string Tooltip;
	SHPStruct * Shape = nullptr;
	bool ShapeAllocated = false;
	BytePalette * Colors = nullptr;
	ConvertClass * Drawer = nullptr;
};
Button Buttons[Campaign_Slots];
bool ListOn = false;
bool ShowDebug = false;
bool Read = false;
bool ArtLoaded = false;

// The battles' own keys, by campaign ID (kept with the campaigns: read
// with them, not forgotten by the library's reset).
struct Battle
{
	std::string Id;
	bool Debug = false;
	std::string Sound;
	std::string Summary;
};
std::vector<Battle> Battles;

// The list's rows: each one's campaign (CampaignClass::Array's index).
std::vector<int> Rows;

// The places: two rows, one button in a row at gamemd's place, two at the
// halves.
enum Place { Nowhere, Upper, Lower, UpperLeft, UpperRight, LowerLeft, LowerRight };
int Places[Campaign_Slots] = {};
bool Changed = false; // a layout other than gamemd's (or the list)

struct Rect
{
	short X;
	short Y;
	short Width;
	short Height;
};
// Indexed by Place: the buttons and their labels in the template's dialog
// units (a screen under 800 wide), then in pixels (800 wide or more,
// gamemd's fixed places for one button in a row).
Rect const UnitButtons[7] = {{0, 0, 0, 0}, {125, 34, 174, 87}, {125, 216, 173, 86}, {33, 34, 174, 87},
	{217, 34, 174, 87}, {33, 216, 174, 86}, {217, 216, 174, 86}};
Rect const UnitLabels[7] = {{0, 0, 0, 0}, {4, 123, 415, 13}, {3, 304, 420, 13}, {4, 123, 205, 13},
	{213, 123, 205, 13}, {4, 304, 205, 13}, {213, 304, 205, 13}};
Rect const PixelButtons[7] = {{0, 0, 0, 0}, {0x8D, 0x3A, 0x15C, 0x88}, {0x8D, 0x16C, 0x15C, 0x88},
	{45, 0x3A, 260, 0x88}, {325, 0x3A, 260, 0x88}, {45, 0x16C, 260, 0x88}, {325, 0x16C, 260, 0x88}};
Rect const PixelLabels[7] = {{0, 0, 0, 0}, {10, 0xC6, 0x262, 0x14}, {10, 0x1F9, 0x262, 0x14},
	{10, 0xC6, 300, 0x14}, {320, 0xC6, 300, 0x14}, {10, 0x1F9, 300, 0x14}, {320, 0x1F9, 300, 0x14}};
// The list's layout, modelled on the page's picture (an 800x600 screen):
// the list centred over the slider at the top of the main area, 19 pixels
// (12 dialog units) a row; the slider, its labels and the summary (at the
// slider's left, down to the menu's foot) as far under the list as
// gamemd's slider is under a list of 7 rows. The rows: Gamma 7's
// CampaignListSize (7 before it); no summary with its ShowSummary=no.
bool List_Place(int id, bool pixels, Rect & place)
{
	int const rows = Gamma7::List_Rows();
	auto put = [&place](int x, int y, int width, int height) {
		place = Rect{static_cast<short>(x), static_cast<short>(y), static_cast<short>(width),
			static_cast<short>(height)};
		return true;
	};
	if (id == SummaryId && !Gamma7::List_Summary()) {
		return false;
	}
	if (pixels) {
		int const shift = (rows - 7) * 19;
		switch (id) {
		case ListId: return put(138, 92, 350, rows * 19);
		case SliderId: return put(0xB1, 0x109 + shift, 0x110, 0x16);  // gamemd's, moved
		case EasierId: return put(0xB1, 0x123 + shift, 0x8D, 0x14);
		case HarderId: return put(0x135, 0x123 + shift, 0x8D, 0x14);
		case SummaryId: return put(0xB1, 355 + shift, 340, 560 - (355 + shift));
		default: return false;
		}
	}
	int const shift = (rows - 7) * 12;
	switch (id) {
	case ListId: return put(117, 31, 180, rows * 12);
	case SliderId: return put(137, 140 + shift, 140, 14); // the template's, moved
	case EasierId: return put(137, 167 + shift, 75, 12);
	case HarderId: return put(203, 167 + shift, 75, 12);
	case SummaryId: return put(137, 208 + shift, 175, 350 - (208 + shift));
	default: return false;
	}
}

void Free_Art()
{
	for (Button & button : Buttons) {
		if (button.ShapeAllocated && button.Shape != nullptr) {
			button.Shape->~SHPStruct();
			::operator delete(button.Shape);
		}
		button.Shape = nullptr;
		button.ShapeAllocated = false;
		if (button.Colors != nullptr) {
			::operator delete(button.Colors);
			button.Colors = nullptr;
		}
		if (button.Drawer != nullptr) {
			delete button.Drawer;
			button.Drawer = nullptr;
		}
	}
	ArtLoaded = false;
}

void Defaults()
{
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		Button & button = Buttons[slot];
		button.Battle = DefaultBattles[slot];
		button.Image.clear();
		button.Palette.clear();
		button.Subline = DefaultSublines[slot];
		button.Tooltip.clear();
	}
	ListOn = false;
	ShowDebug = false;
}

void Settings()
{
	if (Read) {
		return;
	}
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_Campaign_Buttons(&ui);
}

std::string Upper_Case(std::string text)
{
	for (char & c : text) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return text;
}

// The pictures and palettes, loaded at the first ask (kept until Reset).
void Load_Art()
{
	if (ArtLoaded) {
		return;
	}
	ArtLoaded = true;
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		Button & button = Buttons[slot];
		if (!button.Image.empty()) {
			std::string const name = Upper_Case(button.Image);
			button.Shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name.c_str(), button.ShapeAllocated));
		}
		if (slot >= 2 && button.Shape == nullptr) {
			continue; // not shown: no palette
		}
		std::string const palette = Upper_Case(button.Palette.empty() ? DefaultPalettes[slot] : button.Palette);
		if (!palette.empty()) {
			ConvertClass::CreateFromFile(palette.c_str(), button.Colors, button.Drawer);
		}
	}
}

bool Hidden_Battle(std::string const & battle)
{
	return battle.empty() || Game_stricmp(battle.c_str(), "no") == 0;
}

// Whether button `slot` is on the menu (the list shows none).
bool Shown(int slot)
{
	Settings();
	if (ListOn || Hidden_Battle(Buttons[slot].Battle)) {
		return false;
	}
	if (slot < 2) {
		return true;
	}
	Load_Art();
	return Buttons[slot].Shape != nullptr;
}

void Arrange()
{
	int shown[Campaign_Slots] = {};
	int count = 0;
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		Places[slot] = Nowhere;
		if (Shown(slot)) {
			shown[count++] = slot;
		}
	}
	switch (count) {
	case 1:
		Places[shown[0]] = Upper;
		break;
	case 2:
		Places[shown[0]] = Upper;
		Places[shown[1]] = Lower;
		break;
	case 3:
		if (shown[2] == 3 && shown[1] != 2) {
			// The fourth without the third: two above, one below.
			Places[shown[0]] = UpperLeft;
			Places[shown[1]] = UpperRight;
			Places[shown[2]] = Lower;
		} else {
			Places[shown[0]] = Upper;
			Places[shown[1]] = LowerLeft;
			Places[shown[2]] = LowerRight;
		}
		break;
	case 4:
		Places[0] = UpperLeft;
		Places[1] = UpperRight;
		Places[2] = LowerLeft;
		Places[3] = LowerRight;
		break;
	default:
		break;
	}
	Changed = ListOn || Places[0] != Upper || Places[1] != Lower || Places[2] != Nowhere || Places[3] != Nowhere;
}

int Slot_Of_Button(int id)
{
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		if (ButtonIds[slot] == id) {
			return slot;
		}
	}
	return -1;
}

int Slot_Of_Label(int id)
{
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		if (LabelIds[slot] == id) {
			return slot;
		}
	}
	return -1;
}

Battle * Battle_Of(char const * id)
{
	for (Battle & battle : Battles) {
		if (Game_stricmp(battle.Id.c_str(), id) == 0) {
			return &battle;
		}
	}
	return nullptr;
}

// A battle's hover sound: its HoverSound=, else the original campaigns'.
int Battle_Sound(char const * id)
{
	std::string name;
	if (Battle const * const battle = Battle_Of(id)) {
		name = battle->Sound;
	}
	if (name.empty()) {
		if (Game_stricmp(id, "ALL1") == 0) {
			name = "AlliedCampaignSelect";
		} else if (Game_stricmp(id, "SOV1") == 0) {
			name = "SovietCampaignSelect";
		} else if (Game_stricmp(id, "TUT1") == 0) {
			name = "BootCampSelect";
		}
	}
	return name.empty() ? -1 : VocClass::FindIndex(name.c_str());
}

WideChar const * Text_Of(std::string const & label)
{
	static WideChar const Empty[1] = {0};
	if (label.empty()) {
		return Empty;
	}
	return StringTable::LoadString(label.c_str(), nullptr, "gamma2campaign.cpp", 0);
}

void Show_Summary(void * dialog)
{
	void * const summary = Platform::Get_Dialog_Item(dialog, SummaryId);
	if (summary == nullptr) {
		return;
	}
	int row = -1;
	if (void * const list = Platform::Get_Dialog_Item(dialog, ListId)) {
		row = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
	}
	int const campaign = Campaign_List_Index(row);
	std::string label;
	if (campaign >= 0 && campaign < CampaignClass::Array.Count) {
		if (Battle const * const battle = Battle_Of(CampaignClass::Array.Items[campaign]->ID)) {
			label = battle->Summary;
		}
	}
	Platform::Send_Message(summary, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Text_Of(label)));
}

// The template's parts (DLGTEMPLATEEX).
unsigned Word(unsigned char const * at)
{
	return static_cast<unsigned>(at[0]) | static_cast<unsigned>(at[1]) << 8;
}

unsigned Dword(unsigned char const * at)
{
	return Word(at) | Word(at + 2) << 16;
}

void Put_Word(unsigned char * at, unsigned value)
{
	at[0] = static_cast<unsigned char>(value);
	at[1] = static_cast<unsigned char>(value >> 8);
}

void Put_Dword(unsigned char * at, unsigned value)
{
	Put_Word(at, value & 0xFFFF);
	Put_Word(at + 2, value >> 16);
}

// The length in bytes of a template string or ordinal at `at`
// (sz_Or_Ord), or -1 past `end`.
int Field_Size(unsigned char const * at, unsigned char const * end)
{
	if (at + 2 > end) {
		return -1;
	}
	unsigned const first = Word(at);
	if (first == 0) {
		return 2;
	}
	if (first == 0xFFFF) {
		return at + 4 <= end ? 4 : -1;
	}
	unsigned char const * scan = at;
	while (scan + 2 <= end) {
		if (Word(scan) == 0) {
			return static_cast<int>(scan + 2 - at);
		}
		scan += 2;
	}
	return -1;
}

unsigned char Built[0x1000];

bool Append(unsigned & out, unsigned char const * item, unsigned size, int id, Rect const & place)
{
	out = (out + 3) & ~3u;
	if (out + size > sizeof(Built)) {
		return false;
	}
	std::memcpy(Built + out, item, size);
	Put_Word(Built + out + 0x0C, static_cast<unsigned short>(place.X));
	Put_Word(Built + out + 0x0E, static_cast<unsigned short>(place.Y));
	Put_Word(Built + out + 0x10, static_cast<unsigned short>(place.Width));
	Put_Word(Built + out + 0x12, static_cast<unsigned short>(place.Height));
	Put_Dword(Built + out + 0x14, static_cast<unsigned>(id));
	out += size;
	return true;
}

} // namespace

void Read_Campaign_Buttons(INIClass * ui)
{
	Read = true;
	Free_Art();
	Defaults();
	char key[32];
	char value[0x100];
	auto read = [&](int slot, char const * part, std::string & target) {
		if (part[0] != '\0') {
			std::snprintf(key, sizeof(key), "Campaign%d.%s", slot + 1, part);
		} else {
			std::snprintf(key, sizeof(key), "Campaign%d", slot + 1);
		}
		if (ui->ReadString("UISettings", key, "", value, sizeof(value)) > 0) {
			target = value;
		}
	};
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		Button & button = Buttons[slot];
		read(slot, "", button.Battle);
		read(slot, "Image", button.Image);
		read(slot, "Palette", button.Palette);
		read(slot, "Subline", button.Subline);
		read(slot, "Tooltip", button.Tooltip);
	}
	ListOn = ui->ReadBool("UISettings", "CampaignList", false);
	ShowDebug = ui->ReadBool("UISettings", "ShowDebugCampaigns", false);
	Gamma7::Read_List_Keys(ui);
}

void Read_Campaign_Keys(INIClass * ini)
{
	char value[0x100];
	for (int i = 0; i < CampaignClass::Array.Count; ++i) {
		char const * const id = CampaignClass::Array.Items[i]->ID;
		if (ini->GetSection(id) == nullptr) {
			continue;
		}
		Battle * battle = Battle_Of(id);
		if (battle == nullptr) {
			Battles.push_back(Battle{});
			battle = &Battles.back();
			battle->Id = id;
		}
		battle->Debug = ini->ReadBool(id, "DebugOnly", false);
		battle->Sound.clear();
		if (ini->ReadString(id, "HoverSound", "", value, sizeof(value)) > 0) {
			battle->Sound = value;
		}
		battle->Summary.clear();
		if (ini->ReadString(id, "Summary", "", value, sizeof(value)) > 0) {
			battle->Summary = value;
		}
	}
}

void const * Campaign_Template(int id, void const * source)
{
	if (id != CampaignDialog || source == nullptr || !In_Series()) {
		return nullptr;
	}
	Arrange();
	if (!Changed) {
		return nullptr;
	}
	auto const * const from = static_cast<unsigned char const *>(source);
	// The template's size is not known here (a locked resource): the
	// parse stops at its own fields, read no farther than 4,096 bytes.
	unsigned char const * const end = from + sizeof(Built);
	if (Word(from) != 1 || Word(from + 2) != 0xFFFF) {
		return nullptr;
	}
	unsigned const style = Dword(from + 0x0C);
	unsigned const count = Word(from + 0x10);
	unsigned char const * at = from + 0x1A;
	for (int field = 0; field < 3; ++field) {
		int const length = Field_Size(at, end);
		if (length < 0) {
			return nullptr;
		}
		at += length;
	}
	if ((style & 0x40) != 0) { // DS_SETFONT: point size, weight, italic, charset, typeface
		at += 6;
		int const length = Field_Size(at, end);
		if (length < 0) {
			return nullptr;
		}
		at += length;
	}
	unsigned const header = static_cast<unsigned>(at - from);
	if (header > sizeof(Built)) {
		return nullptr;
	}
	std::memcpy(Built, from, header);
	unsigned out = header;
	unsigned items = 0;
	unsigned char const * button = nullptr;
	unsigned buttonSize = 0;
	unsigned char const * label = nullptr;
	unsigned labelSize = 0;
	for (unsigned item = 0; item < count; ++item) {
		at = from + ((static_cast<unsigned>(at - from) + 3) & ~3u);
		if (at + 0x18 > end) {
			return nullptr;
		}
		unsigned char const * scan = at + 0x18;
		for (int field = 0; field < 2; ++field) {
			int const length = Field_Size(scan, end);
			if (length < 0) {
				return nullptr;
			}
			scan += length;
		}
		if (scan + 2 > end) {
			return nullptr;
		}
		scan += 2 + Word(scan);
		if (scan > end) {
			return nullptr;
		}
		unsigned const size = static_cast<unsigned>(scan - at);
		int const control = static_cast<int>(Dword(at + 0x14));
		int const buttonSlot = Slot_Of_Button(control);
		int const labelSlot = Slot_Of_Label(control);
		if (buttonSlot >= 2 || labelSlot >= 2 || control == SummaryId) {
			return nullptr; // a menu with controls of its own there: left as it is
		}
		if (buttonSlot >= 0 || labelSlot >= 0) {
			int const slot = buttonSlot >= 0 ? buttonSlot : labelSlot;
			// The first button's and label's items serve the added ones
			// (else the second's).
			if (buttonSlot == 0 || (button == nullptr && buttonSlot >= 0)) {
				button = at;
				buttonSize = size;
			}
			if (labelSlot == 0 || (label == nullptr && labelSlot >= 0)) {
				label = at;
				labelSize = size;
			}
			if (Places[slot] != Nowhere) {
				Rect const & place = buttonSlot >= 0 ? UnitButtons[Places[slot]] : UnitLabels[Places[slot]];
				if (!Append(out, at, size, control, place)) {
					return nullptr;
				}
				++items;
			}
		} else if (Rect listed{}; ListOn && List_Place(control, false, listed)) {
			if (!Append(out, at, size, control, listed)) {
				return nullptr;
			}
			++items;
		} else {
			out = (out + 3) & ~3u;
			if (out + size > sizeof(Built)) {
				return nullptr;
			}
			std::memcpy(Built + out, at, size);
			out += size;
			++items;
		}
		at = scan;
	}
	if (button == nullptr || label == nullptr) {
		return nullptr;
	}
	// The third and fourth: the first button's item (its class and
	// style) and the first label's, placed, with their own ids.
	for (int slot = 2; slot < Campaign_Slots; ++slot) {
		if (Places[slot] == Nowhere) {
			continue;
		}
		if (!Append(out, button, buttonSize, ButtonIds[slot], UnitButtons[Places[slot]])
			|| !Append(out, label, labelSize, LabelIds[slot], UnitLabels[Places[slot]])) {
			return nullptr;
		}
		items += 2;
	}
	if (Rect summary{}; ListOn && List_Place(SummaryId, false, summary)) {
		if (!Append(out, label, labelSize, SummaryId, summary)) {
			return nullptr;
		}
		++items;
	}
	Put_Word(Built + 0x10, items);
	return Built;
}

bool Campaign_Control_Rect(int dialog, int id, int renderWidth, RectangleStruct * rect)
{
	if (dialog != CampaignDialog || renderWidth < 800 || !In_Series()) {
		return false;
	}
	Arrange();
	if (!Changed) {
		return false;
	}
	Rect const * place = nullptr;
	int const buttonSlot = Slot_Of_Button(id);
	int const labelSlot = Slot_Of_Label(id);
	if (buttonSlot >= 0 && Places[buttonSlot] != Nowhere) {
		place = &PixelButtons[Places[buttonSlot]];
	} else if (labelSlot >= 0 && Places[labelSlot] != Nowhere) {
		place = &PixelLabels[Places[labelSlot]];
	}
	Rect listed{};
	if (place == nullptr && ListOn && List_Place(id, true, listed)) {
		place = &listed;
	}
	if (place == nullptr) {
		return false;
	}
	*rect = RectangleStruct{place->X, place->Y, place->Width, place->Height};
	return true;
}

int Campaign_Button_Slot(int id)
{
	if (!In_Series()) {
		return -1;
	}
	int const slot = Slot_Of_Button(id);
	return slot >= 0 && Shown(slot) ? slot : -1;
}

char const * Campaign_Button_Battle(int id)
{
	int const slot = Campaign_Button_Slot(id);
	return slot >= 0 ? Buttons[slot].Battle.c_str() : nullptr;
}

bool Campaign_Button_Sound(int id, int * sound)
{
	int const slot = Campaign_Button_Slot(id);
	if (slot < 0) {
		return false;
	}
	*sound = Battle_Sound(Buttons[slot].Battle.c_str());
	return true;
}

SHPStruct * Campaign_Button_Shape(int dialog, int id)
{
	if (dialog != CampaignDialog) {
		return nullptr;
	}
	int const slot = Campaign_Button_Slot(id);
	if (slot < 0) {
		return nullptr;
	}
	Load_Art();
	return Buttons[slot].Shape;
}

ConvertClass * Campaign_Button_Drawer(int dialog, int id)
{
	if (dialog != CampaignDialog) {
		return nullptr;
	}
	int const slot = Campaign_Button_Slot(id);
	if (slot < 0) {
		return nullptr;
	}
	Load_Art();
	return Buttons[slot].Drawer;
}

char const * Campaign_Tooltip(int dialog, int id)
{
	if (dialog != CampaignDialog) {
		return nullptr;
	}
	int const slot = Campaign_Button_Slot(id);
	if (slot < 0) {
		return nullptr;
	}
	Button const & button = Buttons[slot];
	std::string const & label = button.Tooltip.empty() ? button.Subline : button.Tooltip;
	return label.empty() ? nullptr : label.c_str();
}

bool Campaign_List_Start(void * dialog)
{
	if (!In_Series()) {
		return false;
	}
	Settings();
	if (!ListOn) {
		return false;
	}
	Rows.clear();
	void * const list = Platform::Get_Dialog_Item(dialog, ListId);
	for (int i = 0; i < CampaignClass::Array.Count; ++i) {
		CampaignClass * const campaign = CampaignClass::Array.Items[i];
		Battle const * const battle = Battle_Of(campaign->ID);
		if (!ShowDebug && battle != nullptr && battle->Debug) {
			continue;
		}
		Rows.push_back(i);
		if (list != nullptr) {
			Platform::Send_Message(list, 0x4CD, 0, reinterpret_cast<std::intptr_t>(campaign->Description));
		}
	}
	if (list != nullptr) {
		Platform::Send_Message(list, 0x186, 0, 0); // LB_SETCURSEL, the first row
	}
	return true;
}

void Campaign_Menu_Started(void * dialog)
{
	if (!In_Series()) {
		return;
	}
	Settings();
	if (ListOn) {
		Show_Summary(dialog);
		return;
	}
	for (int slot = 0; slot < Campaign_Slots; ++slot) {
		if (!Shown(slot)) {
			continue;
		}
		if (void * const label = Platform::Get_Dialog_Item(dialog, LabelIds[slot])) {
			Platform::Send_Message(label, 0x4B2, 0, reinterpret_cast<std::intptr_t>(Text_Of(Buttons[slot].Subline)));
		}
		if (slot >= 2) {
			// As gamemd starts the Allied and Soviet buttons: light out,
			// the dialog told of each frame (0x4D7).
			Platform::Send_Dialog_Item_Message(dialog, ButtonIds[slot], 0x4D5, 0, 0);
			Platform::Send_Dialog_Item_Message(dialog, ButtonIds[slot], 0x4D4, 0, 0);
			if (void * const button = Platform::Get_Dialog_Item(dialog, ButtonIds[slot])) {
				Platform::Post_Message(button, 0x4D7, 0, reinterpret_cast<std::intptr_t>(dialog));
			}
		}
	}
}

int Campaign_List_Command(void * dialog, std::uintptr_t wParam)
{
	if (!In_Series()) {
		return -2;
	}
	Settings();
	if (!ListOn || (wParam & 0xFFFF) != static_cast<unsigned>(ListId) || (wParam >> 16) != 1) { // LBN_SELCHANGE
		return -2;
	}
	Show_Summary(dialog);
	int row = -1;
	if (void * const list = Platform::Get_Dialog_Item(dialog, ListId)) {
		row = static_cast<int>(Platform::Send_Message(list, 0x188, 0, 0)); // LB_GETCURSEL
	}
	int const campaign = Campaign_List_Index(row);
	if (campaign < 0 || campaign >= CampaignClass::Array.Count) {
		return -1;
	}
	return Battle_Sound(CampaignClass::Array.Items[campaign]->ID);
}

int Campaign_List_Index(int selection)
{
	if (!In_Series()) {
		return selection;
	}
	Settings();
	if (!ListOn || selection < 0) {
		return selection;
	}
	return selection < static_cast<int>(Rows.size()) ? Rows[selection] : -1;
}

void Reset_Campaign_Buttons()
{
	Free_Art();
	Defaults();
	Read = false;
	Rows.clear();
	for (int & place : Places) {
		place = Nowhere;
	}
	Changed = false;
}

} // namespace Gamma2
} // namespace Library
