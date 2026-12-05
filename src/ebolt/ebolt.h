#pragma once

#include "runtime/structures.h"

class UnitClass;

// A Tesla bolt being drawn between two points (YRpp EBolt.h), 0x30 bytes.
// Converted: the constructor, Fire, SetOwner, ClearOwner, GetSourceCoords,
// the destructor and Draw.
class EBolt
{
public:
	// Everything zero but the lifetime, which starts at 0x10000 and is
	// halved every draw.
	EBolt();

	// Forgets the owner, which forgets this bolt.
	~EBolt();

	// Where the bolt starts: the owner's firing position for WeaponSlot,
	// or, without an owner, the no-position value (0, 0, 0).
	CoordStruct * GetSourceCoords(CoordStruct * result) const;

	// Starts the bolt from `from` to `to`, `zAdjust` (stored at +0x18)
	// the screen offset the drawing lifts it by. Random takes a number in
	// [0, 256] (the game-wide generator), the bolt joins EBolt::Array (the
	// DynamicVectorClass<EBolt *> at 0x8A0E88; a failure to grow leaves
	// it out), and a DefaultSparkSystem particle system is made at `to`.
	void Fire(CoordStruct from, CoordStruct to, int zAdjust);

	// Takes `unit` as the owner, firing from its weapon `weaponSlot`, when
	// it is a live vehicle on the map; anything else is ignored.
	void SetOwner(UnitClass * unit, int weaponSlot);

	// Forgets the owner and clears its ElectricBolt back-pointer.
	void ClearOwner();

	// (?) Draws the bolt from `from` to `to` on DSurface::Composite: a
	// middle line in the display palette's colour 15 and two side lines in
	// its colour `colorIndex`, each broken at points put halfway and moved
	// by the game-wide generator (the first point also by six sine waves
	// of Random), until the pieces are 64 leptons or shorter or eight
	// halves wait (see the definition). The depth at `from` is lifted by
	// unknown_18, at `to` by nothing. Nothing for a zero length.
	void Draw(CoordStruct from, CoordStruct to, int colorIndex);

	// (YRpp: DrawAll, named in a comment) Every bolt, from the last: a
	// bolt with an owner starts at the owner's firing position for
	// WeaponSlot (GetFLH over a zero base) unless that is the no-position
	// value (0, 0, 0). A bolt with Lifetime left is drawn (Draw, colour 5
	// when AlternateColor, else 10) when its two ends on screen
	// (TacticalClass::CoordsToClient) have a part inside the view
	// (Line_In_Bounds with DSurface::ViewBounds), and its Random counts
	// one more either way. Lifetime is halved; a bolt left with none
	// leaves the list and is deleted (the owner forgets it). The tactical
	// view's Render calls it.
	static void DrawAll();

	// (?) 0x4C1E70: one line of a bolt on DSurface::Composite through slot
	// 13 (DrawLineColor_AZ, +0x34), cut to DSurface::ViewBounds, from
	// `from` to `to` in the display palette's colour `colorIndex`
	// (PALETTE_PAL: a byte on an 8-bit palette, else a word), each end's
	// depth its lift less TacticalClass::AdjustForZ of its height, 2 nearer;
	// the depth is not written. Draw has it in line (three times a part);
	// nothing calls it. Named by behavior.
	static void Draw_Line(CoordStruct from, CoordStruct to, int colorIndex, int fromLift, int toLift);

	// (?) 0x4C2790: DrawAll's step for one bolt, without the owner's
	// position and the removal: with Lifetime left, the bolt is drawn
	// (Draw, colour 5 when AlternateColor, else 10) when its two points on
	// the screen (TacticalClass::CoordsToClient) have a part inside the
	// view (Line_In_Bounds with DSurface::ViewBounds), and Random counts
	// one more; then Lifetime is halved (an arithmetic shift). DrawAll has
	// it in line; nothing calls it. Named by behavior.
	void Draw_And_Fade();

	// (YRpp: DeleteAll, named in a comment) Deletes every bolt in the list
	// (each owner forgets its bolt; null entries are passed over), then
	// empties the list and frees its storage (DynamicVectorClass::Clear in
	// line). Called when a scenario is cleared (0x534450).
	static void DeleteAll();

	CoordStruct Point1{};          // +0x00
	CoordStruct Point2{};          // +0x0C
	int unknown_18 = 0;            // +0x18  YRpp: unknown_18 (duration?)
	int Random = 0;                // +0x1C
	UnitClass * Owner = nullptr;   // +0x20  YRpp types it TechnoClass; the game stores a UnitClass
	int WeaponSlot = 0;            // +0x24
	int Lifetime = 0;              // +0x28
	bool AlternateColor = false;   // +0x2C
};
