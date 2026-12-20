// Library Delta 2 (Phobos 0.2 to 0.2.2.2): [TerrainType]
// SpawnsTiberium.Type=, .Range=, .GrowthStage=, .CellsPerAnim= (0.2) and
// [TechnoType] OreGathering.Anims=, .FramesPerDir=, .Tiberiums= (0.2.2);
// delta2.h. Delta 6 (Phobos 0.5, by Delta_Series()): SpawnsTiberium.Particle=,
// a particle at each cell the tree puts ore on. The 0.5 page gives the key
// and no more: where it spawns is the reading (the cell's centre, through
// the scenario's particle system, as an animation's SpawnsParticle=). The
// key alone, like the others, has the tree spawn by Phobos's keys.

#include "library/delta2.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "game/globals.h"
#include "overlay/overlayclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particletypeclass.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/technotypeclass.h"
#include "types/tiberiumclass.h"
#include "unit/unitclass.h"

#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta2 {

namespace {

struct Spawner
{
	int Type = 0;
	int Range = 1;
	int StageLow = 3;
	int StageHigh = 3;
	int CellsLow = 1;
	int CellsHigh = 1;
	int Particle = -1; // Delta 6 SpawnsTiberium.Particle=: a ParticleTypeClass index
};

struct Gathering
{
	std::vector<AnimTypeClass *> Anims;
	std::vector<int> FramesPerDir{15};
	std::vector<int> Tiberiums{0};
};

std::unordered_map<TerrainTypeClass const *, Spawner> Spawners;
std::unordered_map<TechnoTypeClass const *, Gathering> Gatherings;

// A single number or two, comma-separated (a range, inclusive).
void Read_Range(INIClass * ini, char const * section, char const * key, int & low, int & high)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	char * end = nullptr;
	low = static_cast<int>(std::strtol(value, &end, 10));
	high = low;
	char const * const comma = std::strchr(value, ',');
	if (comma != nullptr) {
		high = static_cast<int>(std::strtol(comma + 1, nullptr, 10));
	}
	if (high < low) {
		int const swap = low;
		low = high;
		high = swap;
	}
}

std::vector<char *> Split(char * text)
{
	std::vector<char *> pieces;
	char * cursor = text;
	while (cursor != nullptr) {
		char * const comma = std::strchr(cursor, ',');
		if (comma != nullptr) {
			*comma = '\0';
		}
		while (*cursor == ' ' || *cursor == '\t') {
			++cursor;
		}
		char * end = cursor + std::strlen(cursor);
		while (end > cursor && (end[-1] == ' ' || end[-1] == '\t')) {
			*--end = '\0';
		}
		pieces.push_back(cursor);
		cursor = comma != nullptr ? comma + 1 : nullptr;
	}
	return pieces;
}

std::vector<int> Read_Numbers(INIClass * ini, char const * section, char const * key, std::vector<int> current)
{
	char value[0x200];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	std::vector<int> numbers;
	for (char * piece : Split(value)) {
		if (*piece != '\0') {
			numbers.push_back(static_cast<int>(std::strtol(piece, nullptr, 10)));
		}
	}
	return numbers;
}

Gathering const * Gathering_Of(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || Gatherings.empty()) {
		return nullptr;
	}
	auto const found = Gatherings.find(unit->GetTechnoType());
	return found != Gatherings.end() ? &found->second : nullptr;
}

// The entry for the ore under the harvester, -1 for none.
int Entry_For(UnitClass const * unit, Gathering const & gathering)
{
	CellClass const * const cell = unit->GetCell();
	if (cell == nullptr) {
		return -1;
	}
	int const tiberium = OverlayClass::GetTiberiumType(cell->OverlayTypeIndex);
	if (tiberium < 0) {
		return -1;
	}
	for (std::size_t index = 0; index < gathering.Tiberiums.size(); ++index) {
		if (gathering.Tiberiums[index] == tiberium) {
			return static_cast<int>(index);
		}
	}
	return -1;
}

} // namespace

void Read_Terrain_Keys(TerrainTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"SpawnsTiberium.Type", "SpawnsTiberium.Range", "SpawnsTiberium.GrowthStage",
		"SpawnsTiberium.CellsPerAnim"};
	bool const particle = Delta_Series() >= 6 && ini->Exists(section, "SpawnsTiberium.Particle");
	bool any = particle;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Spawner & spawner = Spawners[type];
	spawner.Type = ini->ReadInteger(section, "SpawnsTiberium.Type", spawner.Type);
	spawner.Range = ini->ReadInteger(section, "SpawnsTiberium.Range", spawner.Range);
	Read_Range(ini, section, "SpawnsTiberium.GrowthStage", spawner.StageLow, spawner.StageHigh);
	Read_Range(ini, section, "SpawnsTiberium.CellsPerAnim", spawner.CellsLow, spawner.CellsHigh);
	if (particle) {
		// gamemd's particle keys' way (an animation's SpawnsParticle=):
		// found or made by name; empty is none.
		char name[0x80] = {};
		ini->ReadString(section, "SpawnsTiberium.Particle", "", name, sizeof(name));
		spawner.Particle = name[0] != '\0' ? ParticleTypeClass::FindOrAllocate(name) : -1;
	}
}

