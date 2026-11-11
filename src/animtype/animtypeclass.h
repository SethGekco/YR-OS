#pragma once

#include "object/objectclass.h"
#include "types/objecttypeclass.h"

// An animation type from artmd.ini (YRpp AnimTypeClass.h): an
// ObjectTypeClass followed by the animation keys. Only the type array
// lookup is converted so far; the INI constructor is not (MERGE), the
// default constructor is the loading path (see AbstractTypeClass()).
class AnimTypeClass : public ObjectTypeClass
{
public:
	// gamemd 0x428E50 AnimTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AnimType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x378).
	// gamemd 0x428E70 AnimTypeClass::Size() const
	int Size() const override { return 0x378; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 16 (+0x40).
	// gamemd 0x428E60 AnimTypeClass::GetArrayIndex() const
	int GetArrayIndex() const override { return ArrayIndex; }

	// Slot 32 (+0x80): animations are not placed through their type (xor
	// al, al; ret 8).
	// gamemd 0x428E80 AnimTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
	bool SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner) override { (void)mapCoords; (void)owner; return false; }

	// Names from YRpp's AnimTypeClass.h; the defaults are the ones the
	// unconverted INI constructor (0x427530) stores where converted code
	// depends on them (-1 for "none").
	int ArrayIndex = -1;             // +0x294
	int MiddleFrameIndex = 0;        // +0x298  the frame at which the animation does its damage and marks (AnimClass::Middle)
	int MiddleFrameWidth = 0;        // +0x29C  that frame's width and height; -1 until AnimClass::Middle measures them
	int MiddleFrameHeight = 0;       // +0x2A0
	int Rate = 0;                    // +0x2B0  frames of game time per animation frame
	int Start = 0;                   // +0x2B4  the first frame (Start=)
	int LoopEnd = 0;                 // +0x2BC  -1 until the AnimClass constructor copies End
	int End = 0;                     // +0x2C0  the last frame (End=); -1 until the AnimClass constructor counts the picture's frames
	int LoopCount = 0;               // +0x2C4
	int SpawnsParticle = -1;         // +0x2CC  an index into ParticleTypeClass::Array, -1 for none
	int NumParticles = 0;            // +0x2D0
	int RandomRateMin = 0;           // +0x2E4  YRpp: RandomRate (a RandomStruct)
	int RandomRateMax = 0;           // +0x2E8
	int Report = -1;                 // +0x2F8  the sound it starts with (VocClass index)
	int StopSound = -1;              // +0x2FC  the sound it ends with
	double Elasticity = 0.0;         // +0x310
	double MinZVel = 0.0;            // +0x318
	double unknown_double_320 = 0.0; // +0x320  YRpp's name; (?) the highest starting Z speed of a Bouncer
	double MaxXYVel = 0.0;           // +0x328
	int YSortAdjust = 0;             // +0x340
	int ZAdjust = 0;                 // +0x348
	bool IsVeins = false;            // +0x355
	bool IsMeteor = false;           // +0x356
	bool TiberiumChainReaction = false; // +0x357
	bool Bouncer = false;            // +0x35A
	bool Normalized = false;         // +0x362
	enum Layer Layer = Layer::Ground; // +0x364  YRpp Layer; where a free-standing animation is drawn
	bool Scorch = false;             // +0x36B
	bool Crater = false;             // +0x36D
	bool ForceBigCraters = false;    // +0x36E
	bool Reverse = false;            // +0x371
	bool Shadow = false;             // +0x372

	// The index in AnimTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// All animation types: Items and Count of the
	// DynamicVectorClass<AnimTypeClass*> at 0x8B4150 (MERGE when the vector
	// itself exists).
	static AnimTypeClass ** ArrayItems; // 0x8B4154
	static int ArrayCount;              // 0x8B4160
};
