#include "library/alpha2.h"

#include "abstract/abstractclass.h"
#include "audio/vocclass.h"
#include "ini/iniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "runtime/vectorclass.h"
#include "unittype/unittypeclass.h"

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

} // namespace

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
}

} // namespace Alpha2
} // namespace Library
