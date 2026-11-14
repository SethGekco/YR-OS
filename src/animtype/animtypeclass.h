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

	// Slot 35 (+0x8C): no animation is made through its type either (xor
	// eax, eax; ret 4), the same answer as the base's stub.
	// gamemd 0x428E90 AnimTypeClass::CreateObject(HouseClass *)
	ObjectClass * CreateObject(HouseClass * owner) override { (void)owner; return nullptr; }

	// Slot 10 (+0x28): only Next is forgotten when `object` goes; the
	// bases' parts are not called.
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): AbstractTypeClass's values, then Layer, the
	// drawing flags, MiddleFrameIndex, Damage, TiberiumChainReaction, the
	// frame range and sounds, the particle and detail counts, the random
	// loop delay, Translucency and Tiled (the executable's order).
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 39 (+0x9C), YRpp LoadImage: the picture, loaded on the first
	// call when the type has none and DemandLoad asks for one. The file is
	// ImageFile (the ID when ImageFile is empty) + ".SHP"; for a Theater
	// type the ID (quirk: not ImageFile) + "." + the scenario's theater
	// extension; for a NewTheater type the ".SHP" name with the theater's
	// letter in second place (ImageName_SetTheaterLetter). It is read whole
	// through CCFileClass, and when that finds nothing the generic name
	// (ImageName_SetGenericLetter) is read; ImageAllocated is set for a
	// file found. Then slot 40 measures it (for the scenario's theater).
	// Loading fills Image: the original is not const.
	SHPStruct * GetImage() const override;

	// (?) A DemandLoad, FreeLoad type frees the picture it loaded
	// (ImageAllocated cleared); what an animation's destructor does to its
	// type. Named by behavior (0x428DE0).
	void FreeLoadedImage();

	// Slot 40 (+0xA0), YRpp Load2DArt (YRpp gives no parameter; the
	// executable's ret 4 takes the theater): unless DemandLoad, a Theater
	// type loads through ObjectTypeClass::LoadTheaterImage and any other
	// type frees an image of its own and fetches the ".SHP" name of
	// ImageFile (the ID when empty) with `theater`'s letter in second place
	// from the mixes (MixFileClass::Retrieve, as a shape), then the generic
	// name. With a picture, unknown_2A4 is set, End becomes its frame count
	// when 0 (half that for a Shadow type), LoopEnd becomes End when 0,
	// MiddleFrameIndex half the frame count, and the middle frame's size
	// -1 (unmeasured).
	virtual void Load2DArt(int theater);

	// Names from YRpp's AnimTypeClass.h; the defaults are the ones the
	// unconverted INI constructor (0x427530) stores where converted code
	// depends on them (-1 for "none").
	int ArrayIndex = -1;             // +0x294
	int MiddleFrameIndex = 0;        // +0x298  the frame at which the animation does its damage and marks (AnimClass::Middle)
	int MiddleFrameWidth = 0;        // +0x29C  that frame's width and height; -1 until AnimClass::Middle measures them
	int MiddleFrameHeight = 0;       // +0x2A0
	unsigned char unknown_2A4 = 0;   // +0x2A4  YRpp's name; 1 once Load2DArt has a picture
	double Damage = 0.0;             // +0x2A8
	int Rate = 0;                    // +0x2B0  frames of game time per animation frame
	int Start = 0;                   // +0x2B4  the first frame (Start=)
	int LoopStart = 0;               // +0x2B8
	int LoopEnd = 0;                 // +0x2BC  -1 until the AnimClass constructor copies End
	int End = 0;                     // +0x2C0  the last frame (End=); -1 until the AnimClass constructor counts the picture's frames
	int LoopCount = 0;               // +0x2C4
	AnimTypeClass * Next = nullptr;  // +0x2C8  YRpp's name
	int SpawnsParticle = -1;         // +0x2CC  an index into ParticleTypeClass::Array, -1 for none
	int NumParticles = 0;            // +0x2D0
	int DetailLevel = 0;             // +0x2D4
	int TranslucencyDetailLevel = 0; // +0x2D8
	int RandomLoopDelayMin = 0;      // +0x2DC  YRpp: RandomLoopDelay (a RandomStruct)
	int RandomLoopDelayMax = 0;      // +0x2E0
	int RandomRateMin = 0;           // +0x2E4  YRpp: RandomRate (a RandomStruct)
	int RandomRateMax = 0;           // +0x2E8
	int Translucency = 0;            // +0x2EC
	int Report = -1;                 // +0x2F8  the sound it starts with (VocClass index)
	int StopSound = -1;              // +0x2FC  the sound it ends with
	double Elasticity = 0.0;         // +0x310
	double MinZVel = 0.0;            // +0x318
	double unknown_double_320 = 0.0; // +0x320  YRpp's name; (?) the highest starting Z speed of a Bouncer
	double MaxXYVel = 0.0;           // +0x328
	int YSortAdjust = 0;             // +0x340
	int ZAdjust = 0;                 // +0x348
	int RunningFrames = 0;           // +0x350  YRpp's name: a burning infantry's running frames (ObjectClass::Update)
	bool IsFlamingGuy = false;       // +0x354  YRpp's name: a burning infantry, which runs on after landing
	bool IsVeins = false;            // +0x355
	bool IsMeteor = false;           // +0x356
	bool TiberiumChainReaction = false; // +0x357
	bool Bouncer = false;            // +0x35A
	bool Tiled = false;              // +0x35B
	bool ShouldUseCellDrawer = false; // +0x35C  YRpp's name: drawn with the palette and light of the cell (or building) it stands on
	bool DemandLoad = false;         // +0x35E  the picture is loaded on the first GetImage (YRpp: not read from the INI)
	bool FreeLoad = false;           // +0x35F  YRpp's name: a picture loaded on demand is freed with its animation (not read from the INI)
	bool Normalized = false;         // +0x362
	enum Layer Layer = Layer::Ground; // +0x364  YRpp Layer; where a free-standing animation is drawn
	bool Flat = false;               // +0x369
	bool Translucent = false;        // +0x36A
	bool Scorch = false;             // +0x36B
	bool Flamer = false;             // +0x36C
	bool Crater = false;             // +0x36D
	bool ForceBigCraters = false;    // +0x36E
	bool Sticky = false;             // +0x36F
	bool PingPong = false;           // +0x370
	bool Reverse = false;            // +0x371
	bool Shadow = false;             // +0x372

	// The index in AnimTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// (?) The same lookup for a name read from an INI key: the index of the
	// type whose ID is `id` (case-insensitive), or -1 for a null name, for
	// the name "<none>" and for a name no type has. Named by behavior.
	static int FindIndexUnlessNone(char const * id);

	// All animation types: Items and Count of the
	// DynamicVectorClass<AnimTypeClass*> at 0x8B4150 (MERGE when the vector
	// itself exists).
	static AnimTypeClass ** ArrayItems; // 0x8B4154
	static int ArrayCount;              // 0x8B4160
};
