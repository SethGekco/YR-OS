// Library Delta 4 (Phobos 0.4): warheads that spawn powerup crates
// (docs/LIBRARIES.md "Delta 4", "Warheads spawning powerup crates");
// delta4.h.
//
// rulesmd.ini [Warhead] SpawnsCrateN.Type= (N from 0, read while given; a
// powerup by its [Powerups] name: money, unit, healbase, cloak, explosion,
// napalm, squad, darkness, reveal, armor, speed, firepower, icbm,
// invulnerability, veteran, ionstorm, gas, tiberium, pod) and
// SpawnsCrateN.Weight= (1; 0 never); SpawnsCrate.Type= and .Weight= stand
// for N 0 when that is not given. Crate_Detonated (BulletClass::Detonate,
// with Delta 3's detonation keys): one of them, picked by weight, is put
// where the warhead went off as trigger action 108 puts a crate
// (MapClass::PlacePowerupCrate: that cell, else a free one close by).
// Modelled: the pick a draw of the game's generator; a cell that already
// holds a crate gets none.

#include "library/delta4.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/powerups.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct CrateChoice
{
	int Powerup;
	int Weight;
};

std::unordered_map<WarheadTypeClass const *, std::vector<CrateChoice>> crateWarheads;

int Powerup_Named(char const * name)
{
	for (int i = 0; i < Powerups::Count; ++i) {
		if (Platform_Stricmp(name, Powerups::Effects[i]) == 0) {
			return i;
		}
	}
	return -1;
}

// SpawnsCrateN.Type (or the alias): the powerup, -1 for an unknown name,
// -2 when not given.
int Read_Type(INIClass * ini, char const * section, int n)
{
	char key[0x40];
	char value[0x40];
	std::snprintf(key, sizeof(key), "SpawnsCrate%d.Type", n);
	if (!ini->Exists(section, key)) {
		if (n != 0 || !ini->Exists(section, "SpawnsCrate.Type")) {
			return -2;
		}
		std::snprintf(key, sizeof(key), "SpawnsCrate.Type");
	}
	ini->ReadString(section, key, "", value, sizeof(value));
	return Powerup_Named(value);
}

int Read_Weight(INIClass * ini, char const * section, int n)
{
	char key[0x40];
	std::snprintf(key, sizeof(key), "SpawnsCrate%d.Weight", n);
	if (!ini->Exists(section, key) && n == 0) {
		return ini->ReadInteger(section, "SpawnsCrate.Weight", 1);
	}
	return ini->ReadInteger(section, key, 1);
}

bool Holds_Crate(CellStruct const & cell)
{
	for (Crate const & crate : MapClass::Instance.Crates) { // +0x158
		if (crate.Location.X == cell.X && crate.Location.Y == cell.Y && (cell.X != 0 || cell.Y != 0)) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Crate_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (Read_Type(ini, section, 0) == -2) {
		return;
	}
	std::vector<CrateChoice> choices;
	for (int n = 0;; ++n) {
		int const powerup = Read_Type(ini, section, n);
		if (powerup == -2) {
			break;
		}
		int const weight = Read_Weight(ini, section, n);
		if (powerup >= 0 && weight > 0) {
			choices.push_back(CrateChoice{powerup, weight});
		}
	}
	if (choices.empty()) {
		crateWarheads.erase(warhead);
	} else {
		crateWarheads[warhead] = choices;
	}
}

int Crate_Pick(WarheadTypeClass const * warhead, Randomizer & random)
{
	if (!In_Series() || warhead == nullptr || crateWarheads.empty()) {
		return -1;
	}
	auto const found = crateWarheads.find(warhead);
	if (found == crateWarheads.end()) {
		return -1;
	}
	int total = 0;
	for (CrateChoice const & choice : found->second) {
		total += choice.Weight;
	}
	int draw = random.RandomRanged(1, total);
	for (CrateChoice const & choice : found->second) {
		draw -= choice.Weight;
		if (draw <= 0) {
			return choice.Powerup;
		}
	}
	return found->second.back().Powerup;
}

bool Crate_Detonated(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	if (!In_Series() || warhead == nullptr || crateWarheads.empty() || crateWarheads.count(warhead) == 0) {
		return false;
	}
	CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	if (MapClass::Instance.GetCellAt(cell) == nullptr || Holds_Crate(cell)) {
		return false;
	}
	int const powerup = Crate_Pick(warhead, ScenarioClass::Instance->Random);
	return powerup >= 0 && MapClass::Instance.PlacePowerupCrate(cell, powerup);
}

void Reset_Crate_Keys()
{
	crateWarheads.clear();
}

} // namespace Delta4
} // namespace Library
