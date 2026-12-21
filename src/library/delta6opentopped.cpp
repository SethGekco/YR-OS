// Library Delta 6 (Phobos 0.5): open-topped transports' new keys;
// delta6.h.
//
// [General] OpenTopped.AllowFiringIfAttackedByLocomotor= (yes) and the
// transport's own (over it): with no, passengers of a vehicle a locomotor
// warhead holds (a magnetron's, FootClass::IsAttackedByLocomotor) cannot
// fire out (TechnoClass::GetFireError, ILLEGAL); gamemd lets them.
//
// [CombatDamage] OpenTransport.RangeBonus= (0), OpenTransport.DamageMultiplier=
// (1.0) and the passenger's own (over them): the passenger's bonus and
// multiplier while it rides an open-topped transport, beside the
// transport's OpenTopped.RangeBonus= and .DamageMultiplier= (Delta 3's
// Open_Range_Bonus adds the cells, Open_Damage_Multiplier multiplies the two,
// so TechnoClass::InRange and TechnoClass::Fire take both; the passive scan
// for targets takes neither, as for the transport's).
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <climits>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	int AllowLocomotor = -1;   // OpenTopped.AllowFiringIfAttackedByLocomotor= (-1: [General]'s)
	int RangeBonus = INT_MIN;  // OpenTransport.RangeBonus= (INT_MIN: [CombatDamage]'s)
	bool HasMultiplier = false;
	double Multiplier = 1.0;   // OpenTransport.DamageMultiplier=
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
bool allowLocomotorGeneral = true; // [General] OpenTopped.AllowFiringIfAttackedByLocomotor=
int rangeGeneral = 0;              // [CombatDamage] OpenTransport.RangeBonus=
double multiplierGeneral = 1.0;    // [CombatDamage] OpenTransport.DamageMultiplier=

Keys const * Keys_Of(TechnoTypeClass const * type)
{
	if (type == nullptr || types.empty()) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

} // namespace

void Read_Open_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	allowLocomotorGeneral = ini->ReadBool("General", "OpenTopped.AllowFiringIfAttackedByLocomotor", allowLocomotorGeneral);
	rangeGeneral = ini->ReadInteger("CombatDamage", "OpenTransport.RangeBonus", rangeGeneral);
	multiplierGeneral = ini->ReadDouble("CombatDamage", "OpenTransport.DamageMultiplier", multiplierGeneral);
}

void Read_Open_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool const locomotor = ini->Exists(section, "OpenTopped.AllowFiringIfAttackedByLocomotor");
	bool const range = ini->Exists(section, "OpenTransport.RangeBonus");
	bool const multiplier = ini->Exists(section, "OpenTransport.DamageMultiplier");
	if (!locomotor && !range && !multiplier) {
		return;
	}
	Keys & keys = types[type];
	if (locomotor) {
		keys.AllowLocomotor = ini->ReadBool(section, "OpenTopped.AllowFiringIfAttackedByLocomotor",
			keys.AllowLocomotor >= 0 ? keys.AllowLocomotor == 1 : allowLocomotorGeneral) ? 1 : 0;
	}
	if (range) {
		keys.RangeBonus = ini->ReadInteger(section, "OpenTransport.RangeBonus",
			keys.RangeBonus != INT_MIN ? keys.RangeBonus : rangeGeneral);
	}
	if (multiplier) {
		keys.Multiplier = ini->ReadDouble(section, "OpenTransport.DamageMultiplier",
			keys.HasMultiplier ? keys.Multiplier : multiplierGeneral);
		keys.HasMultiplier = true;
	}
}

bool Locomotor_Holds_Fire(TechnoClass const * passenger)
{
	if (!In_Series() || passenger == nullptr || !passenger->InOpenToppedTransport) {
		return false;
	}
	TechnoClass const * const transport = passenger->Transporter;
	if (transport == nullptr) {
		return false;
	}
	AbstractType const kind = transport->WhatAmI();
	if ((kind != AbstractType::Unit && kind != AbstractType::Infantry && kind != AbstractType::Aircraft)
		|| !static_cast<FootClass const *>(transport)->IsAttackedByLocomotor) {
		return false;
	}
	Keys const * const keys = Keys_Of(transport->GetTechnoType());
	bool const allow = keys != nullptr && keys->AllowLocomotor >= 0 ? keys->AllowLocomotor == 1 : allowLocomotorGeneral;
	return !allow;
}

int Passenger_Range_Bonus(TechnoClass const * passenger)
{
	if (!In_Series() || passenger == nullptr) {
		return 0;
	}
	Keys const * const keys = Keys_Of(passenger->GetTechnoType());
	return keys != nullptr && keys->RangeBonus != INT_MIN ? keys->RangeBonus : rangeGeneral;
}

double Passenger_Damage_Multiplier(TechnoClass const * passenger)
{
	if (!In_Series() || passenger == nullptr) {
		return 1.0;
	}
	Keys const * const keys = Keys_Of(passenger->GetTechnoType());
	return keys != nullptr && keys->HasMultiplier ? keys->Multiplier : multiplierGeneral;
}

void Reset_Open()
{
	types.clear();
	allowLocomotorGeneral = true;
	rangeGeneral = 0;
	multiplierGeneral = 1.0;
}

} // namespace Delta6
} // namespace Library
