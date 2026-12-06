#pragma once

// Particle systems in tests (wave 27c2). The constructor (0x62DC50) reads
// its type unchecked (SpawnFrames, Lifetime, SparkSpawnFrames): the game
// always hands it a loaded type, so tests lend a real one. The systems a
// body made are checked and deleted again (the destructor takes them out
// of ParticleSystemClass::Array and the object listeners), so a test
// leaves Array as it found it.
#include "house/houseclass.h"
#include "object/objectclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"

namespace W27c2 {

// A loaded type that holds no particle type (HoldsWhat -1: SpawnParticle
// makes none). Types live on (*new, never deleted).
inline ParticleSystemTypeClass * SystemType()
{
	ParticleSystemTypeClass * const type = new ParticleSystemTypeClass;
	type->HoldsWhat = -1;
	return type;
}

// Whether exactly `count` systems were listed after `before`, each of
// `type`, for `owner` and `house`, aimed at `target`.
inline bool MadeSystems(int before, int count, ParticleSystemTypeClass const * type, ObjectClass const * owner,
	AbstractClass const * target, HouseClass const * house)
{
	if (ParticleSystemClass::Array.Count != before + count) {
		return false;
	}
	for (int i = before; i < ParticleSystemClass::Array.Count; ++i) {
		ParticleSystemClass const * const system = ParticleSystemClass::Array.Items[i];
		if (system->Type != type || system->Owner != owner || system->Target != target || system->OwnerHouse != house) {
			return false;
		}
	}
	return true;
}

// Deletes the systems listed after `before`, the newest first.
inline void DropSystems(int before)
{
	while (ParticleSystemClass::Array.Count > before) {
		delete ParticleSystemClass::Array.Items[ParticleSystemClass::Array.Count - 1];
	}
}

} // namespace W27c2
