#include "library/gamma6.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.8's super weapon range
// limits (new/superweapons/range: [SuperWeapon] SW.RangeMaximum=,
// SW.RangeMinimum=, SW.Designators=, SW.AnyDesignator=; [TechnoType]
// DesignatorRange=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

struct RangeKeys
{
	double Maximum = -1.0; // cells; below 0: no check
	double Minimum = -1.0;
	bool Any = false;
	std::vector<std::string> Designators; // TechnoType IDs, as given
};

std::unordered_map<SuperWeaponTypeClass const *, RangeKeys> Ranges;
std::unordered_map<ObjectTypeClass const *, int> DesignatorRanges; // cells

// The cell under a techno's centre.
CellStruct Cell_Under(TechnoClass const * techno)
{
	CoordStruct where;
	techno->GetCoords(&where);
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

// The squared distance in cells, cell to cell.
double Distance_Squared(CellStruct const & from, CellStruct const & to)
{
	double const dx = to.X - from.X;
	double const dy = to.Y - from.Y;
	return dx * dx + dy * dy;
}

// A building of the firer's granting the weapon: SuperWeapon=,
// SuperWeapon2= or an upgrade's.
bool Grants(BuildingClass const * building, int index)
{
	BuildingTypeClass const * const type = building->Type;
	// Gamma 7 (Ares 0.9): the SuperWeapons= list too.
	if (type->SuperWeapon == index || type->SuperWeapon2 == index || Gamma7::Listed_Super(type, index)) {
		return true;
	}
	for (BuildingTypeClass const * upgrade : building->Upgrades) {
		if (upgrade != nullptr && (upgrade->SuperWeapon == index || upgrade->SuperWeapon2 == index)) {
			return true;
		}
	}
	return false;
}

bool Live(ObjectClass const * object)
{
	return object != nullptr && object->IsAlive && !object->InLimbo;
}

} // namespace

void Read_Range_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Ranges.erase(type);
	}
	char const * const section = type->ID;
	bool const designators = ini->Exists(section, "SW.Designators");
	if (!designators && !ini->Exists(section, "SW.RangeMaximum") && !ini->Exists(section, "SW.RangeMinimum")
		&& !ini->Exists(section, "SW.AnyDesignator")) {
		return;
	}
	RangeKeys & keys = Ranges[type];
	keys.Maximum = ini->ReadDouble(section, "SW.RangeMaximum", keys.Maximum);
	keys.Minimum = ini->ReadDouble(section, "SW.RangeMinimum", keys.Minimum);
	keys.Any = ini->ReadBool(section, "SW.AnyDesignator", keys.Any);
	if (designators) {
		char value[0x400];
		ini->ReadString(section, "SW.Designators", "", value, sizeof(value));
		keys.Designators.clear();
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			while (*piece == ' ' || *piece == '\t') {
				++piece;
			}
			std::size_t length = std::strlen(piece);
			while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
				piece[--length] = '\0';
			}
			if (length != 0 && Game_stricmp(piece, "none") != 0) {
				keys.Designators.emplace_back(piece);
			}
		}
	}
}

void Read_Designator_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		DesignatorRanges.erase(object);
	}
	if (!ini->Exists(type->ID, "DesignatorRange")) {
		return;
	}
	auto const found = DesignatorRanges.find(object);
	int const before = found != DesignatorRanges.end() ? found->second : type->Sight;
	DesignatorRanges[object] = ini->ReadInteger(type->ID, "DesignatorRange", before);
}

int Designator_Range(TechnoTypeClass const * type)
{
	if (!DesignatorRanges.empty()) {
		auto const found = DesignatorRanges.find(type);
		if (found != DesignatorRanges.end()) {
			return found->second;
		}
	}
	return type->Sight; // +0x5E8
}

namespace {

// SW.Designators= or SW.AnyDesignator=: none of the firer's live
// designators has the cell within its DesignatorRange=.
bool Designator_Missing(RangeKeys const & keys, HouseClass const * firer, CellStruct const & cell)
{
	if (!keys.Any && keys.Designators.empty()) {
		return false;
	}
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass const * const techno = TechnoClass::Array.Items[i];
		if (!Live(techno) || techno->Owner != firer) {
			continue;
		}
		TechnoTypeClass const * const kind = techno->GetTechnoType();
		if (kind == nullptr) {
			continue;
		}
		bool listed = keys.Any;
		for (std::size_t n = 0; n < keys.Designators.size() && !listed; ++n) {
			listed = Game_stricmp(keys.Designators[n].c_str(), kind->ID) == 0;
		}
		if (!listed) {
			continue;
		}
		double const range = Designator_Range(kind);
		if (range >= 0.0 && Distance_Squared(Cell_Under(techno), cell) <= range * range) {
			return false;
		}
	}
	return true;
}

} // namespace

bool Out_Of_Range(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell)
{
	if (!In_Series() || type == nullptr) {
		return false;
	}
	// Gamma 7 (Ares 0.9): an enemy inhibitor near the cell.
	if (Gamma7::Inhibited(type, firer, cell)) {
		return true;
	}
	// 0.8's EMPulse: its cannons' ranges in place of the granting
	// buildings' (gamma6empulse.cpp).
	bool const pulse = Is_Pulse(type);
	if (pulse && Pulse_Out_Of_Range(type, firer, cell)) {
		return true;
	}
	if (Ranges.empty()) {
		return false;
	}
	auto const found = Ranges.find(type);
	if (found == Ranges.end()) {
		return false;
	}
	RangeKeys const & keys = found->second;
	if (!pulse && (keys.Maximum >= 0.0 || keys.Minimum >= 0.0)) {
		bool near = false;
		for (int i = 0; i < BuildingClass::Array.Count && !near; ++i) {
			BuildingClass const * const building = BuildingClass::Array.Items[i];
			if (!Live(building) || building->Owner != firer || building->Type == nullptr
				|| !Grants(building, type->ArrayIndex)) {
				continue;
			}
			double const distance = Distance_Squared(Cell_Under(building), cell);
			near = (keys.Maximum < 0.0 || distance <= keys.Maximum * keys.Maximum)
				&& (keys.Minimum < 0.0 || distance >= keys.Minimum * keys.Minimum);
		}
		if (!near) {
			return true;
		}
	}
	return Designator_Missing(keys, firer, cell);
}

bool Undesignated(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell)
{
	if (!In_Series() || type == nullptr || Ranges.empty()) {
		return false;
	}
	auto const found = Ranges.find(type);
	return found != Ranges.end() && Designator_Missing(found->second, firer, cell);
}

bool Designates(SuperWeaponTypeClass const * type, TechnoTypeClass const * kind)
{
	if (!In_Series() || type == nullptr || kind == nullptr || Ranges.empty()) {
		return false;
	}
	auto const found = Ranges.find(type);
	if (found == Ranges.end()) {
		return false;
	}
	RangeKeys const & keys = found->second;
	bool listed = keys.Any;
	for (std::size_t n = 0; n < keys.Designators.size() && !listed; ++n) {
		listed = Game_stricmp(keys.Designators[n].c_str(), kind->ID) == 0;
	}
	return listed;
}

void Reset_Range()
{
	Ranges.clear();
	DesignatorRanges.clear();
}

} // namespace Gamma6
} // namespace Library
