// Library Delta 3 (Phobos 0.3), batch d-8a: the sidebar's power delta
// counter (uimd.ini [Sidebar] PowerDelta.Show=, .ConditionYellow=,
// .ConditionRed=; [ToolTips] PowerLabel=, PowerBlackoutLabel=; [Side]
// Sidebar.PowerDelta.Offset=, .ColorGreen=, .ColorYellow=, .ColorRed=,
// .ColorGrey=, .Align=), the extended tooltips' build time, the tooltips'
// background ([AudioVisual] and [Side] ToolTip.Background.Color=,
// .Opacity=, .BlurSize=; RA2MD.INI [Phobos] ToolTipBlur=) and the
// Quicksave hotkey; delta3.h.

#include "library/delta3.h"
#include "library/delta1.h"
#include "library/delta2.h"
#include "library/delta4.h"
#include "library/gamma11.h"
#include "library/library.h"

#include "buildingtype/buildingtypeclass.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "messagelist/messagelistclass.h"
#include "convert/colorscheme.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/crtrand.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

struct SideUI
{
	bool Offset = false;
	Point2D PowerOffset{0, 0};
	ColorStruct Green{0, 255, 0};
	ColorStruct Yellow{255, 255, 0};
	ColorStruct Red{255, 0, 0};
	ColorStruct Grey{128, 128, 128};
	int Align = 0; // 0 left, 1 centre, 2 right
	bool TipColor = false;
	bool TipOpacity = false;
	bool TipBlur = false;
	ColorStruct TipBackground{0, 0, 0};
	int TipOpaque = 100;
	double TipBlurSize = 0.0;
};

std::unordered_map<std::string, SideUI> Sides; // by the side's ID, upper case
// [AudioVisual] ToolTip.Background.*: the sides' defaults.
ColorStruct TipBackground{0, 0, 0};
int TipOpaque = 100;
double TipBlurSize = 0.0;

// uimd.ini and RA2MD.INI: read once (Ensure_UI), kept across games.
bool UIRead = false;
bool PowerShow = false;
double YellowShare = 0.75; // PowerDelta.ConditionYellow=
double RedShare = 1.0;     // PowerDelta.ConditionRed=
std::string PowerLabel;    // [ToolTips] PowerLabel= (none: U+26A1)
std::string BlackoutLabel; // PowerBlackoutLabel= (none: U+26A1 U+274C)
bool TipBlur = false;      // RA2MD.INI [Phobos] ToolTipBlur=

int ShownDelta = 0;
int ShownState = -1;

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

double Read_Share(INIClass * ini, char const * section, char const * key, double current)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * end = nullptr;
	double const read = Delta_Number(value, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

bool Read_Pair(INIClass * ini, char const * section, char const * key, Point2D & pair)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	pair.X = static_cast<int>(std::strtol(value, nullptr, 10));
	char const * const comma = std::strchr(value, ',');
	pair.Y = comma != nullptr ? static_cast<int>(std::strtol(comma + 1, nullptr, 10)) : 0;
	return true;
}

bool Read_Color(INIClass * ini, char const * section, char const * key, ColorStruct & color)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	int red = 0;
	int green = 0;
	int blue = 0;
	std::sscanf(value, "%d,%d,%d", &red, &green, &blue);
	color = ColorStruct{static_cast<unsigned char>(red), static_cast<unsigned char>(green),
		static_cast<unsigned char>(blue)};
	return true;
}

std::string Read_Label(INIClass * ini, char const * section, char const * key)
{
	char value[0x80];
	ini->ReadString(section, key, "", value, sizeof(value));
	return Platform_Stricmp(value, "<none>") == 0 ? std::string() : std::string(value);
}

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

SideUI const * Player_Side()
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player == nullptr || player->Type == nullptr || Sides.empty()) {
		return nullptr;
	}
	int const side = player->Type->SideIndex;
	if (side < 0 || side >= SideClass::Array.Count) {
		return nullptr;
	}
	auto const found = Sides.find(Upper(SideClass::Array.Items[side]->ID));
	return found != Sides.end() ? &found->second : nullptr;
}

