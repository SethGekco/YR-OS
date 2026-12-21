// Library Gamma 11 (Ares 2.0): type conversion (new/typeconversion):
// Promote.VeteranType=, Promote.EliteType=, Promote.VeteranExperience=,
// Promote.EliteExperience=, Convert.Deploy=, Convert.Water=,
// Convert.Land=, and the techno types' own DeployDir= (gamma11.h).

#include "library/gamma11.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma12a.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma11 {

namespace {

struct ConvertKeys
{
	std::string Veteran;          // Promote.VeteranType=
	std::string Elite;            // Promote.EliteType=
	double VeteranExperience = 0.0; // Promote.VeteranExperience=
	double EliteExperience = 0.0;   // Promote.EliteExperience=
	std::string Deploy;           // Convert.Deploy=
	std::string Water;            // Convert.Water=
	std::string Land;             // Convert.Land=
	int DeployDir = -1;           // DeployDir= (-1: [AudioVisual] DeployDir)
};

std::unordered_map<TechnoTypeClass const *, ConvertKeys> Converts;

ConvertKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (type == nullptr || Converts.empty()) {
		return nullptr;
	}
	auto const found = Converts.find(type);
	return found != Converts.end() ? &found->second : nullptr;
}

// The type of `name` of the same kind as `type` ("unit to unit"), none
// for another kind or an unknown name.
TechnoTypeClass * Same_Kind(TechnoTypeClass const * type, std::string const & name)
{
	if (name.empty()) {
		return nullptr;
	}
	switch (type->WhatAmI()) {
	case AbstractType::UnitType: {
		int const index = UnitTypeClass::FindIndex(name.c_str());
		return index >= 0 ? UnitTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::InfantryType: {
		int const index = InfantryTypeClass::FindIndex(name.c_str());
		return index >= 0 ? InfantryTypeClass::Array.Items[index] : nullptr;
	}
	case AbstractType::AircraftType: {
		int const index = AircraftTypeClass::FindIndex(name.c_str());
		return index >= 0 ? AircraftTypeClass::Array.Items[index] : nullptr;
	}
	default:
		return nullptr;
	}
}

void Read_Name(INIClass * ini, char const * section, char const * key, std::string & name)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x40];
	ini->ReadString(section, key, "", value, sizeof(value));
	std::string read(value);
	std::string upper = read;
	for (char & c : upper) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	name = upper == "NONE" || upper == "<NONE>" ? std::string() : read;
}

// Whether a weapon of `type` needs what `techno` was not made with: a
// mind control, temporal or parasite weapon's own part.
bool Needs_Part(TechnoClass const * techno, TechnoTypeClass const * type)
{
	for (int i = 0; i < 2; ++i) {
		for (bool elite : {false, true}) {
			WeaponStruct const * const weapon = elite ? const_cast<TechnoTypeClass *>(type)->GetEliteWeapon(i)
				: const_cast<TechnoTypeClass *>(type)->GetWeapon(i);
			WarheadTypeClass const * const warhead = weapon != nullptr && weapon->WeaponType != nullptr
				? weapon->WeaponType->Warhead : nullptr;
			if (warhead == nullptr) {
				continue;
			}
			if ((warhead->MindControl && techno->CaptureManager == nullptr)
				|| (warhead->Temporal && techno->TemporalImUsing == nullptr)
				|| (warhead->Parasite && (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
					&& static_cast<FootClass const *>(techno)->ParasiteImUsing == nullptr)) {
				return true;
			}
		}
	}
	return false;
}

void Set_Type(TechnoClass * techno, TechnoTypeClass * next)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Unit:
		static_cast<UnitClass *>(techno)->Type = static_cast<UnitTypeClass *>(next);
		break;
	case AbstractType::Infantry:
		static_cast<InfantryClass *>(techno)->Type = static_cast<InfantryTypeClass *>(next);
		break;
	case AbstractType::Aircraft:
		static_cast<AircraftClass *>(techno)->Type = static_cast<AircraftTypeClass *>(next);
		break;
	default:
		break;
	}
}

} // namespace

void Read_Convert_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Promote.VeteranType", "Promote.EliteType", "Promote.VeteranExperience",
		"Promote.EliteExperience", "Convert.Deploy", "Convert.Water", "Convert.Land", "DeployDir"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	ConvertKeys & keys = Converts[type];
	Read_Name(ini, section, "Promote.VeteranType", keys.Veteran);
	Read_Name(ini, section, "Promote.EliteType", keys.Elite);
	keys.VeteranExperience = ini->ReadDouble(section, "Promote.VeteranExperience", keys.VeteranExperience);
	keys.EliteExperience = ini->ReadDouble(section, "Promote.EliteExperience", keys.EliteExperience);
	Read_Name(ini, section, "Convert.Deploy", keys.Deploy);
	Read_Name(ini, section, "Convert.Water", keys.Water);
	Read_Name(ini, section, "Convert.Land", keys.Land);
	keys.DeployDir = ini->ReadInteger(section, "DeployDir", keys.DeployDir);
}

bool Convert(TechnoClass * techno, TechnoTypeClass * to)
{
	return In_Series() && Change_Type(techno, to);
}

