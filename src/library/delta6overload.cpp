// Library Delta 6 (Phobos 0.5): the Mastermind's overload per type;
// delta6.h.
//
// [CombatDamage] Overload.ParticleSysCount= (5) and a TechnoType's
// Overload.Count=, Overload.Damage=, Overload.Frames= (lists: [CombatDamage]
// OverloadCount=, OverloadDamage=, OverloadFrames=), Overload.DeathSound=
// ([AudioVisual] MasterMindOverloadDeathSound=), Overload.ParticleSys=
// ([CombatDamage] DefaultSparkSystem=) and Overload.ParticleSysCount=
// ([CombatDamage] Overload.ParticleSysCount=): the overload of a techno
// whose capture manager has InfiniteMindControl= takes its own values
// (CaptureManagerClass::HandleOverload). The lists keep gamemd's
// meaning: the step is the first whose count reaches the units held (the
// last at most), its frames the wait to the next and its damage what the
// owner takes. gamemd reads Damage and Frames at the step unchecked; a
// shorter list here gives its last entry (modelled).

#include "library/delta6.h"

#include "audio/vocclass.h"
#include "capture/capturemanagerclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

struct OverloadKeys
{
	std::vector<int> Count;  // Overload.Count= (empty: [CombatDamage]'s)
	std::vector<int> Damage; // Overload.Damage=
	std::vector<int> Frames; // Overload.Frames=
	int Sound = -2;          // Overload.DeathSound= (-2 not given)
	bool HasSystem = false;
	ParticleSystemTypeClass * System = nullptr; // Overload.ParticleSys=
	int Systems = -1;        // Overload.ParticleSysCount= (-1 not given)
};

std::unordered_map<TechnoTypeClass const *, OverloadKeys> overloads;
int generalSystems = 5;      // [CombatDamage] Overload.ParticleSysCount=
bool generalSystemsGiven = false;

void Read_List(INIClass * ini, char const * section, char const * key, std::vector<int> & list)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x200];
	ini->ReadString(section, key, "", value, sizeof(value));
	list.clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		list.push_back(std::atoi(word));
	}
}

// Entry `index` of `own` (its last past the end) or of gamemd's list.
int Entry(std::vector<int> const & own, TypeList<int> const & stock, int index)
{
	if (!own.empty()) {
		return own[static_cast<std::size_t>(index < static_cast<int>(own.size()) ? index : static_cast<int>(own.size()) - 1)];
	}
	if (index >= stock.Count && stock.Count > 0) {
		index = stock.Count - 1;
	}
	return stock.Items[index];
}

} // namespace

void Read_Overload_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini->Exists("CombatDamage", "Overload.ParticleSysCount")) {
		generalSystems = ini->ReadInteger("CombatDamage", "Overload.ParticleSysCount", generalSystems);
		generalSystemsGiven = true;
	}
}

void Read_Overload_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const keys[] = {"Overload.Count", "Overload.Damage", "Overload.Frames", "Overload.DeathSound",
		"Overload.ParticleSys", "Overload.ParticleSysCount"};
	bool given = false;
	for (char const * key : keys) {
		given = given || ini->Exists(section, key);
	}
	if (!given) {
		return;
	}
	OverloadKeys & entry = overloads[type];
	Read_List(ini, section, "Overload.Count", entry.Count);
	Read_List(ini, section, "Overload.Damage", entry.Damage);
	Read_List(ini, section, "Overload.Frames", entry.Frames);
	char value[64];
	if (ini->ReadString(section, "Overload.DeathSound", "", value, sizeof(value)) > 0) {
		entry.Sound = VocClass::FindIndex(value);
	}
	if (ini->ReadString(section, "Overload.ParticleSys", "", value, sizeof(value)) > 0) {
		entry.HasSystem = true;
		entry.System = Platform_Stricmp(value, "none") == 0 ? nullptr : ParticleSystemTypeClass::FindOrAllocate(value);
	}
	if (ini->Exists(section, "Overload.ParticleSysCount")) {
		entry.Systems = ini->ReadInteger(section, "Overload.ParticleSysCount", generalSystems);
	}
}

bool Overload_Step(TechnoTypeClass const * type, int held, OverloadStep & step)
{
	if (!In_Series() || type == nullptr) {
		return false;
	}
	auto const found = overloads.find(type);
	if (found == overloads.end() && !generalSystemsGiven) {
		return false; // gamemd's own
	}
	static OverloadKeys const none;
	OverloadKeys const & keys = found != overloads.end() ? found->second : none;
	RulesClass const * const rules = RulesClass::Instance;
	int const counts = keys.Count.empty() ? rules->OverloadCount.Count : static_cast<int>(keys.Count.size());
	int index = 0;
	if (Entry(keys.Count, rules->OverloadCount, 0) < held) {
		while (index < counts - 1) {
			++index;
			if (!(Entry(keys.Count, rules->OverloadCount, index) < held)) {
				break;
			}
		}
	}
	step.Index = index;
	step.Frames = Entry(keys.Frames, rules->OverloadFrames, index);
	step.Damage = Entry(keys.Damage, rules->OverloadDamage, index);
	step.Sound = keys.Sound != -2 ? keys.Sound : rules->MasterMindOverloadDeathSound;
	step.System = keys.HasSystem ? keys.System : rules->DefaultSparkSystem;
	step.Systems = keys.Systems >= 0 ? keys.Systems : generalSystems;
	return true;
}

bool Overload(CaptureManagerClass * manager)
{
	if (manager == nullptr || manager->Owner == nullptr) {
		return false;
	}
	TechnoClass * const owner = manager->Owner;
	OverloadStep step;
	if (!Overload_Step(owner->GetTechnoType(), manager->ControlNodes.Count, step)) {
		return false;
	}
	RulesClass const * const rules = RulesClass::Instance;
	manager->OverloadDamageDelay = step.Frames;
	int damage = step.Damage;
	if (damage <= 0) {
		manager->OverloadDeathSoundPlayed = false;
		return true;
	}
	manager->OverloadPipState = 10;
	owner->ReceiveDamage(&damage, 0, rules->C4Warhead, nullptr, false, false, nullptr);
	if (!manager->OverloadDeathSoundPlayed) {
		CoordStruct const where = owner->Location;
		VocClass::PlayAt(step.Sound, where, nullptr);
		manager->OverloadDeathSoundPlayed = true;
	}
	for (int i = 0; i < step.Systems; ++i) {
		CoordStruct where = owner->Location;
		int const dy = ScenarioClass::Instance->Random.RandomRanged(-200, 200);
		int const dx = ScenarioClass::Instance->Random.RandomRanged(-200, 200);
		where.X += dx;
		where.Y += dy;
		where.Z += 100;
		if (step.System != nullptr) {
			GameNew<ParticleSystemClass>(step.System, where, nullptr, nullptr, CoordStruct{0, 0, 0}, nullptr);
		}
	}
	if (step.Index > 0 && owner->IsAlive) {
		float rocking = step.Index == 1 ? 0.015f : 0.03f;
		if (ScenarioClass::Instance->Random.RandomRanged(0, 100) < 50) {
			rocking = -rocking;
		}
		owner->RockingSidewaysPerFrame = rocking;
	}
	return true;
}

void Reset_Overload()
{
	overloads.clear();
	generalSystems = 5;
	generalSystemsGiven = false;
}

} // namespace Delta6
} // namespace Library
