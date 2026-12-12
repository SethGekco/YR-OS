#include "library/alpha7.h"

#include "ini/iniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "super/superweapontypeclass.h"

#include <cstring>

// Not game functions: library Alpha 7's superweapons
// (Using_the_new_IonCannon_SW.htm, Adding_a_new_Nuke.htm; alpha7.h).

namespace Library {
namespace Alpha7 {

namespace {

// The superweapons with Type=IonCannon, by ID.
struct IonKeys
{
	char ID[0x20];

	bool operator==(IonKeys const & other) const
	{
		return std::strcmp(ID, other.ID) == 0;
	}
	bool operator!=(IonKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<IonKeys> Ions;

// A nuke clone's NukeDamage=, by ID.
struct NukeKeys
{
	char ID[0x20];
	int Damage;

	bool operator==(NukeKeys const & other) const
	{
		return std::strcmp(ID, other.ID) == 0;
	}
	bool operator!=(NukeKeys const & other) const
	{
		return !(*this == other);
	}
};
DynamicVectorClass<NukeKeys> Nukes;

// The rules' AtomDamage while a clone's is in.
int SavedAtomDamage = 0;
bool AtomSwapped = false;

NukeKeys const * Nuke_Keys_Of(char const * id)
{
	for (int index = 0; index < Nukes.Count; ++index) {
		if (std::strcmp(Nukes.Items[index].ID, id) == 0) {
			return &Nukes.Items[index];
		}
	}
	return nullptr;
}

int Ion_Index(char const * id)
{
	for (int index = 0; index < Ions.Count; ++index) {
		if (std::strcmp(Ions.Items[index].ID, id) == 0) {
			return index;
		}
	}
	return -1;
}

} // namespace

void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini)
{
	char value[0x20];
	if (type == nullptr) {
		return;
	}
	if (ini->ReadString(type->ID, "NukeDamage", "", value, sizeof(value)) != 0) {
		int const damage = ini->ReadInteger(type->ID, "NukeDamage", 0);
		bool found = false;
		for (int index = 0; index < Nukes.Count; ++index) {
			if (std::strcmp(Nukes.Items[index].ID, type->ID) == 0) {
				Nukes.Items[index].Damage = damage;
				found = true;
			}
		}
		if (!found) {
			NukeKeys keys;
			std::memset(&keys, 0, sizeof(keys));
			std::strncpy(keys.ID, type->ID, sizeof(keys.ID) - 1);
			keys.Damage = damage;
			Nukes.AddItem(keys);
		}
	}
	if (ini->ReadString(type->ID, "Type", "", value, sizeof(value)) == 0) {
		return;
	}
	int const index = Ion_Index(type->ID);
	if (Platform_Stricmp(value, "IonCannon") == 0) {
		if (index == -1) {
			IonKeys keys;
			std::memset(&keys, 0, sizeof(keys));
			std::strncpy(keys.ID, type->ID, sizeof(keys.ID) - 1);
			Ions.AddItem(keys);
		}
	} else if (index != -1) {
		// A later read with another Type: no longer one.
		Ions.RemoveItem(index);
	}
}

bool Is_Ion_Cannon(SuperWeaponTypeClass const * type)
{
	return type != nullptr && Renamed() && Ion_Index(type->ID) != -1;
}

void Swap_Atom_Damage(BulletClass const * bullet, bool in)
{
	RulesClass * const rules = RulesClass::Instance;
	if (!in) {
		if (AtomSwapped && rules != nullptr) {
			rules->AtomDamage = SavedAtomDamage;
		}
		AtomSwapped = false;
		return;
	}
	if (AtomSwapped || rules == nullptr || !Renamed()) {
		return;
	}
	int const super = Alpha2::Nuke_Payload_Of(bullet);
	if (super < 0 || super >= SuperWeaponTypeClass::ArrayCount || !Alpha2::Is_Nuke_Clone_At(super)) {
		return;
	}
	NukeKeys const * const keys = Nuke_Keys_Of(SuperWeaponTypeClass::ArrayItems[super]->ID);
	if (keys == nullptr) {
		return;
	}
	SavedAtomDamage = rules->AtomDamage;
	rules->AtomDamage = keys->Damage;
	AtomSwapped = true;
}

void Reset_Supers()
{
	Ions.Clear();
	Nukes.Clear();
}

} // namespace Alpha7
} // namespace Library
