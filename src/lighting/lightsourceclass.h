#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class LightConvertClass;

// A light on the map (YRpp LightSourceClass.h): an AbstractClass (0x24
// bytes) followed by its strength, tint and position, 0x4C bytes. Converted
// from gamemd 0x554760 / 0x555080 / 0x555070 / 0x555130 / 0x555140 and the
// switching and relighting code at 0x554A60..0x555150; Load and Save
// (wave 16b).
//
// Switching a light on or off (or changing it) relights the cells it
// reaches. Done at once, each cell's light is worked out again then and
// there (CellClass::InitLightConvert without an object). Deferred, each
// cell goes into PendingCells and UpdateLightConverts works the queue off
// in time slices: it asks every queued cell for the light it would have
// now (CellClass::GetLightConvert), then, once all are asked and a call
// still has (almost) its whole time budget left, gives every cell what was
// asked and empties the queue.
class LightSourceClass : public AbstractClass
{
public:
	// (?) A cell waiting to be relit; only pointers to it are held so far
	// (the name is the one in its vector's vtable,
	// DynamicVectorClass<LightSourceClass::PendingCellClass*>).
	class PendingCellClass;

	// Switches the light off first when it is on (relighting at once).
	// Leaves Array.
	~LightSourceClass() override;

	// A light at (x, y, z) reaching `visibility` leptons, of `intensity`
	// and the tint given; detail level 2, switched off; appended to Array
	// (when the vector takes it).
	LightSourceClass(int x, int y, int z, int visibility, int intensity, int red, int green, int blue);

	// The class factory's light (TClassFactory<LightSourceClass>, 0x6BFC90
	// makes one): no intensity, no tint, at the zero coordinate (0xABCA00),
	// reaching 0 leptons, switched off; appended to Array (when the
	// vector takes it). DetailLevel is not written by the executable
	// (whatever the allocation held); the member's 2 here.
	LightSourceClass();

	// The loading constructor (YRpp's noinit_t; 0x5548E0, no caller):
	// AbstractClass's (0x4101C0) and the four vtables (0x7ED028, 0x7ED00C,
	// 0x7ED004, 0x7ECFFC), the compiler's part here: nothing a field holds
	// changes.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by; 0 (S_OK), or 0x80004003 (E_POINTER) for null.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 11 (+0x2C).
	// gamemd 0x555140 LightSourceClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::LightSource; }

	// Slot 12 (+0x30): the object's size in bytes.
	// gamemd 0x555130 LightSourceClass::Size() const
	int Size() const override { return 0x4C; }

	// Slot 13 (+0x34): nothing of its own; AbstractClass's.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 5 (+0x14): the image (AbstractClass::Internal_Load), then the
	// loading constructor (AbstractClass's, nothing to do, and the
	// vtables); 0, or the read's HRESULT.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): the image (AbstractClass::Internal_Save); 0, or the
	// write's HRESULT.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// The save image: the light's fields at their offsets.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// YRpp's names. Switch the light on (or off) when it is not already,
	// relighting its cells; `deferred` queues them in PendingCells.
	void Activate(bool deferred);
	void Deactivate(bool deferred);

	// YRpp's name: takes a new intensity and tint; a light that is on
	// relights its cells (`deferred` as for Activate). Quirk kept: the
	// change is recognised by the intensity, the red and the blue only, and
	// the blue is compared with the old red: a change of green alone, or
	// any blue with the red unchanged and the old red equal to it, is
	// passed over.
	void ChangeLevels(int intensity, int red, int green, int blue, bool deferred);

	// (?) Relights the cells within LightVisibility of the light (cell
	// centres, the game's square root, truncated), when lighting is on
	// (LightingEnabled) and the light's DetailLevel is within the game's;
	// then the sidebar's full redraw. Deferred, a queue left from before is
	// first worked off whole, then every cell goes into PendingCells with
	// the plain values; else every cell is relit at once. Only cells of the
	// 512 x 512 allocated grid count. Named by behavior.
	void UpdateCells(bool deferred);

