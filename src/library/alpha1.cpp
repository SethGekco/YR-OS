#include "infantrytype/infantrytypeclass.h"
#include "library/alpha1.h"

#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/alpha6.h"
#include "library/alpha7.h"
#include "library/beta1.h"
#include "library/beta2.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/debuglog.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/gdlgsupp.h"
#include "ui/pcx.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 1 (alpha1.h).

namespace Library {
namespace Alpha1 {

GeneralSettings General;

namespace {

// Whether a RockPatch series is chosen: RP-1's changes live on in RP-2.
bool In_Series()
{
	return Alpha_Series() >= 1;
}

// A numbered list of animation types: the numbers as written (any order,
// any size), the types beside them.
struct NumberedAnims
{
	DynamicVectorClass<int> Numbers;
	DynamicVectorClass<AnimTypeClass *> Types;

	void Clear()
	{
		Numbers.Clear();
		Types.Clear();
	}

	// The type numbered `number`, or null.
	AnimTypeClass * Find(int number) const
	{
		for (int index = 0; index < Numbers.Count; ++index) {
			if (Numbers.Items[index] == number) {
				return Types.Items[index];
			}
		}
		return nullptr;
	}

	// Every `n=<animation>` of `section`; a section that is absent leaves
	// the list. A name no animation type has (or `<none>`) adds nothing.
	void Read(CCINIClass * ini, char const * section)
	{
		if (ini->GetSection(section) == nullptr) {
			return;
		}
		Clear();
		int const count = ini->GetKeyCount(section);
		for (int index = 0; index < count; ++index) {
			char const * const key = ini->GetKeyName(section, index);
			if (key == nullptr) {
				continue;
			}
			char name[64];
			ini->ReadString(section, key, "", name, sizeof(name));
			int const type = AnimTypeClass::FindIndexUnlessNone(name);
			if (type < 0) {
				continue;
			}
			Numbers.AddItem(std::atoi(key));
			Types.AddItem(AnimTypeClass::Array.Items[type]);
		}
	}
};

NumberedAnims NewInfDeaths;
NumberedAnims NewInfMutations;

// [SpecialColors]: the numbers as written, the colours beside them (r, g
// and b in the low three bytes).
DynamicVectorClass<int> SpecialColorNumbers;
DynamicVectorClass<int> SpecialColors;

// The weapons with a UseSpecialColor, by ID (a type freed and another
// made at its address must not inherit the number), the numbers beside
// them.
struct ColoredWeapon
{
	char ID[0x18 + 1];
	int Number;

