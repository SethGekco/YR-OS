#include "library/gamma4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>
#include <unordered_set>
#include <vector>

// Not game functions: library Gamma 4, Ares 0.4: AttachEffect; gamma4.h.

namespace Library {
namespace Gamma4 {

namespace {

struct EffectKeys
{
	AnimTypeClass * Anim = nullptr;   // AttachEffect.Animation=
	int Duration = 0;                 // .Duration= (frames; -1 for ever)
	bool TemporalHidesAnim = false;   // .TemporalHidesAnim=
	double Speed = 1.0;               // .SpeedMultiplier=
	double Armor = 1.0;               // .ArmorMultiplier=
	double Firepower = 1.0;           // .FirepowerMultiplier=
	bool Cloakable = false;           // .Cloakable=
	int Delay = 0;                    // .Delay= (TechnoTypes)
	bool Cumulative = false;          // .Cumulative= (Warheads)
	bool AnimReset = false;           // .AnimResetOnReapply= (Warheads)
	bool ForceDecloak = false;        // .ForceDecloak= (Gamma 5)
	bool DiscardOnEntry = false;      // .DiscardOnEntry= (Gamma 5)
	double Rof = 1.0;                 // .ROFMultiplier= (Gamma 11)
};

bool Is_Default(EffectKeys const & keys)
{
	EffectKeys const plain;
	return keys.Anim == plain.Anim && keys.Duration == plain.Duration && keys.TemporalHidesAnim == plain.TemporalHidesAnim
		&& keys.Speed == plain.Speed && keys.Armor == plain.Armor && keys.Firepower == plain.Firepower
		&& keys.Cloakable == plain.Cloakable && keys.Delay == plain.Delay && keys.Cumulative == plain.Cumulative
		&& keys.AnimReset == plain.AnimReset && keys.ForceDecloak == plain.ForceDecloak
		&& keys.DiscardOnEntry == plain.DiscardOnEntry && keys.Rof == plain.Rof;
}

std::unordered_map<TechnoTypeClass const *, EffectKeys> Own;          // a type's effect on its own units
std::unordered_map<WarheadTypeClass const *, EffectKeys> FromWarheads; // a warhead's on what it reaches

struct Active
{
	EffectKeys Keys;
	void const * Source = nullptr; // the type or the warhead
	bool Owned = false;            // the unit's own type's
	int Left = 0;                  // frames left; -1 for ever
	HouseClass * House = nullptr;  // the animation's owner
	AnimClass * Anim = nullptr;
};

struct Host
{
	std::vector<Active> Effects;
	bool OwnStarted = false; // the type's own effect was started once
	int Delay = 0;           // frames before the type's own effect is renewed
	bool Waited = false;     // Gamma 8's AttachEffect.InitialDelay= set
	double Speed = 1.0;      // the products of the effects at work
	double Armor = 1.0;
	double Firepower = 1.0;
	double Rof = 1.0;
	int Cloaks = 0;          // effects at work with Cloakable=yes
	bool WasCloakable = false;
};

std::unordered_map<TechnoClass const *, Host> Hosts;
std::unordered_set<AnimClass const *> EffectAnims; // the effects' animations alive

void Read_Keys(EffectKeys & keys, INIClass * ini, char const * section, bool techno)
{
	char value[0x40];
	if (ini->ReadString(section, "AttachEffect.Animation", "", value, sizeof(value)) > 0) {
		keys.Anim = Platform_Stricmp(value, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(value);
	}
	keys.Duration = ini->ReadInteger(section, "AttachEffect.Duration", keys.Duration);
	keys.TemporalHidesAnim = ini->ReadBool(section, "AttachEffect.TemporalHidesAnim", keys.TemporalHidesAnim);
	keys.Speed = ini->ReadDouble(section, "AttachEffect.SpeedMultiplier", keys.Speed);
	// Modelled: an armour multiplier of 0 or less is not taken (the
	// damage is divided by it).
	double const armor = ini->ReadDouble(section, "AttachEffect.ArmorMultiplier", keys.Armor);
	keys.Armor = armor > 0.0 ? armor : keys.Armor;
	keys.Firepower = ini->ReadDouble(section, "AttachEffect.FirepowerMultiplier", keys.Firepower);
	keys.Cloakable = ini->ReadBool(section, "AttachEffect.Cloakable", keys.Cloakable);
	if (techno) {
		keys.Delay = ini->ReadInteger(section, "AttachEffect.Delay", keys.Delay);
	} else {
		keys.Cumulative = ini->ReadBool(section, "AttachEffect.Cumulative", keys.Cumulative);
		keys.AnimReset = ini->ReadBool(section, "AttachEffect.AnimResetOnReapply", keys.AnimReset);
	}
	if (Gamma_Series() >= 5) {
		// Gamma 5 (0.5).
		keys.ForceDecloak = ini->ReadBool(section, "AttachEffect.ForceDecloak", keys.ForceDecloak);
		keys.DiscardOnEntry = ini->ReadBool(section, "AttachEffect.DiscardOnEntry", keys.DiscardOnEntry);
	}
	if (Gamma_Series() >= 11) {
		// Gamma 11 (2.0).
		keys.Rof = ini->ReadDouble(section, "AttachEffect.ROFMultiplier", keys.Rof);
	}
}

template <class Type>
void Read_Into(std::unordered_map<Type const *, EffectKeys> & map, Type const * type, INIClass * ini, bool techno)
{
	// Read afresh with the rules; a game mode's or a map's keys go on top.
	if (ini == CCINIClass::INI_Rules) {
		map.erase(type);
	}
	auto const found = map.find(type);
	EffectKeys keys = found != map.end() ? found->second : EffectKeys();
	Read_Keys(keys, ini, type->ID, techno);
	if (found != map.end()) {
		found->second = keys;
	} else if (!Is_Default(keys)) {
		map.emplace(type, keys);
	}
}

void Products(Host & host)
{
	host.Speed = 1.0;
	host.Armor = 1.0;
	host.Firepower = 1.0;
	host.Rof = 1.0;
	for (Active const & effect : host.Effects) {
		host.Speed = FPU::Chop_Multiply(host.Speed, effect.Keys.Speed);
		host.Armor = FPU::Chop_Multiply(host.Armor, effect.Keys.Armor);
		host.Firepower = FPU::Chop_Multiply(host.Firepower, effect.Keys.Firepower);
		host.Rof = FPU::Chop_Multiply(host.Rof, effect.Keys.Rof);
	}
}

void Kill_Anim(Active & effect)
{
	if (effect.Anim != nullptr) {
		EffectAnims.erase(effect.Anim);
		if (effect.Anim->IsAlive) {
			effect.Anim->UnInit(); // its PointerExpired forgets it
		}
		effect.Anim = nullptr;
	}
}

// The animation is kept to two loops left, so it loops while the effect
// lasts and ends within two loops of being forgotten (a loaded game).
void Show(TechnoClass * techno, Active & effect)
{
	bool const shown = effect.Keys.Anim != nullptr && techno->IsOnMap && !techno->InLimbo && techno->CloakState == 0
		&& !(effect.Keys.TemporalHidesAnim && (techno->TemporalTargetingMe != nullptr || techno->BeingWarpedOut));
	if (!shown) {
		Kill_Anim(effect);
		return;
	}
	if (effect.Anim == nullptr) {
		CoordStruct where;
		techno->GetCoords(&where); // slot 18
		AnimClass * const anim = new AnimClass(effect.Keys.Anim, where, 0, 1, 0x600, 0, false);
		if (anim == nullptr) {
			return;
		}
		anim->SetOwnerObject(techno);
		anim->Owner = effect.House;
		effect.Anim = anim;
		EffectAnims.insert(anim);
	}
	if (effect.Anim->RemainingIterations < 2) {
		effect.Anim->RemainingIterations = 2;
	}
}

void Start(TechnoClass * techno, Host & host, EffectKeys const & keys, void const * source, bool owned, HouseClass * house)
{
	Active effect;
	effect.Keys = keys;
	effect.Source = source;
	effect.Owned = owned;
	effect.Left = keys.Duration;
	effect.House = house;
	if (keys.Cloakable && host.Cloaks++ == 0) {
		host.WasCloakable = techno->Cloakable;
		techno->Cloakable = true; // +0x3D2, as a crate's cloak
	}
	if (keys.ForceDecloak && Gamma_Series() >= 5) {
		// Gamma 5 (0.5): AttachEffect.ForceDecloak=.
		techno->Uncloak(false);
	}
	host.Effects.push_back(effect);
	Products(host);
	Show(techno, host.Effects.back());
}

void End(TechnoClass * techno, Host & host, std::size_t index)
{
	Active & effect = host.Effects[index];
	Kill_Anim(effect);
	if (effect.Keys.Cloakable && --host.Cloaks == 0) {
		// Modelled: back to what it was (a crate's cloak taken meanwhile
		// goes with it).
		techno->Cloakable = host.WasCloakable;
	}
	host.Effects.erase(host.Effects.begin() + static_cast<std::ptrdiff_t>(index));
	Products(host);
}

bool Within(TechnoClass * techno, CellStruct centre, int spread)
{
	int const square = spread * spread;
	auto const near = [&](CellStruct cell) {
		int const dx = cell.X - centre.X;
		int const dy = cell.Y - centre.Y;
		return dx * dx + dy * dy <= square;
	};
	CellStruct buffer;
	CellStruct const here = *techno->GetMapCoords(&buffer);
	if (techno->WhatAmI() != AbstractType::Building) {
		return near(here);
	}
	for (CellStruct const * offset = static_cast<BuildingClass *>(techno)->GetFoundationData(false);
		 offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		if (near(CellStruct{static_cast<short>(here.X + offset->X), static_cast<short>(here.Y + offset->Y)})) {
			return true;
		}
	}
	return false;
}

void Attach(TechnoClass * techno, EffectKeys const & keys, WarheadTypeClass const * warhead, HouseClass * house)
{
	Host & host = Hosts[techno];
	if (!keys.Cumulative) {
		for (Active & effect : host.Effects) {
			if (effect.Source == warhead) {
				// One at a time: the one at work starts again.
				effect.Left = keys.Duration;
				effect.House = house;
				if (keys.ForceDecloak && Gamma_Series() >= 5) {
					techno->Uncloak(false);
				}
				if (keys.AnimReset) {
					Kill_Anim(effect);
					Show(techno, effect);
				}
				return;
			}
		}
	}
	Start(techno, host, keys, warhead, false, house);
}

} // namespace

void Read_Effect(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	Read_Into(Own, type, ini, true);
}

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	Read_Into(FromWarheads, warhead, ini, false);
}

void Apply_Effects(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer)
{
	if (FromWarheads.empty() || !In_Series() || warhead == nullptr) {
		return;
	}
	auto const found = FromWarheads.find(warhead);
	if (found == FromWarheads.end() || found->second.Duration == 0) {
		return;
	}
	EffectKeys const keys = found->second;
	HouseClass * const house = firer != nullptr ? firer->Owner : nullptr;
	CellStruct const centre{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	int const spread = FPU::Ftol(warhead->CellSpread);
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->Health <= 0) {
			continue;
		}
		if (!Within(techno, centre, spread)) {
			continue;
		}
		// Modelled: as the Gamma 1 warheads, allies only with
		// AffectsAllies=yes, and nothing at a Verses of 0%.
		if (house != nullptr && techno->Owner != nullptr && !warhead->AffectsAllies
			&& (house == techno->Owner || house->IsAlliedWith(techno->Owner))) {
			continue;
		}
		TechnoTypeClass const * const type = techno->GetTechnoType();
		if (type == nullptr || Gamma1::Verse(warhead, type->Armor) == 0.0) {
			continue;
		}
		// Gamma 10 (0.E): AttachEffect.PenetratesIronCurtain=.
		if (Gamma10::Effect_Blocked(warhead, techno)) {
			continue;
		}
		Attach(techno, keys, warhead, house != nullptr ? house : techno->Owner);
	}
}

void Update_Effects(TechnoClass * techno)
{
	if (Hosts.empty() && Own.empty()) {
		return;
	}
	if (!In_Series()) {
		return;
	}
	EffectKeys const * own = nullptr;
	if (!Own.empty()) {
		auto const found = Own.find(techno->GetTechnoType());
		if (found != Own.end() && found->second.Duration != 0) {
			own = &found->second;
		}
	}
	auto at = Hosts.find(techno);
	if (at == Hosts.end()) {
		if (own == nullptr) {
			return;
		}
		at = Hosts.emplace(techno, Host()).first;
	}
	Host & host = at->second;
	// As an Ivan bomb's: no time passes in a transport or under a
	// temporal weapon.
	bool const frozen = techno->InLimbo || techno->TemporalTargetingMe != nullptr || techno->BeingWarpedOut;
	for (std::size_t i = 0; i < host.Effects.size();) {
		Active & effect = host.Effects[i];
		if (!frozen && effect.Left > 0 && --effect.Left == 0) {
			bool const owned = effect.Owned;
			End(techno, host, i);
			if (owned && own != nullptr) {
				host.Delay = own->Delay;
			}
			continue;
		}
		Show(techno, host.Effects[i]);
		++i;
	}
	if (own != nullptr && !frozen) {
		bool working = false;
		for (Active const & effect : host.Effects) {
			working = working || effect.Owned;
		}
		if (!working) {
			if (!host.OwnStarted) {
				// Gamma 8 (Ares 0.C): AttachEffect.InitialDelay= frames
				// first (none before the series).
				if (!host.Waited) {
					host.Waited = true;
					host.Delay = Gamma8::Initial_Effect_Delay(techno->GetTechnoType());
				}
				if (host.Delay <= 0) {
					host.OwnStarted = true;
					Start(techno, host, *own, techno->GetTechnoType(), true, techno->Owner);
				} else {
					--host.Delay;
				}
			} else if (own->Delay >= 0) {
				// AttachEffect.Delay=: renewed that many frames after it
				// ends; never when negative.
				if (host.Delay <= 0) {
					Start(techno, host, *own, techno->GetTechnoType(), true, techno->Owner);
				} else {
					--host.Delay;
				}
			}
		}
	}
	if (host.Effects.empty() && own == nullptr) {
		Hosts.erase(at);
	}
}

// Delta 4's attached effects (Phobos 0.4) multiply in here too, so
// every place Gamma 4's multipliers reach takes theirs.
double Effect_Speed(TechnoClass const * techno)
{
	double const attached = Delta4::Attached_Speed(techno);
	if (Hosts.empty()) {
		return attached;
	}
	auto const found = Hosts.find(techno);
	double const own = found != Hosts.end() ? found->second.Speed : 1.0;
	return attached == 1.0 ? own : FPU::Chop_Multiply(own, attached);
}

double Effect_Armor(TechnoClass const * techno)
{
	if (Hosts.empty()) {
		return 1.0;
	}
	auto const found = Hosts.find(techno);
	return found != Hosts.end() ? found->second.Armor : 1.0;
}

double Effect_Firepower(TechnoClass const * techno)
{
	double const attached = Delta4::Attached_Firepower(techno);
	if (Hosts.empty()) {
		return attached;
	}
	auto const found = Hosts.find(techno);
	double const own = found != Hosts.end() ? found->second.Firepower : 1.0;
	return attached == 1.0 ? own : FPU::Chop_Multiply(own, attached);
}

int Effect_Rof(TechnoClass const * techno, int rof)
{
	double const attached = Delta4::Attached_Rof(techno);
	auto const found = Hosts.empty() ? Hosts.end() : Hosts.find(techno);
	double const own = found != Hosts.end() ? found->second.Rof : 1.0;
	double const product = attached == 1.0 ? own : FPU::Chop_Multiply(own, attached);
	if (product == 1.0) {
		return rof;
	}
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(rof), product));
}

