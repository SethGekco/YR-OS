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

class MovieSubtitles;

namespace Seam {

// Wave 14b closed the last five of the earlier waves (0x481A00 CellClass::
// CollectCrate, 0x4265B0 ::Direction_Between, 0x6B0880 SlaveManagerClass::
// IsHomeCell, 0x772A50 ArmorType_FindIndex and 0x755CD0 VoxLib::VoxLib;
// their callers call the functions directly). The includes above stay:
// files of other ranges include this header.

// The movie players' subtitles (wave 15b): the 0x34-byte object of the
// upper range's code at 0x6C9900 .. 0x6CABA0 (no class declared yet;
// MovieSubtitles is only named). The Bink and VQA players (movie/) call:
// 0x6C99D0, a __fastcall with the movie's name in ECX: the subtitles read
// for the movie (a new object), or null.
MovieSubtitles * MovieSubtitles_Load(char const * name);
// 0x6C9AE0: the lines and the picture freed (not the object).
void MovieSubtitles_Free(MovieSubtitles * self);
// 0x6C9C60: the lines due at `time` (in 1/60 s) shown; true when the
// picture changed.
bool MovieSubtitles_Update(MovieSubtitles * self, unsigned time);
// 0x6C9D20: back to the first line, none shown.
void MovieSubtitles_Rewind(MovieSubtitles * self);
// 0x6C9D30: a callback (called with the line in ECX) instead of the
// picture.
void MovieSubtitles_SetCallback(MovieSubtitles * self, void * callback);

// The DirectSound primary buffer around a movie (wave 15b; the lower
// range's audio code):
// 0x40A7A0: the DirectSound object (0x87E89C).
void * Audio_DirectSound();
// 0x40A7C0, a __fastcall (`rate` in ECX, `bits` in EDX): the primary
// buffer stopped and set to that format with `channels`, played again.
void Audio_SetPrimaryFormat(int rate, int bits, int channels);
// 0x40A850: the primary buffer back to the sound system's own format.
void Audio_RestorePrimaryFormat();

} // namespace Seam
