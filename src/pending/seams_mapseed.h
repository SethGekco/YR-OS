#pragma once

// Not game functions: the random-map generator's forwarding seams (wave 20a;
// AGENTS.md, runtime/pending.h). Each is Seam::Class_Method(args...) whose
// whole body is Pending::Call<R>(0xADDRESS, args...): the call aborts unless
// a test installed a handler of that exact signature. When the owner
// converts the function, the forwarder becomes the real call.

class CCINIClass;
class PreviewClass;
class RulesClass;

namespace Seam {

// (?) The index in TerrainTypeClass::Array (0xA8E318) of the type named
// `name`, -1 when there is none (0x71DD80, a __fastcall with the name in
// ECX). Callers: MapSeedClass::PlaceTiberium (0x5A28C0, the "TIBTRE0n"
// trees) and the LAT pass's tree placer (0x5A45E0).
int TerrainTypeClass_FindIndex(char const * name);

// (?) The preview sent to the other players of a networked game
// (0x5E7EB0, a thiscall on the preview: "Preview.bin", "Calling Send
// Remote File"). Callers: MapSeedClass::Generate (0x598960, after each
// stage it redraws the preview at, in a world domination game).
void PreviewClass_SendPreview(PreviewClass * preview);

// RulesClass::Init(CCINIClass *) (0x6686C0, YRpp's name): the rules read
// from `ini`. Caller: MapSeedClass::InitMap (0x599650, the preview path,
// with CCINIClass::INI_Rules).
void RulesClass_Init(RulesClass * rules, CCINIClass * ini);

// (?) The scenario read from `ini` (0x686B20, a __fastcall: the INI in
// ECX, `random` in DL; "Clearing old scenario", the [Basic] keys, the
// houses, the map): what a generated map is started with. Caller:
// MapSeedClass::InitMap (0x599650, the game's path, with the INI it wrote
// and `random` true).
bool ScenarioClass_ReadScenarioINI(CCINIClass * ini, bool random);

} // namespace Seam
