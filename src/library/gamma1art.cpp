#include "library/gamma1.h"

#include "animtype/animtypeclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "graphics/pipshapes.h"
#include "graphics/surface.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "scenario/scenarioclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "theater/theater.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 1's art keys ([InfantryType] IsCow=,
// IsDesolator=; Gunner=yes vehicles' IFV keys; [TechnoType]
// Insignia.Rookie=, .Veteran=, .Elite=, Parachute.Anim=,
// AlternateTheaterArt=; [Art] CameoPalette=; [SuperWeapon]
// SidebarPalette=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct ArtKeys
{
	int Cow = -1;       // -1: the name decides
	int Desolator = -1;
	SHPStruct * Insignia[3] = {nullptr, nullptr, nullptr}; // rookie, veteran, elite
	AnimTypeClass * Parachute = nullptr;
	std::string CameoPalette;
};
std::unordered_map<ObjectTypeClass const *, ArtKeys> Arts;

std::unordered_map<SuperWeaponTypeClass const *, std::string> SidebarPalettes;

// AlternateTheaterArt: a type's own image name and the one put in its
// place (to know a name read again from one left by the library).
struct TheaterImage
{
	std::string Base;
	std::string Applied;
};
std::unordered_map<ObjectTypeClass const *, TheaterImage> TheaterImages;

// The palettes the cameos name, by file.
struct Palette
{
	std::string File;
	std::unique_ptr<BytePalette> Colors;
	std::unique_ptr<ConvertClass> Drawer;
};
std::vector<std::unique_ptr<Palette>> Palettes;

SHPStruct * Shape(char const * name)
{
	if (name == nullptr || name[0] == '\0') {
		return nullptr;
	}
	char file[0x40];
	std::snprintf(file, sizeof file, "%s.SHP", name);
	return static_cast<SHPStruct *>(MixFileClass::Retrieve(file, false));
}

ConvertClass * Palette_Named(std::string const & file)
{
	if (file.empty()) {
		return nullptr;
	}
	for (std::unique_ptr<Palette> const & palette : Palettes) {
		if (Platform_Stricmp(palette->File.c_str(), file.c_str()) == 0) {
			return palette->Drawer.get();
		}
	}
	auto made = std::make_unique<Palette>();
	made->File = file;
	Palette * const kept = made.get();
	Palettes.push_back(std::move(made)); // a file not found is asked once
	CCFileClass source(file.c_str());
	unsigned char * const data = static_cast<unsigned char *>(source.ReadWholeFile());
	if (data == nullptr) {
		return nullptr;
	}
	int const size = source.GetFileSize();
	kept->Colors = std::make_unique<BytePalette>();
	for (int i = 0; i < 0x100; ++i) {
		unsigned char component[3] = {0, 0, 0};
		for (int c = 0; c < 3; ++c) {
			if (i * 3 + c < size) {
				component[c] = static_cast<unsigned char>(data[i * 3 + c] << 2); // six bits to eight
			}
		}
		ColorStruct color;
		Drawing::MakeColor(&color, component[0], component[1], component[2]);
		kept->Colors->Entries[i] = color;
	}
	::operator delete(data);
	kept->Drawer = std::make_unique<ConvertClass>(*kept->Colors, FileSystem::TEMPERAT_PAL, DSurface::Primary, 0x35, false);
	return kept->Drawer.get();
}

ArtKeys const * Art_Of(ObjectTypeClass const * type)
{
	if (type == nullptr || Arts.empty()) {
		return nullptr;
	}
	auto const found = Arts.find(type);
	return found != Arts.end() ? &found->second : nullptr;
}

int Read_Tristate(INIClass * ini, char const * section, char const * key, int current)
{
	char value[0x10];
	if (ini->ReadString(section, key, "", value, sizeof value) <= 0) {
		return current;
	}
	return ini->ReadBool(section, key, false) ? 1 : 0;
}

} // namespace

void Read_Art_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Arts.erase(type); // read afresh with the rules; a map's keys go on top
	}
	char const * const section = type->ID;
	ArtKeys keys = Arts.count(type) != 0 ? Arts[type] : ArtKeys{};
	if (type->WhatAmI() == AbstractType::InfantryType) {
		keys.Cow = Read_Tristate(ini, section, "IsCow", keys.Cow);
		keys.Desolator = Read_Tristate(ini, section, "IsDesolator", keys.Desolator);
	}
	char value[0x40];
	char const * const levels[3] = {"Insignia.Rookie", "Insignia.Veteran", "Insignia.Elite"};
	for (int i = 0; i < 3; ++i) {
		if (ini->ReadString(section, levels[i], "", value, sizeof value) > 0) {
			keys.Insignia[i] = Shape(value);
		}
	}
	if (ini->ReadString(section, "Parachute.Anim", "", value, sizeof value) > 0) {
		int const index = AnimTypeClass::FindIndex(value);
		keys.Parachute = index != -1 ? AnimTypeClass::Array.Items[index] : nullptr;
	}
	// The art INI's image section.
	CCINIClass & art = CCINIClass::INI_Art;
	if (art.ReadString(type->ImageFile, "CameoPalette", "", value, sizeof value) > 0) {
		keys.CameoPalette = value;
	}
	bool const any = keys.Cow != -1 || keys.Desolator != -1 || keys.Insignia[0] != nullptr
		|| keys.Insignia[1] != nullptr || keys.Insignia[2] != nullptr || keys.Parachute != nullptr
		|| !keys.CameoPalette.empty();
	if (any) {
		Arts[type] = keys;
	} else {
		Arts.erase(type);
	}
}

