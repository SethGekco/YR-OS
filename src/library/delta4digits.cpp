// Library Delta 4 (Phobos 0.4): the digital display of a techno's numbers
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [DigitalDisplayTypes] lists the types (a type a list names is made too);
// [AudioVisual] Buildings.DefaultDigitalDisplayTypes=,
// Infantry.DefaultDigitalDisplayTypes=, Vehicles.DefaultDigitalDisplayTypes=
// and Aircraft.DefaultDigitalDisplayTypes= give each kind its own; a
// TechnoType's DigitalDisplayTypes= replaces its kind's and
// DigitalDisplay.Disable= (no) shows none. RA2MD.INI [Phobos]
// DigitalDisplay.Enable= (no) is the player's choice, flipped in the game
// by the "Toggle Digital Display" hotkey (Interface; TXT_DIGITAL_DISPLAY,
// TXT_DIGITAL_DISPLAY_DESC).
//
// A type: InfoType= (health; shield, ammo, mindcontrol, spawns,
// passengers, tiberium, experience, occupants, gattlingstage: the value
// and its maximum; nothing for a techno without it), Offset= (0,0; y
// down), Offset.ShieldDelta= (0,-10 for a shield's, else 0,0; added while
// a shield stands), Align= (right; left, center/centre),
// Anchor.Horizontal= (right; left, center/centre), Anchor.Vertical= (top;
// center/centre, bottom), Anchor.Building= (top; lefttop, leftbottom,
// bottom, rightbottom, righttop: a corner of the building's box as
// drawn), Percentage= (no: "value/max"; yes "N%"), HideMaxValue= (an
// infantry's yes, else no: the value alone), VisibleToHouses= (owner) and
// VisibleToHouses.Observer= (yes), ValueScaleDivisor= (1: both numbers
// divided when above 1); Text.Color= (0,255,0), Text.Color.ConditionYellow=
// (255,255,0), Text.Color.ConditionRed= (255,0,0), Text.Background= (no:
// the game's text box in black); Shape= (none: the game's font), Palette=
// (palette.pal), Shape.Spacing= (4,-2 for a building, else 4,0: from one
// character to the next). A shape's frames: the digits 0-9, then 10-19 and
// 20-29 for the yellow and red conditions; "/" 30, 32, 34 and "%" 31, 33,
// 35 by condition.
//
// Draw_Digits (TechnoClass::DrawHealthBar, after the bar: shown with it,
// while selected or under the mouse) draws each type in turn. Modelled:
// a techno's box is its health bar's row (the pips' first to last, the
// bar's top) and as far below its centre as the bar is above;
// the condition (colour, frames) is the health's, a shield's the
// shield's; experience is the veterancy in hundredths (200 elite); text
// is aligned by the font's own right and centre styles, a shape's
// characters each centred, the line's start moved back by its whole
// spacing (right) or half (centre).

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "drawing/textprint.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "file/filesystem.h"
#include "spawn/spawnmanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"

#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

enum class Info { Health, Shield, Ammo, MindControl, Spawns, Passengers, Tiberium, Experience, Occupants, Gattling };

struct DigitType
{
	Info Kind = Info::Health;
	Point2D Offset{0, 0};
	bool ShieldDeltaSet = false;
	Point2D ShieldDelta{0, 0};
	int Align = 1;         // 0 left, 1 right, 2 centre
	int Horizontal = 1;    // 0 left, 1 right, 2 centre
	int Vertical = 0;      // 0 top, 1 centre, 2 bottom
	int Building = 0;      // top, lefttop, leftbottom, bottom, rightbottom, righttop
	bool Percentage = false;
	int HideMax = -1;      // -1: an infantry's yes
	int Houses = Delta3::HousesOwner;
	bool Observer = true;
	int Divisor = 1;
	ColorStruct Colors[3] = {{0, 255, 0}, {255, 255, 0}, {255, 0, 0}};
	bool Background = false;
	std::string Shape;
	std::string Palette;
	bool SpacingSet = false;
	Point2D Spacing{4, 0};
};

