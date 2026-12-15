// Library Delta 4 (Phobos 0.4): TerrainType frames and palettes
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [TerrainType] HasDamagedFrames= (no), HasCrumblingFrames= (no),
// CrumblingSound=, AnimationLength= (frames); [AudioVisual]
// ConditionYellow.Terrain= (not given: ConditionYellow=); artmd.ini
// [TerrainType image] Palette=.
// - Frames (Terrain_Frame in TerrainClass::DrawIt and DrawAgain): gamemd's
//   damaged frame at 1 point of health is gone; with HasDamagedFrames=yes
//   a tree at or below ConditionYellow.Terrain of its strength shows its
//   damaged frames: frame 1, or an animated one's frames after its
//   AnimationLength= regular ones. AnimationLength= (Terrain_Anim_Length,
//   where an animated tree stands still again in TerrainClass::Update):
//   not given, half the image's frames, a quarter with HasDamagedFrames=.
// - Crumbling (Terrain_Stays in ObjectClass::ReceiveDamage's kill, which
//   leaves it on the map; Terrain_Crumbles in TerrainClass::ReceiveDamage;
//   Crumbled in TerrainClass::Update): with HasCrumblingFrames=yes a tree
//   killed (not an ore tree, which bursts as gamemd's) stays and shows its
//   crumbling frames, from the first after its regular and damaged ones to
//   the half of the image's frames, a step every 2 frames, CrumblingSound=
//   playing as it starts (a burning one's fires end first, as gamemd's
//   do); then Delta 3's DestroyAnim= and DestroySound=, and it is gone.
// - Palette= (Terrain_Palette in DrawIt and DrawAgain): the tree is drawn
//   in that palette (ColorScheme::GeneratePalette, the first colour
//   scheme's) as an object is, not in its cell's tinted tile palette.
// Modelled: the colour scheme a tree takes from its palette; DrawAgain's
// frame as DrawIt's but standing still (gamemd's DrawAgain draws frame 0).

#include "library/delta4.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "game/globals.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct TerrainKeys
{
	bool Damaged = false;  // HasDamagedFrames=
	bool Crumbles = false; // HasCrumblingFrames=
	int Sound = -1;        // CrumblingSound=
	int Length = 0;        // AnimationLength= (0: not given)
};

std::unordered_map<TerrainTypeClass const *, TerrainKeys> terrainKeys;
double yellowTerrain = -1.0; // [AudioVisual] ConditionYellow.Terrain= (below 0: not given)

TerrainKeys const & Keys_Of(TerrainTypeClass const * type)
{
	static TerrainKeys const none;
	if (terrainKeys.empty()) {
		return none;
	}
	auto const found = terrainKeys.find(type);
	return found != terrainKeys.end() ? found->second : none;
}

int Half(TerrainTypeClass const * type)
{
	SHPStruct const * const image = type->GetImage();
	return image != nullptr ? image->Frames / 2 : 0;
}

int Length_Of(TerrainKeys const & keys, int half)
{
	if (keys.Length > 0) {
		return keys.Length;
	}
	return keys.Damaged ? half / 2 : half;
}

// The first crumbling frame: after the regular and damaged ones.
int Crumble_Start(TerrainTypeClass const * type, TerrainKeys const & keys)
{
	int const regular = type->IsAnimated ? Length_Of(keys, Half(type)) : 1;
	return keys.Damaged ? regular * 2 : regular;
}

bool Damaged(TerrainClass const * terrain, TerrainKeys const & keys)
{
	if (!keys.Damaged) {
		return false;
	}
	double const yellow = yellowTerrain >= 0.0 ? yellowTerrain : RulesClass::Instance->ConditionYellow;
	return terrain->GetHealthPercentage() <= yellow;
}

} // namespace

void Read_Terrain_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr || !ini->Exists("AudioVisual", "ConditionYellow.Terrain")) {
		return;
	}
	yellowTerrain = ini->ReadDouble("AudioVisual", "ConditionYellow.Terrain", 0.0);
}

