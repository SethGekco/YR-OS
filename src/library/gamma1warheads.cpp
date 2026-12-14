#include "library/gamma1.h"

#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "ini/iniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 1's warhead keys "Iron Curtain
// Effect" (IronCurtain.Duration=), "Customizable WarpAway"
// (Temporal.WarpAway=), "Ion Cannon Ripple Effect" (Ripple.Radius=),
// "Deployed Infantry Damage multiplier" (Deployed.Damage=) and
// "AffectsEnemies" (AffectsEnemies=); gamma1.h.

namespace Library {
namespace Gamma1 {

namespace {

struct WarheadKeys
{
	int IronCurtain = 0;              // IronCurtain.Duration= (0 none)
	AnimTypeClass * WarpAway = nullptr; // Temporal.WarpAway=
	int Ripple = 0;                   // Ripple.Radius= (0 none)
	double Deployed = 1.0;            // Deployed.Damage=
	bool AffectsEnemies = true;       // AffectsEnemies=
};
std::unordered_map<std::string, WarheadKeys> Warheads; // by the warhead's ID, upper case

// The ripples made, with their radius, while they last.
std::unordered_map<IonBlastClass const *, int> Ripples;

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return out;
}

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = Warheads.find(Upper(warhead->ID));
	return found != Warheads.end() ? &found->second : nullptr;
}

} // namespace

void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	WarheadKeys & keys = Warheads[Upper(section)];
	keys.IronCurtain = ini->ReadInteger(section, "IronCurtain.Duration", keys.IronCurtain);
	char value[0x40];
	if (ini->ReadString(section, "Temporal.WarpAway", "", value, sizeof(value)) != 0) {
		keys.WarpAway = AnimTypeClass::FindOrAllocate(value);
	}
	keys.Ripple = ini->ReadInteger(section, "Ripple.Radius", keys.Ripple);
	// Gamma 2 (0.2p2): spelled Damage.Deployed.
	keys.Deployed = ini->ReadDouble(section, Gamma_Series() >= 2 ? "Damage.Deployed" : "Deployed.Damage", keys.Deployed);
	keys.AffectsEnemies = ini->ReadBool(section, "AffectsEnemies", keys.AffectsEnemies);
}

int Iron_Curtain_Duration(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr ? keys->IronCurtain : 0;
}

void Curtain(TechnoClass * techno, int duration, HouseClass * house)
{
	if (techno == nullptr || duration == 0) {
		return;
	}
	if (techno->IsIronCurtained()) {
		// Longer or shorter by `duration` from now on: the frames left made
		// `left + duration`, at most none.
		int const left = techno->IronCurtainTimer.GetTimeLeft();
		int next = left + duration;
		if (next < 0) {
			next = 0;
		}
		techno->IronCurtainTimer.TimeLeft += next - left;
	} else if (duration > 0) {
		techno->IronCurtain(duration, house, false);
	}
}

void Make_Ripple(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	// Gamma 11 (Ares 2.0) renamed the key IonCannon.Ripple=.
	if (keys == nullptr || keys->Ripple <= 0 || Gamma11::In_Series()) {
		return;
	}
	IonBlastClass * const blast = new IonBlastClass(coords);
	blast->DisableIonBeam = 1; // the ripple drawn, no strike and no shove
	Ripples[blast] = keys->Ripple;
}

bool Ripple_Done(IonBlastClass const * blast)
{
	if (blast == nullptr || Ripples.empty()) {
		return false;
	}
	auto const found = Ripples.find(blast);
	return found != Ripples.end() && blast->Lifetime >= found->second;
}

void Forget_Ripple(IonBlastClass const * blast)
{
	Ripples.erase(blast);
}

AnimTypeClass * Warp_Away(TechnoClass * owner, AnimTypeClass * type)
{
	if (owner == nullptr || !In_Series()) {
		return type;
	}
	WeaponTypeClass const * const weapon = owner->GetWeapon(owner->SelectWeapon(nullptr))->WeaponType;
	WarheadKeys const * const keys = weapon != nullptr ? Keys_Of(weapon->Warhead) : nullptr;
	return keys != nullptr && keys->WarpAway != nullptr ? keys->WarpAway : type;
}

int Deployed_Damage(InfantryClass const * infantry, WarheadTypeClass const * warhead, int damage)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->Deployed == 1.0 || infantry == nullptr || !infantry->IsDeployed()) {
		return damage;
	}
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), keys->Deployed));
}

bool Spares_Enemy(WarheadTypeClass const * warhead, HouseClass const * attacker, HouseClass const * victim)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->AffectsEnemies || attacker == nullptr || victim == nullptr) {
		return false;
	}
	return attacker != victim && !attacker->IsAlliedWith(victim);
}

void Reset_Warheads()
{
	Warheads.clear();
	Ripples.clear();
}

} // namespace Gamma1
} // namespace Library
