#pragma once

// Not game functions: the interface pass's forwarding seams (wave 18g;
// AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee of the map's interface layers (radar, power, sidebar, tab,
// scroll, tactical) that belongs to another class and is not converted
// yet is reached through a free function here: Seam::Class_Method(self,
// args...) whose whole body is Pending::Call<R>(0xADDRESS, self, args...).
// The call aborts unless a test installed a handler of that exact
// signature. When the owner converts the function, the forwarder becomes
// the real call (or goes, its callers calling the member).

#include "core/basicstructures.h"

class BeaconManagerClass;
class BuildingClass;
class CellClass;
class FactoryClass;
class GameOptionsClass;
class Surface;

namespace Seam {

// 0x47EC90 (?), CellClass's (835 bytes): the placement grid's square on
// `self` drawn at `where` within `bounds` (`alpha` for the alpha pass);
// answers whether the building may stand there. Named by behavior.
// TacticalClass::DrawPlacement calls it for every legal cell of the
// placed building's (and its copy's) foundation.
bool CellClass_DrawPlacement(CellClass * self, Point2D const * where, RectangleStruct const * bounds, bool alpha);

// 0x5FBF70 (?), GameOptionsClass's: the scroll method (+0x0C) as a
// thiscall answers it. Named by behavior. ScrollClass::DragScroll calls it
// on GameOptionsClass::Instance.
int GameOptionsClass_GetScrollMethod(GameOptionsClass * self);

// 0x732950 (?), the command bar's TypeSelect button (729 bytes). Named
// by behavior. TabClass::Update calls it.
void Game_TypeSelect();

// 0x4C9C50 (?), FactoryClass's: its OnHold byte (+0x5C) as a thiscall
// answers it. Named by behavior. StripClass::AI calls it.
bool FactoryClass_IsOnHold(FactoryClass * self);

// 0x734250 (?), the sidebar tab's object: `self` (a building) kept in
// TechnoClass::SidebarTabObjects, [1] for a defense (its type's BuildCat
// 5), [0] otherwise. Named by behavior. StripClass::AI calls it for a
// finished building.
void BuildingClass_SetSidebarTabObject(BuildingClass * self);

// 0x431700, BeaconManagerClass::DrawRadar (YRpp's name; 241 bytes): on
// the frames a beacon shows (the frame counter modulo
// RadarBeaconAnimPeriod below RadarBeaconFrameCount + 1, with a beacon
// allocated), each placed beacon the player may see (BeaconClass
// DrawRadar on `surface` within `bounds`). RadarClass::DrawPicture calls
// it on the radar's surface with its whole rectangle.
void BeaconManagerClass_DrawRadar(BeaconManagerClass * self, Surface * surface, RectangleStruct bounds);

// 0x431800 (?), BeaconManagerClass's (207 bytes): whether a placed beacon
// the player may see shows on this frame (the same tests as DrawRadar).
// Named by behavior. RadarClass::DrawPicture asks it whether the radar
// must be drawn although nothing else changed.
bool BeaconManagerClass_IsRadarBeaconShown(BeaconManagerClass * self);

} // namespace Seam
