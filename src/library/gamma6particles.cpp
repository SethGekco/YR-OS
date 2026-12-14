#include "library/gamma6.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "animtype/animtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "particle/particlesystemtypeclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <unordered_map>
#include <vector>

// Not game functions: library Gamma 6, Ares 0.7's damage particle systems
// (new/damageparticlesystems: [TechnoType] DamageSparks=,
// DamageSmokeParticleSystems=, DamageSparksParticleSystems=) and aircraft
// smoke (new/aircraftsmoke: [AircraftType] Smoke.Anim=, Smoke.ChanceRed=,
// Smoke.ChanceDead=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

// A type's keys, each only when given.
struct ParticleKeys
{
	bool SparksGiven = false;
	bool Sparks = false;
	bool SmokeGiven = false;
	std::vector<ParticleSystemTypeClass *> Smoke;
	bool SparkSystemsGiven = false;
	std::vector<ParticleSystemTypeClass *> SparkSystems;
};

// An aircraft type's smoke: the animation (SGRYSMK1 found once, at the
// read) and the chances.
struct SmokeKeys
{
	AnimTypeClass * Anim = nullptr;
	int ChanceRed = 10;
	int ChanceDead = 80;
};

std::unordered_map<ObjectTypeClass const *, ParticleKeys> Particles;
std::unordered_map<ObjectTypeClass const *, SmokeKeys> Smokes;

ParticleKeys const * Particles_Of(TechnoTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Particles.empty()) {
		return nullptr;
	}
	auto const found = Particles.find(type);
	return found != Particles.end() ? &found->second : nullptr;
}

// A list of particle system names, each found or made as gamemd's own
// lists are.
std::vector<ParticleSystemTypeClass *> Systems(char const * value)
{
	std::vector<ParticleSystemTypeClass *> systems;
	char buffer[0x200];
	std::strncpy(buffer, value, sizeof(buffer) - 1);
	buffer[sizeof(buffer) - 1] = '\0';
	for (char * name = std::strtok(buffer, ","); name != nullptr; name = std::strtok(nullptr, ",")) {
		while (*name == ' ' || *name == '\t') {
			++name;
		}
		std::size_t length = std::strlen(name);
		while (length > 0 && (name[length - 1] == ' ' || name[length - 1] == '\t')) {
			name[--length] = '\0';
		}
		if (length == 0) {
			continue;
		}
		if (ParticleSystemTypeClass * const system = ParticleSystemTypeClass::FindOrAllocate(name)) {
			systems.push_back(system);
		}
	}
	return systems;
}

} // namespace

void Read_Particle_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	ObjectTypeClass const * const object = type;
	if (ini == CCINIClass::INI_Rules) {
		Particles.erase(object);
		Smokes.erase(object);
	}
	char const * const section = type->ID;
	char value[0x200];
	// A key given (gamemd's loader keeps no empty value; ReadString trims
	// every byte up to 0x20, so no sentinel default can mark a missing key).
	auto const given = [&](char const * key) {
		if (!ini->Exists(section, key)) {
			return false;
		}
		ini->ReadString(section, key, "", value, sizeof(value));
		return true;
	};
	if (ini->Exists(section, "DamageSparks")) {
		ParticleKeys & keys = Particles[object];
		keys.Sparks = ini->ReadBool(section, "DamageSparks", keys.SparksGiven && keys.Sparks);
		keys.SparksGiven = true;
	}
	if (given("DamageSmokeParticleSystems")) {
		ParticleKeys & keys = Particles[object];
		keys.SmokeGiven = true;
		keys.Smoke = Systems(value);
	}
	if (given("DamageSparksParticleSystems")) {
		ParticleKeys & keys = Particles[object];
		keys.SparkSystemsGiven = true;
		keys.SparkSystems = Systems(value);
	}
	if (type->WhatAmI() != AbstractType::AircraftType) {
		return;
	}
	auto const found = Smokes.find(object);
	SmokeKeys keys = found != Smokes.end() ? found->second : SmokeKeys{};
	if (keys.Anim == nullptr) {
		int const index = AnimTypeClass::FindIndex("SGRYSMK1");
		keys.Anim = index >= 0 ? AnimTypeClass::Array.Items[index] : nullptr;
	}
	if (given("Smoke.Anim")) {
		int const index = value[0] != '\0' ? AnimTypeClass::FindIndex(value) : -1;
		if (index >= 0) {
			keys.Anim = AnimTypeClass::Array.Items[index];
		}
	}
	keys.ChanceRed = ini->ReadInteger(section, "Smoke.ChanceRed", keys.ChanceRed);
	keys.ChanceDead = ini->ReadInteger(section, "Smoke.ChanceDead", keys.ChanceDead);
	Smokes[object] = keys;
}

bool Damage_Sparks(TechnoTypeClass const * type)
{
	if (type == nullptr) {
		return false;
	}
	if (!In_Series()) {
		return type->DamageSparks; // +0xC8F
	}
	ParticleKeys const * const keys = Particles_Of(type);
	if (keys != nullptr && keys->SparksGiven) {
		return keys->Sparks;
	}
	// Cyborg's for an InfantryType (not cleared by a read without the
	// section), no otherwise.
	return type->WhatAmI() == AbstractType::InfantryType && static_cast<InfantryTypeClass const *>(type)->Cyborg;
}

int Damage_System_Count(TechnoTypeClass const * type, bool sparks)
{
	ParticleKeys const * const keys = Particles_Of(type);
	if (keys == nullptr || !(sparks ? keys->SparkSystemsGiven : keys->SmokeGiven)) {
		return -1;
	}
	return static_cast<int>((sparks ? keys->SparkSystems : keys->Smoke).size());
}

ParticleSystemTypeClass * Damage_System(TechnoTypeClass const * type, bool sparks, int index)
{
	ParticleKeys const * const keys = Particles_Of(type);
	if (keys == nullptr || index < 0) {
		return nullptr;
	}
	std::vector<ParticleSystemTypeClass *> const & list = sparks ? keys->SparkSystems : keys->Smoke;
	return static_cast<std::size_t>(index) < list.size() ? list[static_cast<std::size_t>(index)] : nullptr;
}

int Smoke_Chance(AircraftClass const * aircraft, int live)
{
	if (!In_Series() || aircraft == nullptr || aircraft->Type == nullptr || Smokes.empty()) {
		return live;
	}
	auto const found = Smokes.find(aircraft->Type);
	if (found == Smokes.end()) {
		return live;
	}
	return aircraft->Health != 0 ? found->second.ChanceRed : found->second.ChanceDead; // +0x6C
}

bool Smoke_Anim(AircraftClass const * aircraft, AnimTypeClass ** anim)
{
	if (!In_Series() || aircraft == nullptr || aircraft->Type == nullptr || anim == nullptr || Smokes.empty()) {
		return false;
	}
	auto const found = Smokes.find(aircraft->Type);
	if (found == Smokes.end() || found->second.Anim == nullptr) {
		return false;
	}
	*anim = found->second.Anim;
	return true;
}

void Reset_Particles()
{
	Particles.clear();
	Smokes.clear();
}

} // namespace Gamma6
} // namespace Library
