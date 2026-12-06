#include "house/houseclass.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>

int & Campaign::Difficulty = GameOptionsClass::Instance.Difficulty; // 0xA8EB64, +0x04

namespace {

char const HouseIniSource[] = "D:\\ra2mdpost\\House.CPP"; // 0x824724

// The scheme at `index`, or null for an index outside the array (the
// bound of the fix HouseColorSchemeBound; the executable reads the items
// without looking at the count).
ColorScheme * Scheme_At(int index)
{
	if (index < 0 || index >= ColorScheme::Array.Count) {
		return nullptr;
	}
	return ColorScheme::Array.Items[index];
}

// One channel of a display pixel: down by `down` (a 16-bit shift, nothing
// left from 16 on), the low byte up by `up` (an 8-bit shift); the shift
// counts as the x86 takes them (their low five bits).
unsigned char Channel(unsigned pixel, int down, int up)
{
	unsigned const low = (pixel >> (static_cast<unsigned>(down) & 31)) & 0xFF;
	return static_cast<unsigned char>(low << (static_cast<unsigned>(up) & 31));
}

// What the executable's wcsncpy / wcscpy into UIName (21 units at
// +0x1602A) write: `units` units from `text` (wcsncpy pads with zeros up
// to `units`; wcscpy, `units` 0, stops after the terminator). Quirk kept:
// past UIName's 21 units the copy runs on into ColorSchemeIndex
// (+0x16054), StartPoint (+0x16058) and Team (+0x1605C), two units each,
// low unit first; so a wcsncpy of 32 units of a short name clears all
// three. Modelling: the executable's last five units land on PlanningGrid
// (+0x16060, set before every read), WaypointPath's vtable pointer and the
// low half of its Items (+0x16064 .. +0x16069); they are not modelled
// (the model's vector is not laid out as the executable's; nothing reads
// it). A wcscpy of more than 32 units runs on past
// them (the fix HouseDisplayNameUnbounded stops there).
void Copy_Display_Name(HouseClass & house, WideChar const * text, int units)
{
	constexpr int Image = 32;
	WideChar image[Image];
	for (int i = 0; i < 21; ++i) {
		image[i] = house.UIName[i];
	}
	int const * const words[3] = {&house.ColorSchemeIndex, &house.StartPoint, &house.Team};
	for (int w = 0; w < 3; ++w) {
		unsigned const value = static_cast<unsigned>(*words[w]);
		image[21 + 2 * w] = static_cast<WideChar>(value & 0xFFFF);
		image[22 + 2 * w] = static_cast<WideChar>(value >> 16);
	}
	for (int i = 27; i < Image; ++i) {
		image[i] = 0;
	}
	if (units > 0) {
		// wcsncpy
		int i = 0;
		for (; i < units && i < Image && text[i] != 0; ++i) {
			image[i] = text[i];
		}
		for (; i < units && i < Image; ++i) {
			image[i] = 0;
		}
	} else {
		// wcscpy
		int i = 0;
		for (; i < Image; ++i) {
			image[i] = text[i];
			if (text[i] == 0) {
				break;
			}
		}
		if constexpr (!Fixes::Enabled) {
			// The units past the 32, written on unbounded (the fix
			// HouseDisplayNameUnbounded, noted at the call, stops there).
			if (i == Image) {
				WideChar * const target = house.UIName; // +0x1602A
				for (int k = Image; (target[k] = text[k]) != 0; ++k) {
				}
			}
		}
	}
	for (int i = 0; i < 21; ++i) {
		house.UIName[i] = image[i];
	}
	int * const targets[3] = {&house.ColorSchemeIndex, &house.StartPoint, &house.Team};
	for (int w = 0; w < 3; ++w) {
		unsigned const value = static_cast<unsigned>(image[21 + 2 * w]) | (static_cast<unsigned>(image[22 + 2 * w]) << 16);
		*targets[w] = static_cast<int>(value);
	}
}

// One part of a colour vector scaled to 240 over `length`, held to 255.
double Scaled(double part, double length)
{
	double const value = FPU::Chop_Divide(FPU::Chop_Multiply(part, 240.0), length); // 0x7E5F78
	return value > 255.0 ? 255.0 : value; // 0x7EAA50
}

// The laser colour's first scaling, the same in Read_INI and
// UpdateLaserColor: Color's bytes scaled to a length of 240 (parts held
// to 255), parts under 96 dropped; black (and a NaN length) all 255,
// without that test.
void Laser_First_Pass(ColorStruct const & color, double & red, double & green, double & blue)
{
	red = color.R;
	green = color.G;
	blue = color.B;
	// Whole numbers: the sum of squares is exact in any order.
	double const length = Math::sqrt(blue * blue + green * green + red * red); // 0x4CAC40
	if (length == 0.0 || length != length) {
		blue = 255.0;
		green = 255.0;
		red = 255.0;
		return;
	}
	red = Scaled(red, length);
	green = Scaled(green, length);
	blue = Scaled(blue, length);
	// fcomp sets C0 for less and for unordered.
	if (!(red >= 96.0)) { // 0x7EAA48
		red = 0.0;
	}
	if (!(green >= 96.0)) {
		green = 0.0;
	}
	if (!(blue >= 96.0)) {
		blue = 0.0;
	}
}

} // namespace