std::map<std::string, DigitType> types;
std::vector<DigitType const *> defaults[4]; // buildings, infantry, vehicles, aircraft
struct TypeDigits
{
	bool Disabled = false;
	bool Listed = false;
	std::vector<DigitType const *> Types;
};
std::unordered_map<TechnoTypeClass const *, TypeDigits> owners;
bool shown = false; // RA2MD.INI [Phobos] DigitalDisplay.Enable=, the hotkey
std::unordered_map<std::string, SHPStruct *> shapes;
std::unordered_map<std::string, ConvertClass *> palettes;

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::size_t length = std::strlen(text);
	while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t')) {
		text[--length] = 0;
	}
	return text;
}

bool Same(char const * a, char const * b)
{
	for (; *a != 0 && *b != 0; ++a, ++b) {
		if (std::tolower(static_cast<unsigned char>(*a)) != std::tolower(static_cast<unsigned char>(*b))) {
			return false;
		}
	}
	return *a == *b;
}

int Word(char const * text, char const * const * words, int count, int current)
{
	for (int i = 0; i < count; ++i) {
		if (Same(text, words[i])) {
			return i;
		}
	}
	return current;
}

bool Read_Text(INIClass * ini, char const * section, char const * key, char * value, int size)
{
	return ini->ReadString(section, key, "", value, size) > 0;
}

void Read_Point(INIClass * ini, char const * section, char const * key, Point2D & point, bool * set = nullptr)
{
	char value[64];
	int x = 0;
	int y = 0;
	if (Read_Text(ini, section, key, value, sizeof(value)) && std::sscanf(value, "%d , %d", &x, &y) == 2) {
		point = Point2D{x, y};
		if (set != nullptr) {
			*set = true;
		}
	}
}

void Read_Color(INIClass * ini, char const * section, char const * key, ColorStruct & color)
{
	char value[64];
	int r = 0;
	int g = 0;
	int b = 0;
	if (Read_Text(ini, section, key, value, sizeof(value)) && std::sscanf(value, "%d , %d , %d", &r, &g, &b) == 3) {
		auto const clamp = [](int v) { return static_cast<unsigned char>(v < 0 ? 0 : v > 255 ? 255 : v); };
		color = ColorStruct{clamp(r), clamp(g), clamp(b)};
	}
}

void Read_Type(DigitType & type, char const * section, INIClass * ini)
{
	char value[128];
	static char const * const infos[] = {"health", "shield", "ammo", "mindcontrol", "spawns", "passengers", "tiberium",
		"experience", "occupants", "gattlingstage"};
	static char const * const aligns[] = {"left", "right", "center", "centre"};
	static char const * const verticals[] = {"top", "center", "centre", "bottom"};
	static char const * const corners[] = {"top", "lefttop", "leftbottom", "bottom", "rightbottom", "righttop"};
	if (Read_Text(ini, section, "InfoType", value, sizeof(value))) {
		type.Kind = static_cast<Info>(Word(Trim(value), infos, 10, static_cast<int>(type.Kind)));
	}
	Read_Point(ini, section, "Offset", type.Offset);
	Read_Point(ini, section, "Offset.ShieldDelta", type.ShieldDelta, &type.ShieldDeltaSet);
	if (Read_Text(ini, section, "Align", value, sizeof(value))) {
		int const word = Word(Trim(value), aligns, 4, -1);
		type.Align = word < 0 ? type.Align : word >= 2 ? 2 : word;
	}
	if (Read_Text(ini, section, "Anchor.Horizontal", value, sizeof(value))) {
		int const word = Word(Trim(value), aligns, 4, -1);
		type.Horizontal = word < 0 ? type.Horizontal : word >= 2 ? 2 : word;
	}
	if (Read_Text(ini, section, "Anchor.Vertical", value, sizeof(value))) {
		int const word = Word(Trim(value), verticals, 4, -1);
		type.Vertical = word < 0 ? type.Vertical : word == 0 ? 0 : word == 3 ? 2 : 1;
	}
	if (Read_Text(ini, section, "Anchor.Building", value, sizeof(value))) {
		type.Building = Word(Trim(value), corners, 6, type.Building);
	}
	type.Percentage = ini->ReadBool(section, "Percentage", type.Percentage);
	if (ini->Exists(section, "HideMaxValue")) {
		type.HideMax = ini->ReadBool(section, "HideMaxValue", false) ? 1 : 0;
	}
	if (Read_Text(ini, section, "VisibleToHouses", value, sizeof(value))) {
		int const mask = Delta3::House_Mask(Trim(value));
		type.Houses = mask >= 0 ? mask : type.Houses;
	}
	type.Observer = ini->ReadBool(section, "VisibleToHouses.Observer", type.Observer);
	type.Divisor = ini->ReadInteger(section, "ValueScaleDivisor", type.Divisor);
	Read_Color(ini, section, "Text.Color", type.Colors[0]);
	Read_Color(ini, section, "Text.Color.ConditionYellow", type.Colors[1]);
	Read_Color(ini, section, "Text.Color.ConditionRed", type.Colors[2]);
	type.Background = ini->ReadBool(section, "Text.Background", type.Background);
	if (Read_Text(ini, section, "Shape", value, sizeof(value))) {
		char const * const name = Trim(value);
		type.Shape = Same(name, "none") ? std::string() : std::string(name);
	}
	if (Read_Text(ini, section, "Palette", value, sizeof(value))) {
		type.Palette = Trim(value);
	}
	Read_Point(ini, section, "Shape.Spacing", type.Spacing, &type.SpacingSet);
}