void Read_Sidebar_Palette(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		SidebarPalettes.erase(type);
	}
	char value[0x40];
	if (ini->ReadString(type->ID, "SidebarPalette", "", value, sizeof value) > 0) {
		SidebarPalettes[type] = value;
	}
}

bool Is_Cow(InfantryTypeClass const * type, bool named)
{
	if (!In_Series()) {
		return named;
	}
	ArtKeys const * const keys = Art_Of(type);
	return keys != nullptr && keys->Cow != -1 ? keys->Cow == 1 : named;
}

bool Is_Desolator(InfantryTypeClass const * type, bool named)
{
	if (!In_Series()) {
		return named;
	}
	ArtKeys const * const keys = Art_Of(type);
	return keys != nullptr && keys->Desolator != -1 ? keys->Desolator == 1 : named;
}

bool Gunner_Reads_IFV(UnitTypeClass const * type)
{
	return In_Series() && type != nullptr && type->Gunner;
}

bool Draw_Insignia(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	if (techno->Veterancy.IsNegative()) {
		return false; // gamemd's own mark
	}
	ArtKeys const * const keys = Arts.empty() ? nullptr : Art_Of(techno->GetTechnoType());
	int const level = techno->Veterancy.IsElite() ? 2 : techno->Veterancy.IsVeteran() ? 1 : 0;
	SHPStruct * shape = keys != nullptr ? keys->Insignia[level] : nullptr;
	// Gamma 11 (Ares 2.0): InsigniaFrame.*=, of pips.shp without a shape.
	int frame = Gamma11::Insignia_Frame(techno->GetTechnoType(), level);
	if (shape == nullptr) {
		if (frame < 0) {
			return false;
		}
		shape = FileSystem::PIPS_SHP;
	}
	if (frame < 0) {
		frame = 0;
	}
	Point2D where{location->X + 5, location->Y + 2};
	if (techno->WhatAmI() != AbstractType::Infantry) {
		where.X += 5;
		where.Y += 4;
	}
	CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, frame, &where, bounds, 0xE00, nullptr, -2, 0,
		1000, 0, nullptr, 0, 0, 0);
	return true;
}

AnimTypeClass * Parachute_Anim(ObjectClass const * object, AnimTypeClass * fallback)
{
	if (!In_Series() || object == nullptr) {
		return fallback;
	}
	ArtKeys const * const keys = Arts.empty() ? nullptr : Art_Of(object->GetType());
	if (keys != nullptr && keys->Parachute != nullptr) {
		return keys->Parachute;
	}
	// Gamma 2 (Ares 0.2): the owner's country's or side's.
	return House_Parachute(object->GetOwningHouse(), fallback);
}

ConvertClass * Cameo_Palette(TechnoTypeClass const * type, SHPStruct const * cameo, ConvertClass * fallback)
{
	if (!In_Series()) {
		return fallback;
	}
	if (type != nullptr) {
		ArtKeys const * const keys = Art_Of(type);
		if (keys != nullptr && !keys->CameoPalette.empty()) {
			if (ConvertClass * const own = Palette_Named(keys->CameoPalette)) {
				return own;
			}
		}
		return fallback;
	}
	if (cameo == nullptr || SidebarPalettes.empty()) {
		return fallback;
	}
	for (auto const & entry : SidebarPalettes) {
		if (entry.first->SidebarImage == cameo) {
			if (ConvertClass * const own = Palette_Named(entry.second)) {
				return own;
			}
		}
	}
	return fallback;
}

ConvertClass * File_Palette(char const * file)
{
	return file != nullptr ? Palette_Named(file) : nullptr;
}

void Theater_Art(ObjectTypeClass * type)
{
	// Gamma 2 (0.2): the 0.1 manual held the key in a hidden block for 0.2.
	if (Gamma_Series() < 2 || type == nullptr || CCINIClass::INI_Rules == nullptr || ScenarioClass::Instance == nullptr) {
		return;
	}
	bool const wanted = CCINIClass::INI_Rules->ReadBool(type->ID, "AlternateTheaterArt", false);
	auto found = TheaterImages.find(type);
	if (!wanted && found == TheaterImages.end()) {
		return;
	}
	TheaterImage & image = TheaterImages[type];
	if (image.Base.empty() || image.Applied != type->ImageFile) {
		image.Base = type->ImageFile; // read again: the type's own name
	}
	std::string chosen = image.Base;
	int const theater = ScenarioClass::Instance->Theater;
	if (wanted && theater >= 0 && theater < 6) {
		std::string const candidate = image.Base + Theater::Array[theater].Letter;
		if (CCINIClass::INI_Art.GetSection(candidate.c_str()) != nullptr) {
			chosen = candidate;
		}
	}
	std::size_t const room = sizeof(type->ImageFile) - 1;
	std::strncpy(type->ImageFile, chosen.c_str(), room);
	type->ImageFile[room] = '\0';
	image.Applied = type->ImageFile;
}

void Reset_Art()
{
	Arts.clear();
	SidebarPalettes.clear();
	TheaterImages.clear();
	Palettes.clear();
}

} // namespace Gamma1
} // namespace Library