// gamemd 0x50B840 HouseClass::SetColorFromScheme() (?)
void HouseClass::SetColorFromScheme()
{
	if (ColorSchemeIndex < 0) {
		ColorSchemeIndex = 5;
	}
	// FIX HouseColorSchemeBound: the executable reads ColorScheme::Array's
	// items at the index (and at 5) without looking at the count; this
	// takes an index past it as a missing scheme.
	ColorScheme * scheme = Fixes::Enabled ? Scheme_At(ColorSchemeIndex) : ColorScheme::Array.Items[ColorSchemeIndex];
	if (scheme == nullptr) {
		// "********* Forcing House %s [%s] to color WHITE (%d)" with
		// PlainName, the country's name and the index, through the logger
		// that does nothing (0x4068E0).
		ColorSchemeIndex = 5;
		scheme = Fixes::Enabled ? Scheme_At(5) : ColorScheme::Array.Items[5]; // FIX HouseColorSchemeBound
	}
	if constexpr (Fixes::Enabled) {
		// FIX HouseColorSchemeNull: without scheme 5, its LightConvert or
		// its palette the executable reads through a null pointer; this
		// leaves Color alone.
		if (scheme == nullptr || scheme->LightConvert == nullptr || scheme->LightConvert->PaletteData == nullptr) {
			return;
		}
	}
	ConvertClass const & convert = *scheme->LightConvert;
	unsigned pixel = 0;
	if (convert.BytesPerPixel == 1) {
		pixel = static_cast<unsigned char const *>(convert.PaletteData)[scheme->MainShadeIndex];
	} else {
		pixel = static_cast<unsigned short const *>(convert.PaletteData)[scheme->MainShadeIndex];
	}
	Color.R = Channel(pixel, Drawing::RedShiftLeft, Drawing::RedShiftRight);       // 0x8A0DD0 / 0x8A0DD4
	Color.G = Channel(pixel, Drawing::GreenShiftLeft, Drawing::GreenShiftRight);   // 0x8A0DE0 / 0x8A0DE4
	Color.B = Channel(pixel, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);     // 0x8A0DD8 / 0x8A0DDC
}

// gamemd 0x50B920 HouseClass::Scale_Color(double *, double *, double *) (?)
void HouseClass::Scale_Color(double * red, double * green, double * blue)
{
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(*red, *red), FPU::Chop_Multiply(*blue, *blue)),
		FPU::Chop_Multiply(*green, *green));
	double const length = Math::sqrt(sum); // 0x4CAC40
	// fcom sets C3 for equal and for unordered: a NaN length would count
	// as 0 (Math::sqrt never answers NaN: a NaN sum gives 0, so a NaN part
	// makes all three 255).
	if (length == 0.0 || length != length) { // 0x7E2800
		*blue = 255.0;
		*green = 255.0;
		*red = 255.0;
		return;
	}
	*red = Scaled(*red, length);
	*green = Scaled(*green, length);
	*blue = Scaled(*blue, length);
}

