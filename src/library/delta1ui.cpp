// Library Delta 1 (Phobos 0.1 and 0.1.1): the score themes, the sidebar's
// GDI positions and the extended sidebar tooltips; delta1.h.

#include "library/delta1.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "scenario/scenarioclass.h"
#include "side/sideclass.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "types/technotypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "file/ccfileclass.h"
#include "ui/cctooltip.h"

#include <cstdio>
#include <string>
#include <unordered_map>

namespace Library {
namespace Delta1 {

namespace {

struct SideKeys
{
	std::string WinTheme;  // IngameScore.WinTheme=
	std::string LoseTheme; // IngameScore.LoseTheme=
	int GDIPositions = -1; // Sidebar.GDIPositions= (-1: not given)
};

struct TipKeys
{
	bool Extended = false;  // [ToolTips] ExtendedToolTips=
	std::string CostLabel;  // CostLabel= (a CSF label; none: $)
	std::string PowerLabel; // PowerLabel= (none: U+26A1)
	std::string TimeLabel;  // TimeLabel= (none: U+231A)
	std::string ShotsFormat; // Delta 4 SWShotsFormat= (none: "Shots: %d")
	bool Anchored = false;   // Delta 4 AnchoredToolTips=
	int MaxWidth = 0;       // MaxWidth= (pixels; 0: no limit of its own)
	bool Descriptions = true; // RA2MD.INI [Phobos] ToolTipDescriptions=
};

std::unordered_map<std::string, SideKeys> Sides; // side IDs, upper case
std::unordered_map<void const *, std::string> Descriptions; // TechnoType or SWType: UIDescription=
TipKeys Tips;
bool UIRead = false;    // uimd.ini's keys read (Ensure_UI)
bool SpawnDotsOff = false; // [LoadingScreen] DisableEmptySpawnPositions=
WideChar TipBuffer[1024] = {}; // an extended tip
WideChar LongText[1024] = {};  // the whole text of the tip on show
RectangleStruct Both{};        // Tip_Area's answer for a sidebar tip

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper;
}

SideKeys const * Player_Side()
{
	if (!In_Series() || Sides.empty() || ScenarioClass::Instance == nullptr) {
		return nullptr;
	}
	int const side = ScenarioClass::Instance->PlayerSideIndex;
	if (side < 0 || side >= SideClass::Array.Count) {
		return nullptr;
	}
	auto const found = Sides.find(Upper(SideClass::Array.Items[side]->ID));
	return found != Sides.end() ? &found->second : nullptr;
}

std::string Read(INIClass * ini, char const * section, char const * key)
{
	char value[0x100];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string text(value);
	std::size_t const first = text.find_first_not_of(" \t");
	std::size_t const last = text.find_last_not_of(" \t");
	return first == std::string::npos ? std::string() : text.substr(first, last - first + 1);
}

// Appends `text` to the tip buffer (cut at its end).
void Append(std::size_t & length, WideChar const * text)
{
	for (; text != nullptr && *text != 0 && length + 1 < sizeof(TipBuffer) / sizeof(TipBuffer[0]); ++text) {
		TipBuffer[length++] = *text;
	}
	TipBuffer[length] = 0;
}

void Append(std::size_t & length, char const * text)
{
	for (; text != nullptr && *text != 0 && length + 1 < sizeof(TipBuffer) / sizeof(TipBuffer[0]); ++text) {
		TipBuffer[length++] = static_cast<unsigned char>(*text);
	}
	TipBuffer[length] = 0;
}

// A label's text from the string table, else the character given.
void Append_Label(std::size_t & length, std::string const & label, WideChar fallback)
{
	if (!label.empty()) {
		Append(length, StringTable::LoadString(label.c_str(), nullptr, __FILE__, __LINE__));
		return;
	}
	WideChar const text[2] = {fallback, 0};
	Append(length, text);
}

// Delta 4 (Phobos 0.4) SWShotsFormat=: the format's %d's are the shots
// left, then SW.Shots=, and %% a percent sign; any other % is shown as it
// is (Modelled: no other conversion is run).
void Append_Shots(std::size_t & length, int left, int total)
{
	static WideChar const fallback[] = u"Shots: %d";
	WideChar const * format = fallback;
	if (!Tips.ShotsFormat.empty()) {
		format = StringTable::LoadString(Tips.ShotsFormat.c_str(), nullptr, __FILE__, __LINE__);
	}
	int used = 0;
	char number[32];
	for (; format != nullptr && *format != 0; ++format) {
		if (format[0] == u'%' && format[1] == u'%') {
			Append(length, u"%");
			++format;
		} else if (format[0] == u'%' && format[1] == u'd' && used < 2) {
			std::snprintf(number, sizeof(number), "%d", used == 0 ? left : total);
			Append(length, number);
			++used;
			++format;
		} else {
			WideChar const one[2] = {format[0], 0};
			Append(length, one);
		}
	}
}

void Append_Description(std::size_t & length, void const * type)
{
	if (!Tips.Descriptions) {
		return;
	}
	auto const found = Descriptions.find(type);
	if (found == Descriptions.end() || found->second.empty()) {
		return;
	}
	Append(length, u"\n");
	Append(length, StringTable::LoadString(found->second.c_str(), nullptr, __FILE__, __LINE__));
}

// uimd.ini read once, when a key is first asked for: the game reads the
// file only with the side's archives, and its rules again only after the
// loading screen is drawn.
void Ensure_UI()
{
	if (UIRead) {
		return;
	}
	CCINIClass ui;
	CCFileClass file("UIMD.INI");
	if (file.Exists(false)) {
		ui.ReadCCFile(&file, false, false);
	}
	Read_UI_Keys(&ui);
}

} // namespace

void Read_Side_Keys(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	for (int i = 0; i < SideClass::Array.Count; ++i) {
		char const * const section = SideClass::Array.Items[i]->ID;
		std::string const id = Upper(section);
		if (ini == CCINIClass::INI_Rules) {
			Sides.erase(id);
		}
		bool const win = ini->Exists(section, "IngameScore.WinTheme");
		bool const lose = ini->Exists(section, "IngameScore.LoseTheme");
		bool const gdi = ini->Exists(section, "Sidebar.GDIPositions");
		if (!win && !lose && !gdi) {
			continue;
		}
		SideKeys & keys = Sides[id];
		if (win) {
			keys.WinTheme = Read(ini, section, "IngameScore.WinTheme");
		}
		if (lose) {
			keys.LoseTheme = Read(ini, section, "IngameScore.LoseTheme");
		}
		if (gdi) {
			keys.GDIPositions = ini->ReadBool(section, "Sidebar.GDIPositions", i == 0) ? 1 : 0;
		}
	}
}

void Read_UI_Keys(CCINIClass * ui)
{
	if (ui == nullptr) {
		return;
	}
	UIRead = true;
	SpawnDotsOff = ui->ReadBool("LoadingScreen", "DisableEmptySpawnPositions", SpawnDotsOff);
	Tips.Extended = ui->ReadBool("ToolTips", "ExtendedToolTips", Tips.Extended);
	if (ui->Exists("ToolTips", "CostLabel")) {
		Tips.CostLabel = Read(ui, "ToolTips", "CostLabel");
	}
	if (ui->Exists("ToolTips", "PowerLabel")) {
		Tips.PowerLabel = Read(ui, "ToolTips", "PowerLabel");
	}
	if (ui->Exists("ToolTips", "TimeLabel")) {
		Tips.TimeLabel = Read(ui, "ToolTips", "TimeLabel");
	}
	Tips.Anchored = ui->ReadBool("ToolTips", "AnchoredToolTips", Tips.Anchored);
	if (ui->Exists("ToolTips", "SWShotsFormat")) {
		Tips.ShotsFormat = Read(ui, "ToolTips", "SWShotsFormat");
	}
	Tips.MaxWidth = ui->ReadInteger("ToolTips", "MaxWidth", Tips.MaxWidth);
	Tips.Descriptions = CCINIClass::INI_RA2MD.ReadBool("Phobos", "ToolTipDescriptions", true);
}

void Read_Description(void const * type, char const * section, INIClass * ini)
{
	if (!In_Series() || type == nullptr || section == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Descriptions.erase(type);
	}
	if (ini->Exists(section, "UIDescription")) {
		Descriptions[type] = Read(ini, section, "UIDescription");
	}
}

int Score_Theme(int fallback)
{
	SideKeys const * const keys = Player_Side();
	if (keys == nullptr) {
		return fallback;
	}
	bool const won = HouseClass::CurrentPlayer != nullptr && HouseClass::CurrentPlayer->IsWinner;
	std::string const & theme = won ? keys->WinTheme : keys->LoseTheme;
	if (theme.empty()) {
		return fallback;
	}
	return ThemeClass::Instance.FindIndex(theme.c_str());
}

bool GDI_Positions(bool fallback)
{
	SideKeys const * const keys = Player_Side();
	return keys != nullptr && keys->GDIPositions != -1 ? keys->GDIPositions == 1 : fallback;
}

bool Extended_Tips()
{
	if (!In_Series()) {
		return false;
	}
	Ensure_UI();
	return Tips.Extended;
}

bool Spawn_Dots_Hidden()
{
	if (!In_Series()) {
		return false;
	}
	Ensure_UI();
	return SpawnDotsOff;
}

WideChar const * Extended_Tip(AbstractType kind, int index)
{
	if (!Extended_Tips() || index < 0) {
		return nullptr;
	}
	std::size_t length = 0;
	TipBuffer[0] = 0;
	char number[32];
	if (kind == AbstractType::Special) {
		if (index >= SuperWeaponTypeClass::Array.Count) {
			return nullptr;
		}
		SuperWeaponTypeClass const * const type = SuperWeaponTypeClass::ArrayItems[index];
		Append(length, type->UIName);
		int const cost = Gamma1::Money_Amount(type);
		int const seconds = type->RechargeTime / 15;
		if (cost != 0 || seconds > 0) {
			Append(length, u"\n");
		}
		if (cost != 0) {
			Append_Label(length, Tips.CostLabel, u'$');
			std::snprintf(number, sizeof(number), "%d", cost < 0 ? -cost : cost);
			Append(length, number);
		}
		if (seconds > 0) {
			if (cost != 0) {
				Append(length, u" ");
			}
			Append_Label(length, Tips.TimeLabel, u'⌚');
			std::snprintf(number, sizeof(number), "%d:%02d", seconds / 60, seconds % 60);
			Append(length, number);
		}
		// Delta 4 (Phobos 0.4): Ares' SW.Shots= (Gamma 12) on a line of
		// its own.
		int left = 0;
		int total = 0;
		if (Delta_Series() >= 4 && Gamma12::Shots_Of(HouseClass::CurrentPlayer, index, &left, &total)) {
			Append(length, u"\n");
			Append_Shots(length, left, total);
		}
		Append_Description(length, type);
		return TipBuffer;
	}
	TechnoTypeClass * const type = TechnoTypeClass::GetByTypeAndIndex(kind, index);
	if (type == nullptr) {
		return nullptr;
	}
	Append(length, type->UIName);
	Append(length, u"\n");
	Append_Label(length, Tips.CostLabel, u'$');
	std::snprintf(number, sizeof(number), "%d", type->GetActualCost(HouseClass::CurrentPlayer));
	Append(length, number);
	if (type->WhatAmI() == AbstractType::BuildingType) {
		BuildingTypeClass const * const building = static_cast<BuildingTypeClass const *>(type);
		int const power = building->Power - building->Drain;
		if (power != 0) {
			Append(length, u" ");
			Append_Label(length, Tips.PowerLabel, u'⚡');
			std::snprintf(number, sizeof(number), "%+d", power);
			Append(length, number);
		}
	}
	// Delta 3 (0.3): the build time for the player (m:ss at 15 frames a
	// second, as the recharge time above).
	int const frames = Delta3::Build_Frames(type, HouseClass::CurrentPlayer);
	if (frames >= 0) {
		int const seconds = frames / 15;
		Append(length, u" ");
		Append_Label(length, Tips.TimeLabel, u'⌚');
		std::snprintf(number, sizeof(number), "%d:%02d", seconds / 60, seconds % 60);
		Append(length, number);
	}
	Append_Description(length, type);
	return TipBuffer;
}

void Keep_Tip(WideChar const * text)
{
	LongText[0] = 0;
	if (!Extended_Tips() || text == nullptr) {
		return;
	}
	std::size_t i = 0;
	for (; text[i] != 0 && i + 1 < sizeof(LongText) / sizeof(LongText[0]); ++i) {
		LongText[i] = text[i];
	}
	LongText[i] = 0;
}

WideChar const * Tip_Text(WideChar const * shown)
{
	if (!Extended_Tips() || shown == nullptr || LongText[0] == 0) {
		return shown;
	}
	// The same tip: the shown text is the long one's first 256 units.
	for (int i = 0; i < 0x100; ++i) {
		if (shown[i] != LongText[i]) {
			return shown;
		}
		if (shown[i] == 0) {
			return LongText;
		}
	}
	return LongText;
}

int Tip_Width(int fallback)
{
	if (!Extended_Tips() || Tips.MaxWidth <= 0) {
		return fallback;
	}
	return Tips.MaxWidth;
}

RectangleStruct const * Tip_Area(RectangleStruct const * fallback)
{
	if (!Extended_Tips() || fallback != &DSurface::SidebarBounds) {
		return fallback;
	}
	// A sidebar tip may reach into the view: the two areas together.
	RectangleStruct const & view = DSurface::ViewBounds;
	RectangleStruct const & side = DSurface::SidebarBounds;
	int const left = view.X < side.X ? view.X : side.X;
	int const top = view.Y < side.Y ? view.Y : side.Y;
	int const right = view.X + view.Width > side.X + side.Width ? view.X + view.Width : side.X + side.Width;
	int const bottom = view.Y + view.Height > side.Y + side.Height ? view.Y + view.Height : side.Y + side.Height;
	Both = RectangleStruct{left, top, right - left, bottom - top};
	return &Both;
}

bool Anchor_Tip(ToolTipManagerData & from, RectangleStruct const * area)
{
	if (Delta_Series() < 4 || !Extended_Tips() || !Tips.Anchored || area != &Both) {
		return true;
	}
	// Beside the sidebar, on the view's side; the height as placed.
	RectangleStruct const & side = DSurface::SidebarBounds;
	from.Dimension.X = GameOptionsClass::Instance.SidebarMode ? side.X - from.Dimension.Width : side.X + side.Width;
	return true;
}

bool Draw_Straddling(ToolTipManagerData const & from, bool fullRedraw)
{
	if (!Extended_Tips() || !fullRedraw) {
		return false;
	}
	// Where the view meets the sidebar, in screen pixels.
	bool const right = GameOptionsClass::Instance.SidebarMode;
	int const edge = right ? DSurface::ViewBounds.X + DSurface::ViewBounds.Width
						   : DSurface::SidebarBounds.X + DSurface::SidebarBounds.Width;
	int const x = from.Dimension.X;
	if (!(x < edge && x + from.Dimension.Width > edge)) {
		return false;
	}
	BitFont * const font = BitFont::Instance;
	if (font == nullptr) {
		return false;
	}
	WideChar const * const text = Tip_Text(from.HelpText);
	int width = 0;
	int height = 0;
	font->GetTextDimension(text, &width, &height, Tip_Width(DSurface::ViewBounds.Width + DSurface::SidebarBounds.Width));
	int const boxWidth = width + 8;
	int const boxHeight = height + 4;
	ColorStruct const & tint = CCToolTip::ToolTipTextColor;
	unsigned const color = (static_cast<unsigned>(tint.B) >> Drawing::BlueShiftRight << Drawing::BlueShiftLeft)
		| (static_cast<unsigned>(tint.G) >> Drawing::GreenShiftRight << Drawing::GreenShiftLeft)
		| (static_cast<unsigned>(tint.R) >> Drawing::RedShiftRight << Drawing::RedShiftLeft);
	// The view's surface starts at its left edge (0 with the sidebar on
	// the right), the sidebar's at its own.
	struct Part
	{
		Surface * On;
		int Left;
	};
	Part const parts[2] = {{DSurface::Composite, right ? 0 : edge}, {DSurface::Sidebar, right ? edge : 0}};
	for (Part const & part : parts) {
		if (part.On == nullptr) {
			continue;
		}
		int const left = x - part.Left;
		RectangleStruct const box = {left, from.Dimension.Y, boxWidth, boxHeight};
		Delta3::Tip_Background(part.On, box);
		part.On->DrawRect(&box, color);
		font->SetField41(true);
		LTRBStruct const bounds = {left, box.Y, left + boxWidth, box.Y + boxHeight};
		font->SetBounds(&bounds);
		font->SetColor(static_cast<unsigned short>(color));
		BitText::Instance.DrawText(font, part.On, text, left + 4, box.Y + 2, Delta3::Tip_Wrap(boxWidth), boxHeight, 0,
			0, 0);
	}
	return true;
}

void Tab_Switched()
{
	if (!In_Series() || ToolTipManager::GameInstance == nullptr) {
		return;
	}
	ToolTipManager::GameInstance->Hide();
}

void Reset_UI()
{
	Sides.clear();
	Descriptions.clear();
	Tips = TipKeys{};
	UIRead = false;
	SpawnDotsOff = false;
	TipBuffer[0] = 0;
	LongText[0] = 0;
}

} // namespace Delta1
} // namespace Library