DigitType const * Find_Or_Make(char const * name, INIClass * ini)
{
	auto const found = types.find(name);
	if (found != types.end()) {
		return &found->second;
	}
	DigitType & type = types[name];
	Read_Type(type, name, ini);
	return &type;
}

void Read_List(INIClass * ini, char const * section, char const * key, std::vector<DigitType const *> & list)
{
	char value[512];
	if (!Read_Text(ini, section, key, value, sizeof(value))) {
		return;
	}
	list.clear();
	// Split by hand: a type read on the way parses its own lists.
	std::vector<std::string> names;
	for (char * part = value; part != nullptr;) {
		char * const comma = std::strchr(part, ',');
		if (comma != nullptr) {
			*comma = 0;
		}
		names.emplace_back(Trim(part));
		part = comma != nullptr ? comma + 1 : nullptr;
	}
	for (std::string const & name : names) {
		if (!name.empty() && !Same(name.c_str(), "none")) {
			list.push_back(Find_Or_Make(name.c_str(), ini));
		}
	}
}

void Toggle_Digits()
{
	shown = !shown;
}

int Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Building:
		return 0;
	case AbstractType::Infantry:
		return 1;
	case AbstractType::Aircraft:
		return 3;
	default:
		return 2;
	}
}

// The value and its maximum; false when the techno has none to show.
bool Values(DigitType const & type, TechnoClass const * techno, int & value, int & maximum, int & condition)
{
	TechnoTypeClass const * const kind = techno->GetTechnoType();
	condition = !(techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow) ? 1 : 0;
	if (!(techno->GetHealthPercentage() > RulesClass::Instance->ConditionRed)) {
		condition = 2;
	}
	switch (type.Kind) {
	case Info::Health:
		value = techno->Health;
		maximum = kind->Strength;
		return maximum > 0;
	case Info::Shield: {
		int shield = 0;
		int most = 0;
		int state = 0;
		if (!Delta2::Shield_Numbers(techno, &shield, &most, &state)) {
			return false;
		}
		value = shield;
		maximum = most;
		condition = state;
		return maximum > 0;
	}
	case Info::Ammo:
		value = techno->Ammo;
		maximum = kind->Ammo;
		return maximum > 0;
	case Info::MindControl:
		if (techno->CaptureManager == nullptr) {
			return false;
		}
		value = techno->CaptureManager->ControlNodes.Count;
		maximum = techno->CaptureManager->MaxControlNodes;
		return maximum > 0;
	case Info::Spawns:
		if (techno->SpawnManager == nullptr) {
			return false;
		}
		value = techno->SpawnManager->CountAliveSpawns();
		maximum = kind->SpawnsNumber;
		return maximum > 0;
	case Info::Passengers:
		value = techno->Passengers.NumPassengers;
		maximum = kind->Passengers;
		return maximum > 0;
	case Info::Tiberium:
		value = static_cast<int>(techno->Tiberium.GetTotalAmount());
		maximum = kind->Storage;
		return maximum > 0;
	case Info::Experience:
		value = static_cast<int>(techno->Veterancy.Veterancy * 100.0f);
		maximum = 200;
		return kind->Trainable;
	case Info::Occupants:
		if (techno->WhatAmI() != AbstractType::Building) {
			return false;
		}
		value = static_cast<BuildingClass const *>(techno)->Occupants.Count;
		maximum = static_cast<BuildingClass const *>(techno)->Type->MaxNumberOccupants;
		return maximum > 0;
	case Info::Gattling:
		value = techno->CurrentGattlingStage + 1;
		maximum = kind->WeaponStages;
		return kind->IsGattling && maximum > 0;
	}
	return false;
}

