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
class BaseClass;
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
class CCINIClass;
class VoxLib;
struct StorageClass;
struct VQAHandle;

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

// Wave 17a closed three of wave 16b: 0x4125F0 and 0x412600 (audio/
// vqasound.h, VQA::Open and VQA::Close call them) and the clock 0x4E24A0
// (runtime/tickclock.h, TickClock::Ticks); and the seven of the house's
// base plan and counters (BaseClass 0x42F070, 0x42EE30, 0x42F1E0,
// 0x42EBE0 and CounterClass 0x49FB70, 0x49FBE0, 0x49F9B0: HouseClass's
// save, load, loading constructor and INI reader call the members).

// Wave 16b: the sound clock and the sound handler VQAClass gives the
// library (VQAClass::VQAClass 0x759260), the lower range's audio code:
// without option 4 the clock is 0x4116A0, the sound clock (it falls back to
// TickClock::Ticks 0x4E24A0); the sound handler is 0x411820. Neither is a
// ledger function. Called by the library whenever a VQAClass movie opens,
// plays or seeks.
unsigned Audio_Unknown4116A0(VQAHandle * handle); // 0x4116A0
int Audio_Unknown411820(VQAHandle * handle, int command, void * data, int size); // 0x411820

} // namespace Seam
