#include "library/gamma1.h"

#include "convert/colorscheme.h"
#include "convert/bytepalette.h"
#include "file/ccfileclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma3.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "ui/pcx.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

// Not game functions: library Gamma 1's side and country sections' menu,
// loading screen, taunt and sidebar keys (the manual's "Sides &
// Countries"); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

// A side section's keys, by the side's name.
struct SideFace
{
	std::string Side;
	bool HasColor = false;
	ColorStruct Color{};    // LoadScreenText.Color=
	int Mix = 0;            // Sidebar.MixFileIndex= (0 none)
	int YuriNames = -1;     // Sidebar.YuriFileNames= (-1 none)
};
std::vector<SideFace> Sides;

// A country section's keys, by the country's name.
struct CountryFace
{
	std::string Country;
	std::string Flag;       // File.Flag=
	std::string LoadScreen; // File.LoadScreen=
	std::string Palette;    // File.LoadScreenPAL=
	std::string Taunt;      // File.Taunt=
	std::string Name;       // LoadScreenText.Name=
	std::string Special;    // LoadScreenText.SpecialName=
	std::string Brief;      // LoadScreenText.Brief=
	std::string Status;     // MenuText.Status=
	std::string LoadColor;  // LoadScreenText.Color= (Gamma 2: a scheme name)
};
std::vector<CountryFace> Countries;

template<class Keys>
Keys & Made(std::vector<Keys> & all, std::string Keys::*name, char const * section)
{
	for (Keys & keys : all) {
		if (keys.*name == section) {
			return keys;
		}
	}
	all.emplace_back();
	all.back().*name = section;
	return all.back();
}

std::string Trimmed(char const * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	std::string name(text);
	while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) {
		name.pop_back();
	}
	return name;
}

SideFace const * Side_Of(int side)
{
	if (!In_Series() || side < 0 || side >= SideClass::Array.Count) {
		return nullptr;
	}
	char const * const name = SideClass::Array.Items[side]->ID;
	for (SideFace const & keys : Sides) {
		if (keys.Side == name) {
			return &keys;
		}
	}
	return nullptr;
}

CountryFace const * Country_Of(int country)
{
	if (!In_Series() || country < 0 || country >= HouseTypeClass::Array.Count || country >= MaxCountries) {
		return nullptr;
	}
	char const * const name = HouseTypeClass::Array.Items[country]->ID;
	for (CountryFace const & keys : Countries) {
		if (keys.Country == name) {
			return &keys;
		}
	}
	return nullptr;
}

// `format` with its one conversion (`conversion`, "%s" or "%02i") put
// in by `piece`, into `name`; false for a format with no such conversion,
// another one ("%%" stands for "%"), or a name too long. The manual's
// raw C formats are taken this way, never handed to the C library.
bool Substituted(std::string const & format, char const * conversion, char const * piece, char * name,
	std::size_t size)
{
	std::string made;
	bool put = false;
	std::size_t const length = std::strlen(conversion);
	for (std::size_t i = 0; i < format.size(); ++i) {
		if (format[i] != '%') {
			made += format[i];
			continue;
		}
		if (i + 1 < format.size() && format[i + 1] == '%') {
			made += '%';
			++i;
			continue;
		}
		if (put || format.compare(i, length, conversion) != 0) {
			return false;
		}
		made += piece;
		put = true;
		i += length - 1;
	}
	if (!put || made.size() + 1 > size) {
		return false;
	}
	std::memcpy(name, made.c_str(), made.size() + 1);
	return true;
}

char const * Label(std::string const & label)
{
	return label.empty() ? nullptr : label.c_str();
}

} // namespace

