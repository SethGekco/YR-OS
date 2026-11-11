#pragma once

#include "runtime/vectorclass.h"
#include "types/objecttypeclass.h"

class AnimTypeClass;
enum class LandType : int;

// An overlay type (walls, ore, crates, rubble; [OverlayTypes] in
// rulesmd.ini): an ObjectTypeClass (0x294 bytes) followed by the keys
// below, 0x2BC bytes in all (YRpp OverlayTypeClass.h). The INI
// constructor is not converted yet (MERGE); the default constructor is
// the loading path (see AbstractTypeClass()). The GetImage override
// (0x5FEDE0, a demand load through CCFileClass) is not converted and the
// base body answers meanwhile (see src/types/objecttypeclass.h).
class OverlayTypeClass : public ObjectTypeClass
{
public:
	// Slot 3 (+0x0C), IPersist: the class id
	// {5AF2CE79-0634-11D2-ACA4-006008055BB5}; E_POINTER without `id`.
	long GetClassID(ClassID * id) const override;

	// gamemd 0x5FEF00 OverlayTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::OverlayType; }

	// Slot 12 (+0x30): the object's size, 0x2BC bytes.
	// gamemd 0x5FEF10 OverlayTypeClass::Size() const
	int Size() const override { return 0x2BC; }

	// Slot 16 (+0x40): mov eax, [ecx+0x294].
	// gamemd 0x5FEF20 OverlayTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 27 (+0x6C), YRpp vt_entry_6C: `source` copied to `dest`, the
	// same body as ObjectTypeClass's (0x41CF80) at an address of its own.
	// gamemd 0x5FEA30 OverlayTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
	CoordStruct * vt_entry_6C(CoordStruct * dest, CoordStruct * source) const override
	{
		*dest = *source;
		return dest;
	}

	// Slot 36 (+0x90): one cell and the terminator, a static of this class's
	// own (0xAC1640 in the executable, made on the first call).
	CellStruct * GetFoundationData(bool includeBib) const override;

	// Slot 32 (+0x80): makes an overlay of this type at `mapCoords` for no
	// house (owner index -1; `owner` is not used): always true (the
	// executable only answers false when the allocation fails).
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override;

	// (?) The colour of frame `frame` of the overlay's picture (the frame
	// header's colour, SHPStruct::GetColor), for the radar: the picture is
	// GetImage's (slot 39), or CellAnim's when the type has none; black
	// when neither has one. Quirk kept: for the overlay types numbered 127
	// to 138 and 147 to 158 green and blue change places. Named by
	// behavior.
	ColorStruct * GetFrameColor(ColorStruct * result, int frame);

	// All overlay types: the DynamicVectorClass<OverlayTypeClass*> at
	// 0xA83D80. ArrayItems and ArrayCount are references into it, kept for
	// the code written against the pair (the wall and ore tests index
	// Items by OverlayTypeIndex).
	static DynamicVectorClass<OverlayTypeClass *> Array;
	static OverlayTypeClass **& ArrayItems; // 0xA83D84
	static int & ArrayCount;                // 0xA83D90

	int ArrayIndex = -1;                 // +0x294
	LandType Land;                       // +0x298  YRpp: LandType (initialized in the constructor)
	AnimTypeClass * CellAnim = nullptr;  // +0x29C
	int DamageLevels = 0;                // +0x2A0
	int Strength = 0;                    // +0x2A4  YRpp's name; hides ObjectTypeClass::Strength as YRpp does
	bool Wall = false;                   // +0x2A8
	bool Tiberium = false;               // +0x2A9
	bool Crate = false;                  // +0x2AA
	bool CrateTrigger = false;           // +0x2AB
	bool NoUseTileLandType = false;      // +0x2AC
	bool IsVeinholeMonster = false;      // +0x2AD
	bool IsVeins = false;                // +0x2AE
	bool ImageLoaded = false;            // +0x2AF
	bool Explodes = false;               // +0x2B0
	bool ChainReaction = false;          // +0x2B1
	bool Overrides = false;              // +0x2B2
	bool DrawFlat = false;               // +0x2B3
	bool IsRubble = false;               // +0x2B4
	bool IsARock = false;                // +0x2B5
	ColorStruct RadarColor{};            // +0x2B6

	OverlayTypeClass();
};