void Read_Terrain_Keys(TerrainTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "HasDamagedFrames") && !ini->Exists(section, "HasCrumblingFrames")
		&& !ini->Exists(section, "CrumblingSound") && !ini->Exists(section, "AnimationLength")) {
		return;
	}
	TerrainKeys & keys = terrainKeys[type];
	keys.Damaged = ini->ReadBool(section, "HasDamagedFrames", keys.Damaged);
	keys.Crumbles = ini->ReadBool(section, "HasCrumblingFrames", keys.Crumbles);
	keys.Length = ini->ReadInteger(section, "AnimationLength", keys.Length);
	char value[0x40];
	if (ini->ReadString(section, "CrumblingSound", "", value, sizeof(value)) > 0) {
		keys.Sound = VocClass::FindIndex(value);
	}
}

int Terrain_Frame(TerrainClass const * terrain, int stock, bool again)
{
	if (!In_Series() || terrain == nullptr || terrain->Type == nullptr) {
		return stock;
	}
	TerrainTypeClass const * const type = terrain->Type;
	TerrainKeys const & keys = Keys_Of(type);
	if (terrain->IsCrumbling) {
		return keys.Crumbles ? Crumble_Start(type, keys) + terrain->Animation.Value : stock;
	}
	int const damaged = Damaged(terrain, keys) ? 1 : 0;
	if (type->IsAnimated) {
		int const shown = again ? 0 : terrain->Animation.Value;
		return shown + damaged * Length_Of(keys, Half(type));
	}
	return damaged;
}

int Terrain_Anim_Length(TerrainTypeClass const * type, int stock)
{
	if (!In_Series() || type == nullptr) {
		return stock;
	}
	TerrainKeys const & keys = Keys_Of(type);
	return keys.Length > 0 || keys.Damaged ? Length_Of(keys, stock) : stock;
}

bool Terrain_Stays(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr || object->WhatAmI() != AbstractType::Terrain) {
		return false;
	}
	TerrainClass const * const terrain = static_cast<TerrainClass const *>(object);
	return terrain->Type != nullptr && !terrain->Type->SpawnsTiberium && !terrain->IsCrumbling
		&& Keys_Of(terrain->Type).Crumbles;
}

bool Terrain_Crumbles(TerrainClass * terrain)
{
	if (!In_Series() || terrain == nullptr || terrain->Type == nullptr || terrain->Type->SpawnsTiberium
		|| terrain->IsCrumbling || !Keys_Of(terrain->Type).Crumbles) {
		return false;
	}
	if (terrain->IsBurning) {
		AnimClass::EndAnimsFollowing(terrain);
	}
	terrain->IsCrumbling = true;
	terrain->Animation.Value = 0;
	terrain->Animation.Rate = 2;
	terrain->Animation.Timer.StartTime = Unsorted::CurrentFrame;
	terrain->Animation.Timer.TimeLeft = 2;
	int const sound = Keys_Of(terrain->Type).Sound;
	if (sound != -1) {
		VocClass::PlayAt(sound, terrain->Location, nullptr);
	}
	return true;
}

bool Crumbled(TerrainClass * terrain)
{
	if (!In_Series() || terrain == nullptr || terrain->Type == nullptr || !terrain->IsCrumbling) {
		return false;
	}
	TerrainKeys const & keys = Keys_Of(terrain->Type);
	if (!keys.Crumbles) {
		return false;
	}
	if (Crumble_Start(terrain->Type, keys) + terrain->Animation.Value < Half(terrain->Type)) {
		return true;
	}
	Delta3::Terrain_Destroyed(terrain);
	if (TacticalClass::Instance != nullptr) {
		RectangleStruct rect;
		TacticalClass::Instance->RegisterDirtyArea(*terrain->GetRenderDimensions(&rect), false);
	}
	terrain->Disappear(true);
	terrain->UnInit();
	return true;
}

ConvertClass * Terrain_Palette(TerrainTypeClass const * type, ConvertClass * stock)
{
	return Object_Palette(type, 0, stock);
}

void Reset_Terrain_Looks()
{
	terrainKeys.clear();
	yellowTerrain = -1.0;
}

} // namespace Delta4
} // namespace Library
