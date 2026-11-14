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

// Wave 16b: the VQA library (movie/vqalibrary.h) calls two six-byte
// functions of the lower range's sound code around a movie's sound, both
// `mov eax, 1; ret` (not converted). VQA::Open calls the first after the
// sound opened; VQA::Close the second when the first was called. Their
// answers are not read.
int Audio_Unknown4125F0(); // 0x4125F0
int Audio_Unknown412600(); // 0x412600

// Wave 16b: the clocks and the sound handler VQAClass gives the library
// (VQAClass::VQAClass 0x759260), the lower range's audio code: with option
// 4 the clock is 0x412540, a five-byte `jmp 0x4E24A0` (FUN_004E24A0, the
// system clock at 60 a second, not converted); else 0x4116A0, the sound
// clock (it falls back to 0x4E24A0); the sound handler is 0x411820. The
// last two are not ledger functions. Called by the library whenever a
// VQAClass movie opens, plays or seeks.
unsigned Clock_Unknown4E24A0(); // 0x4E24A0
unsigned Audio_Unknown4116A0(VQAHandle * handle); // 0x4116A0
int Audio_Unknown411820(VQAHandle * handle, int command, void * data, int size); // 0x411820

// Wave 16b: the house's save (HouseClass::Save 0x504080) hands its base
// plan and its twelve counters to the lower range's savers, neither
// converted: BaseClass's slot 1 (0x42F070, FUN_0042F070; BaseClass does
// not declare it) and CounterClass's (0x49FB70, FUN_0049FB70: Total,
// Capacity, then that many counts). The house does not read their
// answers.
long BaseClass_Save(BaseClass * base, IStream * stream); // 0x42F070
long CounterClass_Save(CounterClass const * counter, IStream * stream); // 0x49FB70

// Wave 16b: the house's load (HouseClass::Load 0x503040) and its loading
// constructor (HouseClass::ConstructNoInit 0x4F5190) hand the base plan
// and the twelve counters to the lower range's code, none converted:
// BaseClass's slot 0 (0x42EE30, FUN_0042EE30; not declared) and its
// loading constructor (0x42F1E0: the three vectors anew), CounterClass's
// load (0x49FBE0: the header anew, Total, the capacity, then that many
// counts) and its loading constructor (0x49F9B0: the header anew, Total
// 0). The house does not read the loads' answers.
long BaseClass_Load(BaseClass * base, IStream * stream); // 0x42EE30
void BaseClass_NoInit(BaseClass * base); // 0x42F1E0
long CounterClass_Load(CounterClass * counter, IStream * stream); // 0x49FBE0
void CounterClass_NoInit(CounterClass * counter); // 0x49F9B0

// Wave 16b: the house's scenario reader (HouseClass::Read_INI 0x500B40)
// ends by handing the base plan its part of the house's section to the
// lower range's BaseClass reader (0x42EBE0, FUN_0042EBE0, not converted:
// PercentBuilt, NodeCount and the numbered nodes). Its answer is none.
void BaseClass_Read_INI(BaseClass * base, CCINIClass & ini, char const * section); // 0x42EBE0

} // namespace Seam