int Effect_Count(TechnoClass const * techno)
{
	auto const found = Hosts.find(techno);
	return found != Hosts.end() ? static_cast<int>(found->second.Effects.size()) : 0;
}

AnimClass * Effect_Anim(TechnoClass const * techno, int index)
{
	auto const found = Hosts.find(techno);
	if (found == Hosts.end() || index < 0 || static_cast<std::size_t>(index) >= found->second.Effects.size()) {
		return nullptr;
	}
	return found->second.Effects[static_cast<std::size_t>(index)].Anim;
}

void Discard_On_Entry(TechnoClass * techno)
{
	if (Hosts.empty() || Gamma_Series() < 5) {
		return;
	}
	auto const at = Hosts.find(techno);
	if (at == Hosts.end()) {
		return;
	}
	Host & host = at->second;
	auto const found = Own.find(techno->GetTechnoType());
	EffectKeys const * const own = found != Own.end() ? &found->second : nullptr;
	for (std::size_t i = 0; i < host.Effects.size();) {
		if (!host.Effects[i].Keys.DiscardOnEntry) {
			++i;
			continue;
		}
		bool const owned = host.Effects[i].Owned;
		End(techno, host, i);
		if (owned && own != nullptr) {
			// The type's own is renewed as after it ends.
			host.Delay = own->Delay;
		}
	}
}

void Forget_Effects(TechnoClass const * techno)
{
	if (Hosts.empty()) {
		return;
	}
	auto const found = Hosts.find(techno);
	if (found == Hosts.end()) {
		return;
	}
	// The unit is going: its animations end with their loop (nothing is
	// removed while the game deletes its objects).
	for (Active & effect : found->second.Effects) {
		if (effect.Anim != nullptr) {
			EffectAnims.erase(effect.Anim);
			effect.Anim->RemainingIterations = 0;
			effect.Anim = nullptr;
		}
	}
	Hosts.erase(found);
}

void Forget_Anim(AnimClass const * anim)
{
	if (EffectAnims.empty() || EffectAnims.erase(anim) == 0) {
		return;
	}
	for (auto & [techno, host] : Hosts) {
		for (Active & effect : host.Effects) {
			if (effect.Anim == anim) {
				effect.Anim = nullptr;
			}
		}
	}
}

void Effects_Cleared()
{
	Hosts.clear();
	EffectAnims.clear();
}

void Reset_Effects()
{
	Own.clear();
	FromWarheads.clear();
	Effects_Cleared();
}

} // namespace Gamma4
} // namespace Library
