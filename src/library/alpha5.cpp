#include "library/alpha5.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

// Not game functions: library Alpha 5 (alpha5.h).

namespace Library {
namespace Alpha5 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 5;
}

// A warhead's keys, by its ID.
struct WarheadKeys
{
	char ID[0x18 + 1] = "";
	AnimTypeClass * InfDeathAnim = nullptr;
};

DynamicVectorClass<WarheadKeys *> Warheads;

// A techno type's keys, by its ID.
struct TechnoKeys
{
	char ID[0x18 + 1] = "";
	bool DontSayUnitLost = false;
};

DynamicVectorClass<TechnoKeys *> Technos;

// [General] ScreenshotFileName=, empty when not given (room for a form
// longer than gamemd's 127-character name, which then names nothing).
char ScreenshotForm[0x200] = "";

template <class Keys>
Keys * Keys_Of(DynamicVectorClass<Keys *> const & list, char const * id)
{
	for (int index = 0; index < list.Count; ++index) {
		if (std::strcmp(list.Items[index]->ID, id) == 0) {
			return list.Items[index];
		}
	}
	return nullptr;
}

template <class Keys>
Keys * Made(DynamicVectorClass<Keys *> & list, char const * id)
{
	Keys * keys = Keys_Of(list, id);
	if (keys == nullptr) {
		keys = new Keys;
		std::strncpy(keys->ID, id, sizeof(keys->ID) - 1);
		list.AddItem(keys);
	}
	return keys;
}

template <class Keys>
void Forget(DynamicVectorClass<Keys *> & list)
{
	for (int index = 0; index < list.Count; ++index) {
		delete list.Items[index];
	}
	list.Clear();
}

// Whether a screenshot form has exactly one number: %d with flags and a
// width at most, %% for a percent sign, nothing else after a %.
bool Usable_Form(char const * form)
{
	int numbers = 0;
	for (char const * at = form; *at != '\0'; ++at) {
		if (*at != '%') {
			continue;
		}
		++at;
		if (*at == '%') {
			continue;
		}
		while (*at == '-' || *at == '+' || *at == ' ' || *at == '#' || *at == '0') {
			++at;
		}
		while (*at >= '0' && *at <= '9') {
			++at;
		}
		if (*at != 'd') {
			return false;
		}
		++numbers;
	}
	return numbers == 1;
}

} // namespace

bool Renamed()
{
	return In_Series();
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	char value[0x80];
	if (ini->ReadString(warhead->ID, "InfDeathAnim", "", value, sizeof(value)) != 0) {
		Made(Warheads, warhead->ID)->InfDeathAnim = AnimTypeClass::FindOrAllocate(value);
	}
}

AnimTypeClass * Inf_Death_Anim(WarheadTypeClass const * warhead, int death)
{
	if (warhead == nullptr || !In_Series() || death != warhead->InfDeath) {
		return nullptr;
	}
	WarheadKeys const * const keys = Keys_Of(Warheads, warhead->ID);
	return keys != nullptr ? keys->InfDeathAnim : nullptr;
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	char value[0x20];
	if (ini->ReadString(type->ID, "DontSayUnitLost", "", value, sizeof(value)) != 0) {
		TechnoKeys * const keys = Made(Technos, type->ID);
		keys->DontSayUnitLost = ini->ReadBool(type->ID, "DontSayUnitLost", keys->DontSayUnitLost);
	}
}

bool Dont_Say_Unit_Lost(TechnoTypeClass const * type)
{
	if (type == nullptr || !In_Series()) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(Technos, type->ID);
	return keys != nullptr && keys->DontSayUnitLost;
}

void Read_General(CCINIClass * ini)
{
	char value[sizeof(ScreenshotForm)];
	if (ini->ReadString("General", "ScreenshotFileName", "", value, sizeof(value)) != 0) {
		std::strcpy(ScreenshotForm, value);
	}
}

bool Screenshot_Name(char * name, int size, int number)
{
	if (!In_Series() || ScreenshotForm[0] == '\0' || !Usable_Form(ScreenshotForm)) {
		return false;
	}
	int const written = std::snprintf(name, static_cast<std::size_t>(size), ScreenshotForm, number);
	return written > 0 && written < size;
}

void Reset()
{
	Forget(Warheads);
	Forget(Technos);
	ScreenshotForm[0] = '\0';
}

} // namespace Alpha5
} // namespace Library
