#include "library/gamma4.h"

#include "audio/voxclass.h"
#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 4, Ares 0.4: EVA types and the sides'
// EVA.Tag=, ToolTipColor= and MessageTextColor=; gamma4.h.

namespace Library {
namespace Gamma4 {

namespace {

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string out = text;
	while (!out.empty() && (out.back() == ' ' || out.back() == '\t')) {
		out.pop_back();
	}
	return out;
}

// The EVA types: Allied, Russian and Yuri (gamemd's three voices), then
// [EVATypes] of evamd.ini in order; upper case.
std::vector<std::string> & Types()
{
	static std::vector<std::string> types;
	if (types.empty()) {
		types = {"ALLIED", "RUSSIAN", "YURI"};
	}
	return types;
}
// The names as [EVATypes] spells them: the key read in each EVA line's
// section (keys are matched as written).
std::vector<std::string> TypeKeys;
INIClass const * TypesFrom = nullptr; // the INI [EVATypes] was read from

// An EVA line's file names for the new types (index 3 on), by the line's
// name (upper case); "" where none is given.
std::unordered_map<std::string, std::vector<std::string>> Files;

struct SideKeys
{
	bool TagGiven = false;
	std::string Tag;          // EVA.Tag= (upper case; "NONE" disables)
	bool ColorGiven = false;
	ColorStruct Color{};      // ToolTipColor=
	std::string Scheme;       // MessageTextColor= ("" not given)
};
std::unordered_map<std::string, SideKeys> Sides; // by the side's ID, upper case

SideKeys const * Side_Keys(int side)
{
	if (side < 0 || side >= SideClass::Array.Count || SideClass::Array.Items[side] == nullptr || Sides.empty()) {
		return nullptr;
	}
	auto const found = Sides.find(Upper(SideClass::Array.Items[side]->ID));
	return found != Sides.end() ? &found->second : nullptr;
}

// Which of the page's defaults a side takes: 1 for Nod, 2 for ThirdSide,
// 0 for any other (by the side's name).
int Default_Kind(int side)
{
	if (side < 0 || side >= SideClass::Array.Count || SideClass::Array.Items[side] == nullptr) {
		return 0;
	}
	char const * const id = SideClass::Array.Items[side]->ID;
	if (Platform_Stricmp(id, "Nod") == 0) {
		return 1;
	}
	return Platform_Stricmp(id, "ThirdSide") == 0 ? 2 : 0;
}

void Read_Types(INIClass * ini)
{
	if (ini == TypesFrom) {
		return;
	}
	TypesFrom = ini;
	std::vector<std::string> & types = Types();
	types.resize(3);
	TypeKeys.assign(3, std::string());
	static char const section[] = "EVATypes";
	if (ini->GetSection(section) == nullptr) {
		return;
	}
	int const count = ini->GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		char value[0x40];
		if (ini->ReadString(section, ini->GetKeyName(section, i), "", value, sizeof(value)) < 1) {
			continue;
		}
		std::string const key = Trimmed(value);
		std::string const name = Upper(key.c_str());
		bool known = name.empty();
		for (std::string const & type : types) {
			known = known || type == name;
		}
		if (!known) {
			types.push_back(name);
			TypeKeys.push_back(key);
		}
	}
}

} // namespace

void Read_Eva(char const * name, INIClass * ini)
{
	// Read whichever library is chosen (as Alpha 7's Fourth=): evamd.ini
	// is read once.
	if (name == nullptr || ini == nullptr) {
		return;
	}
	Read_Types(ini);
	std::vector<std::string> const & types = Types();
	std::vector<std::string> & files = Files[Upper(name)];
	files.assign(types.size(), std::string());
	for (std::size_t i = 3; i < types.size(); ++i) {
		char value[0x40];
		ini->ReadString(name, TypeKeys[i].c_str(), "", value, sizeof(value));
		// Up to eight characters, as gamemd keeps the three voices'.
		value[8] = '\0';
		files[i] = value;
	}
}