void Read_Side_Faces(CCINIClass * ini)
{
	if (ini == nullptr) {
		return;
	}
	char value[0x100];
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		char const * const section = SideClass::Array.Items[side]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		// Gamma 2 (0.2): the key moved to the country.
		if (Gamma_Series() < 2 && ini->ReadString(section, "LoadScreenText.Color", "", value, sizeof(value)) != 0) {
			int r = 0;
			int g = 0;
			int b = 0;
			if (std::sscanf(value, "%d,%d,%d", &r, &g, &b) == 3) {
				SideFace & keys = Made(Sides, &SideFace::Side, section);
				keys.HasColor = true;
				keys.Color = ColorStruct{static_cast<unsigned char>(r), static_cast<unsigned char>(g),
					static_cast<unsigned char>(b)};
			}
		}
		if (ini->ReadString(section, "Sidebar.MixFileIndex", "", value, sizeof(value)) != 0) {
			Made(Sides, &SideFace::Side, section).Mix = ini->ReadInteger(section, "Sidebar.MixFileIndex", 0);
		}
		if (ini->ReadString(section, "Sidebar.YuriFileNames", "", value, sizeof(value)) != 0) {
			Made(Sides, &SideFace::Side, section).YuriNames
				= ini->ReadBool(section, "Sidebar.YuriFileNames", false) ? 1 : 0;
		}
	}
	struct Key
	{
		char const * Name;
		std::string CountryFace::*Field;
	};
	static Key const keys[] = {
		{"File.Flag", &CountryFace::Flag},
		{"File.LoadScreen", &CountryFace::LoadScreen},
		{"File.LoadScreenPAL", &CountryFace::Palette},
		{"File.Taunt", &CountryFace::Taunt},
		{"LoadScreenText.Name", &CountryFace::Name},
		{"LoadScreenText.SpecialName", &CountryFace::Special},
		{"LoadScreenText.Brief", &CountryFace::Brief},
		{"MenuText.Status", &CountryFace::Status},
	};
	for (int country = 0; country < HouseTypeClass::Array.Count && country < MaxCountries; ++country) {
		char const * const section = HouseTypeClass::Array.Items[country]->ID;
		if (ini->GetSection(section) == nullptr) {
			continue;
		}
		for (Key const & key : keys) {
			if (ini->ReadString(section, key.Name, "", value, sizeof(value)) != 0) {
				Made(Countries, &CountryFace::Country, section).*key.Field = Trimmed(value);
			}
		}
		if (Gamma_Series() >= 2 && ini->ReadString(section, "LoadScreenText.Color", "", value, sizeof(value)) != 0) {
			Made(Countries, &CountryFace::Country, section).LoadColor = Trimmed(value);
		}
	}
	// Gamma 3 (0.3): the observer's pictures.
	Gamma3::Read_Observer_Keys(ini);
	// Gamma 4 (0.4): EVA.Tag=, ToolTipColor=, MessageTextColor=.
	Gamma4::Read_Side_Keys(ini);
}

bool Playable_Country(int country)
{
	return In_Series() && country > 9 && country < MaxCountries && country < HouseTypeClass::Array.Count;
}

BSurface * Country_Flag(int country)
{
	CountryFace const * const keys = Country_Of(country);
	if (keys == nullptr || keys->Flag.empty()) {
		return nullptr;
	}
	char const * const name = keys->Flag.c_str();
	BSurface * surface = PCX::Instance.GetSurface(name, nullptr);
	if (surface == nullptr && PCX::Instance.ForceLoadFile(name, 2, 0)) {
		surface = PCX::Instance.GetSurface(name, nullptr);
	}
	return surface;
}

bool Load_Screen(int country, char const * width, char * name, unsigned size)
{
	CountryFace const * const keys = Country_Of(country);
	if (keys == nullptr || keys->LoadScreen.empty()) {
		return false;
	}
	// Gamma 2 (0.2): a plain file name, nothing put in.
	if (Gamma_Series() >= 2) {
		if (keys->LoadScreen.size() + 1 > size) {
			return false;
		}
		std::strcpy(name, keys->LoadScreen.c_str());
		return true;
	}
	return Substituted(keys->LoadScreen, "%s", width, name, size);
}

char const * Load_Screen_Palette(int country)
{
	CountryFace const * const keys = Country_Of(country);
	return keys != nullptr ? Label(keys->Palette) : nullptr;
}

bool Taunt_Name(unsigned country, int number, char * name, unsigned size)
{
	if (country > 15) {
		return false; // the taunt's code holds four bits of country
	}
	CountryFace const * const keys = Country_Of(static_cast<int>(country));
	if (keys == nullptr || keys->Taunt.empty() || number < 0 || number > 99) {
		return false;
	}
	char piece[4];
	std::snprintf(piece, sizeof(piece), "%02d", number);
	// Gamma 11 (Ares 2.0): the placeholder is ~~ (modelled: %02i still
	// read when there is none).
	if (Gamma_Series() >= 11) {
		std::size_t const at = keys->Taunt.find("~~");
		if (at != std::string::npos) {
			std::string made = keys->Taunt;
			made.replace(at, 2, piece);
			if (made.find("~~") != std::string::npos || made.size() + 1 > size) {
				return false;
			}
			std::memcpy(name, made.c_str(), made.size() + 1);
			return true;
		}
	}
	return Substituted(keys->Taunt, "%02i", piece, name, size);
}

