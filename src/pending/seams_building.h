#pragma once

// Not game functions: the forwarding seams of the BuildingClass work
// (AGENTS.md, runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another class's owner and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BuildingClass;
class BuildingTypeClass;
class HouseClass;
class LightSourceClass;
class RadarClass;
class TechnoClass;
struct SHPStruct;

namespace Seam {

// 0x705E00 TechnoClass::DrawObject (YRpp's name and parameter list): draws
// frame `frame` of `shape` for the object at `location`, cut to `bounds`,
// at the depth `zAdjust` with the depth gradient `zGradient`, lit by
// `brightness` and tinted with `tint`, against the depth shape `zShape`
// (frame `zFrame`, moved by the two offsets). Called by
// BuildingClass::DrawIt.
void TechnoClass_DrawObject(TechnoClass const * self, SHPStruct * shape, int frame, Point2D const * location,
	RectangleStruct const * bounds, int unknown5, int unknown6, int zAdjust, int zGradient, int unknown9,
	int brightness, int tint, SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, int unknown16);

// 0x656580 (?) RadarClass::GetFoundationPixels: the radar's list of pixel
// offsets a building of `type`'s Foundation covers (the vector at +0x1278
// + Foundation * 0x18). Called by BuildingClass::RadarTrackingStart /
// RadarTrackingStop.
DynamicVectorClass<Point2D> * RadarClass_GetFoundationPixels(RadarClass * self, BuildingTypeClass * type);

// 0x554A60 LightSourceClass::Activate(DWORD) and 0x554A80
// LightSourceClass::Deactivate(DWORD). Called by BuildingClass::EnableStuff
// / GoOnline and DisableStuff.
void LightSourceClass_Activate(LightSourceClass * self, unsigned unknown);
void LightSourceClass_Deactivate(LightSourceClass * self, unsigned unknown);

// 0x50DB00 HouseClass::sub_50DB00(BuildingClass *): what a house does when
// a construction yard becomes (or stays) its primary one. Called by
// BuildingClass::MakePrimaryFactory.
int HouseClass_sub_50DB00(HouseClass * self, BuildingClass * building);

// The byte at 0x880CF4 (the Map object +0x150C), which BuildingClass::Unlimbo
// sets before it asks for the sidebar's redraw. MERGE: belongs to the map
// layer that owns it once that declares it.
extern bool MapByte_880CF4; // 0x880CF4

} // namespace Seam
