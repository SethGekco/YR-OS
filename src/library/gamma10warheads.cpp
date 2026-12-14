// Library Gamma 10 (Ares 0.E): the warheads' durations, Sonar.Duration=,
// Flash.Duration=, NukeFlash.Duration= and DisableWeapons.Duration=
// (new/warheads), and AttachEffect.PenetratesIronCurtain=
// (new/attacheffect; gamma10.h).

#include "library/gamma10.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "runtime/fpu.h"
#include "super/nukeflash.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma10 {

namespace {

struct WarheadKeys
{
	int Sonar = 0;
	int Flash = 0;
	int NukeFlash = -1; // -1: not given (30 for the warhead named NUKE, 0 otherwise)
	int Disable = 0;
	bool Penetrates = false; // AttachEffect.PenetratesIronCurtain=
};
std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;
std::unordered_map<int, int> SonarHeld;  // UniqueID: the frame the hold ends
std::unordered_map<int, int> Disabled;   // UniqueID: the frame the weapons come back

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (warhead == nullptr || Warheads.empty()) {
		return nullptr;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? &found->second : nullptr;
}

// Whether `techno` stands on a cell within `spread` cells of `centre`
// (a building on any of its cells), as Gamma 1's warheads ask.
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

void Hold(std::unordered_map<int, int> & map, TechnoClass const * techno, int frames)
{
	int const until = Unsorted::CurrentFrame + frames;
	auto const found = map.find(techno->UniqueID);
	if (found == map.end() || found->second < until) {
		map[techno->UniqueID] = until;
	}
}

bool Held(std::unordered_map<int, int> const & map, TechnoClass const * techno)
{
	if (map.empty() || techno == nullptr) {
		return false;
	}
	auto const found = map.find(techno->UniqueID);
	return found != map.end() && Unsorted::CurrentFrame < found->second;
}

} // namespace

void Read_Warhead_Durations(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "Sonar.Duration") && !ini->Exists(section, "Flash.Duration")
		&& !ini->Exists(section, "NukeFlash.Duration") && !ini->Exists(section, "DisableWeapons.Duration")
		&& !ini->Exists(section, "AttachEffect.PenetratesIronCurtain")) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	keys.Sonar = ini->ReadInteger(section, "Sonar.Duration", keys.Sonar);
	keys.Flash = ini->ReadInteger(section, "Flash.Duration", keys.Flash);
	keys.NukeFlash = ini->ReadInteger(section, "NukeFlash.Duration", keys.NukeFlash);
	keys.Disable = ini->ReadInteger(section, "DisableWeapons.Duration", keys.Disable);
	keys.Penetrates = ini->ReadBool(section, "AttachEffect.PenetratesIronCurtain", keys.Penetrates);
}

int Nuke_Flash_Duration(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr) {
		return -1;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys != nullptr && keys->NukeFlash >= 0) {
		return keys->NukeFlash;
	}
	return warhead->IsNamed("NUKE") ? 30 : 0;
}

bool Flash_Nuke(WarheadTypeClass const * warhead)
{
	int const duration = Nuke_Flash_Duration(warhead);
	if (duration < 0) {
		return false;
	}
	if (duration > 0) {
		NukeFlash::FadeIn();
		NukeFlash::Duration = duration;
	}
	return true;
}

void Apply_Durations(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass const * firer, int damage)
{
	if (!In_Series() || warhead == nullptr) {
		return;
	}
	// The warhead named NUKE flashed where its projectile reached the
	// ground (Flash_Nuke in BulletClass's update).
	if (!warhead->IsNamed("NUKE")) {
		Flash_Nuke(warhead);
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || (keys->Sonar <= 0 && keys->Flash <= 0 && keys->Disable <= 0)) {
		return;
	}
	HouseClass const * const house = firer != nullptr ? firer->Owner : nullptr;
	CellStruct const centre{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	int const spread = FPU::Ftol(warhead->CellSpread);
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || techno->Health <= 0
			|| !Within(techno, centre, spread)) {
			continue;
		}
		// As Gamma 1's and 4's warheads: allies only with AffectsAllies=yes
		// (Gamma 11: the firer's own house with AffectsOwner=).
		if (house != nullptr && techno->Owner != nullptr && !Gamma11::Affects_House(warhead, house, techno->Owner)
			&& (house == techno->Owner || house->IsAlliedWith(techno->Owner))) {
			continue;
		}
		TechnoTypeClass const * const type = techno->GetTechnoType();
		// Gamma 11 (Ares 2.0): EffectsRequireVerses=, EffectsRequireDamage=.
		if (type == nullptr
			|| (Gamma11::In_Series() ? !Gamma11::Effect_Applies(warhead, damage, type->Armor)
									 : Gamma1::Verse(warhead, type->Armor) == 0.0)) {
			continue;
		}
		if (keys->Sonar > 0) {
			if (techno->CloakState == 1 || techno->CloakState == 2) { // cloaking, cloaked
				techno->Uncloak(false);
			}
			Hold(SonarHeld, techno, keys->Sonar);
		}
		if (keys->Flash > 0 && (Gamma11::In_Series() || damage > 0)) {
			techno->Flash(keys->Flash);
		}
		if (keys->Disable > 0) {
			Hold(Disabled, techno, keys->Disable);
		}
	}
}

bool Effect_Blocked(WarheadTypeClass const * warhead, TechnoClass const * techno)
{
	if (!In_Series() || warhead == nullptr || techno == nullptr || !techno->IsIronCurtained()) {
		return false;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys == nullptr || !keys->Penetrates;
}

bool Sonar_Holds(TechnoClass const * techno)
{
	return In_Series() && Held(SonarHeld, techno);
}

bool Weapons_Disabled(TechnoClass const * techno)
{
	return In_Series() && Held(Disabled, techno);
}

void Script_Hold(TechnoClass * techno, bool sonar, int frames)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	std::unordered_map<int, int> & map = sonar ? SonarHeld : Disabled;
	if (frames <= 0) {
		map.erase(techno->UniqueID);
		return;
	}
	if (sonar && (techno->CloakState == 1 || techno->CloakState == 2)) { // cloaking, cloaked
		techno->Uncloak(false);
	}
	map[techno->UniqueID] = Unsorted::CurrentFrame + frames;
}

void Reset_Warheads()
{
	Warheads.clear();
	SonarHeld.clear();
	Disabled.clear();
}

} // namespace Gamma10
} // namespace Library
