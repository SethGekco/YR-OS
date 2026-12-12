#include "library/alpha1.h"

#include "animtype/animtypeclass.h"
#include "convert/colorscheme.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "runtime/debuglog.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "ui/gdlgsupp.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 1 (alpha1.h).

namespace Library {
namespace Alpha1 {

GeneralSettings General;

namespace {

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

// The executable's colours, kept from the first [MenuColors] read until
// Reset puts them back.
int SavedMenuColors[8];
bool MenuColorsSaved = false;

void Read_Menu_Colors(CCINIClass * ini)
{
	if (ini->GetSection("MenuColors") == nullptr) {
		return;
	}
	if (!MenuColorsSaved) {
		std::memcpy(SavedMenuColors, GDlgSupp::ColorValues, sizeof(SavedMenuColors));
		MenuColorsSaved = true;
	}
	for (int index = 0; index < 8; ++index) {
		char key[2] = {static_cast<char>('1' + index), '\0'};
		int const value = GDlgSupp::ColorValues[index]; // a COLORREF: red low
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
	char plane[sizeof(General.Spyplane)];
	ini->ReadString("General", "Spyplane", General.Spyplane, plane, sizeof(plane));
	std::memcpy(General.Spyplane, plane, sizeof(plane));
	General.SpyplanesNum = ini->ReadInteger("General", "SpyplanesNum", General.SpyplanesNum);
	NewInfDeaths.Read(ini, "NewInfDeaths");
	NewInfMutations.Read(ini, "NewInfMutations");
	Read_Menu_Colors(ini);
}

void Start_Up(int argc, char const * const * argv)
{
	if (!Active(Id::Alpha1) || LogFile != nullptr || Debug::LogSink != nullptr) {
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

ColorScheme * Third_Load_Scheme(int side)
{
	if (!Active(Id::Alpha1) || side != 2) {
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
	if (!Active(Id::Alpha1) || infDeath < 100) {
		return nullptr;
	}
	return NewInfDeaths.Find(infDeath - 100);
}

AnimTypeClass * New_Infantry_Mutation(int infDeath)
{
	if (!Active(Id::Alpha1) || infDeath < 11 || infDeath > 99) {
		return nullptr;
	}
	return NewInfMutations.Find(infDeath - 10);
}

bool Special_Yuri_UI()
{
	return Active(Id::Alpha1) && General.LoadSpecialYuriUI;
}

void Reset()
{
	General = GeneralSettings();
	NewInfDeaths.Clear();
	NewInfMutations.Clear();
	Close_Log();
	Restore_Menu_Colors();
}

} // namespace Alpha1
} // namespace Library