void Read_Gathering_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "OreGathering.Anims") && !ini->Exists(section, "OreGathering.FramesPerDir")
		&& !ini->Exists(section, "OreGathering.Tiberiums")) {
		return;
	}
	Gathering & gathering = Gatherings[type];
	char value[0x200];
	if (ini->ReadString(section, "OreGathering.Anims", "", value, sizeof(value)) > 0) {
		gathering.Anims.clear();
		for (char * piece : Split(value)) {
			gathering.Anims.push_back(*piece != '\0' ? AnimTypeClass::FindOrAllocate(piece) : nullptr);
		}
	}
	gathering.FramesPerDir = Read_Numbers(ini, section, "OreGathering.FramesPerDir", gathering.FramesPerDir);
	gathering.Tiberiums = Read_Numbers(ini, section, "OreGathering.Tiberiums", gathering.Tiberiums);
}

int Plan_Tiberium(TerrainClass const * terrain, int * type, CellStruct * cells, int * stages, int most)
{
	if (!In_Series() || terrain == nullptr || Spawners.empty()) {
		return -1;
	}
	auto const found = Spawners.find(terrain->Type);
	if (found == Spawners.end()) {
		return -1;
	}
	Spawner const & spawner = found->second;
	*type = spawner.Type;
	if (spawner.Type < 0 || spawner.Type >= TiberiumClass::Array.Count) {
		return 0; // no such ore: none spawned
	}
	TiberiumClass const * const tiberium = TiberiumClass::Array.Items[spawner.Type];
	int const range = spawner.Range < 0 ? 0 : spawner.Range > 11 ? 11 : spawner.Range;
	CellStruct centre{};
	terrain->GetMapCoords(&centre);
	// The cells of the spread around the tree (CellSpread's rings), not its
	// own, where the ore can grow.
	std::vector<CellStruct> candidates;
	for (int index = 1; index < CellSpread::NumCells[range]; ++index) {
		CellStruct const at = centre + Unsorted::CellSpreadTable[index];
		if (!MapClass::Instance.CoordinatesLegal(at)) {
			continue;
		}
		CellClass const * const cell = MapClass::Instance.GetCellAt(at);
		if (cell != nullptr && cell->CanTiberiumGerminate(tiberium)) {
			candidates.push_back(at);
		}
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	int count = random.RandomRanged(spawner.CellsLow, spawner.CellsHigh);
	int made = 0;
	while (count-- > 0 && !candidates.empty() && made < most) {
		int const pick = random.RandomRanged(0, static_cast<int>(candidates.size()) - 1);
		cells[made] = candidates[static_cast<std::size_t>(pick)];
		candidates.erase(candidates.begin() + pick);
		stages[made] = random.RandomRanged(spawner.StageLow, spawner.StageHigh);
		++made;
	}
	return made;
}

bool Spawn_Tiberium(TerrainClass * terrain)
{
	CellStruct cells[369];
	int stages[369];
	int type = 0;
	int const count = Plan_Tiberium(terrain, &type, cells, stages, 369);
	if (count < 0) {
		return false;
	}
	int const particle = Spawners.find(terrain->Type)->second.Particle;
	for (int index = 0; index < count; ++index) {
		CellClass * const cell = MapClass::Instance.GetCellAt(cells[index]);
		bool const grown = cell->IncreaseTiberium(type, stages[index]);
		// Delta 6 SpawnsTiberium.Particle=: where ore was given.
		if (grown && particle >= 0 && particle < ParticleTypeClass::Array.Count && ParticleTypeClass::Array.Items[particle] != nullptr) {
			CoordStruct where{};
			cell->GetCoords(&where);
			Ore_Particle(ParticleTypeClass::Array.Items[particle], where);
		}
	}
	return true;
}

namespace {

void Spawn_Ore_Particle(ParticleTypeClass * type, CoordStruct const & where)
{
	auto * const system = static_cast<ParticleSystemClass *>(Game::ScenarioParticleSystem); // 0xA8ED78
	if (system != nullptr) {
		system->SpawnParticle(type, &where);
	}
}

} // namespace

void (*Ore_Particle)(ParticleTypeClass * type, CoordStruct const & where) = Spawn_Ore_Particle;

SHPStruct * Ore_Gather_Shape(UnitClass const * unit, SHPStruct * fallback)
{
	Gathering const * const gathering = Gathering_Of(unit);
	if (gathering == nullptr) {
		return fallback;
	}
	int const entry = Entry_For(unit, *gathering);
	if (entry < 0 || entry >= static_cast<int>(gathering->Anims.size()) || gathering->Anims[entry] == nullptr) {
		return fallback;
	}
	SHPStruct * const shape = gathering->Anims[entry]->GetImage();
	return shape != nullptr ? shape : fallback;
}

int Ore_Gather_Frames(UnitClass const * unit)
{
	Gathering const * const gathering = Gathering_Of(unit);
	if (gathering == nullptr) {
		return 15;
	}
	int const entry = Entry_For(unit, *gathering);
	if (entry < 0 || entry >= static_cast<int>(gathering->Anims.size()) || gathering->Anims[entry] == nullptr
		|| gathering->Anims[entry]->GetImage() == nullptr) {
		return 15;
	}
	int const frames = entry < static_cast<int>(gathering->FramesPerDir.size()) ? gathering->FramesPerDir[entry] : 15;
	return frames > 0 ? frames : 15;
}

void Reset_Ore()
{
	Spawners.clear();
	Gatherings.clear();
}

} // namespace Delta2
} // namespace Library
