// Library Gamma 8 (Ares 0.C): particles (new/particles: [ParticleType]
// DamageRange, Palette), projectiles' particle systems
// (new/projectiles/attachedsystem: [Projectile] AttachedSystem) and
// animations' particle spawning at a distance (new/spawnsparticle:
// [AnimType] SpawnsParticle.RangeMinimum, .RangeMaximum); gamma8.h.

#include "library/gamma8.h"

#include "library/gamma1.h"

#include "abstract/abstractclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "text/stricmp.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma8 {

namespace {

std::unordered_map<ParticleTypeClass const *, double> Damage_Ranges; // DamageRange= (cells)
// Palette=: the file, and its drawer once looked for.
struct ParticlePalette
{
	std::string File;
	bool Looked = false;
	ConvertClass * Drawer = nullptr;
};

std::unordered_map<ParticleTypeClass const *, ParticlePalette> Palettes;
std::unordered_map<BulletTypeClass const *, ParticleSystemTypeClass *> Attached; // AttachedSystem=
std::unordered_map<BulletClass const *, ParticleSystemClass *> Systems;

struct SpawnRange
{
	double Minimum = 0.0; // SpawnsParticle.RangeMinimum= (cells)
	double Maximum = 0.0; // SpawnsParticle.RangeMaximum=
};

std::unordered_map<AnimTypeClass const *, SpawnRange> Spawn_Ranges;

double const Pi = 3.14159265358979323846;

} // namespace

void Read_Particle_Type(ParticleTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini->Exists(type->ID, "DamageRange")) {
		Damage_Ranges[type] = ini->ReadDouble(type->ID, "DamageRange", 0.0);
	}
	if (ini->Exists(type->ID, "Palette")) {
		char value[0x40];
		ini->ReadString(type->ID, "Palette", "", value, sizeof(value));
		if (value[0] != '\0' && Game_stricmp(value, "none") != 0) {
			Palettes[type] = ParticlePalette{value, false, nullptr};
		} else {
			Palettes.erase(type);
		}
	}
}

void Read_Projectile_System(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "AttachedSystem")) {
		return;
	}
	char value[0x40];
	ini->ReadString(type->ID, "AttachedSystem", "", value, sizeof(value));
	if (value[0] == '\0' || Game_stricmp(value, "none") == 0) {
		Attached.erase(type);
		return;
	}
	Attached[type] = ParticleSystemTypeClass::FindOrAllocate(value);
}

void Read_Spawn_Range(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	bool const minimum = ini->Exists(type->ID, "SpawnsParticle.RangeMinimum");
	bool const maximum = ini->Exists(type->ID, "SpawnsParticle.RangeMaximum");
	if (minimum || maximum) {
		SpawnRange & range = Spawn_Ranges[type];
		range.Minimum = ini->ReadDouble(type->ID, "SpawnsParticle.RangeMinimum", range.Minimum);
		range.Maximum = ini->ReadDouble(type->ID, "SpawnsParticle.RangeMaximum", range.Maximum);
	}
}