bool Seen(DigitType const & type, TechnoClass const * techno)
{
	HouseClass const * const player = HouseClass::CurrentPlayer;
	if (player != nullptr && player == HouseClass::Observer) {
		return type.Observer;
	}
	return Delta3::House_Affected(type.Houses, techno->Owner, player);
}

// The box's corners: a building's by its drawn box, another's by its bar.
Point2D Anchor(DigitType const & type, TechnoClass const * techno, Point2D const & location)
{
	if (techno->WhatAmI() == AbstractType::Building) {
		CoordStruct extent{};
		techno->GetTechnoType()->Dimension2(&extent);
		int const farX = extent.X - extent.X / 2;
		int const farY = extent.Y - extent.Y / 2;
		static int const signs[6][3] = {{-1, -1, 1}, {-1, 1, 1}, {-1, 1, 0}, {1, 1, 0}, {1, -1, 0}, {1, -1, 1}};
		int const * const sign = signs[type.Building];
		CoordStruct const corner{sign[0] * farX, sign[1] * farY, sign[2] * extent.Z};
		Point2D screen{0, 0};
		if (TacticalClass::Instance != nullptr) {
			TacticalClass::Instance->CoordsToScreen(&screen, &corner);
		}
		return Point2D{location.X + screen.X, location.Y + screen.Y};
	}
	bool const infantry = techno->WhatAmI() == AbstractType::Infantry;
	int const delta = techno->GetTechnoType()->PixelSelectionBracketDelta;
	int const left = location.X + (infantry ? -5 : -15);
	int const right = left + (infantry ? 8 : 17) * 2;
	int const top = location.Y + delta + (infantry ? -24 : -25);
	int const bottom = location.Y + (location.Y - top);
	int const x = type.Horizontal == 0 ? left : type.Horizontal == 1 ? right : (left + right) / 2;
	int const y = type.Vertical == 0 ? top : type.Vertical == 2 ? bottom : location.Y;
	return Point2D{x, y};
}

void Put_Number(std::u16string & text, int number)
{
	if (number < 0) {
		text.push_back(u'-');
		number = -number;
	}
	char digits[16];
	std::snprintf(digits, sizeof(digits), "%d", number);
	for (char const * c = digits; *c != 0; ++c) {
		text.push_back(static_cast<char16_t>(*c));
	}
}

SHPStruct * Load_Shape(char const * name)
{
	bool owned = false;
	return static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, owned));
}

ConvertClass * Palette_Of(std::string const & name)
{
	if (name.empty()) {
		return ShapeButtonClass::PalettePal;
	}
	auto const found = palettes.find(name);
	if (found != palettes.end()) {
		return found->second;
	}
	ConvertClass * made = Gamma1::File_Palette(name.c_str());
	if (made == nullptr) {
		made = ShapeButtonClass::PalettePal;
	}
	palettes[name] = made;
	return made;
}

} // namespace

