// Library Delta 6 (Phobos 0.5): AutoDeath upon an ownership change;
// delta6.h.
//
// [TechnoType] AutoDeath.OnOwnerChange= (no), .HumanToComputer= and
// .ComputerToHuman= (both OnOwnerChange='s when not given),
// .IgnoreRevertOnExit= ([CombatDamage] AutoDeath.OnOwnerChange.
// IgnoreRevertOnExit=, no): TechnoClass::SetOwningHouse marks one whose
// owner changes (a capture, mind control, a defection, Passengers.SyncOwner=
// on boarding), and Delta 3's AutoDeath check (with AutoDeath.Behavior=
// set, as every AutoDeath condition needs) carries it out at its next
// update. A human house's object going to a computer's asks
// HumanToComputer=, a computer's going to a human's ComputerToHuman=, any
// other change OnOwnerChange=. With IgnoreRevertOnExit= the owner a synced
// passenger gets back on leaving (Passengers.SyncOwner.RevertOnExit=) is
// not a change. "Human" is HouseClass::IsControlledByHuman.
//
// [TechnoType] AutoDeath.AllowLimboed= ([CombatDamage]'s, yes): with no an
// object in limbo (InLimbo: a building delivered by LimboDelivery=, one
// updated while out of the map) does not die by AutoDeath= while it is
// there (Limbo_Death_Held, asked by Delta 3's Death_Comes); its
// AfterDelay= still counts down and its other conditions still hold, so it
// dies once it is out of limbo and updated.

#include "library/delta6.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool OnChange = false;   // AutoDeath.OnOwnerChange=
	int ToComputer = -1;     // .HumanToComputer= (-1: OnOwnerChange=)
	int ToHuman = -1;        // .ComputerToHuman=
	int IgnoreRevert = -1;   // .IgnoreRevertOnExit= (-1: [CombatDamage]'s)
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
bool ignoreRevertGeneral = false; // [CombatDamage] AutoDeath.OnOwnerChange.IgnoreRevertOnExit=
std::unordered_map<TechnoTypeClass const *, bool> limboed; // AutoDeath.AllowLimboed= when given
bool limboedGeneral = true;       // [CombatDamage] AutoDeath.AllowLimboed=
std::unordered_set<TechnoClass const *> changed; // owners changed, death due
bool reverting = false; // Delta 3 giving a synced passenger its owner back

int Read_Tri(INIClass * ini, char const * section, char const * key, int value)
{
	if (!ini->Exists(section, key)) {
		return value;
	}
	return ini->ReadBool(section, key, value == 1) ? 1 : 0;
}

} // namespace

void Read_Owner_Death_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	ignoreRevertGeneral = ini->ReadBool("CombatDamage", "AutoDeath.OnOwnerChange.IgnoreRevertOnExit",
		ignoreRevertGeneral);
	limboedGeneral = ini->ReadBool("CombatDamage", "AutoDeath.AllowLimboed", limboedGeneral);
}

void Read_Owner_Death_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (Given(ini, section, "AutoDeath.AllowLimboed")) {
		auto const found = limboed.find(type);
		limboed[type] = ini->ReadBool(section, "AutoDeath.AllowLimboed",
			found != limboed.end() ? found->second : limboedGeneral);
	}
	if (!Given(ini, section, "AutoDeath.OnOwnerChange") && !Given(ini, section, "AutoDeath.OnOwnerChange.HumanToComputer")
		&& !Given(ini, section, "AutoDeath.OnOwnerChange.ComputerToHuman")
		&& !Given(ini, section, "AutoDeath.OnOwnerChange.IgnoreRevertOnExit") && types.find(type) == types.end()) {
		return;
	}
	Keys & keys = types[type];
	keys.OnChange = ini->ReadBool(section, "AutoDeath.OnOwnerChange", keys.OnChange);
	keys.ToComputer = Read_Tri(ini, section, "AutoDeath.OnOwnerChange.HumanToComputer", keys.ToComputer);
	keys.ToHuman = Read_Tri(ini, section, "AutoDeath.OnOwnerChange.ComputerToHuman", keys.ToHuman);
	keys.IgnoreRevert = Read_Tri(ini, section, "AutoDeath.OnOwnerChange.IgnoreRevertOnExit", keys.IgnoreRevert);
}

void Owner_Changing(TechnoClass const * techno, HouseClass const * from, HouseClass const * to)
{
	if (!In_Series() || techno == nullptr || types.empty() || from == to) {
		return;
	}
	auto const found = types.find(techno->GetTechnoType());
	if (found == types.end()) {
		return;
	}
	Keys const & keys = found->second;
	if (reverting && (keys.IgnoreRevert >= 0 ? keys.IgnoreRevert == 1 : ignoreRevertGeneral)) {
		return;
	}
	bool const fromHuman = from != nullptr && from->IsControlledByHuman();
	bool const toHuman = to != nullptr && to->IsControlledByHuman();
	bool due = keys.OnChange;
	if (fromHuman && !toHuman) {
		due = keys.ToComputer >= 0 ? keys.ToComputer == 1 : keys.OnChange;
	} else if (!fromHuman && toHuman) {
		due = keys.ToHuman >= 0 ? keys.ToHuman == 1 : keys.OnChange;
	}
	if (due) {
		changed.insert(techno);
	}
}

void Reverting_Owner(bool on)
{
	reverting = on;
}

bool Owner_Change_Due(TechnoClass const * techno)
{
	return !changed.empty() && changed.count(techno) != 0;
}

void Forget_Owner_Change(TechnoClass const * techno)
{
	if (!changed.empty()) {
		changed.erase(techno);
	}
}

bool Limbo_Death_Held(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || !techno->InLimbo) {
		return false;
	}
	if (!limboed.empty()) {
		auto const found = limboed.find(techno->GetTechnoType());
		if (found != limboed.end()) {
			return !found->second;
		}
	}
	return !limboedGeneral;
}

void Reset_Owner_Death()
{
	types.clear();
	ignoreRevertGeneral = false;
	limboed.clear();
	limboedGeneral = true;
	changed.clear();
	reverting = false;
}

} // namespace Delta6
} // namespace Library