// The CSF value of `label`; `fallback` for none or a missing one.
WideChar const * Text_Or(char const * label, WideChar const * fallback)
{
	if (label == nullptr || label[0] == '\0') {
		return fallback;
	}
	WideChar const * const text = StringTable::LoadString(label, nullptr, "delta3sidebar.cpp", 0);
	if (text == nullptr) {
		return fallback;
	}
	static char16_t const missing[] = u"MISSING:";
	for (int i = 0; missing[i] != 0; ++i) {
		if (text[i] != missing[i]) {
			return text;
		}
	}
	return fallback;
}

// Text for Fancy_Text_Print_Wide's format: a '%' doubled.
void Put(std::u16string & text, WideChar const * piece)
{
	for (; piece != nullptr && *piece != 0; ++piece) {
		text.push_back(static_cast<char16_t>(*piece));
		if (*piece == u'%') {
			text.push_back(u'%');
		}
	}
}

void Say(WideChar const * text)
{
	int scheme = ColorScheme::FindIndex("White", 0x35);
	if (scheme < 0) {
		scheme = 0;
	}
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, timeout, false);
}

unsigned Packed(ColorStruct const & color)
{
	return Drawing::RGB_To_Int(color.R, color.G, color.B);
}

// The object kind a type makes (TechnoClass::TimeToBuild's WhatAmI).
AbstractType Object_Kind(TechnoTypeClass const * type)
{
	switch (type->WhatAmI()) {
	case AbstractType::UnitType:
		return AbstractType::Unit;
	case AbstractType::InfantryType:
		return AbstractType::Infantry;
	case AbstractType::AircraftType:
		return AbstractType::Aircraft;
	case AbstractType::BuildingType:
		return AbstractType::Building;
	default:
		return AbstractType::None;
	}
}

// A box blur of `box` (two passes of `radius`) on a 16-bit surface.
void Blur(Surface * surface, RectangleStruct const & box, int radius)
{
	if (surface == nullptr || surface->GetBytesPerPixel() != 2 || radius < 1) {
		return;
	}
	RectangleStruct whole;
	RectangleStruct area;
	Drawing::Intersect(&area, *surface->GetRect(&whole), box, nullptr, nullptr);
	if (area.Width <= 0 || area.Height <= 0) {
		return;
	}
	char * const pixels = static_cast<char *>(surface->Lock(area.X, area.Y));
	if (pixels == nullptr) {
		return;
	}
	int const pitch = surface->GetPitch();
	int const width = area.Width;
	int const height = area.Height;
	std::vector<unsigned short> image(static_cast<std::size_t>(width) * height);
	for (int y = 0; y < height; ++y) {
		std::memcpy(&image[static_cast<std::size_t>(y) * width], pixels + static_cast<std::ptrdiff_t>(pitch) * y,
			static_cast<std::size_t>(width) * 2);
	}
	unsigned const masks[3] = {(0xFFu >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31),
		(0xFFu >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31),
		(0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31)};
	std::vector<unsigned short> pass(image.size());
	// Across, then down: each pixel the mean of the pixels within
	// `radius` of it on the line (cut at the area's edges).
	for (int step = 0; step < 2; ++step) {
		int const lines = step == 0 ? height : width;
		int const length = step == 0 ? width : height;
		for (int line = 0; line < lines; ++line) {
			for (int at = 0; at < length; ++at) {
				unsigned sums[3] = {0, 0, 0};
				int count = 0;
				for (int i = at - radius; i <= at + radius; ++i) {
					if (i < 0 || i >= length) {
						continue;
					}
					std::size_t const index = step == 0 ? static_cast<std::size_t>(line) * width + i
														: static_cast<std::size_t>(i) * width + line;
					for (int c = 0; c < 3; ++c) {
						sums[c] += image[index] & masks[c];
					}
					++count;
				}
				unsigned value = 0;
				for (int c = 0; c < 3; ++c) {
					value |= (sums[c] / static_cast<unsigned>(count)) & masks[c];
				}
				std::size_t const index = step == 0 ? static_cast<std::size_t>(line) * width + at
													: static_cast<std::size_t>(at) * width + line;
				pass[index] = static_cast<unsigned short>(value);
			}
		}
		image.swap(pass);
	}
	for (int y = 0; y < height; ++y) {
		std::memcpy(pixels + static_cast<std::ptrdiff_t>(pitch) * y, &image[static_cast<std::size_t>(y) * width],
			static_cast<std::size_t>(width) * 2);
	}
	surface->Unlock();
}

bool Save_Now(char const * name, WideChar const * description)
{
	return ScenarioClass::SaveGame(name, description, false);
}

