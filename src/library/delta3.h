#pragma once

// Library Delta 3: Phobos 0.3 and 0.3.0.1 (2023-01 to 07), series P3
// (docs/LIBRARIES.md "Delta 3"): 0.3's fixes of the game's own behaviour
// (delta3fixes.cpp). Delta 3's changes to Delta 2's keys stay with them
// (delta2*.cpp by Delta_Series()). This header is read by gamemd's own
// files: forward declarations only (VC6).

#include "core/basicstructures.h"

class CellClass;
class INIClass;
class TechnoClass;
class TerrainTypeClass;

namespace Library {
namespace Delta3 {

// Delta_Series() is 3 or more.
bool In_Series();

// Foundation=0x0 on a TerrainType: no cells (the executable's row 21 has
// no end and runs on past the table); else stock.
CellStruct * Terrain_Foundation(int foundation, CellStruct * stock);
// An IsAnimated= TerrainType animates without SpawnsTiberium=.
bool Animated_Terrain(TerrainTypeClass const * type);
// The cell's tree is RadarInvisible=: no tree colour on the radar.
bool Radar_Hidden_Terrain(CellClass const * cell);
// The part of a map before [Map] has no [PreviewPack]: the preview is
// read from the whole map.
bool Preview_After_Map(INIClass & head);
// A self-healing building above ConditionYellow again leaves its damaged
// animations, as a repair does.
void After_Self_Heal(TechnoClass * techno, int before);
// The self-heal sign moves with PixelSelectionBracketDelta= as the
// health pips do.
int Heal_Pip_Lift(TechnoClass const * techno);

} // namespace Delta3
} // namespace Library