// The shape file loader (a test may give its own).
SHPStruct * (*Digit_Shape_File)(char const *) = &Load_Shape;

namespace {

SHPStruct * Shape_Of(std::string const & name)
{
	auto const found = shapes.find(name);
	if (found != shapes.end()) {
		return found->second;
	}
	SHPStruct * const shape = Digit_Shape_File(name.c_str());
	shapes[name] = shape;
	return shape;
}

void Print_Text(WideChar const * text, Point2D const & where, unsigned color, unsigned style, RectangleStruct const * bounds)
{
	if (DSurface::Temp == nullptr || bounds == nullptr) {
		return;
	}
	Point2D const position{where.X - bounds->X, where.Y - bounds->Y};
	Point2D printed;
	Simple_Text_Print_Wide(&printed, text, DSurface::Temp, bounds, &position, color, 0, style, true);
}

void Print_Shape(SHPStruct * shape, ConvertClass * palette, int frame, Point2D const & where, RectangleStruct const * bounds)
{
	if (DSurface::Temp == nullptr || shape == nullptr || frame >= shape->Frames) {
		return;
	}
	CC_Draw_Shape(DSurface::Temp, palette, shape, frame, &where, bounds, 0x600, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
}

} // namespace

// Where the digits go (a test may watch them).
void (*Digit_Text)(WideChar const *, Point2D const &, unsigned, unsigned, RectangleStruct const *) = &Print_Text;
void (*Digit_Shape)(SHPStruct *, ConvertClass *, int, Point2D const &, RectangleStruct const *) = &Print_Shape;

void Read_Digit_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	int const count = ini->GetKeyCount("DigitalDisplayTypes");
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName("DigitalDisplayTypes", i);
		char value[128];
		if (key == nullptr || !Read_Text(ini, "DigitalDisplayTypes", key, value, sizeof(value))) {
			continue;
		}
		char * const name = Trim(value);
		if (*name == 0 || Same(name, "none")) {
			continue;
		}
		auto const found = types.find(name);
		if (found != types.end()) {
			Read_Type(found->second, name, ini);
		} else {
			Find_Or_Make(name, ini);
		}
	}
	Read_List(ini, "AudioVisual", "Buildings.DefaultDigitalDisplayTypes", defaults[0]);
	Read_List(ini, "AudioVisual", "Infantry.DefaultDigitalDisplayTypes", defaults[1]);
	Read_List(ini, "AudioVisual", "Vehicles.DefaultDigitalDisplayTypes", defaults[2]);
	Read_List(ini, "AudioVisual", "Aircraft.DefaultDigitalDisplayTypes", defaults[3]);
	shown = CCINIClass::INI_RA2MD.ReadBool("Phobos", "DigitalDisplay.Enable", false);
}

void Read_Digit_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	bool const disable = ini->Exists(type->ID, "DigitalDisplay.Disable");
	bool const listed = ini->Exists(type->ID, "DigitalDisplayTypes");
	if (!disable && !listed) {
		return;
	}
	TypeDigits & digits = owners[type];
	digits.Disabled = ini->ReadBool(type->ID, "DigitalDisplay.Disable", digits.Disabled);
	if (listed) {
		digits.Listed = true;
		Read_List(ini, type->ID, "DigitalDisplayTypes", digits.Types);
	}
}

void Add_Digit_Command()
{
	if (!In_Series()) {
		return;
	}
	Delta2::Add_Command("ToggleDigitalDisplay", "TXT_DIGITAL_DISPLAY", u"Toggle Digital Display",
		"TXT_DIGITAL_DISPLAY_DESC", u"Switches the digital display of health, shields and more on or off.", Toggle_Digits);
}

