// Library Delta 6 (Phobos 0.5): "Toggle per-target warhead effects apply
// timing"; delta6.h.
//
// [CombatDamage] ApplyPerTargetEffectsOnDetonate= (yes) and the warhead's
// own (the rule's when not given). No: the Phobos warhead effects that go
// on each target (Delta 2's Detonated: the shield keys, ConvertN.*=,
// AttachEffect.*=, BuildingSell=, BuildingUndeploy=, RemoveDisguise=,
// RemoveMindControl=, Crit.*) are not applied where the warhead goes off
// but on each techno it hurts, in TechnoClass::ReceiveDamage, so damage
// with no projectile (particles, radiation, a generic warhead) applies
// them too, and whatever turns the damage away (DamageSelf=, AffectsAllies=,
// the Iron Curtain, Immune= and the rest) keeps them off. A building a
// CellSpread= warhead hurts more than once gets them more than once.
//
// Modelled: they go on once the hit got through to the object's own damage
// (ObjectClass::ReceiveDamage, an Immune= type's not; a heal and a hit of
// 0 too) or a shield took it, while the techno is still alive after it; a
// techno they kill (a critical hit) ends the hit as PostMortem. A
// critical hit's damage with the same warhead on the same techno applies
// them no second time.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

bool onDetonate = true; // [CombatDamage] ApplyPerTargetEffectsOnDetonate=
std::unordered_map<WarheadTypeClass const *, bool> warheads;
// The hits applying them now (the techno and the warhead).
std::vector<std::pair<TechnoClass const *, WarheadTypeClass const *>> applying;

} // namespace

void Read_Per_Target_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	onDetonate = ini->ReadBool("CombatDamage", "ApplyPerTargetEffectsOnDetonate", onDetonate);
}

void Read_Per_Target_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr
		|| !ini->Exists(warhead->ID, "ApplyPerTargetEffectsOnDetonate")) {
		return;
	}
	auto const found = warheads.find(warhead);
	warheads[warhead] = ini->ReadBool(warhead->ID, "ApplyPerTargetEffectsOnDetonate",
		found != warheads.end() ? found->second : onDetonate);
}

bool Effects_On_Damage(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return false;
	}
	auto const found = warheads.find(warhead);
	return !(found != warheads.end() ? found->second : onDetonate);
}

DamageState Damage_Effects(TechnoClass * techno, WarheadTypeClass * warhead, ObjectClass * attacker, HouseClass * house,
	bool ignoreDefenses, DamageState result)
{
	if (techno == nullptr || !Effects_On_Damage(warhead) || !techno->IsAlive || techno->Health <= 0) {
		return result;
	}
	if (!ignoreDefenses && techno->GetType()->Immune) {
		return result;
	}
	std::pair<TechnoClass const *, WarheadTypeClass const *> const hit{techno, warhead};
	if (std::find(applying.begin(), applying.end(), hit) != applying.end()) {
		return result;
	}
	TechnoClass * const firer = attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker) : nullptr;
	HouseClass * const by = house != nullptr ? house : (firer != nullptr ? firer->Owner : nullptr);
	applying.push_back(hit);
	Delta2::Damage_Effects(warhead, techno, firer, by);
	applying.erase(std::find(applying.begin(), applying.end(), hit));
	if (!techno->IsAlive) {
		return DamageState::PostMortem;
	}
	return result;
}

void Reset_Per_Target()
{
	onDetonate = true;
	warheads.clear();
	applying.clear();
}

} // namespace Delta6
} // namespace Library