void Run_Quicksave()
{
	Quicksave();
}

} // namespace

bool (*Quick_Save)(char const *, WideChar const *) = &Save_Now;

void Read_UI_Keys(INIClass * ui)
{
	UIRead = true;
	TipBlur = CCINIClass::INI_RA2MD.ReadBool("Phobos", "ToolTipBlur", TipBlur);
	if (ui == nullptr) {
		return;
	}
	PowerShow = ui->ReadBool("Sidebar", "PowerDelta.Show", PowerShow);
	YellowShare = Read_Share(ui, "Sidebar", "PowerDelta.ConditionYellow", YellowShare);
	RedShare = Read_Share(ui, "Sidebar", "PowerDelta.ConditionRed", RedShare);
	if (ui->Exists("ToolTips", "PowerLabel")) {
		PowerLabel = Read_Label(ui, "ToolTips", "PowerLabel");
	}
	if (ui->Exists("ToolTips", "PowerBlackoutLabel")) {
		BlackoutLabel = Read_Label(ui, "ToolTips", "PowerBlackoutLabel");
	}
}

void Read_UI_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		TipBackground = ColorStruct{0, 0, 0};
		TipOpaque = 100;
		TipBlurSize = 0.0;
	}
	Read_Color(ini, "AudioVisual", "ToolTip.Background.Color", TipBackground);
	TipOpaque = ini->ReadInteger("AudioVisual", "ToolTip.Background.Opacity", TipOpaque);
	TipBlurSize = ini->ReadDouble("AudioVisual", "ToolTip.Background.BlurSize", TipBlurSize);
	static char const * const names[] = {"Sidebar.PowerDelta.Offset", "Sidebar.PowerDelta.ColorGreen",
		"Sidebar.PowerDelta.ColorYellow", "Sidebar.PowerDelta.ColorRed", "Sidebar.PowerDelta.ColorGrey",
		"Sidebar.PowerDelta.Align", "ToolTip.Background.Color", "ToolTip.Background.Opacity",
		"ToolTip.Background.BlurSize"};
	for (int i = 0; i < SideClass::Array.Count; ++i) {
		char const * const section = SideClass::Array.Items[i]->ID;
		std::string const id = Upper(section);
		if (ini == CCINIClass::INI_Rules) {
			Sides.erase(id);
		}
		bool any = false;
		for (char const * name : names) {
			any = any || ini->Exists(section, name);
		}
		if (!any) {
			continue;
		}
		SideUI & side = Sides[id];
		Read_Pair(ini, section, names[0], side.PowerOffset);
		Read_Color(ini, section, names[1], side.Green);
		Read_Color(ini, section, names[2], side.Yellow);
		Read_Color(ini, section, names[3], side.Red);
		Read_Color(ini, section, names[4], side.Grey);
		char value[0x20];
		if (ini->ReadString(section, names[5], "", value, sizeof(value)) > 0) {
			side.Align = Platform_Stricmp(value, "right") == 0 ? 2
				: Platform_Stricmp(value, "center") == 0 || Platform_Stricmp(value, "centre") == 0 ? 1 : 0;
		}
		side.TipColor = Read_Color(ini, section, names[6], side.TipBackground) || side.TipColor;
		if (ini->Exists(section, names[7])) {
			side.TipOpacity = true;
			side.TipOpaque = ini->ReadInteger(section, names[7], side.TipOpaque);
		}
		if (ini->Exists(section, names[8])) {
			side.TipBlur = true;
			side.TipBlurSize = ini->ReadDouble(section, names[8], side.TipBlurSize);
		}
	}
}

bool Power_Delta(int * delta, int * state)
{
	if (!In_Series()) {
		return false;
	}
	Ensure_UI();
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (!PowerShow || !Delta4::Show_Power_Delta() || player == nullptr) {
		return false;
	}
	if (player->PowerBlackoutTimer.GetTimeLeft() != 0) {
		*delta = 0;
		*state = PowerGrey;
		return true;
	}
	int const output = player->PowerOutput;
	int const drain = player->PowerDrain;
	*delta = output - drain;
	if (output == 0 && drain == 0) {
		*state = PowerYellow;
		return true;
	}
	// The share of the output drained; none against a drain: past any.
	double const used = output > 0 ? static_cast<double>(drain) / output : 1e9;
	*state = used > RedShare ? PowerRed : used > YellowShare ? PowerYellow : PowerGreen;
	return true;
}