// gamemd 0x500B40 HouseClass::Read_INI(CCINIClass &) (?)
void HouseClass::Read_INI(CCINIClass & ini)
{
	// The executable's copy of the name is 20 bytes on the stack; a
	// 20-character name's terminator spills into the next buffer, which is
	// written before it is read. Room for 21 here.
	char section[sizeof(PlainName) + 1] = {};
	std::memcpy(section, PlainName, sizeof(PlainName));
	ini.Reset(); // 0x526B00

	TechLevel = ini.ReadInteger(section, "TechLevel", ScenarioClass::Instance->TechLevel); // +0x1254
	StartingCredits = ini.ReadInteger(section, "Credits", 0) * 100;
	IsInPlayerControl = ini.ReadBool(section, "PlayerControl", false);
	if (!IsInPlayerControl || SessionClass::Instance.GameMode != 0) {
		Balance = StartingCredits;
	} else {
		RulesClass const & rules = *RulesClass::Instance;
		if (Campaign::Difficulty == 0) {
			Balance = rules.CampaignMoneyDeltaEasy + StartingCredits; // +0xDFC
		} else if (Campaign::Difficulty == 2) {
			Balance = rules.CampaignMoneyDeltaHard + StartingCredits; // +0xE00
		} else {
			Balance = StartingCredits;
		}
		if (Balance <= 0) {
			Balance = 0;
		}
	}

	// UIName=: read into 32 bytes (the label as it was by default), cut to
	// 31 characters and copied over the label's first 32 bytes.
	char text[0x20];
	ini.ReadString(section, "UIName", UINameString, text, sizeof(text)); // 0x81784C
	char label[0x20];
	std::strncpy(label, text, 0x1F); // 0x7C91D0
	label[0x1F] = '\0';
	std::memcpy(UINameString, label, sizeof(label));
	if (UINameString[0] != '\0') {
		WideChar const * name = StringTable::LoadString(UINameString, nullptr, HouseIniSource, 0x213B);
		Copy_Display_Name(*this, name, 0x20); // wcsncpy, 0x7CA422
		UIName[20] = 0; // +0x16052
	} else {
		// FIX HouseDisplayNameUnbounded: the executable copies the
		// country's name unbounded, past 32 units over the house's fields
		// after the image; this stops at 32 units.
		Copy_Display_Name(*this, Type->UIName, 0); // wcscpy, 0x7CA489; the country's (+0x60)
	}

	RatioAITriggerTeam = ini.ReadInteger(section, "RatioAITriggerTeam", RatioAITriggerTeam);
	RatioTeamAircraft = ini.ReadInteger(section, "RatioTeamAircraft", 75);
	RatioTeamInfantry = ini.ReadInteger(section, "RatioTeamInfantry", 75);
	RatioTeamBuildings = ini.ReadInteger(section, "RatioTeamUnits", 75); // +0x5668
	SideIndex = Type->SideIndex; // +0xBC
	if (SideIndex == -1) {
		SideIndex = 0;
	}
	int iq = ini.ReadInteger(section, "IQ", 0);
	if (iq > RulesClass::Instance->MaxIQLevels) { // +0x1434
		iq = 1;
	}
	IQLevel = iq;
	IQLevel2 = iq;
	StartingEdge = ini.ReadEdge(section, "Edge", -1);
	ColorSchemeIndex = ini.ReadColorString(section, "Color", ColorSchemeIndex);
	SetColorFromScheme(); // inlined in the executable

	// LaserColor: Color scaled to a length of 240 (parts held to 255),
	// parts under 96 dropped (all 255 for black, without that test), then
	// scaled again (Scale_Color) and truncated.
	double red = 0.0;
	double green = 0.0;
	double blue = 0.0;
	Laser_First_Pass(Color, red, green, blue);
	Scale_Color(&red, &green, &blue); // 0x50B920
	Set_Color(LaserColor, static_cast<unsigned char>(FPU::Ftol(red)), static_cast<unsigned char>(FPU::Ftol(green)),
		static_cast<unsigned char>(FPU::Ftol(blue))); // 0x7C5F00 each; 0x50E430 on +0x56FC

	// Changed nothing: an interface already held would be dropped without
	// its Release, as in the executable (nothing sets one).
	AIGeneral = nullptr; // +0x57E0
	MakeAlly(ArrayItems[ArrayIndex], false); // 0x4F9B70
	unsigned const allies = ini.ReadHousesList(section, "Allies", 0);
	for (int i = 0; i < ArrayCount; ++i) {
		HouseClass * const house = ArrayItems[i];
		if ((allies & (1u << (static_cast<unsigned>(house->ArrayIndex) & 31))) != 0) {
			MakeAlly(house, false);
		}
	}

	// As AssignHandicap: unchecked index. Quirk kept: the timer's middle
	// word comes from a stack slot the compiler reused, the high half of
	// green's double after Scale_Color (0x406FE000 for 255).
	TeamDelayTimer.StartTime = Unsorted::CurrentFrame;
	TeamDelayTimer.Clock = static_cast<int>(static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(green) >> 32));
	TeamDelayTimer.TimeLeft = RulesClass::Instance->TeamDelays.Items[AIDifficulty] + ArrayIndex * 175; // +0x115C, +0x184

	Base.Read_INI(ini, section); // 0x42EBE0
	Base.Owner = this; // +0x5774
}