int Eva_Type(int side)
{
	if (!In_Series()) {
		return -1;
	}
	// Gamma 12 (Ares 3.0): trigger action 148's voice.
	int const forced = Gamma12::Eva_Voice();
	if (forced != -3) {
		return forced;
	}
	int const kind = Default_Kind(side);
	int type = kind; // Allied 0, Russian 1, Yuri 2
	SideKeys const * const keys = Side_Keys(side);
	if (keys != nullptr && keys->TagGiven) {
		if (keys->Tag == "NONE") {
			return -2;
		}
		std::vector<std::string> const & types = Types();
		for (std::size_t i = 0; i < types.size(); ++i) {
			if (types[i] == keys->Tag) {
				type = static_cast<int>(i);
			}
		}
	}
	return type;
}

char const * Eva_File(VoxClass const * vox, int side)
{
	if (!In_Series() || vox == nullptr) {
		return nullptr;
	}
	int const type = Eva_Type(side);
	switch (type) {
	case -2:
		return ""; // EVA.Tag=none: no line opens
	case 0:
		return vox->Allied;
	case 1:
		return vox->Russian;
	case 2:
		return vox->Yuri;
	default:
		break;
	}
	auto const found = Files.find(Upper(vox->Name));
	if (found == Files.end() || type < 0 || static_cast<std::size_t>(type) >= found->second.size()) {
		return "";
	}
	return found->second[static_cast<std::size_t>(type)].c_str();
}

void Read_Side_Keys(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x40];
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		char const * const section = SideClass::Array.Items[side]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		std::string const id = Upper(section);
		if (ini == CCINIClass::INI_Rules) {
			Sides.erase(id);
		}
		if (ini->ReadString(section, "EVA.Tag", "", value, sizeof(value)) > 0) {
			SideKeys & keys = Sides[id];
			keys.TagGiven = true;
			keys.Tag = Upper(Trimmed(value).c_str());
		}
		if (ini->ReadString(section, "ToolTipColor", "", value, sizeof(value)) > 0) {
			int r = 0;
			int g = 0;
			int b = 0;
			if (std::sscanf(value, "%d,%d,%d", &r, &g, &b) == 3) {
				SideKeys & keys = Sides[id];
				keys.ColorGiven = true;
				keys.Color = ColorStruct{static_cast<unsigned char>(r), static_cast<unsigned char>(g),
					static_cast<unsigned char>(b)};
			}
		}
		if (ini->ReadString(section, "MessageTextColor", "", value, sizeof(value)) > 0) {
			Sides[id].Scheme = Trimmed(value);
		}
	}
}

ColorStruct Side_Text_Color(int side, ColorStruct const & color)
{
	if (!In_Series()) {
		return color;
	}
	SideKeys const * const keys = Side_Keys(side);
	if (keys != nullptr && keys->ColorGiven) {
		return keys->Color;
	}
	// The page's defaults, by the side's name.
	return Default_Kind(side) != 0 ? ColorStruct{255, 255, 0} : ColorStruct{164, 210, 255};
}

int Message_Scheme(int side, int scheme)
{
	if (!In_Series()) {
		return scheme;
	}
	SideKeys const * const keys = Side_Keys(side);
	if (keys != nullptr && !keys->Scheme.empty()) {
		int const named = ColorScheme::FindIndex(keys->Scheme.c_str(), 53);
		if (named >= 0) {
			return named;
		}
	}
	// The page's defaults: the 6th scheme for Nod, the 13th for ThirdSide,
	// the 11th for any other side (DarkRed, DarkSky and DarkBlue in the
	// game's lists).
	int const kind = Default_Kind(side);
	int const index = kind == 1 ? 5 : kind == 2 ? 12 : 10;
	return index < ColorScheme::Array.Count ? index : scheme;
}

void Reset_Sides()
{
	Sides.clear();
	Files.clear();
	Types().resize(3);
	TypeKeys.clear();
	TypesFrom = nullptr;
}

} // namespace Gamma4
} // namespace Library
