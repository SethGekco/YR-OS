#include "library/alpha2.h"

#include "abstract/abstractclass.h"
#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha1.h"
#include "library/alpha2cursor.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdlib>
#include <cstring>

// Not game functions: library Alpha 2 (alpha2.h).

namespace Library {
namespace Alpha2 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 2;
}

// A type's own keys, kept by its kind and ID (a type freed and another
// made at its address must not inherit them).
struct TypeKeys
{
	int Kind;
	char ID[0x18 + 1];
	bool IsCow;
	bool IsDesolator;
	bool IsIFV;
	int VoiceIFVRepair;

	bool operator==(TypeKeys const & other) const
	{
		return Kind == other.Kind && std::strcmp(ID, other.ID) == 0 && IsCow == other.IsCow
			&& IsDesolator == other.IsDesolator && IsIFV == other.IsIFV && VoiceIFVRepair == other.VoiceIFVRepair;
	}
	bool operator!=(TypeKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<TypeKeys> Keys;

TypeKeys * Keys_Of(ObjectTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	int const kind = static_cast<int>(type->WhatAmI());
	for (int index = 0; index < Keys.Count; ++index) {
		TypeKeys & keys = Keys.Items[index];
		if (keys.Kind == kind && std::strcmp(keys.ID, type->ID) == 0) {
			return &keys;
		}
	}
	return nullptr;
}

// The type's entry, made with the defaults when it has none.
TypeKeys & Keys_For(ObjectTypeClass const * type)
{
	if (TypeKeys * const found = Keys_Of(type)) {
		return *found;
	}
	TypeKeys made{};
	made.Kind = static_cast<int>(type->WhatAmI());
	std::memcpy(made.ID, type->ID, sizeof(made.ID));
	made.ID[sizeof(made.ID) - 1] = '\0';
	made.VoiceIFVRepair = -1;
	Keys.AddItem(made);
	return Keys.Items[Keys.Count - 1];
}

// A superweapon's own keys, kept by its ID.
struct SuperKeys
{
	char ID[0x18 + 1];
	char EvaReady[0x40];
	char EvaActivated[0x40];
	char EvaDetected[0x40];

	bool operator==(SuperKeys const & other) const
	{
		return std::strcmp(ID, other.ID) == 0;
	}
	bool operator!=(SuperKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<SuperKeys> Supers;

SuperKeys * Super_Keys_Of(SuperWeaponTypeClass const * type)
{
	if (type == nullptr) {
		return nullptr;
	}
	for (int index = 0; index < Supers.Count; ++index) {
		if (std::strcmp(Supers.Items[index].ID, type->ID) == 0) {
			return &Supers.Items[index];
		}
	}
	return nullptr;
}

// Whether a superweapon is a clone of the series' kinds.
bool Is_Clone(SuperWeaponTypeClass const * type)
{
	return Alpha1::Para_Drop_Clone(type) != nullptr;
}

// Whether a superweapon is a Dominator clone (none yet: NewDominator).
bool Is_Dominator_Clone(SuperWeaponTypeClass const * type)
{
	(void)type;
	return false;
}

char const * Line(char const * own, char const * line)
{
	return own[0] != '\0' ? own : line;
}

// [MousePointers], in order.
struct Pointer
{
	char Name[0x20];
	DisplayClass::MouseCursor Cursor;

	bool operator==(Pointer const & other) const
	{
		return std::strcmp(Name, other.Name) == 0;
	}
	bool operator!=(Pointer const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<Pointer> Pointers;

int const FirstCustomAction = 73;
int const FirstCustomCursor = 86;

// The paradrop's cursor (47) as the series has it: animated.
DisplayClass::MouseCursor const AnimatedParaDrop = {259, 10, 4, 516, -1, 0x3039, 0x3039};

// The entries that are actions: the first only in this series.
int Usable_Pointers()
{
	if (!In_Series()) {
		return 0;
	}
	return Library::Alpha_Series() == 2 && Pointers.Count > 1 ? 1 : Pointers.Count;
}

} // namespace

void Read_General(CCINIClass * ini)
{
	char const * const section = "MousePointers";
	if (ini->GetSection(section) == nullptr) {
		return;
	}
	Pointers.Clear();
	int const count = ini->GetKeyCount(section);
	for (int index = 0; index < count; ++index) {
		char const * const key = ini->GetKeyName(section, index);
		char value[0x80];
		if (key == nullptr || ini->ReadString(section, key, "", value, sizeof(value)) == 0) {
			continue;
		}
		// StartFrame first; the frame count, interval and minimap form
		// that follow are not used in this series.
		char * const first = std::strtok(value, ",");
		Pointer pointer{};
		std::strncpy(pointer.Name, key, sizeof(pointer.Name) - 1);
		// Centred, as the executable's superweapon cursors.
		pointer.Cursor = DisplayClass::MouseCursor{first != nullptr ? std::atoi(first) : 0, 1, 0, -1, -1, 0x3039, 0x3039};
		Pointers.AddItem(pointer);
	}
}

bool Has_Custom_Actions()
{
	return Usable_Pointers() > 0;
}

int Read_SW_Action(CCINIClass * ini, char const * section, char const * key, int defaultValue,
	char const * const * names, int count)
{
	char const * fallback = Custom_Action_Name(defaultValue);
	if (fallback == nullptr) {
		fallback = defaultValue >= 0 && defaultValue < count ? names[defaultValue] : names[0];
	}
	char value[0x20];
	ini->ReadString(section, key, fallback, value, sizeof(value));
	for (int index = 0; index < count; ++index) {
		if (Platform_Stricmp(value, names[index]) == 0) {
			return index;
		}
	}
	int const custom = Custom_Action(value);
	return custom != -1 ? custom : 0;
}

int Custom_Action(char const * name)
{
	if (name == nullptr) {
		return -1;
	}
	int const usable = Usable_Pointers();
	for (int index = 0; index < usable; ++index) {
		if (Platform_Stricmp(Pointers.Items[index].Name, name) == 0) {
			return FirstCustomAction + index;
		}
	}
	return -1;
}

char const * Custom_Action_Name(int action)
{
	int const index = action - FirstCustomAction;
	if (index < 0 || index >= Usable_Pointers()) {
		return nullptr;
	}
	return Pointers.Items[index].Name;
}

int Custom_Cursor(int action)
{
	int const index = action - FirstCustomAction;
	if (index < 0 || index >= Usable_Pointers()) {
		return -1;
	}
	return FirstCustomCursor + index;
}

DisplayClass::MouseCursor const * Cursor_Data(int cursor)
{
	if (!In_Series()) {
		return nullptr;
	}
	if (cursor == 47) {
		return &AnimatedParaDrop;
	}
	int const index = cursor - FirstCustomCursor;
	if (index < 0 || index >= Usable_Pointers()) {
		return nullptr;
	}
	return &Pointers.Items[index].Cursor;
}

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	SuperKeys * found = Super_Keys_Of(type);
	char ready[0x40];
	char activated[0x40];
	char detected[0x40];
	ini->ReadString(type->ID, "EvaReady", found != nullptr ? found->EvaReady : "", ready, sizeof(ready));
	ini->ReadString(type->ID, "EvaActivated", found != nullptr ? found->EvaActivated : "", activated, sizeof(activated));
	ini->ReadString(type->ID, "EvaDetected", found != nullptr ? found->EvaDetected : "", detected, sizeof(detected));
	if (found == nullptr) {
		if (ready[0] == '\0' && activated[0] == '\0' && detected[0] == '\0') {
			return;
		}
		SuperKeys made{};
		std::memcpy(made.ID, type->ID, sizeof(made.ID));
		made.ID[sizeof(made.ID) - 1] = '\0';
		Supers.AddItem(made);
		found = &Supers.Items[Supers.Count - 1];
	}
	std::memcpy(found->EvaReady, ready, sizeof(ready));
	std::memcpy(found->EvaActivated, activated, sizeof(activated));
	std::memcpy(found->EvaDetected, detected, sizeof(detected));
}

char const * Eva_Ready(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = In_Series() && Is_Clone(type) ? Super_Keys_Of(type) : nullptr;
	return keys != nullptr ? Line(keys->EvaReady, line) : line;
}

char const * Eva_Activated(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = In_Series() && Is_Dominator_Clone(type) ? Super_Keys_Of(type) : nullptr;
	return keys != nullptr ? Line(keys->EvaActivated, line) : line;
}

char const * Eva_Detected(SuperWeaponTypeClass const * type, char const * line)
{
	SuperKeys const * const keys = In_Series() && Is_Clone(type) ? Super_Keys_Of(type) : nullptr;
	return keys != nullptr ? Line(keys->EvaDetected, line) : line;
}

void Read_Infantry_Type(ObjectTypeClass const * type, INIClass * ini)
{
	TypeKeys * const found = Keys_Of(type);
	bool const cow = ini->ReadBool(type->ID, "IsCow", found != nullptr && found->IsCow);
	bool const desolator = ini->ReadBool(type->ID, "IsDesolator", found != nullptr && found->IsDesolator);
	if (found == nullptr && !cow && !desolator) {
		return;
	}
	TypeKeys & keys = Keys_For(type);
	keys.IsCow = cow;
	keys.IsDesolator = desolator;
}

void Read_Unit_Type(ObjectTypeClass const * type, INIClass * ini)
{
	TypeKeys * const found = Keys_Of(type);
	bool const ifv = ini->ReadBool(type->ID, "IsIFV", found != nullptr && found->IsIFV);
	int voice = found != nullptr ? found->VoiceIFVRepair : -1;
	// As the rules read their voices: a name no sound has keeps the value.
	char name[0x80];
	if (ini->ReadString(type->ID, "VoiceIFVRepair", "", name, sizeof(name)) != 0) {
		int const index = VocClass::FindIndex(name);
		if (index != -1) {
			voice = index;
		}
	}
	if (found == nullptr && !ifv && voice == -1) {
		return;
	}
	TypeKeys & keys = Keys_For(type);
	keys.IsIFV = ifv;
	keys.VoiceIFVRepair = voice;
}

bool Is_Cow(ObjectTypeClass const * type)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->IsCow;
}

bool Is_Desolator(ObjectTypeClass const * type)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->IsDesolator;
}

bool Is_IFV(ObjectTypeClass const * type)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->IsIFV;
}

int IFV_Repair_Voice(ObjectTypeClass const * type, int rules)
{
	TypeKeys const * const keys = In_Series() ? Keys_Of(type) : nullptr;
	return keys != nullptr && keys->VoiceIFVRepair != -1 ? keys->VoiceIFVRepair : rules;
}

void Reset()
{
	Keys.Clear();
	Supers.Clear();
	Pointers.Clear();
}

} // namespace Alpha2
} // namespace Library