// gamemd 0x50BA00 HouseClass::UpdateLaserColor() (?)
void HouseClass::UpdateLaserColor()
{
	double red = 0.0;
	double green = 0.0;
	double blue = 0.0;
	Laser_First_Pass(Color, red, green, blue);
	// Scale_Color in line, its squares summed blue, green, red (the
	// function's order is red, blue, green; with the chopped rounding the
	// order can matter in the last bit).
	double const sum = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(blue, blue), FPU::Chop_Multiply(green, green)),
		FPU::Chop_Multiply(red, red));
	double const length = Math::sqrt(sum); // 0x4CAC40
	if (length == 0.0 || length != length) { // 0x7E2800
		red = 255.0;
		green = 255.0;
		blue = 255.0;
	} else {
		red = Scaled(red, length);
		green = Scaled(green, length);
		blue = Scaled(blue, length);
	}
	// _ftol (0x7C5F00) each, its low byte stored.
	LaserColor.R = static_cast<unsigned char>(FPU::Ftol(red)); // +0x56FC
	LaserColor.G = static_cast<unsigned char>(FPU::Ftol(green));
	LaserColor.B = static_cast<unsigned char>(FPU::Ftol(blue));
}

// gamemd 0x5009B0 HouseClass::LoadFromINIList(CCINIClass*)
void HouseClass::LoadFromINIList(CCINIClass * ini)
{
	char const * const section = "Houses"; // 0x824D54
	int const count = ini->GetKeyCount(section); // 0x526960
	for (int i = 0; i < count; ++i) {
		char name[0x14] = {};
		ini->ReadString(section, ini->GetKeyName(section, i), "", name, sizeof name); // 0x526CC0, 0x528A10; 0x889F64
		int type = ini->ReadHouseType(name, "Country", -1); // 0x475540; 0x824D4C
		if (type == -1) {
			type = 0;
		}
		HouseClass * const house = new (std::nothrow) HouseClass(HouseTypeClass::ArrayItems[type]); // 0x7C8E17, 0x160B8; 0x4F54A0
		if constexpr (Fixes::Enabled) {
			// FIX HouseListNoMemory: the executable writes the name (and has
			// the section read) through null when the house could not be
			// made; this passes it over.
			if (house == nullptr) {
				continue;
			}
		}
		// strncpy of 20 characters into a 21-byte copy, ended; then the
		// copy into PlainName (unless it is that very buffer).
		char plain[21] = {};
		std::strncpy(plain, name, 0x14); // 0x7C91D0
		std::memcpy(house->PlainName, plain, sizeof plain); // +0x15FF4
	}
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238, read each turn
		HouseClass * const house = ArrayItems[i]; // 0xA8022C
		house->Read_INI(*ini); // 0x500B40
		if (session.GameMode == 0) {
			ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
			house->AssignHandicap(house->IsHumanPlayer || house->IsInPlayerControl ? scenario->Difficulty1 // +0x1EC, +0x1ED; +0x60C
				: scenario->Difficulty2); // +0x610; 0x4F6EC0
		}
	}
	if (ArrayCount == 0) {
		for (int i = 0; i < HouseTypeClass::ArrayCount; ++i) { // 0xA83CA8
			HouseClass * const house = new (std::nothrow) HouseClass(HouseTypeClass::ArrayItems[i]);
			if (!Fixes::Enabled || house != nullptr) { // FIX HouseListNoMemory
				house->Read_INI(*ini);
			}
		}
	}
}

