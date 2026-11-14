#pragma once

// Not game functions: the middle range's forwarding seams (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// A callee that belongs to another range's class and is not converted yet
// is reached through a free function here: Seam::Class_Method(self, args...)
// whose whole body is Pending::Call<R>(0xADDRESS, self, args...). The call
// aborts unless a test installed a handler of that exact signature. When
// the owner converts the function, the forwarder's callers call the real
// member and the forwarder goes.

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AnimClass;
class BuildingClass;
class CaptureManagerClass;
class CellClass;
class FacingClass;
class FootClass;
class HouseClass;
class InfantryClass;
class ObjectClass;
class SlaveManagerClass;
class SuperClass;
class TechnoClass;
class TechnoTypeClass;
class CCFileClass;
class VoxLib;
struct StorageClass;

namespace Seam {

// Wave 14b closed the last five of the earlier waves (0x481A00 CellClass::
// CollectCrate, 0x4265B0 ::Direction_Between, 0x6B0880 SlaveManagerClass::
// IsHomeCell, 0x772A50 ArmorType_FindIndex and 0x755CD0 VoxLib::VoxLib;
// their callers call the functions directly). The includes above stay:
// files of other ranges include this header.

// Wave 16a closed the eight of wave 15b: the movie players' subtitles
// (0x6C99D0 MovieSubtitles::Load, 0x6C9AE0 Free, 0x6C9C60 Update, 0x6C9D20
// Rewind, 0x6C9D30 SetCallback) and the DirectSound primary buffer around a
// movie (0x40A7A0 Audio::DirectSound, 0x40A7C0 SetPrimaryFormat, 0x40A850
// RestorePrimaryFormat), converted by the media pass; the players call
// them directly. No forwarder is open here.

} // namespace Seam