	// YRpp's name. Works PendingCells off, within `budget` milliseconds of
	// MillisecondTimerClass::Lighting (checked every 16 cells, from the end
	// of the queue backwards, resumed by the next call) unless `force`:
	// each queued cell not asked yet is asked for its light. When all are
	// asked, the queue is applied and emptied (the sidebar's full redraw
	// after it) by a call that is forced or has at least `budget` - 1 of
	// its milliseconds left. Every call counts in CallCount; when time is
	// left and Interval calls passed since the last time, the executable
	// offers the rest to a hook that does nothing (Game::AlwaysFalse) and
	// sets Interval to 50 again. A __fastcall static.
	static void UpdateLightConverts(int budget, bool force);

	// (?) Every light and every deferred cell deleted, with relighting
	// (LightingEnabled) off meanwhile: while Array holds lights the front
	// one is deleted (when not null) and the front entry removed; then
	// each deferred cell freed and removed the same way. Since a light's
	// destructor takes itself out of Array, every second light only leaves
	// Array (a quirk kept; see the definition). Named by behavior;
	// ScenarioClass::Clear_Scenario calls it.
	static void DeleteAll();

	static DynamicVectorClass<LightSourceClass *> Array; // 0xABCA10
	// The deferred cells (0xABCA40, its own vector; the name is the one in
	// the vector's vtable).
	static DynamicVectorClass<PendingCellClass *> PendingCells;
	// (?) 0x829AE4: relighting happens at all (true in the executable's data).
	static bool LightingEnabled;
	// (?) The deferred queue's state: calls of UpdateLightConverts
	// (0xABCA74), the count at the last offer to the hook (0xABCA78), the
	// calls between offers (0x829AE8, 50), the next cell to ask from the end
	// (0xABCA7C), the cells left to ask (0xABCA80) and all asked (0xABCA84).
	static unsigned UpdateCount;
	static unsigned LastOfferCount;
	static unsigned OfferInterval;
	static int ScanIndex;
	static int ScanRemaining;
	static bool ScanDone;

	int LightIntensity = 0;    // +0x24
	int LightTint[3] = {};     // +0x28  YRpp TintStruct (red, green, blue)
	int DetailLevel = 2;       // +0x34
	CoordStruct Location;      // +0x38
	int LightVisibility = 0;   // +0x44
	bool Activated = false;    // +0x48
};

// One deferred cell, 0x14 bytes (operator new in UpdateCells): the light
// it was asked for and the cell. Queued with no object and the plain
// values (scale 0x10000, lights 0, 1000 three times).
class LightSourceClass::PendingCellClass
{
public:
	LightConvertClass * Convert = nullptr; // +0x00  null until asked
	int Scale = 0x10000;                   // +0x04
	unsigned short Lights = 0;             // +0x08
	unsigned short Ambient = 1000;         // +0x0A
	unsigned short Normal = 1000;          // +0x0C
	unsigned short Terrain = 1000;         // +0x0E
	CellStruct Cell{};                     // +0x10
};

namespace Lighting {

// (?) Brings a tint and the brightness that goes with it into the form the
// light tables are built from: the largest of the three components becomes
// 1000 (one, in thousandths) and the brightness takes up the difference.
// Each component is first clamped to 0..2000. When all three are 1000
// nothing more happens to them and `scale` is 0x10000. Otherwise `scale` is
// the largest component as a 16.16 fraction of 1000 (truncated), the other
// two are divided by it (truncated), and `intensity` is multiplied by it
// (>> 16). A largest component under 0x42 / 65536 of 1000 (that is, 0)
// gives the neutral tint instead: 1000 each, scale 0x10000, intensity 0.
// At the end `intensity` is capped at 2000 (not clamped at 0).
// Which one counts as the largest on a tie: red when it is no smaller than
// both others; else green when it is no smaller than blue; else blue.
// Quirk kept: with red the largest the other two are divided by the
// unrounded product, with green or blue by the truncated `scale`.
// A __fastcall free function in the executable (`scale` in ECX,
// `intensity` in EDX). Named by behavior.
void NormalizeTint(int * scale, int * intensity, int * red, int * green, int * blue);

} // namespace Lighting
