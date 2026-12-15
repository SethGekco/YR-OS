// Library Delta 4 (Phobos 0.4): the projectile's return weapon
// (docs/LIBRARIES.md "Delta 4", "Projectile return weapon"); delta4.h.
//
// rulesmd.ini [Projectile] ReturnWeapon= (a weapon, looked up by name when
// used). Return_Weapon (BulletClass::Detonate, with Delta 3's detonation
// keys): where such a projectile goes off, the weapon's own projectile
// (its Damage, Warhead, Speed, Bright) is sent straight back at the firer
// from there; none when the firer has died. Modelled: aimed at the firer's
// centre at the weapon's Speed; a laser or electric bolt weapon draws its
// laser or bolt from there to the firer, as a shrapnel fragment does.

#include "library/delta4.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

#include <cmath>
#include <string>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_map<BulletTypeClass const *, std::string> returnWeapons;

} // namespace

void Read_Return_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ReturnWeapon")) {
		return;
	}
	char value[0x40];
	ini->ReadString(type->ID, "ReturnWeapon", "", value, sizeof(value));
	std::string const name(value);
	if (name.empty() || name == "none" || name == "<none>") {
		returnWeapons.erase(type);
	} else {
		returnWeapons[type] = name;
	}
}

bool Return_Weapon(BulletClass * bullet, CoordStruct const & coords)
{
	if (!In_Series() || returnWeapons.empty() || bullet == nullptr || bullet->Type == nullptr) {
		return false;
	}
	auto const found = returnWeapons.find(bullet->Type);
	if (found == returnWeapons.end()) {
		return false;
	}
	TechnoClass * const firer = bullet->Owner; // +0xB0
	if (firer == nullptr || !firer->IsAlive) {
		return false;
	}
	int const index = WeaponTypeClass::FindIndex(found->second.c_str());
	WeaponTypeClass * const weapon = index >= 0 ? WeaponTypeClass::Array.Items[index] : nullptr;
	if (weapon == nullptr || weapon->Projectile == nullptr) {
		return false;
	}
	BulletClass * const back = weapon->Projectile->CreateBullet(firer, firer, weapon->Damage, weapon->Warhead,
		weapon->Speed, weapon->Bright);
	if (back == nullptr) {
		return false;
	}
	back->SetWeaponType(weapon);
	CoordStruct to{};
	firer->GetCoords(&to);
	double const dx = static_cast<double>(to.X - coords.X);
	double const dy = static_cast<double>(to.Y - coords.Y);
	double const dz = static_cast<double>(to.Z - coords.Z);
	double const length = std::sqrt(dx * dx + dy * dy + dz * dz);
	double const scale = length > 0.0 ? static_cast<double>(weapon->Speed) / length : 0.0;
	back->MoveTo(coords, Vector3D<double>{dx * scale, dy * scale, dz * scale}); // slot 124
	if (weapon->IsLaser) {
		firer->CreateLaser(firer, 0, weapon, coords);
	}
	if (weapon->IsElectricBolt) {
		firer->CreateEBolt(firer, weapon, coords);
	}
	return true;
}

void Reset_Return_Keys()
{
	returnWeapons.clear();
}

} // namespace Delta4
} // namespace Library
