// Library Gamma 12 (Ares 3.0): Culling.* (new/warheads/culling),
// DieSound.Override= and VoiceDie.Override= (new/warheads/diesound) and
// RelativeDamage.Terrain= (new/warheads/relativedamage); gamma12.h.

#include "library/gamma12.h"

#include "audio/vocclass.h"
#include "foot/footclass.h"
#include "ini/iniclass.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "terrain/terrainclass.h"
#include "types/objecttypeclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma12 {

namespace {

struct WarheadKeys
{
	int Below[3] = {0, 0, -1};        // Culling.RookieBelowHealth=, .VeteranBelowHealth=, .EliteBelowHealth=
	int Chance[3] = {100, 100, 100};  // Culling.RookieChance=, .VeteranChance=, .EliteChance=
	bool DieGiven = false;            // DieSound.Override=
	int Die = -1;
	bool VoiceGiven = false;          // VoiceDie.Override=
	int Voice = -1;
};
std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (Warheads.empty() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? &found->second : nullptr;
}

int Clamp(int value, int low, int high)
{
	return value < low ? low : (value > high ? high : value);
}

// A soundmd entry's index; none, <none>, an empty value or an unknown name
// are -1 (silence).
int Sound_Index(char const * value)
{
	std::string name(value);
	while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) {
		name.pop_back();
	}
	std::size_t const start = name.find_first_not_of(" \t");
	name = start == std::string::npos ? std::string() : name.substr(start);
	std::string upper = name;
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	if (upper.empty() || upper == "NONE" || upper == "<NONE>") {
		return -1;
	}
	return VocClass::FindIndex(name.c_str());
}

// The firer's rank: 0 rookie (and a firer that is no techno), 1 veteran,
// 2 elite.
int Rank(ObjectClass const * firer)
{
	if (firer == nullptr || (firer->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return 0;
	}
	TechnoClass const * const techno = static_cast<TechnoClass const *>(firer);
	if (techno->Veterancy.IsElite()) {
		return 2;
	}
	return techno->Veterancy.IsVeteran() ? 1 : 0;
}

bool Below(TechnoClass const * victim, int line)
{
	if (line <= -2) {
		return true;
	}
	HealthState const state = victim->GetHealthStatus();
	if (line == -1) {
		return state == HealthState::Red || state == HealthState::Yellow;
	}
	if (line == 0) {
		return state == HealthState::Red;
	}
	ObjectTypeClass const * const type = victim->GetType();
	if (type == nullptr) {
		return false;
	}
	return static_cast<long long>(victim->Health) * 100 < static_cast<long long>(line) * type->Strength;
}

} // namespace

void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const belows[] = {"Culling.RookieBelowHealth", "Culling.VeteranBelowHealth",
		"Culling.EliteBelowHealth"};
	static char const * const chances[] = {"Culling.RookieChance", "Culling.VeteranChance", "Culling.EliteChance"};
	bool any = ini->Exists(section, "Culling.Chance") || ini->Exists(section, "DieSound.Override")
		|| ini->Exists(section, "VoiceDie.Override");
	for (int rank = 0; rank < 3; ++rank) {
		any = any || ini->Exists(section, belows[rank]) || ini->Exists(section, chances[rank]);
	}
	if (!any) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	for (int rank = 0; rank < 3; ++rank) {
		keys.Below[rank] = Clamp(ini->ReadInteger(section, belows[rank], keys.Below[rank]), -2, 100);
	}
	if (ini->Exists(section, "Culling.Chance")) {
		int const all = Clamp(ini->ReadInteger(section, "Culling.Chance", 100), 0, 100);
		for (int & chance : keys.Chance) {
			chance = all;
		}
	}
	for (int rank = 0; rank < 3; ++rank) {
		keys.Chance[rank] = Clamp(ini->ReadInteger(section, chances[rank], keys.Chance[rank]), 0, 100);
	}
	char value[0x40];
	if (ini->Exists(section, "DieSound.Override")) {
		ini->ReadString(section, "DieSound.Override", "", value, sizeof(value));
		keys.DieGiven = true;
		keys.Die = Sound_Index(value);
	}
	if (ini->Exists(section, "VoiceDie.Override")) {
		ini->ReadString(section, "VoiceDie.Override", "", value, sizeof(value));
		keys.VoiceGiven = true;
		keys.Voice = Sound_Index(value);
	}
}

bool Culls(TechnoClass const * victim, WarheadTypeClass const * warhead, ObjectClass const * firer)
{
	if (victim == nullptr) {
		return false;
	}
	static WarheadKeys const defaults;
	WarheadKeys const * keys = Keys_Of(warhead);
	if (keys == nullptr) {
		keys = &defaults;
	}
	int const rank = Rank(firer);
	if (!Below(victim, keys->Below[rank])) {
		return false;
	}
	int const chance = keys->Chance[rank];
	if (chance >= 100) {
		return true;
	}
	if (chance <= 0) {
		return false;
	}
	return ScenarioClass::Instance->Random.RandomRanged(0, 99) < chance;
}

DamageState Cull(TechnoClass * victim, int * damage, WarheadTypeClass * warhead, ObjectClass * attacker,
	bool preventPassengerEscape, HouseClass * attackingHouse, DamageState result)
{
	if (!In_Series() || victim == nullptr || damage == nullptr || warhead == nullptr || !warhead->Culling) {
		return result;
	}
	if (result != DamageState::Unchanged && result != DamageState::NowYellow && result != DamageState::NowRed) {
		return result;
	}
	if (!victim->IsAlive || victim->Health <= 0 || victim->WhatAmI() == AbstractType::Building) {
		return result;
	}
	if (attacker != nullptr && (victim->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
		&& static_cast<ObjectClass const *>(static_cast<FootClass *>(victim)->ParasiteEatingMe) == attacker) {
		return result;
	}
	if (!Culls(victim, warhead, attacker)) {
		return result;
	}
	int blow = victim->Health;
	DamageState const culled = victim->ObjectClass::ReceiveDamage(&blow, 0, warhead, attacker, true,
		preventPassengerEscape, attackingHouse);
	*damage += blow;
	return culled;
}

int Die_Override(WarheadTypeClass const * warhead, bool voice)
{
	if (!In_Series()) {
		return NoOverride;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr) {
		return NoOverride;
	}
	if (voice) {
		return keys->VoiceGiven ? keys->Voice : NoOverride;
	}
	return keys->DieGiven ? keys->Die : NoOverride;
}

bool Relative_Terrain(TerrainClass const * terrain, WarheadTypeClass const * warhead, int * damage)
{
	if (!In_Series() || terrain == nullptr || damage == nullptr) {
		return false;
	}
	int share = 0;
	if (!Gamma10::Relative_Terrain_Share(warhead, &share)) {
		return false;
	}
	if (share == 0) {
		*damage = 0;
		return true;
	}
	ObjectTypeClass const * const type = terrain->GetType();
	if (type == nullptr) {
		return false;
	}
	// As Gamma 10's: a positive share of Strength, a negative one of the
	// health left; the dummy Damage= gives the sign.
	long long const base = share > 0 ? type->Strength : terrain->Health;
	long long const amount = base * (share > 0 ? share : -share) / 100;
	*damage = static_cast<int>(*damage < 0 ? -amount : amount);
	return false;
}

void Reset_Warheads()
{
	Warheads.clear();
}

} // namespace Gamma12
} // namespace Library