	bool operator==(ColoredWeapon const & other) const
	{
		return Number == other.Number && std::strcmp(ID, other.ID) == 0;
	}
	bool operator!=(ColoredWeapon const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<ColoredWeapon> ColoredWeapons;

// The entry of the weapon with this ID, or null.
ColoredWeapon * Colored_Weapon(char const * id)
{
	for (int index = 0; index < ColoredWeapons.Count; ++index) {
		if (std::strcmp(ColoredWeapons.Items[index].ID, id) == 0) {
			return &ColoredWeapons.Items[index];
		}
	}
	return nullptr;
}

void Read_Special_Colors(CCINIClass * ini)
{
	char const * const section = "SpecialColors";
	if (ini->GetSection(section) == nullptr) {
		return;
	}
	SpecialColorNumbers.Clear();
	SpecialColors.Clear();
	int const count = ini->GetKeyCount(section);
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(section, index);
		if (key == nullptr) {
			continue;
		}
		ColorStruct color{0, 0, 0};
		ini->ReadColor(&color, section, key, color);
		SpecialColorNumbers.AddItem(std::atoi(key));
		SpecialColors.AddItem(color.R | (color.G << 8) | (color.B << 16));
	}
}

// The executable's colours, kept from the first [MenuColors] read until
// Reset puts them back.
int SavedMenuColors[8];
bool MenuColorsSaved = false;

void Save_Menu_Colors()
{
	if (!MenuColorsSaved) {
		std::memcpy(SavedMenuColors, GDlgSupp::ColorValues, sizeof(SavedMenuColors));
		MenuColorsSaved = true;
	}
}

void Read_Menu_Colors(CCINIClass * ini)
{
	if (ini->GetSection("MenuColors") == nullptr || Beta2::In_Series()) {
		return;
	}
	Save_Menu_Colors();
	for (int index = 0; index < 8; ++index) {
		char key[2] = {static_cast<char>('1' + index), '\0'};
		// A COLORREF (red low); from 1.08 SE (Alpha 6) an entry left out
		// is no longer the colour it was.
		int const value = Alpha6::Menu_Color_Default(GDlgSupp::ColorValues[index]);
		ColorStruct const current{static_cast<unsigned char>(value), static_cast<unsigned char>(value >> 8),
			static_cast<unsigned char>(value >> 16)};
		ColorStruct color;
		ini->ReadColor(&color, "MenuColors", key, current);
		GDlgSupp::ColorValues[index] = color.R | (color.G << 8) | (color.B << 16);
	}
}

void Restore_Menu_Colors()
{
	if (MenuColorsSaved) {
		std::memcpy(GDlgSupp::ColorValues, SavedMenuColors, sizeof(SavedMenuColors));
		MenuColorsSaved = false;
	}
}

// DEBUG.txt while -LOG writes it.
std::FILE * LogFile = nullptr;

void Write_Log(char const * text)
{
	if (LogFile != nullptr) {
		std::fputs(text, LogFile);
		std::fflush(LogFile);
	}
}

void Close_Log()
{
	if (LogFile == nullptr) {
		return;
	}
	if (Debug::LogSink == Write_Log) {
		Debug::LogSink = nullptr;
	}
	std::fclose(LogFile);
	LogFile = nullptr;
}

// Whether `arg` holds `-LOG` in any letter case.
bool Has_Log_Switch(char const * arg)
{
	char upper[256];
	std::size_t length = 0;
	for (; arg[length] != '\0' && length + 1 < sizeof(upper); ++length) {
		char const c = arg[length];
		upper[length] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
	}
	upper[length] = '\0';
	return std::strstr(upper, "-LOG") != nullptr;
}

} // namespace

void Read_General(CCINIClass * ini)
{
	// The help's value is `yes`; read as the game reads its own booleans.
	General.LoadSpecialYuriUI = ini->ReadBool("General", "LoadSpecialYuriUI", General.LoadSpecialYuriUI);
	// The spy plane's keys as the series spells them (1.05 made them
	// SpyPlane and SpyPlanesNum; the game's keys are case-sensitive).
	bool const firstSpelling = Alpha_Series() == 1;
	char plane[sizeof(General.Spyplane)];
	ini->ReadString("General", firstSpelling ? "Spyplane" : "SpyPlane", General.Spyplane, plane, sizeof(plane));
	std::memcpy(General.Spyplane, plane, sizeof(plane));
	General.SpyplanesNum = ini->ReadInteger("General", firstSpelling ? "SpyplanesNum" : "SpyPlanesNum",
		General.SpyplanesNum);
	General.NewPlayableCountries = ini->ReadInteger("General", "NewPlayableCountries", General.NewPlayableCountries);
	NewInfDeaths.Read(ini, "NewInfDeaths");
	NewInfMutations.Read(ini, "NewInfMutations");
	Read_Menu_Colors(ini);
	// Removed in 1.07 (specialcolors.htm: "does not work anymore").
	if (Alpha_Series() < 4) {
		Read_Special_Colors(ini);
	}
}

void Read_Weapon_Type(WeaponTypeClass * weapon, INIClass * ini)
{
	ColoredWeapon * const entry = Colored_Weapon(weapon->ID);
	// A later INI without the key keeps the number.
	int const number = ini->ReadInteger(weapon->ID, "UseSpecialColor", entry != nullptr ? entry->Number : 0);
	if (entry != nullptr) {
		entry->Number = number;
		return;
	}
	if (number != 0) {
		ColoredWeapon entry;
		std::memcpy(entry.ID, weapon->ID, sizeof(entry.ID));
		entry.ID[sizeof(entry.ID) - 1] = '\0';
		entry.Number = number;
		ColoredWeapons.AddItem(entry);
	}
}

// The paradrop clones, by ID.
DynamicVectorClass<ParaDropClone *> ParaDropClones;

int Para_Drop_Clone_Index(char const * id)
{
	for (int index = 0; index < ParaDropClones.Count; ++index) {
		if (std::strcmp(ParaDropClones.Items[index]->ID, id) == 0) {
			return index;
		}
	}
	return -1;
}

void Copy_Name(char (&to)[0x18 + 1], char const * from)
{
	std::strncpy(to, from, sizeof(to) - 1);
	to[sizeof(to) - 1] = '\0';
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass * type, INIClass * ini)
{
	char const * const section = type->ID;
	char value[0x80];
	int index = Para_Drop_Clone_Index(section);
	if (ini->ReadString(section, "Type", "", value, sizeof(value)) != 0) {
		bool const clone = Platform_Stricmp(value, "NewParaDrop") == 0;
		if (clone && index == -1) {
			ParaDropClone * const made = new ParaDropClone;
			Copy_Name(made->ID, section);
			Copy_Name(made->Plane, "PDPLANE");
			ParaDropClones.AddItem(made);
			index = ParaDropClones.Count - 1;
		} else if (!clone && index != -1) {
			delete ParaDropClones.Items[index];
			ParaDropClones.RemoveItem(index);
			index = -1;
		}
	}
	if (index == -1) {
		return;
	}
	ParaDropClone & clone = *ParaDropClones.Items[index];
	if (ini->ReadString(section, Alpha7::Key("ParaDropInf", "DropInf"), "", value, sizeof(value)) != 0) {
		// As the executable's lists: a name that makes no type is passed
		// over, an empty piece ends the list.
		clone.Infantry.Clear();
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			if (InfantryTypeClass * const infantry = InfantryTypeClass::FindOrAllocate(token)) {
				clone.Infantry.AddItem(infantry);
			}
		}
	}
	if (ini->ReadString(section, Alpha7::Key("ParaDropNum", "DropInfNum"), "", value, sizeof(value)) != 0) {
		clone.Numbers.Clear();
		for (char * token = std::strtok(value, ","); token != nullptr && *token != '\0'; token = std::strtok(nullptr, ",")) {
			clone.Numbers.AddItem(std::atoi(token));
		}
	}
	if (ini->ReadString(section, "ParaDropPlane", "", value, sizeof(value)) != 0) {
		Copy_Name(clone.Plane, value);
	}
}

ParaDropClone const * Para_Drop_Clone(SuperWeaponTypeClass const * type)
{
	if (!In_Series()) {
		return nullptr;
	}
	int const index = Para_Drop_Clone_Index(type->ID);
	return index == -1 ? nullptr : ParaDropClones.Items[index];
}

bool Special_Color(WeaponTypeClass const * weapon, ColorStruct * color)
{
	if (!In_Series() || Alpha_Series() >= 4) { // removed in 1.07
		return false;
	}
	ColoredWeapon const * const entry = Colored_Weapon(weapon->ID);
	int const number = entry != nullptr ? entry->Number : 0;
	if (number == 0) {
		return false;
	}
	for (int index = 0; index < SpecialColorNumbers.Count; ++index) {
		if (SpecialColorNumbers.Items[index] == number) {
			int const value = SpecialColors.Items[index];
			color->R = static_cast<unsigned char>(value);
			color->G = static_cast<unsigned char>(value >> 8);
			color->B = static_cast<unsigned char>(value >> 16);
			return true;
		}
	}
	return false;
}

void Start_Up(int argc, char const * const * argv)
{
	if (!In_Series() || LogFile != nullptr || Debug::LogSink != nullptr) {
		return;
	}
	for (int index = 1; index < argc; ++index) {
		if (argv[index] != nullptr && Has_Log_Switch(argv[index])) {
			LogFile = std::fopen("DEBUG.txt", "w");
			if (LogFile != nullptr) {
				Debug::LogSink = Write_Log;
			}
			return;
		}
	}
}

bool More_Countries()
{
	return In_Series();
}

int Last_Random_Country()
{
	if (!In_Series()) {
		return 9;
	}
	int const last = 9 + General.NewPlayableCountries;
	return last < 0 ? 0 : last;
}

BSurface * Country_Flag(int country)
{
	char name[32];
	std::snprintf(name, sizeof(name), "c%d_flag.pcx", country);
	BSurface * surface = PCX::Instance.GetSurface(name, nullptr);
	if (surface == nullptr && PCX::Instance.ForceLoadFile(name, 2, 0)) {
		surface = PCX::Instance.GetSurface(name, nullptr);
	}
	return surface;
}

int Random_Map_Theaters()
{
	return In_Series() ? 4 : 2;
}

ColorScheme * Third_Load_Scheme(int side)
{
	if (!In_Series() || side != 2) {
		return nullptr;
	}
	return ColorScheme::Find("ThirdLoad", 1);
}

bool Logging()
{
	return LogFile != nullptr;
}

AnimTypeClass * New_Infantry_Death(int infDeath)
{
	// Withdrawn in 1.08 (Alpha 5) for InfDeathAnim=.
	if (!In_Series() || Alpha_Series() >= 5 || infDeath < 100) {
		return nullptr;
	}
	return NewInfDeaths.Find(infDeath - 100);
}

AnimTypeClass * New_Infantry_Mutation(int infDeath)
{
	// Withdrawn in 1.08 (Alpha 5) for InfDeathAnim=.
	if (!In_Series() || Alpha_Series() >= 5 || infDeath < 11 || infDeath > 99) {
		return nullptr;
	}
	return NewInfMutations.Find(infDeath - 10);
}

bool Unlimited_Palettes()
{
	return In_Series();
}

void Put_Menu_Color(int index, int value)
{
	if (index < 0 || index >= 8) {
		return;
	}
	Save_Menu_Colors();
	GDlgSupp::ColorValues[index] = value;
}

bool Special_Yuri_UI()
{
	if (Beta1::In_Series()) {
		// NPatch 1.00: [UISettings] UseSpecialThirdUI in its place.
		return Beta1::Use_Special_Third_UI();
	}
	return In_Series() && General.LoadSpecialYuriUI;
}

void Reset()
{
	General = GeneralSettings();
	NewInfDeaths.Clear();
	NewInfMutations.Clear();
	Close_Log();
	Restore_Menu_Colors();
	SpecialColorNumbers.Clear();
	SpecialColors.Clear();
	ColoredWeapons.Clear();
	for (int index = 0; index < ParaDropClones.Count; ++index) {
		delete ParaDropClones.Items[index];
	}
	ParaDropClones.Clear();
}

} // namespace Alpha1
} // namespace Library