void Draw_Digits(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds)
{
	if (!In_Series() || !shown || techno == nullptr || location == nullptr || types.empty()) {
		return;
	}
	TechnoTypeClass const * const kind = techno->GetTechnoType();
	if (kind == nullptr || RulesClass::Instance == nullptr) {
		return;
	}
	std::vector<DigitType const *> const * list = &defaults[Kind_Of(techno)];
	auto const own = owners.find(kind);
	if (own != owners.end()) {
		if (own->second.Disabled) {
			return;
		}
		if (own->second.Listed) {
			list = &own->second.Types;
		}
	}
	int shieldValue = 0;
	int shieldMost = 0;
	int shieldState = 0;
	bool const shielded = Delta2::Shield_Numbers(techno, &shieldValue, &shieldMost, &shieldState) && shieldValue > 0;
	bool const building = techno->WhatAmI() == AbstractType::Building;
	bool const infantry = techno->WhatAmI() == AbstractType::Infantry;
	for (DigitType const * type : *list) {
		int value = 0;
		int maximum = 0;
		int condition = 0;
		if (!Seen(*type, techno) || !Values(*type, techno, value, maximum, condition)) {
			continue;
		}
		if (type->Divisor > 1) {
			value /= type->Divisor;
			maximum /= type->Divisor;
		}
		bool const hideMax = type->HideMax >= 0 ? type->HideMax == 1 : infantry;
		Point2D where = Anchor(*type, techno, *location);
		where.X += type->Offset.X;
		where.Y += type->Offset.Y;
		if (shielded) {
			Point2D const delta = type->ShieldDeltaSet ? type->ShieldDelta
				: type->Kind == Info::Shield ? Point2D{0, -10} : Point2D{0, 0};
			where.X += delta.X;
			where.Y += delta.Y;
		}
		// The characters: digits, '/' (10) and '%' (11).
		std::vector<int> marks;
		std::u16string text;
		auto const put = [&](int number) {
			std::u16string part;
			Put_Number(part, number);
			for (char16_t c : part) {
				text.push_back(c);
				if (c >= u'0' && c <= u'9') {
					marks.push_back(c - u'0');
				}
			}
		};
		if (type->Percentage) {
			put(maximum > 0 ? value * 100 / maximum : 0);
			text.push_back(u'%');
			marks.push_back(11);
		} else {
			put(value);
			if (!hideMax) {
				text.push_back(u'/');
				marks.push_back(10);
				put(maximum);
			}
		}
		if (type->Shape.empty()) {
			ColorStruct const & color = type->Colors[condition];
			unsigned const style = (type->Align == 1 ? 0x200u : type->Align == 2 ? 0x100u : 0u)
				| (type->Background ? 0x400u : 0u);
			Digit_Text(reinterpret_cast<WideChar const *>(text.c_str()), where,
				Drawing::RGB_To_Int(color.R, color.G, color.B), style, bounds);
			continue;
		}
		SHPStruct * const shape = Shape_Of(type->Shape);
		if (shape == nullptr) {
			continue;
		}
		ConvertClass * const palette = Palette_Of(type->Palette);
		Point2D const spacing = type->SpacingSet ? type->Spacing : building ? Point2D{4, -2} : Point2D{4, 0};
		int const count = static_cast<int>(marks.size());
		if (type->Align == 1) {
			where.X -= spacing.X * count;
			where.Y -= spacing.Y * count;
		} else if (type->Align == 2) {
			where.X -= spacing.X * count / 2;
			where.Y -= spacing.Y * count / 2;
		}
		for (int i = 0; i < count; ++i) {
			int const mark = marks[static_cast<std::size_t>(i)];
			int const frame = mark < 10 ? mark + condition * 10 : 30 + condition * 2 + (mark - 10);
			Digit_Shape(shape, palette, frame, Point2D{where.X + spacing.X * i, where.Y + spacing.Y * i}, bounds);
		}
	}
}

void Reset_Digits()
{
	types.clear();
	for (auto & list : defaults) {
		list.clear();
	}
	owners.clear();
	shown = false;
}

} // namespace Delta4
} // namespace Library
