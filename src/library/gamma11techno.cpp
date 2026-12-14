// Library Gamma 11 (Ares 2.0): techno type keys (new/selfheal,
// new/customizableinsignia, new/passengers, new/reverseengineerlogic):
// SelfHealing.CombatDelay=, InsigniaFrame.Rookie=, .Veteran=, .Elite=,
// Passengers.BySize=, ReversedAs= (gamma11.h).

#include "library/gamma11.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma11 {

namespace {

struct TechnoKeys
{
	int CombatDelay = 0;          // SelfHealing.CombatDelay= (frames)
	int Insignia[3] = {-1, -1, -1}; // InsigniaFrame.Rookie=, .Veteran=, .Elite=
	bool BySize = true;           // Passengers.BySize=
	bool HasReversed = false;
	std::string Reversed;         // ReversedAs= (empty: none, its own)
	TechnoTypeClass * ReversedType = nullptr;
	bool Looked = false;
};

std::unordered_map<TechnoTypeClass const *, TechnoKeys> Technos;
// When each techno last took damage.
std::unordered_map<TechnoClass const *, int> Hurt;

TechnoKeys * Keys_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Technos.empty()) {
		return nullptr;
	}
	auto const found = Technos.find(type);
	return found != Technos.end() ? &found->second : nullptr;
}

std::string Upper(char const * text)
{
	std::string upper(text);
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return upper;
}

TechnoTypeClass * Named_Type(char const * name)
{
	int index = UnitTypeClass::FindIndex(name);
	if (index >= 0) {
		return UnitTypeClass::Array.Items[index];
	}
	index = InfantryTypeClass::FindIndex(name);
	if (index >= 0) {
		return InfantryTypeClass::Array.Items[index];
	}
	index = AircraftTypeClass::FindIndex(name);
	if (index >= 0) {
		return AircraftTypeClass::Array.Items[index];
	}
	index = BuildingTypeClass::FindIndex(name);
	return index >= 0 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

} // namespace

void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"SelfHealing.CombatDelay", "InsigniaFrame.Rookie", "InsigniaFrame.Veteran",
		"InsigniaFrame.Elite", "Passengers.BySize", "ReversedAs"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	TechnoKeys & keys = Technos[type];
	keys.CombatDelay = ini->ReadInteger(section, "SelfHealing.CombatDelay", keys.CombatDelay);
	keys.Insignia[0] = ini->ReadInteger(section, "InsigniaFrame.Rookie", keys.Insignia[0]);
	keys.Insignia[1] = ini->ReadInteger(section, "InsigniaFrame.Veteran", keys.Insignia[1]);
	keys.Insignia[2] = ini->ReadInteger(section, "InsigniaFrame.Elite", keys.Insignia[2]);
	if (type->WhatAmI() == AbstractType::UnitType) {
		keys.BySize = ini->ReadBool(section, "Passengers.BySize", keys.BySize);
	}
	AbstractType const kind = type->WhatAmI();
	if ((kind == AbstractType::InfantryType || kind == AbstractType::UnitType) && ini->Exists(section, "ReversedAs")) {
		char value[0x40];
		ini->ReadString(section, "ReversedAs", "", value, sizeof(value));
		std::string const word = Upper(value);
		keys.HasReversed = true;
		keys.Reversed = word == "NONE" || word == "<NONE>" ? std::string() : std::string(value);
		keys.ReversedType = nullptr;
		keys.Looked = false;
	}
}

void Damaged(TechnoClass const * techno, int damage, bool affected)
{
	if (!In_Series() || techno == nullptr || damage <= 0 || !affected) {
		return;
	}
	TechnoKeys const * const keys = Keys_Of(techno->GetTechnoType());
	if (keys != nullptr && keys->CombatDelay > 0) {
		Hurt[techno] = Unsorted::CurrentFrame;
	}
}

bool Heal_Paused(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Hurt.empty()) {
		return false;
	}
	auto const found = Hurt.find(techno);
	if (found == Hurt.end()) {
		return false;
	}
	TechnoKeys const * const keys = Keys_Of(techno->GetTechnoType());
	int const delay = keys != nullptr ? keys->CombatDelay : 0;
	int const since = Unsorted::CurrentFrame - found->second;
	return since >= 0 && since < delay;
}

void Forget_Techno(TechnoClass const * techno)
{
	if (!Hurt.empty()) {
		Hurt.erase(techno);
	}
}

int Insignia_Frame(TechnoTypeClass const * type, int level)
{
	TechnoKeys const * const keys = Keys_Of(type);
	return keys != nullptr && level >= 0 && level <= 2 ? keys->Insignia[level] : -1;
}

int Passenger_Load(TechnoTypeClass const * type, int count, int size)
{
	TechnoKeys const * const keys = Keys_Of(type);
	return keys != nullptr && !keys->BySize ? count : size;
}

double Passenger_Size(TechnoTypeClass const * type, double size)
{
	TechnoKeys const * const keys = Keys_Of(type);
	return keys != nullptr && !keys->BySize ? 1.0 : size;
}

TechnoTypeClass * Reversed_As(TechnoTypeClass * type)
{
	TechnoKeys * const keys = Keys_Of(type);
	if (keys == nullptr || !keys->HasReversed || keys->Reversed.empty()) {
		return type;
	}
	if (!keys->Looked) {
		keys->ReversedType = Named_Type(keys->Reversed.c_str());
		keys->Looked = true;
	}
	return keys->ReversedType != nullptr ? keys->ReversedType : type;
}

void Techno_Cleared()
{
	Hurt.clear();
}

void Reset_Technos()
{
	Technos.clear();
	Hurt.clear();
}

} // namespace Gamma11
} // namespace Library