bool Power_Changed()
{
	int delta = 0;
	int state = 0;
	return Power_Delta(&delta, &state) && (delta != ShownDelta || state != ShownState);
}

void Draw_Power_Delta()
{
	int delta = 0;
	int state = 0;
	if (!Power_Delta(&delta, &state) || DSurface::Sidebar == nullptr) {
		return;
	}
	ShownDelta = delta;
	ShownState = state;
	SideUI const * const side = Player_Side();
	SideUI const defaults;
	SideUI const & keys = side != nullptr ? *side : defaults;
	std::u16string text;
	if (state == PowerGrey) {
		WideChar const blackout[] = {static_cast<WideChar>(0x26A1), static_cast<WideChar>(0x274C), 0};
		Put(text, Text_Or(BlackoutLabel.c_str(), blackout));
	} else {
		WideChar const bolt[] = {static_cast<WideChar>(0x26A1), 0};
		Put(text, Text_Or(PowerLabel.c_str(), bolt));
		char number[0x20];
		std::snprintf(number, sizeof(number), "%+d", delta);
		for (char const * c = number; *c != '\0'; ++c) {
			text.push_back(static_cast<char16_t>(*c));
		}
	}
	ColorStruct const & color = state == PowerGrey ? keys.Grey
		: state == PowerRed ? keys.Red : state == PowerYellow ? keys.Yellow : keys.Green;
	// Modelled: on the credits' line, a quarter of the bar from its left
	// edge (the harvester counter is to the right of the credits), the
	// text left of, centred on or right of that point by Align=.
	static unsigned const aligns[3] = {0x4008, 0x4108, 0x4208};
	Point2D const position{DSurface::Sidebar->GetWidth() / 4 + keys.PowerOffset.X, 2 + keys.PowerOffset.Y};
	Point2D where;
	RectangleStruct bounds;
	Fancy_Text_Print_Wide(&where, reinterpret_cast<WideChar const *>(text.c_str()), DSurface::Sidebar,
		DSurface::Sidebar->GetRect(&bounds), &position, Packed(color), 0, aligns[keys.Align]);
}

int Build_Frames(TechnoTypeClass const * type, HouseClass const * house)
{
	if (!In_Series() || type == nullptr || house == nullptr) {
		return -1;
	}
	// TechnoClass::TimeToBuild's arithmetic for an object of the type
	// owned by `house` (techno/technoclass.cpp), the library keys with it.
	RulesClass const * const rules = RulesClass::Instance;
	int const speed = type->GetBuildSpeed();
	int time = FPU::Ftol(FPU::Chop_Multiply(house->GetCountryBuildTimeMultiplier(type), speed));
	time = FPU::Ftol(FPU::Chop_Multiply(time, type->BuildTimeMultiplier));
	float const power = FPU::Chop_To_Float(house->GetPowerPercentage());
	double factor = FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, power),
		Gamma11::Low_Power_Penalty(type, rules->LowPowerPenaltyModifier)));
	float const floor = Gamma11::Min_Low_Power(type, rules->MinLowPowerProductionSpeed);
	if (!(factor > floor)) {
		factor = floor;
	}
	float const ceiling = Gamma11::Max_Low_Power(type, rules->MaxLowPowerProductionSpeed);
	if (!(power >= 1.0f) && factor >= ceiling) {
		factor = ceiling;
	}
	if (!(factor < 0.0) && !(factor > 0.0)) {
		factor = 0.01f;
	}
	time = FPU::Ftol(FPU::Chop_Divide(time, factor));
	AbstractType const kind = Object_Kind(type);
	int const factories = house->GetFactoryCount(kind, kind == AbstractType::Unit && type->Naval);
	float const multiple = Gamma11::Multiple_Factory(type, rules->MultipleFactory);
	if (multiple > 0.0f) {
		for (int extra = factories - 1; extra > 0; --extra) {
			time = FPU::Ftol(FPU::Chop_Multiply(time, multiple));
		}
	}
	if (kind == AbstractType::Building && static_cast<BuildingTypeClass const *>(type)->Wall
		&& !Gamma11::Build_Time_Final(type)) {
		return FPU::Ftol(FPU::Chop_Multiply(time, rules->WallBuildSpeedCoefficient));
	}
	return time;
}

