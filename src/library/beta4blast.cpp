// Library Beta 4 to Beta 6: NPatch Extended's projectile and blast keys
// (11 ScatterRadius=, 16 IsFlatExplosion= and the 3D blast, 17
// UseRippleEffect=, 21 BombParachute= for vehicles, 23
// BunkerProtectionLevel= / BunkerPenetrationLevel=) and NPSE 2.0's
// AirDamageSettings=, AirDamageThreshold=, AirExplosion=; beta4.h.

#include "library/beta4.h"

#include "bullet/bulletclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "infantry/infantryclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/gamma6.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Beta4 {

namespace {

struct BlastKeys
{
	bool Flat = false;         // NPExt IsFlatExplosion=: never hits aircraft
	bool Ripple = false;       // UseRippleEffect=
	int Penetration = 0;       // NPExt BunkerPenetrationLevel=
	bool AirSettings = false;  // NPSE 2.0 AirDamageSettings=
	int AirThreshold = 0;      // NPSE 2.0 AirDamageThreshold= (leptons above the ground)
	bool AirExplosion = false; // NPSE 2.0 AirExplosion=
};
std::unordered_map<WarheadTypeClass const *, BlastKeys> Blasts;

// NPExt BunkerProtectionLevel= of a building type.
std::unordered_map<TechnoTypeClass const *, int> Protection;

// ScatterRadius= of a projectile, in leptons (read as cells).
std::unordered_map<BulletTypeClass const *, int> Scatter;

BlastKeys const * Blast_Of(WarheadTypeClass const * warhead)
{
	if (Blasts.empty()) {
		return nullptr;
	}
	auto const found = Blasts.find(warhead);
	return found == Blasts.end() ? nullptr : &found->second;
}

// The occupant leaves the building's list (as UC.PassThrough='s kill).
void Drop_Occupant(BuildingClass * building, int index)
{
	building->Occupants.RemoveItem(index);
	if (building->FiringOccupantIndex >= building->Occupants.Count) {
		building->FiringOccupantIndex = 0;
	}
}

} // namespace

void Read_Projectile(BulletTypeClass const * type, INIClass * ini)
{
	if (!Line() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Scatter.erase(type);
	}
	Read_Npse_Projectile(type, ini);
	if (ini->Exists(type->ID, "ScatterRadius")) {
		Scatter[type] = ini->ReadLeptons(type->ID, "ScatterRadius", 0);
	}
}

void Read_Blast_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		Blasts.erase(warhead);
	}
	char const * const section = warhead->ID;
	static char const * const keys[] = {"IsFlatExplosion", "UseRippleEffect", "BunkerPenetrationLevel",
		"AirDamageSettings", "AirDamageThreshold", "AirExplosion"};
	bool any = false;
	for (char const * key : keys) {
		any = any || ini->Exists(section, key);
	}
	if (!any) {
		return;
	}
	BlastKeys & own = Blasts[warhead];
	own.Ripple = ini->ReadBool(section, "UseRippleEffect", own.Ripple);
	if (In_Series()) {
		own.Flat = ini->ReadBool(section, "IsFlatExplosion", own.Flat);
		own.Penetration = ini->ReadInteger(section, "BunkerPenetrationLevel", own.Penetration);
	}
	if (NPSE2()) {
		own.AirSettings = ini->ReadBool(section, "AirDamageSettings", own.AirSettings);
		own.AirThreshold = ini->ReadInteger(section, "AirDamageThreshold", own.AirThreshold);
		own.AirExplosion = ini->ReadBool(section, "AirExplosion", own.AirExplosion);
	}
}

void Read_Blast_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (ini == CCINIClass::INI_Rules) {
		Protection.erase(type);
	}
	if (In_Series() && type->WhatAmI() == AbstractType::BuildingType && ini->Exists(type->ID, "BunkerProtectionLevel")) {
		Protection[type] = ini->ReadInteger(type->ID, "BunkerProtectionLevel", 0);
	}
}

int Scatter_Radius(BulletTypeClass const * type)
{
	if (Scatter.empty() || !Line() || type == nullptr || !type->Inaccurate || !type->FlakScatter) {
		return 0;
	}
	auto const found = Scatter.find(type);
	return found == Scatter.end() || found->second <= 0 ? 0 : found->second;
}

