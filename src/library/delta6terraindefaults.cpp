// Library Delta 6 (Phobos 0.5): the [General] defaults of TerrainTypes'
// IsPassable= and CanBeBuiltOn=; delta6.h.
//
// [General] Terrain.IsPassable= (no), Tibtree.IsPassable= (no),
// Terrain.CanBeBuiltOn= (no), Tibtree.CanBeBuiltOn= (no): what a
// TerrainType that does not give IsPassable= or CanBeBuiltOn= has (the
// Tibtree.* ones for a SpawnsTiberium=yes type, a tree that grows ore; the
// Terrain.* ones for the others). Delta 3's terrain keys ask these at every
// lookup (Passable_Of, Buildable_Of), so the order the rules are read in
// does not matter.
//
// Before Delta 6 none of the keys is read and a type without the keys is
// neither passable nor built on (Delta 3's rule).

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "library/library.h"

namespace Library {
namespace Delta6 {

namespace {

bool terrainPassable = false;  // [General] Terrain.IsPassable=
bool treePassable = false;     // [General] Tibtree.IsPassable=
bool terrainBuildable = false; // [General] Terrain.CanBeBuiltOn=
bool treeBuildable = false;    // [General] Tibtree.CanBeBuiltOn=

} // namespace

void Read_Terrain_Default_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	terrainPassable = ini->ReadBool("General", "Terrain.IsPassable", terrainPassable);
	treePassable = ini->ReadBool("General", "Tibtree.IsPassable", treePassable);
	terrainBuildable = ini->ReadBool("General", "Terrain.CanBeBuiltOn", terrainBuildable);
	treeBuildable = ini->ReadBool("General", "Tibtree.CanBeBuiltOn", treeBuildable);
}

bool Terrain_Passable_Default(bool tree)
{
	return In_Series() && (tree ? treePassable : terrainPassable);
}

bool Terrain_Buildable_Default(bool tree)
{
	return In_Series() && (tree ? treeBuildable : terrainBuildable);
}

bool Terrain_Defaults_Given()
{
	return In_Series() && (terrainPassable || treePassable || terrainBuildable || treeBuildable);
}

void Reset_Terrain_Defaults()
{
	terrainPassable = false;
	treePassable = false;
	terrainBuildable = false;
	treeBuildable = false;
}

} // namespace Delta6
} // namespace Library