bool Gas_Damage(ParticleClass * particle)
{
	if (!In_Series() || particle == nullptr || particle->Type == nullptr) {
		return false;
	}
	auto const found = Damage_Ranges.find(particle->Type);
	if (found == Damage_Ranges.end() || found->second <= 0.0) {
		return false; // gamemd's: the particle's own cell
	}
	double const reach = found->second * 256.0;
	int const cells = static_cast<int>(std::ceil(found->second)) + 1;
	CoordStruct const here = particle->Location;
	CellStruct const centre{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
	// Every object in range, once (a building stands in several cells);
	// each cell's FirstObject list, as gamemd's.
	std::vector<ObjectClass *> victims;
	for (int dy = -cells; dy <= cells; ++dy) {
		for (int dx = -cells; dx <= cells; ++dx) {
			CellStruct const at{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			if (!MapClass::Instance.CoordinatesLegal(at)) {
				continue;
			}
			for (ObjectClass * object = MapClass::Instance.GetCellAt(at)->FirstObject; object != nullptr;
				 object = object->NextObject) {
				double const x = static_cast<double>(object->Location.X - here.X);
				double const y = static_cast<double>(object->Location.Y - here.Y);
				if (x * x + y * y <= reach * reach
					&& std::find(victims.begin(), victims.end(), object) == victims.end()) {
					victims.push_back(object);
				}
			}
		}
	}
	// As gamemd's damage: the type's warhead, the system's owner house,
	// the distance the X and Y differences added.
	HouseClass * const house = particle->ParticleSystem != nullptr ? particle->ParticleSystem->OwnerHouse : nullptr;
	for (ObjectClass * const object : victims) {
		if (!object->IsAlive || object->Health <= 0) {
			continue;
		}
		int const distance = std::abs(here.Y - object->Location.Y) + std::abs(here.X - object->Location.X);
		int damage = particle->Type->Damage;
		object->ReceiveDamage(&damage, TacticalClass::AdjustForZ(distance), particle->Type->Warhead, nullptr, false, false,
			house);
	}
	return true;
}

ConvertClass * Particle_Palette(ParticleTypeClass const * type, ConvertClass * stock)
{
	if (!In_Series() || type == nullptr) {
		return stock;
	}
	auto const found = Palettes.find(type);
	if (found == Palettes.end()) {
		return stock;
	}
	if (!found->second.Looked) {
		found->second.Looked = true;
		found->second.Drawer = Gamma1::File_Palette(found->second.File.c_str());
	}
	return found->second.Drawer != nullptr ? found->second.Drawer : stock;
}

ParticleSystemTypeClass * Attached_System(BulletTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Attached.find(type);
	// Only smoke systems (BehavesLike=Smoke, 0) follow their owner.
	return found != Attached.end() && found->second != nullptr && found->second->BehavesLike == 0 ? found->second
		: nullptr;
}

void Bullet_Launched(BulletClass * bullet)
{
	if (bullet == nullptr || Systems.count(bullet) != 0) {
		return;
	}
	ParticleSystemTypeClass * const type = Attached_System(bullet->Type);
	if (type == nullptr) {
		return;
	}
	// As VoxelAnimClass's: at the projectile, aimed at its cell, owned by
	// it (the system follows its owner and ends with it).
	CoordStruct const where = bullet->Location;
	Point2D const leptons{where.X, where.Y};
	ParticleSystemClass * const system = GameNew<ParticleSystemClass>(type, where,
		static_cast<AbstractClass *>(MapClass::Instance.GetTargetCell(leptons)), static_cast<ObjectClass *>(bullet),
		CoordStruct{0, 0, 0}, static_cast<HouseClass *>(nullptr));
	if (system != nullptr) {
		Systems[bullet] = system;
	}
}

void Bullet_Gone(BulletClass const * bullet)
{
	auto const found = Systems.find(bullet);
	if (found == Systems.end()) {
		return;
	}
	ParticleSystemClass * const system = found->second;
	Systems.erase(found);
	// Only a system still there (it may have ended on its own).
	if (ParticleSystemClass::Array.FindItemIndex(system) != -1) {
		system->UnInit();
	}
}

int Attached_Systems()
{
	return static_cast<int>(Systems.size());
}

CoordStruct Particle_Spawn_Place(AnimTypeClass const * type, int index, CoordStruct const & base)
{
	if (!In_Series() || type == nullptr) {
		return base;
	}
	auto const found = Spawn_Ranges.find(type);
	if (found == Spawn_Ranges.end() || (found->second.Minimum == 0.0 && found->second.Maximum == 0.0)) {
		return base;
	}
	// One particle in each of NumParticles sections of the circle, at a
	// random distance between the two (a negative one taken as its
	// absolute value) and the animation's height above the ground.
	int const sections = std::max(1, type->NumParticles);
	int const low = static_cast<int>(found->second.Minimum * 256.0);
	int const high = std::max(low, static_cast<int>(found->second.Maximum * 256.0));
	Randomizer & random = ScenarioClass::Instance->Random;
	int const distance = std::abs(random.RandomRanged(low, high));
	double const angle = (static_cast<double>(index % sections) + random.RandomRanged(0, 999) / 1000.0) * 2.0 * Pi
		/ static_cast<double>(sections);
	CoordStruct place{base.X + static_cast<int>(std::lround(distance * std::cos(angle))),
		base.Y - static_cast<int>(std::lround(distance * std::sin(angle))), base.Z};
	place.Z = base.Z - MapClass::Instance.GetZPos(base) + MapClass::Instance.GetZPos(place);
	return place;
}

void Reset_Particles()
{
	Damage_Ranges.clear();
	Palettes.clear();
	Attached.clear();
	Systems.clear();
	Spawn_Ranges.clear();
}

} // namespace Gamma8
} // namespace Library
