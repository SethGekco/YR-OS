// Library Delta 3 (Phobos 0.3), batch d-7a: terrain objects and ore.
// [TerrainType] DestroyAnim=, DestroySound= (played where it is destroyed);
// MinimapColor= (R,G,B; the minimap's colour of its cell); IsPassable= (no;
// no obstacle: no occupation bits, no passability, vehicles drive
// through, the move cursor over it unless force firing); CanBeBuiltOn= (no;
// a building may be placed over it and it goes); RadarInvisible= as the
// section sets it (gamemd's TerrainTypes are RadarInvisible from their
// constructor, which the INI reader keeps: counted as given, every tree
// would leave the minimap); [Tiberium] MinimapColor= (the ore's cells on
// the minimap); delta3.h. Delta 6 (Phobos 0.5): DestroyAnim= as a list,
// one played at random.

#include "library/delta3.h"
#include "library/delta6anims.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "overlay/overlayclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "runtime/structures.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"
#include "types/tiberiumclass.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

struct TerrainKeys
{
	AnimTypeClass * Anim = nullptr; // DestroyAnim=
	std::vector<AnimTypeClass *> Anims; // Delta 6: as a list, one at random
	int Sound = -1;                 // DestroySound=
	bool Colored = false;           // MinimapColor=
	ColorStruct Color{};
	bool Passable = false;          // IsPassable=
	bool Buildable = false;         // CanBeBuiltOn=
	bool Hidden = false;            // RadarInvisible=, as the section sets it
};

std::unordered_map<TerrainTypeClass const *, TerrainKeys> terrains;
std::unordered_map<TiberiumClass const *, ColorStruct> ores;

