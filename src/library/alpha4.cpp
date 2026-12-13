#include "library/alpha4.h"

#include "aircraft/aircraftclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "foot/footclass.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha1.h"
#include "library/alpha7.h"
#include "library/beta3.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "team/reinforcements.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 4 (alpha4.h).

namespace Library {
namespace Alpha4 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 4;
}

// A type's name (an ID's length).
using Name = char[0x18 + 1];

enum class Clone
{
	None,
	Money,
	SpySat,
};

// A superweapon type's 1.07 keys, by its ID.
struct SuperKeys
{
	Name ID = "";
	Clone Kind = Clone::None;
	int Money = 0;         // Money=
	bool AutoFire = false; // AutoFire=
	DynamicVectorClass<UnitTypeClass *> Units; // ParaDropUnits=
	DynamicVectorClass<int> UnitNumbers;       // ParaDropUnitsNum=
};

// Set while Drop_Units sends its planes.
bool DroppingUnits = false;

// An animation's Palette=, by its ID.
struct AnimKeys
{
	Name ID = "";
	char Palette[0x20] = "";
};
DynamicVectorClass<AnimKeys *> Anims;

// A palette file read once: its name with .PAL, the palette and drawer
// made from it (none when it could not be read).
struct Palette
{
	char File[0x28] = "";
	BytePalette * Colors = nullptr;
	ConvertClass * Drawer = nullptr;
};
DynamicVectorClass<Palette *> Palettes;

bool LoadScreenTextOff = false;
DynamicVectorClass<SuperKeys *> Supers;

SuperKeys * Keys_Of(char const * id)
{
	for (int index = 0; index < Supers.Count; ++index) {
		if (std::strcmp(Supers.Items[index]->ID, id) == 0) {
			return Supers.Items[index];
		}
	}
	return nullptr;
}

SuperKeys const * Series_Keys_Of(SuperWeaponTypeClass const * type)
{
	return type != nullptr && In_Series() ? Keys_Of(type->ID) : nullptr;
}

SuperKeys const * Clone_Of(SuperWeaponTypeClass const * type, Clone kind)
{
	SuperKeys const * const keys = Series_Keys_Of(type);
	return keys != nullptr && keys->Kind != Clone::None && (kind == Clone::None || keys->Kind == kind) ? keys : nullptr;
}

} // namespace

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	SuperKeys * keys = Keys_Of(section);
	auto const made = [&]() {
		if (keys == nullptr) {
			keys = new SuperKeys;
			std::strncpy(keys->ID, section, sizeof(keys->ID) - 1);
			keys->ID[sizeof(keys->ID) - 1] = '\0';
			Supers.AddItem(keys);
		}
		return keys;
	};
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		Clone kind = Clone::None;
		if (Platform_Stricmp(value, "Money") == 0) {
			kind = Clone::Money;
		} else if (Platform_Stricmp(value, "SpySat") == 0) {
			kind = Clone::SpySat;
		}
		if (kind != Clone::None || keys != nullptr) {
			made()->Kind = kind;
		}
	}
	if (ini->ReadString(section, "Money", "", value, sizeof(value)) != 0) {
		made()->Money = ini->ReadInteger(section, "Money", 0);
	}
	if (ini->ReadString(section, "AutoFire", "", value, sizeof(value)) != 0) {
		made()->AutoFire = ini->ReadBool(section, "AutoFire", false);
	}
	if (ini->ReadString(section, Alpha7::Key("ParaDropUnits", "DropUnits"), "", value, sizeof(value)) != 0) {
		SuperKeys * const to = made();
		to->Units.Clear();
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			if (UnitTypeClass * const unit = UnitTypeClass::FindOrAllocate(token)) {
				to->Units.AddItem(unit);
			}
		}
	}
	if (ini->ReadString(section, Alpha7::Key("ParaDropUnitsNum", "DropUnitsNum"), "", value, sizeof(value)) != 0) {
		SuperKeys * const to = made();
		to->UnitNumbers.Clear();
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			to->UnitNumbers.AddItem(std::atoi(token));
		}
	}
}

void Drop_Units(HouseClass * house, int plane, CellClass * target, SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Series_Keys_Of(type);
	if (keys == nullptr || Alpha1::Para_Drop_Clone(type) == nullptr || plane == -1 || target == nullptr
		|| keys->Units.Count != keys->UnitNumbers.Count) {
		return;
	}
	DroppingUnits = true;
	for (int i = 0; i < keys->Units.Count; ++i) {
		int const kind = keys->Units.Items[i]->ArrayIndex;
		if (kind == -1) {
			continue;
		}
		Reinforcements::Create_Paradrop(house, plane, 1, Mission::ParadropApproach, target, nullptr, kind,
			keys->UnitNumbers.Items[i]);
	}
	DroppingUnits = false;
}