char const * Load_Screen_Label(int country, int which)
{
	CountryFace const * const keys = Country_Of(country);
	if (keys == nullptr) {
		return nullptr;
	}
	switch (which) {
	case 0:
		return Label(keys->Name);
	case 1:
		return Label(keys->Special);
	default:
		return Label(keys->Brief);
	}
}

char const * Status_Label(int country)
{
	CountryFace const * const keys = Country_Of(country);
	return keys != nullptr ? Label(keys->Status) : nullptr;
}

ColorScheme * Campaign_Load_Scheme()
{
	if (Gamma_Series() < 2 || SessionClass::Instance.GameMode != 0) {
		return nullptr;
	}
	char const * const mission = SessionClass::Instance.ScenarioFilename;
	// missionmd.ini's key, read once a mission.
	static std::string readFor;
	static std::string named;
	if (readFor != mission) {
		readFor = mission;
		named.clear();
		CCFileClass file("MISSIONMD.INI");
		if (file.Exists(false)) {
			CCINIClass ini;
			ini.ReadCCFile(&file, false, false);
			char value[0x40];
			if (ini.ReadString(mission, "LoadScreenText.Color", "", value, sizeof(value)) != 0) {
				named = Trimmed(value);
			}
		}
	}
	if (!named.empty()) {
		if (ColorScheme * const scheme = ColorScheme::Find(named.c_str(), 1)) {
			return scheme;
		}
	}
	auto const starts = [mission](char const * prefix) {
		for (int i = 0; prefix[i] != '\0'; ++i) {
			char c = mission[i];
			if (c >= 'a' && c <= 'z') {
				c = static_cast<char>(c - 'a' + 'A');
			}
			if (c != prefix[i]) {
				return false;
			}
		}
		return true;
	};
	if (Gamma_Series() >= 11) {
		// Gamma 11 (Ares 2.0p1's documented defaults): SOV, YUR (YuriLoad,
		// else Purple), TUT, else AlliedLoad.
		if (starts("SOV")) {
			return ColorScheme::Find("SovietLoad", 1);
		}
		if (starts("YUR")) {
			ColorScheme * const yuri = ColorScheme::Find("YuriLoad", 1);
			return yuri != nullptr ? yuri : ColorScheme::Find("Purple", 1);
		}
		if (starts("TUT")) {
			return ColorScheme::Find("LightGrey", 1);
		}
		return ColorScheme::Find("AlliedLoad", 1);
	}
	if (starts("ALL")) {
		return ColorScheme::Find("AlliedLoad", 1);
	}
	if (starts("SOV")) {
		return ColorScheme::Find("SovietLoad", 1);
	}
	return nullptr;
}

ColorScheme * Load_Scheme(int side)
{
	if (Gamma_Series() >= 2) {
		// Gamma 2 (0.2): the campaign's or the country's.
		if (SessionClass::Instance.GameMode == 0) {
			return Campaign_Load_Scheme();
		}
		if (NodeNameType::Array.Count > 0 && NodeNameType::Array.Items[0] != nullptr) {
			CountryFace const * const country = Country_Of(NodeNameType::Array.Items[0]->GetCountry());
			if (country != nullptr && !country->LoadColor.empty()) {
				if (ColorScheme * const scheme = ColorScheme::Find(country->LoadColor.c_str(), 1)) {
					return scheme;
				}
			}
		}
		if (side == 2 && Gamma_Series() >= 11) {
			// Gamma 11 (Ares 2.0p1): YuriLoad, else Purple.
			if (ColorScheme * const yuri = ColorScheme::Find("YuriLoad", 1)) {
				return yuri;
			}
		}
		return side == 2 ? ColorScheme::Find("Purple", 1) : nullptr;
	}
	SideFace const * const keys = Side_Of(side);
	if (keys == nullptr || !keys->HasColor) {
		return nullptr;
	}
	char name[0x20];
	std::snprintf(name, sizeof(name), "G1Load%02X%02X%02X", keys->Color.R, keys->Color.G, keys->Color.B);
	int const index = ColorScheme::FindByName(name, keys->Color, FileSystem::UnitPalette, FileSystem::TEMPERAT_PAL, 1);
	return index >= 0 && index < ColorScheme::Array.Count ? ColorScheme::Array.Items[index] : nullptr;
}

int Sidebar_Mix(int side)
{
	SideFace const * const keys = Side_Of(side);
	return keys != nullptr && keys->Mix > 0 ? keys->Mix : 0;
}

int Yuri_File_Names(int side)
{
	SideFace const * const keys = Side_Of(side);
	return keys != nullptr ? keys->YuriNames : -1;
}

void Reset_Side_Faces()
{
	Sides.clear();
	Countries.clear();
}

} // namespace Gamma1
} // namespace Library
