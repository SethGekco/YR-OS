// Library Delta 6 (Phobos 0.5): "Updateable firing anim"; delta6.h.
//
// [AudioVisual] FiringAnim.Update= (no) and [Weapon] Anim.Update= (by it):
// a muzzle flash a techno's weapon makes from its facing list
// (TechnoClass::Fire: the eight Anim= entries by facing, else the first,
// or Ares's 16 or 32) follows the firer while it plays (AnimClass::
// Update): it becomes the entry for the firer's facing now and moves to
// the muzzle (the weapon's FLH for the burst that fired) where it is now.
// Gamma's (Ares's) attachment keeps it on the firer as it moves; a
// building's flash is not attached and is left, as gamemd's.
// Modelled: only a flash still showing the type this last gave it is
// changed, so one that [Animation] Next= moved on is left to end (the page
// warns the two fight and the animation never ends); the frame and timing
// are kept; an occupant's or an open-topped transport's flash is left;
// UseCenterCoordsIfAttached= keeps it at the centre.

#include "library/delta6.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/gamma7.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Flash
{
	TechnoClass * Firer;
	WeaponTypeClass const * Weapon;
	int WeaponIndex;
	int Burst;
	AnimTypeClass * Shown;
};

bool globalUpdate = false;
std::unordered_map<WeaponTypeClass const *, bool> byWeapon;
std::unordered_map<AnimClass const *, Flash> flashes;

bool Updates(WeaponTypeClass const * weapon)
{
	auto const found = byWeapon.find(weapon);
	return found != byWeapon.end() ? found->second : globalUpdate;
}

// TechnoClass::Fire's choice by facing (with Ares's longer lists).
AnimTypeClass * Facing_Type(TechnoClass * techno, WeaponTypeClass const * weapon)
{
	AnimTypeClass * flash = nullptr;
	if (weapon->Anim.Count == 8) {
		DirStruct facing;
		techno->GetRealFacing(&facing);
		unsigned const index = (((((static_cast<unsigned>(facing.Raw) >> 12) + 1) >> 1) & 7) + 1) % 8;
		flash = weapon->Anim.Items[index];
	} else if (weapon->Anim.Count > 0) {
		flash = weapon->Anim.Items[0];
	}
	return Gamma7::Facing_Flash(techno, weapon, flash);
}

} // namespace

void Read_Firing_Anim_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	globalUpdate = ini->ReadBool("AudioVisual", "FiringAnim.Update", globalUpdate);
}

void Read_Firing_Anim_Weapon(WeaponTypeClass * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr || !ini->Exists(weapon->ID, "Anim.Update")) {
		return;
	}
	byWeapon[weapon] = ini->ReadBool(weapon->ID, "Anim.Update", Updates(weapon));
}

void Firing_Anim(TechnoClass * techno, WeaponTypeClass const * weapon, int weaponIndex, AnimClass * anim)
{
	if (!In_Series() || techno == nullptr || weapon == nullptr || anim == nullptr || !Updates(weapon)
		|| anim->OwnerObject != techno || anim->Type == nullptr || anim->Type != Facing_Type(techno, weapon)) {
		return;
	}
	// The burst that fired: Fire has counted it on by now.
	int const burst = weapon->Burst > 0 ? (techno->CurrentBurstIndex + weapon->Burst - 1) % weapon->Burst : 0;
	flashes[anim] = Flash{techno, weapon, weaponIndex, burst, anim->Type};
}

void Update_Firing_Anim(AnimClass * anim)
{
	if (flashes.empty()) {
		return;
	}
	auto const found = flashes.find(anim);
	if (found == flashes.end()) {
		return;
	}
	Flash & flash = found->second;
	TechnoClass * const firer = flash.Firer;
	if (!In_Series() || anim->OwnerObject != firer || anim->Type != flash.Shown || !firer->IsAlive) {
		flashes.erase(found);
		return;
	}
	AnimTypeClass * const now = Facing_Type(firer, flash.Weapon);
	if (now != nullptr && now != anim->Type) {
		anim->Type = now;
		flash.Shown = now;
	}
	if (Delta3::Center_Attached(anim->Type)) {
		return;
	}
	int const saved = firer->CurrentBurstIndex;
	firer->CurrentBurstIndex = flash.Burst;
	CoordStruct muzzle;
	firer->GetFLH(&muzzle, flash.WeaponIndex, CoordStruct{0, 0, 0});
	firer->CurrentBurstIndex = saved;
	CoordStruct theirs;
	firer->GetCoords(&theirs);
	anim->SetLocation(CoordStruct{muzzle.X - theirs.X, muzzle.Y - theirs.Y, muzzle.Z - theirs.Z});
}

void Forget_Firing_Anim(AnimClass const * anim)
{
	if (!flashes.empty()) {
		flashes.erase(anim);
	}
}

void Reset_Firing_Anim()
{
	globalUpdate = false;
	byWeapon.clear();
	flashes.clear();
}

} // namespace Delta6
} // namespace Library