#include "base/baseclass.h"

// gamemd 0x501160 HouseClass::Write_INI_List(CCINIClass &) (?)
void HouseClass::Write_INI_List(CCINIClass & ini)
{
	ini.Clear("Houses", nullptr); // 0x824D54; 0x5257C0
	for (int index = 0; index < ArrayCount; ++index) { // 0xA80238
		// The name is copied (strcpy, in line) into 32 bytes on the stack;
		// PlainName holds at most 20 characters and its terminator.
		char name[32] = {};
		std::memcpy(name, ArrayItems[index]->PlainName, sizeof(ArrayItems[index]->PlainName)); // 0xA8022C; +0x15FF4
		char key[32];
		std::snprintf(key, sizeof key, "%d", index); // 0x817F6C; 0x7C8EF4
		ini.WriteString("Houses", key, name); // 0x528660
	}
	for (int index = 0; index < ArrayCount; ++index) {
		ArrayItems[index]->Write_INI(ini); // 0x501210
	}
}

// gamemd 0x501210 HouseClass::Write_INI(CCINIClass &) (?)
void HouseClass::Write_INI(CCINIClass & ini)
{
	// The executable copies the name into 20 bytes on the stack (an
	// unbounded strcpy); PlainName holds at most 20 characters, so room
	// for 21 here.
	char section[sizeof(PlainName) + 1] = {};
	std::memcpy(section, PlainName, sizeof(PlainName)); // +0x15FF4
	ini.Clear(section, nullptr); // 0x5257C0
	ini.WriteString(section, "Country", Type->ID); // 0x528660; +0x34, +0x24
	ini.WriteInteger(section, "TechLevel", TechLevel, false); // 0x5275C0; +0x1D4
	ini.WriteInteger(section, "Credits", StartingCredits / 100, false); // +0x1DC
	ini.WriteInteger(section, "IQ", IQLevel, false); // +0x1D0
	ini.WriteEdge(section, "Edge", StartingEdge); // 0x4759D0; +0x1E0
	ini.WriteBool(section, "PlayerControl", IsInPlayerControl); // 0x529560; +0x1ED
	ini.WriteColorString(section, "Color", ColorSchemeIndex); // 0x474B20; +0x16054
	unsigned allies = 0;
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238
		unsigned const bit = 1u << (ArrayItems[i]->ArrayIndex & 31); // 0xA8022C; +0x30
		if ((bit & AltAllies) != 0) { // +0x1D8
			allies |= bit;
		}
	}
	ini.WriteHousesList(section, "Allies", allies); // 0x4752E0
	if (UINameString[0] != '\0') { // +0x16009
		ini.WriteString(section, "UIName", UINameString);
	}
	Base.Write_INI(ini, section); // 0x42ED60; +0x5700
}