void Tip_Background(Surface * surface, RectangleStruct const & box)
{
	if (surface == nullptr) {
		return;
	}
	if (!In_Series()) {
		surface->FillRect(box, 0);
		return;
	}
	Ensure_UI();
	SideUI const * const side = Player_Side();
	ColorStruct const color = side != nullptr && side->TipColor ? side->TipBackground : TipBackground;
	int opacity = side != nullptr && side->TipOpacity ? side->TipOpaque : TipOpaque;
	double const blur = side != nullptr && side->TipBlur ? side->TipBlurSize : TipBlurSize;
	if (TipBlur && blur > 0.0) {
		int const radius = static_cast<int>(std::lround(blur < 16.0 ? blur : 16.0));
		Blur(surface, box, radius < 1 ? 1 : radius);
	}
	opacity = opacity < 0 ? 0 : opacity > 100 ? 100 : opacity;
	if (opacity >= 100) {
		surface->FillRect(box, Packed(color));
	} else if (opacity > 0) {
		surface->FillRectTrans(&box, &color, opacity);
	}
}

int Tip_Wrap(int stock)
{
	return In_Series() ? Delta1::Tip_Width(stock) : stock;
}

namespace {

// A campaign or skirmish game saved as "<the scenario's name> - <suffix>"
// (Quicksave, trigger action 500).
bool Save_Described(WideChar const * suffix)
{
	Say(Text_Or("TXT_SAVING_GAME", u"Saving game..."));
	std::u16string description;
	for (WideChar const * c = ScenarioClass::Instance->Name; *c != 0; ++c) {
		description.push_back(static_cast<char16_t>(*c));
	}
	description += u" - ";
	for (WideChar const * c = suffix; c != nullptr && *c != 0; ++c) {
		description.push_back(static_cast<char16_t>(*c));
	}
	if (description.size() > 0x7F) {
		description.resize(0x7F);
	}
	// Modelled: a new save each time, named as the save dialog names one
	// (SAVEnnnn.SAV that no file has), so no earlier game is written over.
	char name[0x20];
	CCFileClass file;
	do {
		std::snprintf(name, sizeof(name), "SAVE%04lX.SAV", static_cast<unsigned long>(CRT_rand()));
		file.SetFileName(name);
	} while (file.Exists(false));
	bool const saved = Quick_Save(name, reinterpret_cast<WideChar const *>(description.c_str()));
	Say(saved ? Text_Or("TXT_GAME_WAS_SAVED", u"Game was saved.")
			  : Text_Or("TXT_ERROR_SAVING_GAME", u"Error saving game!"));
	return saved;
}

bool Single_Player()
{
	int const mode = SessionClass::Instance.GameMode;
	return mode == 0 || mode == 5; // a campaign or a skirmish
}

} // namespace

bool Quicksave()
{
	if (!In_Series()) {
		return false;
	}
	if (!Single_Player()) {
		Say(Text_Or("MSG:NotAvailableInMultiplayer", u"Not available in multiplayer."));
		return false;
	}
	// "<the scenario's name> - <TXT_QUICKSAVE_SUFFIX>".
	return Save_Described(Text_Or("TXT_QUICKSAVE_SUFFIX", u"QuickSaved"));
}

bool Trigger_Save(char const * label)
{
	// Silently none in a multiplayer game. The label's text, else the
	// label itself.
	if (!In_Series() || !Single_Player() || ScenarioClass::Instance == nullptr) {
		return false;
	}
	std::u16string own;
	for (char const * c = label; c != nullptr && *c != '\0'; ++c) {
		own.push_back(static_cast<char16_t>(static_cast<unsigned char>(*c)));
	}
	return Save_Described(Text_Or(label, reinterpret_cast<WideChar const *>(own.c_str())));
}

void Show_Message(WideChar const * text)
{
	Say(text);
}

void Add_UI_Commands()
{
	if (!In_Series()) {
		return;
	}
	Delta2::Add_Command("Quicksave", "TXT_QUICKSAVE", u"Quicksave", "TXT_QUICKSAVE_DESC",
		u"Save the current singleplayer game.", Run_Quicksave);
}

void Reset_Sidebar()
{
	Sides.clear();
	TipBackground = ColorStruct{0, 0, 0};
	TipOpaque = 100;
	TipBlurSize = 0.0;
	ShownDelta = 0;
	ShownState = -1;
}

} // namespace Delta3
} // namespace Library
