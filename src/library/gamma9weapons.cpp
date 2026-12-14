// Library Gamma 9 (Ares 0.D): the Iron Curtain's and force shield's hit
// flash ([AudioVisual] IronCurtainFlash=, [Warhead] IronCurtain.Flash=;
// new/warheads/ironcurtain) and the target's health in a temporal warp
// ([Warhead] Temporal.HealthFactor=; new/warheads/temporal); gamma9.h.
// Abductor.Temporal= is Gamma 2's abductor (gamma2abductor.cpp), the
// death bombs Gamma 1's bombs (gamma1bombs.cpp).

#include "library/gamma9.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma9 {

namespace {

struct WarheadKeys
{
	int Flash = -1;            // IronCurtain.Flash= (-1 not given)
	double HealthFactor = 0.0; // Temporal.HealthFactor=
};
std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;
bool Flashes = true; // [AudioVisual] IronCurtainFlash=

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? &found->second : nullptr;
}

} // namespace

void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "IronCurtain.Flash") && !ini->Exists(section, "Temporal.HealthFactor")) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	if (ini->Exists(section, "IronCurtain.Flash")) {
		keys.Flash = ini->ReadBool(section, "IronCurtain.Flash", keys.Flash == 1) ? 1 : 0;
	}
	double const factor = ini->ReadDouble(section, "Temporal.HealthFactor", keys.HealthFactor);
	keys.HealthFactor = factor < 0.0 ? 0.0 : (factor > 1.0 ? 1.0 : factor);
}

void Read_Warhead_General(CCINIClass * ini)
{
	if (In_Series() && ini != nullptr) {
		Flashes = ini->ReadBool("AudioVisual", "IronCurtainFlash", Flashes);
	}
}

bool Curtain_Flash(WarheadTypeClass const * warhead)
{
	if (!In_Series()) {
		return true;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->Flash != -1 ? keys->Flash == 1 : Flashes;
}

int Warp_Remaining(TechnoClass * owner, TechnoClass const * target, int warp)
{
	if (!In_Series() || owner == nullptr || target == nullptr) {
		return warp;
	}
	// The temporal weapon at work: the owner's against nothing (as
	// TemporalClass::Update steps it).
	WeaponStruct const * const weapon = owner->GetWeapon(owner->SelectWeapon(nullptr));
	WarheadKeys const * const keys = weapon != nullptr && weapon->WeaponType != nullptr
		? Keys_Of(weapon->WeaponType->Warhead)
		: nullptr;
	if (keys == nullptr || keys->HealthFactor <= 0.0) {
		return warp;
	}
	double const health = target->GetHealthPercentage();
	double const lost = health < 0.0 ? 1.0 : (health > 1.0 ? 0.0 : 1.0 - health);
	double const share = FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(keys->HealthFactor, lost));
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(warp), share));
}

void Reset_Weapons()
{
	Warheads.clear();
	Flashes = true;
}

} // namespace Gamma9
} // namespace Library