bool Change_Type(TechnoClass * techno, TechnoTypeClass * to)
{
	if (techno == nullptr || to == nullptr || techno->Owner == nullptr) {
		return false;
	}
	TechnoTypeClass * const from = techno->GetTechnoType();
	if (from == nullptr || from == to || from->WhatAmI() != to->WhatAmI() || from->WhatAmI() == AbstractType::BuildingType
		|| (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) == 0) {
		return false;
	}
	// No place the new type cannot be in: its passengers must fit, and so
	// must it in the transport it is in.
	if (techno->Passengers.NumPassengers > 0
		&& (to->Passengers < techno->Passengers.NumPassengers || techno->Passengers.GetTotalSize() > to->Passengers)) {
		return false;
	}
	TechnoClass const * const transport = techno->Transporter;
	if (transport != nullptr && transport->GetTechnoType() != nullptr
		&& to->Size > transport->GetTechnoType()->SizeLimit) {
		return false;
	}
	// No weapon part it was not made with.
	if (Needs_Part(techno, to)) {
		return false;
	}
	// Health kept as the same share of Strength.
	int health = techno->Health;
	if (from->Strength > 0) {
		health = static_cast<int>(static_cast<long long>(techno->Health) * to->Strength / from->Strength);
	}
	if (techno->Health > 0 && health < 1) {
		health = 1;
	}
	// The owner's counts move from the one type to the other (as Alpha 6's
	// NextStage moves them).
	HouseClass * const owner = techno->Owner;
	if (!techno->InLimbo) {
		owner->RegisterLoss(techno, false);
	}
	owner->RemoveTracking(techno);
	Set_Type(techno, to);
	owner->AddTracking(techno);
	if (!techno->InLimbo) {
		owner->RegisterGain(techno, false);
	}
	owner->RecheckTechTree = true;
	techno->Health = health > to->Strength ? to->Strength : health;
	int const ammo = to->Ammo;
	if (techno->Ammo > ammo) {
		techno->Ammo = ammo;
	}
	techno->Cloakable = to->Cloakable;
	techno->PrimaryFacing.SetROT(to->ROT);
	techno->SecondaryFacing.SetROT(Gamma9::Turret_ROT(to, to->ROT));
	// Gamma 12A (Antares): a temporal victim let go, the barrel at the new
	// type's FireAngle=.
	Gamma12A::Converted(techno, to);
	// Delta 4 (Phobos 0.4): open-topped passengers, the move sound, a
	// deployed soldier.
	Delta4::Type_Converted(techno, from, to);
	// Delta 6 (Phobos 0.5-alpha2's fix): the jumpjet locomotor's speed.
	Delta6::Jumpjet_Converted(techno, to);
	return true;
}

void Promoted(TechnoClass * techno, int was, int now)
{
	// The remaining level: rookie 2, veteran 1, elite 0; -1 before the
	// first frame counted it.
	if (!In_Series() || techno == nullptr || was == -1 || now == -1 || now >= was) {
		return;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	ConvertKeys const * const keys = Keys_Of(type);
	if (keys == nullptr) {
		return;
	}
	// Straight to elite: the elite keys only.
	bool const elite = now == 0;
	TechnoTypeClass * const to = Same_Kind(type, elite ? keys->Elite : keys->Veteran);
	double const experience = elite ? keys->EliteExperience : keys->VeteranExperience;
	if (to == nullptr || !Convert(techno, to)) {
		return;
	}
	double value = static_cast<double>(techno->Veterancy.Veterancy) + experience;
	if (value < 0.0) {
		value = 0.0;
	}
	techno->Veterancy.Veterancy = static_cast<float>(value);
}

bool Deploy_Converted(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr) {
		return false;
	}
	ConvertKeys const * const keys = Keys_Of(unit->Type);
	TechnoTypeClass * const to = keys != nullptr ? Same_Kind(unit->Type, keys->Deploy) : nullptr;
	if (to == nullptr || !Convert(unit, to)) {
		return false;
	}
	// Unlike a siege chopper the new type stays movable.
	unit->Deployed = false;
	return true;
}

void Convert_On_Cell(FootClass * foot)
{
	if (!In_Series() || foot == nullptr || Converts.empty() || foot->InLimbo || !foot->IsAlive || foot->IsInAir()) {
		return;
	}
	TechnoTypeClass const * const type = foot->GetTechnoType();
	ConvertKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || (keys->Water.empty() && keys->Land.empty())) {
		return;
	}
	CellClass const * const cell = foot->GetCell();
	if (cell == nullptr) {
		return;
	}
	bool const wet = cell->Land == LandType::Water || cell->Land == LandType::Beach;
	TechnoTypeClass * const to = Same_Kind(type, wet ? keys->Water : keys->Land);
	if (to != nullptr) {
		Convert(foot, to);
	}
}

bool Turns_To_Deploy(UnitClass const * unit)
{
	return !In_Series() || (unit != nullptr && unit->Type != nullptr && unit->Type->DeployingAnim != nullptr);
}

int Deploy_Dir(TechnoClass const * techno, int stock)
{
	if (!In_Series() || techno == nullptr) {
		return stock;
	}
	ConvertKeys const * const keys = Keys_Of(techno->GetTechnoType());
	return keys != nullptr && keys->DeployDir != -1 ? (keys->DeployDir & 7) * 32 : stock;
}

bool Turning_To_Deploy(UnitClass * unit, int stock)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr || unit->Type->DeployingAnim == nullptr) {
		return false;
	}
	unsigned short const target = static_cast<unsigned short>((Deploy_Dir(unit, stock) & 0xFF) << 8);
	DirStruct const now = unit->PrimaryFacing.Current();
	if (now.Raw == target) {
		return false;
	}
	if (!unit->PrimaryFacing.IsRotating()) {
		DirStruct facing = now;
		facing.Raw = target;
		unit->PrimaryFacing.SetDesired(facing);
	}
	// The deploy mission waits while it turns.
	unit->Deploying = true;
	return true;
}

void Reset_Converts()
{
	Converts.clear();
}

} // namespace Gamma11
} // namespace Library