bool Board_Units(TechnoClass * plane, HouseClass * house, int kind, int count)
{
	if (!DroppingUnits) {
		return false;
	}
	if (plane->WhatAmI() != AbstractType::Aircraft || kind == -1 || count == 0) {
		return true;
	}
	AircraftClass * const aircraft = static_cast<AircraftClass *>(plane);
	aircraft->HasPassengers = true;
	UnitTypeClass * const type = UnitTypeClass::Array.Items[kind];
	if (type == nullptr) {
		return true;
	}
	for (int made = 0; made < count; ++made) {
		FootClass * const passenger = static_cast<FootClass *>(type->CreateObject(house));
		if (passenger != nullptr) {
			passenger->Limbo();
			aircraft->Passengers.AddPassenger(passenger);
		}
	}
	return true;
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	char value[0x20];
	if (ini->ReadString(type->ID, "Palette", "", value, sizeof(value)) == 0) {
		return;
	}
	AnimKeys * keys = nullptr;
	for (int index = 0; index < Anims.Count; ++index) {
		if (std::strcmp(Anims.Items[index]->ID, type->ID) == 0) {
			keys = Anims.Items[index];
		}
	}
	if (keys == nullptr) {
		keys = new AnimKeys;
		std::strncpy(keys->ID, type->ID, sizeof(keys->ID) - 1);
		Anims.AddItem(keys);
	}
	std::strncpy(keys->Palette, value, sizeof(keys->Palette) - 1);
	keys->Palette[sizeof(keys->Palette) - 1] = '\0';
}

ConvertClass * Anim_Palette(AnimTypeClass const * type)
{
	if (type == nullptr || !In_Series()) {
		return nullptr;
	}
	AnimKeys const * keys = nullptr;
	for (int index = 0; index < Anims.Count && keys == nullptr; ++index) {
		if (std::strcmp(Anims.Items[index]->ID, type->ID) == 0) {
			keys = Anims.Items[index];
		}
	}
	if (keys == nullptr || keys->Palette[0] == '\0') {
		return nullptr;
	}
	char file[0x28];
	// From CE (Alpha 7) the key names the file, extension and all
	// (Anims_Palettes.htm: "Filename with *.PAL extension", "Palette=
	// MYANIM.PAL").
	std::snprintf(file, sizeof(file), Alpha7::Renamed() ? "%s" : "%s.PAL", keys->Palette);
	for (int index = 0; index < Palettes.Count; ++index) {
		if (Platform_Stricmp(Palettes.Items[index]->File, file) == 0) {
			return Palettes.Items[index]->Drawer;
		}
	}
	Palette * const made = new Palette;
	std::strncpy(made->File, file, sizeof(made->File) - 1);
	Palettes.AddItem(made);
	CCFileClass source(file);
	unsigned char * const data = static_cast<unsigned char *>(source.ReadWholeFile());
	if (data == nullptr) {
		return nullptr;
	}
	int const size = source.GetFileSize();
	made->Colors = new BytePalette;
	for (int i = 0; i < 0x100; ++i) {
		unsigned char component[3] = {0, 0, 0};
		for (int c = 0; c < 3; ++c) {
			if (i * 3 + c < size) {
				component[c] = static_cast<unsigned char>(data[i * 3 + c] << 2);
			}
		}
		ColorStruct color;
		Drawing::MakeColor(&color, component[0], component[1], component[2]);
		made->Colors->Entries[i] = color;
	}
	::operator delete(data);
	made->Drawer = new ConvertClass(*made->Colors, FileSystem::TEMPERAT_PAL, DSurface::Primary, 0x35, false);
	return made->Drawer;
}

void Read_General(CCINIClass * ini)
{
	// Beta 3 (NPatch AE): "Can be placed only in primary rules file".
	if (Beta3::Primary_Rules(ini)) {
		LoadScreenTextOff = ini->ReadBool("General", "DisableLoadScreenText", LoadScreenTextOff);
	}
}

bool Load_Screen_Text_Disabled()
{
	return In_Series() && LoadScreenTextOff;
}

bool Is_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::None) != nullptr;
}

bool Is_Money_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::Money) != nullptr;
}

bool Is_Spy_Sat_Clone(SuperWeaponTypeClass const * type)
{
	return Clone_Of(type, Clone::SpySat) != nullptr;
}

int Money(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Clone_Of(type, Clone::Money);
	return keys != nullptr ? keys->Money : 0;
}

bool Auto_Fires(SuperWeaponTypeClass const * type)
{
	SuperKeys const * const keys = Series_Keys_Of(type);
	return keys != nullptr && keys->AutoFire;
}

bool Auto_Fire(HouseClass * house, SuperClass * super)
{
	if (house == nullptr || super == nullptr || !Auto_Fires(super->Type)) {
		return false;
	}
	if (!super->IsPresent || !super->IsReady || super->IsSuspended) {
		return false;
	}
	int const index = house->Supers.FindItemIndex(super);
	if (index == -1) {
		return false;
	}
	CellStruct center;
	house->GetBaseCenter(&center);
	house->Fire_SW(index, center);
	return true;
}

void Reset()
{
	for (int index = 0; index < Supers.Count; ++index) {
		delete Supers.Items[index];
	}
	Supers.Clear();
	for (int index = 0; index < Anims.Count; ++index) {
		delete Anims.Items[index];
	}
	Anims.Clear();
	for (int index = 0; index < Palettes.Count; ++index) {
		delete Palettes.Items[index]->Drawer;
		delete Palettes.Items[index]->Colors;
		delete Palettes.Items[index];
	}
	Palettes.Clear();
	LoadScreenTextOff = false;
	Reset_Radiation();
}

} // namespace Alpha4
} // namespace Library