TerrainKeys const * Keys_Of(TerrainTypeClass const * type)
{
	if (terrains.empty() || type == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = terrains.find(type);
	return found != terrains.end() ? &found->second : nullptr;
}

TerrainKeys const * Keys_Of(ObjectClass const * object)
{
	if (terrains.empty() || object == nullptr || object->WhatAmI() != AbstractType::Terrain) {
		return nullptr;
	}
	return Keys_Of(static_cast<TerrainClass const *>(object)->Type);
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

bool Read_Color(INIClass * ini, char const * section, ColorStruct * color)
{
	char value[0x40];
	if (ini->ReadString(section, "MinimapColor", "", value, sizeof(value)) <= 0) {
		return false;
	}
	int r = 0;
	int g = 0;
	int b = 0;
	if (std::sscanf(value, "%d,%d,%d", &r, &g, &b) != 3) {
		return false;
	}
	color->R = static_cast<unsigned char>(r);
	color->G = static_cast<unsigned char>(g);
	color->B = static_cast<unsigned char>(b);
	return true;
}

// The terrain object types in a cell, by the given test.
template<class Test>
std::vector<TerrainClass *> Terrain_In(CellClass const * cell, Test test)
{
	std::vector<TerrainClass *> found;
	for (ObjectClass * object = cell->FirstObject; object != nullptr; object = object->NextObject) {
		TerrainKeys const * const keys = Keys_Of(object);
		if (keys != nullptr && test(*keys)) {
			found.push_back(static_cast<TerrainClass *>(object));
		}
	}
	return found;
}

} // namespace

void Read_Terrain_Keys(TerrainTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		terrains.erase(type);
	}
	char const * const section = type->ID;
	static char const * const names[] = {"DestroyAnim", "DestroySound", "MinimapColor", "IsPassable", "CanBeBuiltOn",
		"RadarInvisible"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	TerrainKeys & keys = terrains[type];
	char value[0x80];
	// Delta 6 (Phobos 0.5): a list, one played at random.
	Delta6::Read_Anim_Or_List(ini, section, "DestroyAnim", keys.Anim, keys.Anims);
	if (ini->ReadString(section, "DestroySound", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.Sound = Platform_Stricmp(name, "none") == 0 ? -1 : VocClass::FindIndex(name);
	}
	if (Read_Color(ini, section, &keys.Color)) {
		keys.Colored = true;
	}
	keys.Passable = ini->ReadBool(section, "IsPassable", keys.Passable);
	keys.Buildable = ini->ReadBool(section, "CanBeBuiltOn", keys.Buildable);
	keys.Hidden = ini->ReadBool(section, "RadarInvisible", keys.Hidden);
}

void Read_Ore_Keys(TiberiumClass const * ore, INIClass * ini)
{
	if (!In_Series() || ore == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		ores.erase(ore);
	}
	ColorStruct color{};
	if (Read_Color(ini, ore->ID, &color)) {
		ores[ore] = color;
	}
}

// TerrainClass::ReceiveDamage, the object destroyed: the animation and
// the sound at it.
void Terrain_Destroyed(TerrainClass * terrain)
{
	TerrainKeys const * const keys = terrain != nullptr ? Keys_Of(terrain->Type) : nullptr;
	if (keys == nullptr) {
		return;
	}
	CoordStruct where;
	terrain->GetCoords(&where);
	if (keys->Anim != nullptr) {
		GameNew<AnimClass>(Delta6::One_Of(keys->Anim, keys->Anims), where, 0, 1, 0x600u, 0, false);
	}
	if (keys->Sound >= 0) {
		VocClass::PlayAt(keys->Sound, where, nullptr);
	}
}

// CellClass::GetRadarColors over a terrain object shown on the minimap:
// the first one's MinimapColor= in place of the tree colour.
void Terrain_Radar_Color(CellClass const * cell, ColorStruct * left, ColorStruct * right)
{
	if (cell == nullptr || terrains.empty() || !In_Series()) {
		return;
	}
	ObjectClass const * const tree = cell->FindObjectOfType(AbstractType::Terrain, false);
	TerrainKeys const * const keys = Keys_Of(tree);
	if (keys != nullptr && keys->Colored) {
		*left = keys->Color;
		*right = keys->Color;
	}
}

// CellClass::GetRadarColors over an ore overlay: its Tiberium's
// MinimapColor=, when given.
bool Ore_Radar_Color(int overlay, ColorStruct * left, ColorStruct * right)
{
	if (ores.empty() || !In_Series()) {
		return false;
	}
	int const index = OverlayClass::GetTiberiumType(overlay);
	if (index < 0 || index >= TiberiumClass::Array.Count) {
		return false;
	}
	auto const found = ores.find(TiberiumClass::Array.Items[index]);
	if (found == ores.end()) {
		return false;
	}
	*left = found->second;
	*right = found->second;
	return true;
}

// CellClass::GetRadarColors (Radar_Hidden_Terrain): a terrain object whose
// section sets RadarInvisible=.
bool Hidden_Terrain(ObjectClass const * object)
{
	TerrainKeys const * const keys = Keys_Of(object);
	return keys != nullptr && keys->Hidden;
}

bool Passable_Terrain(ObjectClass const * object)
{
	TerrainKeys const * const keys = Keys_Of(object);
	return keys != nullptr && keys->Passable;
}

bool Buildable_Terrain(ObjectClass const * object)
{
	TerrainKeys const * const keys = Keys_Of(object);
	return keys != nullptr && keys->Buildable;
}

// The occupation bits (OccupationFlags 0x4, 0x8, 0x10) the cell's
// CanBeBuiltOn= terrain objects took; a building may be placed over them.
unsigned Buildable_Bits(CellClass const * cell)
{
	if (cell == nullptr || terrains.empty() || !In_Series()) {
		return 0;
	}
	unsigned bits = 0;
	for (TerrainClass * const terrain :
		Terrain_In(cell, [](TerrainKeys const & keys) { return keys.Buildable && !keys.Passable; })) {
		int const taken = ScenarioClass::Instance->Theater == 1 ? terrain->Type->SnowOccupationBits
			: terrain->Type->TemperateOccupationBits;
		bits |= static_cast<unsigned>(taken & 7) << 2;
	}
	return bits;
}

// BuildingClass::Unlimbo, the place free: the CanBeBuiltOn= terrain
// objects under the foundation go.
void Clear_Buildable_Terrain(BuildingClass * building, CoordStruct const & coords)
{
	if (building == nullptr || building->Type == nullptr || terrains.empty() || !In_Series()) {
		return;
	}
	CellStruct const origin{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
	std::vector<TerrainClass *> doomed;
	for (CellStruct const * offset = building->Type->GetFoundationData(false);
		offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const at{static_cast<short>(origin.X + offset->X), static_cast<short>(origin.Y + offset->Y)};
		if (!MapClass::Instance.CoordinatesLegal(at)) {
			continue;
		}
		for (TerrainClass * const terrain :
			Terrain_In(MapClass::Instance.GetCellAt(at), [](TerrainKeys const & keys) { return keys.Buildable; })) {
			doomed.push_back(terrain);
		}
	}
	for (TerrainClass * const terrain : doomed) {
		if (terrain->IsAlive) {
			terrain->UnInit();
		}
	}
}

void Reset_Terrain()
{
	terrains.clear();
	ores.clear();
}

} // namespace Delta3
} // namespace Library
