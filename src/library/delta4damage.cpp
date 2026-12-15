// Library Delta 4 (Phobos 0.4): warhead keys of the damage itself
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [Warhead] PenetratesIronCurtain= (no) and PenetratesForceShield= (as
// PenetratesIronCurtain=): the damage goes through the curtain (the force
// shield) where gamemd's TechnoClass::ReceiveDamage would nullify it.
// RemoveParasite=: a parasite leaves (gamemd: on a heal, before Verses)
// on any hit of the warhead (yes), never (no), or as gamemd (unset).
// ApplyModifiersOnNegativeDamage= (no): a heal goes through Verses= and
// PercentAtMax= as damage does (MapClass::GetTotalDamage leaves a heal as
// it is, nothing past distance 8). Nonprovocative= (no): no announcement
// (base, ally base, ore miner), no "attacked" or "attacked by house"
// trigger events, no call to the AI's base defence (ToProtect=, a
// Whiner= team) and no retaliation.
// [BuildingType] CanC4.AllowZeroDamage= (no): a CanC4=no building takes
// at least one point only from a blow its Verses= brought down to 0; a
// heal is a heal (gamemd turned it into a point of damage).

#include "library/delta4.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/iniclass.h"
#include "library/alpha8.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

struct Keys
{
	bool Curtain = false;     // PenetratesIronCurtain=
	int Force = -1;           // PenetratesForceShield= (-1: as Curtain)
	int Parasite = -1;        // RemoveParasite= (-1: unset)
	bool Negative = false;    // ApplyModifiersOnNegativeDamage=
	bool Quiet = false;       // Nonprovocative=
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;
std::unordered_set<BuildingTypeClass const *> zeroDamage; // CanC4.AllowZeroDamage=yes

Keys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (warheads.empty() || warhead == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() ? &found->second : nullptr;
}

} // namespace

bool Curtain_Penetrated(TechnoClass const * techno, WarheadTypeClass const * warhead)
{
	Keys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || techno == nullptr) {
		return false;
	}
	if (techno->ForceShielded == 1) {
		return keys->Force >= 0 ? keys->Force == 1 : keys->Curtain;
	}
	return keys->Curtain;
}

bool Removes_Parasite(WarheadTypeClass const * warhead, bool healing)
{
	Keys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->Parasite < 0) {
		return healing;
	}
	return keys->Parasite == 1;
}

bool Negative_Modified(WarheadTypeClass const * warhead)
{
	Keys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->Negative;
}

int Negative_Damage(int damage, WarheadTypeClass const * warhead, int armor, int distance)
{
	// The fall-off as for damage, from the full heal at the centre to
	// PercentAtMax= of it at the spread's edge (modelled: the same
	// arithmetic as GetTotalDamage's, no floor at 0), then the Verses=.
	double value = static_cast<double>(damage);
	double const atMax = FPU::Chop_Multiply(value, static_cast<double>(warhead->PercentAtMax));
	int const spread = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(warhead->CellSpread), 256.0));
	if (spread != 0 && atMax != value) {
		value = FPU::Chop_Add(FPU::Chop_Divide(FPU::Chop_Multiply(FPU::Chop_Subtract(value, atMax),
			static_cast<double>(spread - distance)), static_cast<double>(spread)), atMax);
	}
	int const result = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(FPU::Ftol(value)), Alpha8::Verse(warhead, armor)));
	return result > 0 ? 0 : result;
}

bool Nonprovocative(WarheadTypeClass const * warhead)
{
	Keys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->Quiet;
}

bool C4_Spared(BuildingClass const * building, int damage)
{
	if (!In_Series() || building == nullptr) {
		return false;
	}
	return damage < 0 || zeroDamage.count(building->Type) != 0;
}

void Read_Damage_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"PenetratesIronCurtain", "PenetratesForceShield", "RemoveParasite",
		"ApplyModifiersOnNegativeDamage", "Nonprovocative"};
	bool any = warheads.count(warhead) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Keys & keys = warheads[warhead];
	keys.Curtain = ini->ReadBool(section, "PenetratesIronCurtain", keys.Curtain);
	if (ini->Exists(section, "PenetratesForceShield")) {
		keys.Force = ini->ReadBool(section, "PenetratesForceShield", keys.Force == 1) ? 1 : 0;
	}
	if (ini->Exists(section, "RemoveParasite")) {
		keys.Parasite = ini->ReadBool(section, "RemoveParasite", keys.Parasite == 1) ? 1 : 0;
	}
	keys.Negative = ini->ReadBool(section, "ApplyModifiersOnNegativeDamage", keys.Negative);
	keys.Quiet = ini->ReadBool(section, "Nonprovocative", keys.Quiet);
}

void Read_Building_Damage(BuildingTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "CanC4.AllowZeroDamage")) {
		return;
	}
	if (ini->ReadBool(type->ID, "CanC4.AllowZeroDamage", zeroDamage.count(type) != 0)) {
		zeroDamage.insert(type);
	} else {
		zeroDamage.erase(type);
	}
}

void Reset_Damage()
{
	warheads.clear();
	zeroDamage.clear();
}

} // namespace Delta4
} // namespace Library