bool Damages_Air(WarheadTypeClass const * warhead, int height, bool stock)
{
	if (!Line()) {
		return stock;
	}
	BlastKeys const * const keys = Blast_Of(warhead);
	if (In_Series()) {
		// Every blast may reach aircraft, unless flat.
		return keys == nullptr || !keys->Flat;
	}
	if (keys == nullptr || !keys->AirSettings) {
		return stock;
	}
	if (keys->AirThreshold > 0) {
		return height >= keys->AirThreshold;
	}
	return keys->AirExplosion;
}

int Blast_Height(int height)
{
	// NPExt's 3D blast: the height counted three times.
	return In_Series() ? height * 3 : height;
}

void Make_Ripple(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	if (!Line()) {
		return;
	}
	BlastKeys const * const keys = Blast_Of(warhead);
	if (keys != nullptr && keys->Ripple) {
		new IonBlastClass(coords); // the ion cannon's ripple; Array owns it
	}
}

AnimTypeClass * Vehicle_Parachute(ObjectClass const * object, AnimTypeClass * stock)
{
	if (!In_Series() || object == nullptr || object->WhatAmI() != AbstractType::Unit || RulesClass::Instance == nullptr
		|| RulesClass::Instance->BombParachute == nullptr) {
		return stock;
	}
	return RulesClass::Instance->BombParachute;
}

void Penetrate(BuildingClass * building, WarheadTypeClass const * warhead, ObjectClass * attacker)
{
	if (!In_Series() || building == nullptr || warhead == nullptr || building->Occupants.Count == 0
		|| building->Type->InfantryAbsorb) {
		return;
	}
	BlastKeys const * const keys = Blast_Of(warhead);
	int const level = keys != nullptr ? keys->Penetration : 0;
	int protection = 0;
	if (!Protection.empty()) {
		auto const found = Protection.find(static_cast<TechnoTypeClass const *>(building->Type));
		if (found != Protection.end()) {
			protection = found->second;
		}
	}
	bool const all = level < 0;
	if ((all ? -level : level) <= protection) {
		return;
	}
	TechnoClass * const killer = attacker != nullptr
			&& (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker)
		: nullptr;
	// The last one in first; a negative level takes them all.
	do {
		int const last = building->Occupants.Count - 1;
		InfantryClass * const occupant = building->Occupants.Items[last];
		Drop_Occupant(building, last);
		occupant->RegisterDestruction(killer);
		occupant->UnInit();
	} while (all && building->Occupants.Count > 0);
	building->UpdateThreatInCell(building->GetCell());
}

bool Bursts(BulletTypeClass const * type)
{
	if (!Line() || type == nullptr || type->AirburstWeapon == nullptr) {
		return false;
	}
	// NPSE 2.0: Airburst=yes still needed.
	return In_Series() || type->Airburst;
}

int Detonations(BulletTypeClass const * type)
{
	// NPExt: Cluster= counts the bomblets of a projectile with an
	// AirburstWeapon=; it goes off once.
	return In_Series() && Bursts(type) ? 1 : type->Cluster;
}

bool Cluster_Burst(BulletClass * bullet)
{
	if (bullet == nullptr || !Bursts(bullet->Type)) {
		return false;
	}
	WeaponTypeClass * const weapon = bullet->Type->AirburstWeapon;
	if (weapon->Projectile == nullptr) {
		return false; // gamemd's own path (it reads it unchecked)
	}
	int const count = bullet->Type->Cluster;
	CellClass * const cell = bullet->GetCell();
	// gamemd's nine, in its order: the eight around (facings 0 to 7), then
	// the cell itself. Fewer take the end of that list, more go round.
	int const rest = count % 9 == 0 ? 9 : count % 9;
	for (int k = 0; k < count; ++k) {
		int const place = (9 - rest + k) % 9;
		CellClass * const target = place < 8 ? cell->GetNeighbourCell(static_cast<FacingType>(place)) : cell;
		BulletClass * const made = weapon->Projectile->CreateBullet(target, bullet->Owner, weapon->Damage, weapon->Warhead,
			50, false);
		if (made != nullptr) {
			Gamma6::Drop_Bomblet(made, bullet->Location, weapon);
		}
	}
	return true;
}

void Reset_Blast()
{
	Blasts.clear();
	Protection.clear();
	Scatter.clear();
}

} // namespace Beta4
} // namespace Library
