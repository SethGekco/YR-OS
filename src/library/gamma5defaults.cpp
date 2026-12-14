#include "library/gamma5.h"

#include "ini/cciniclass.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "rules/rulesclass.h"

#include <vector>

// Not game functions: library Gamma 5, Ares 0.5; the nine keys whose
// default 0.5 made their global's last read value (gamma5.h).

namespace Library {
namespace Gamma5 {

namespace {

// The nine globals as the rules INI's read leaves them (rulesmd.ini's), by
// gamemd's side order: Allied, Soviet, Third.
struct FirstRead
{
	bool Taken = false;
	InfantryTypeClass * Disguise[3] = {};
	InfantryTypeClass * Crew[3] = {};
	InfantryTypeClass * Technician = nullptr;
	int Divisor[3] = {};
	std::vector<BuildingTypeClass *> Defenses[3];
	std::vector<int> Counts[3];
	WarheadTypeClass * IvanWarhead = nullptr;
	int IvanDamage = 0;
	int IvanDelay = 0;
	int IvanFlicker = 0;
};

FirstRead & First()
{
	static FirstRead first;
	return first;
}

template <typename T>
std::vector<T> Copied(TypeList<T> const & list)
{
	return std::vector<T>(list.Items, list.Items + list.Count);
}

} // namespace

void Rules_Read(RulesClass const * rules, CCINIClass const * ini)
{
	if (rules == nullptr || ini == nullptr || ini != CCINIClass::INI_Rules) {
		return;
	}
	FirstRead & first = First();
	first.Taken = true;
	first.Disguise[0] = rules->AlliedDisguise;
	first.Disguise[1] = rules->SovietDisguise;
	first.Disguise[2] = rules->ThirdDisguise;
	first.Crew[0] = rules->AlliedCrew;
	first.Crew[1] = rules->SovietCrew;
	first.Crew[2] = rules->ThirdCrew;
	first.Technician = rules->Technician;
	first.Divisor[0] = rules->AlliedSurvivorDivisor;
	first.Divisor[1] = rules->SovietSurvivorDivisor;
	first.Divisor[2] = rules->ThirdSurvivorDivisor;
	first.Defenses[0] = Copied(rules->AlliedBaseDefenses);
	first.Defenses[1] = Copied(rules->SovietBaseDefenses);
	first.Defenses[2] = Copied(rules->ThirdBaseDefenses);
	first.Counts[0] = Copied(rules->AlliedBaseDefenseCounts);
	first.Counts[1] = Copied(rules->SovietBaseDefenseCounts);
	first.Counts[2] = Copied(rules->ThirdBaseDefenseCounts);
	first.IvanWarhead = rules->IvanWarhead;
	first.IvanDamage = rules->IvanDamage;
	first.IvanDelay = rules->IvanTimedDelay;
	first.IvanFlicker = rules->IvanIconFlickerRate;
}

bool First_Read_Defaults()
{
	int const series = Gamma_Series();
	return series >= 1 && series < 5 && First().Taken;
}

InfantryTypeClass * First_Disguise(int side)
{
	if (!First_Read_Defaults() || side < 0) {
		return nullptr;
	}
	if (side >= 3 && Alpha7::Fourth_Disguise(side) != nullptr) {
		return nullptr; // Alpha 7's fourth side's own
	}
	// gamemd's: Allied, Soviet, else Third.
	return First().Disguise[side < 2 ? side : 2];
}

InfantryTypeClass * First_Crew(int side)
{
	if (!First_Read_Defaults() || side < 0) {
		return nullptr;
	}
	// gamemd's GetCrew: Allied, Soviet, Third, else the Technician.
	return side < 3 ? First().Crew[side] : First().Technician;
}

bool First_Divisor(int side, int * divisor)
{
	if (!First_Read_Defaults() || side < 0 || side > 2 || divisor == nullptr) {
		return false;
	}
	*divisor = First().Divisor[side];
	return true;
}

std::vector<BuildingTypeClass *> const * First_Defenses(int side)
{
	if (!First_Read_Defaults() || side < 0) {
		return nullptr;
	}
	// gamemd's: Allied, Soviet, else Third.
	return &First().Defenses[side < 2 ? side : 2];
}

std::vector<int> const * First_Counts(int side)
{
	if (!First_Read_Defaults() || side < 0 || side > 2) {
		return nullptr; // gamemd's: no count for another side
	}
	return &First().Counts[side];
}

WarheadTypeClass * Ivan_Warhead(WarheadTypeClass * live)
{
	return First_Read_Defaults() ? First().IvanWarhead : live;
}

int Ivan_Damage(int live)
{
	return First_Read_Defaults() ? First().IvanDamage : live;
}

int Ivan_Delay()
{
	return First_Read_Defaults() ? First().IvanDelay : -1;
}

int Ivan_Flicker(int live)
{
	return First_Read_Defaults() ? First().IvanFlicker : live;
}

void Reset_Defaults()
{
	FirstRead & first = First();
	first = FirstRead{};
}

} // namespace Gamma5
} // namespace Library
