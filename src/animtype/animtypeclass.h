#pragma once

#include "object/objectclass.h"
#include "types/objecttypeclass.h"

class OverlayTypeClass;
class WarheadTypeClass;
struct IStream; // platform/com.h

// An animation type from artmd.ini (YRpp AnimTypeClass.h): an
// ObjectTypeClass followed by the animation keys. The default constructor
// is the loading path (see AbstractTypeClass()); the INI constructor is
// the named one.
class AnimTypeClass : public ObjectTypeClass
{
public:
	// The loading path (see AbstractTypeClass()): no registration, the
	// header's defaults.
	AnimTypeClass() = default;

	// A type named `id` (ObjectTypeClass's constructor), with the
	// executable's starting values (they differ from the header's
	// defaults, which the loading path and the tests keep): Rate 1,
	// MakeInfantry, Report and StopSound -1, Elasticity 0.8 (as a float),
	// MinZVel and the Z speed above it 3.5, MaxXYVel 15, the Air layer,
	// ShouldUseCellDrawer and ShouldFogRemove set; a logic type
	// (IsLogic), radar-invisible, neither selectable nor a legal target,
	// insignificant, immune, no cell content. It gets an id
	// (Create_ID), is appended to Array and to the invalid-type
	// notification list, and ArrayIndex becomes its place in Array.
	explicit AnimTypeClass(char const * id);

	// Slot 8 (+0x20): the type leaves the invalid-type notification list
	// and Array (the first entry that is this type each; nothing for a
	// type that never was in them), then ObjectTypeClass's destructor.
	~AnimTypeClass() override;

	// (?) What the executable's no-init constructor (0x427850) does:
	// ObjectTypeClass's (0x5F7320), then the four vtable words.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// YRpp's name: the type named `name` (case-insensitive), or a new one
	// of that name (the INI constructor) when Array has none; null for
	// "<none>" and "none" (any case) and when the allocation fails.
	static AnimTypeClass * FindOrAllocate(char const * name);

	// (?) The same search over `array` instead of Array (the name in ECX,
	// the list in EDX: a second copy of the template, which the INI reader
	// calls with Array). A type it does not hold is still made with the INI
	// constructor, which adds it to Array. Named by behavior.
	static AnimTypeClass * FindOrAllocateIn(char const * name, DynamicVectorClass<AnimTypeClass *> const & array);

	// Slot 25 (+0x64): `ini` is reset, ObjectTypeClass's reader runs (its
	// false is answered), then the section named ID. Shadow first: a change
	// halves End (toward zero) when it becomes set and doubles it when it
	// clears, and LoopEnd is lowered to End. A type with an ImageFile and no
	// picture reads Theater and NewTheater from the art INI; any type with
	// an ImageFile then runs Load2DArt(-1). Then Layer, AltPalette (from
	// the art INI too), the drawing flags, Rate (900 / n, 0 below 1, kept
	// for -1), Damage, the frame range, Next and Spawns (FindOrAllocateIn
	// over Array), the detail levels, RandomLoopDelay, the tiberium, bounce
	// and burn keys, the sounds (StartSound, else Report, as the start
	// sound; a name no sound has keeps the old one, except Report's -1),
	// BounceAnim, ExpireAnim, TrailerAnim (FindOrAllocate), Warhead,
	// SpawnsParticle (an index) and RandomRate (each 900 / n as Rate; the
	// highest at least 0 and the lowest at most the highest). True.
	bool LoadFromINI(INIClass * ini) override;

	// Slot 6 (+0x18): ObjectTypeClass's Save; any success is answered 0
	// (S_OK), a failure as it is.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14), IPersistStream: ObjectTypeClass's Load, whose failure
	// is answered; then the voxels (ObjectTypeClass::LoadVoxel) and the
	// theater's picture (LoadTheaterImage) are fetched again and the seven
	// type pointers (Next, ExpireAnim, TrailerAnim, BounceAnim, Spawns,
	// Warhead, TiberiumSpawnType) go to the swizzle manager. Unless
	// DemandLoad, a Theater type then fetches "<ID>.<the scenario
	// theater's extension>" from the mixes as its picture, and a
	// NewTheater one runs Load2DArt (slot 40) for the scenario's theater.
	// 0 after that.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 24 (+0x60): the art of `theater`, unless it is the one already
	// loaded (Theater::LastTheater) outside ArmageddonMode. A Theater type
	// that is not DemandLoad frees a picture of its own, and fetches
	// "<ID>.<the theater's extension>" from the mixes; any other
	// NewTheater type runs Load2DArt (slot 40).
	void LoadTheaterSpecificArt(int theater) override;

	// Not game functions: ObjectTypeClass's saved-game image (see
	// AbstractClass::Pack_Image) with the animation fields (+0x294 ..
	// +0x374) at their offsets, the pointers as their four bytes.
	// Unpack_Image takes them back (the pointers as ids until swizzled).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// gamemd 0x428E50 AnimTypeClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::AnimType; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x378).
	// gamemd 0x428E70 AnimTypeClass::Size() const
	int Size() const override { return 0x378; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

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

	// Names from YRpp's AnimTypeClass.h. The defaults are the loading
	// path's (and the tests'): the INI constructor's values where converted
	// code depends on them (-1 for "none"), zero elsewhere; the INI
	// constructor (0x427530) stores its own.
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
	AnimTypeClass * Spawns = nullptr; // +0x2F0
	int SpawnCount = 0;              // +0x2F4
	int Report = -1;                 // +0x2F8  the sound it starts with (VocClass index)
	int StopSound = -1;              // +0x2FC  the sound it ends with
	AnimTypeClass * BounceAnim = nullptr;  // +0x300
	AnimTypeClass * ExpireAnim = nullptr;  // +0x304
	AnimTypeClass * TrailerAnim = nullptr; // +0x308
	int TrailerSeperation = 0;       // +0x30C  YRpp's spelling (the INI key's)
	double Elasticity = 0.0;         // +0x310
	double MinZVel = 0.0;            // +0x318
	double unknown_double_320 = 0.0; // +0x320  YRpp's name; (?) the highest starting Z speed of a Bouncer
	double MaxXYVel = 0.0;           // +0x328
	WarheadTypeClass * Warhead = nullptr;  // +0x330
	int DamageRadius = 0;            // +0x334
	OverlayTypeClass * TiberiumSpawnType = nullptr; // +0x338
	int TiberiumSpreadRadius = 0;    // +0x33C
	int YSortAdjust = 0;             // +0x340
	int YDrawOffset = 0;             // +0x344
	int ZAdjust = 0;                 // +0x348
	int MakeInfantry = -1;           // +0x34C  an index into the rules' AnimToInfantry, -1 for none
	int RunningFrames = 0;           // +0x350  YRpp's name: a burning infantry's running frames (ObjectClass::Update)
	bool IsFlamingGuy = false;       // +0x354  YRpp's name: a burning infantry, which runs on after landing
	bool IsVeins = false;            // +0x355
	bool IsMeteor = false;           // +0x356
	bool TiberiumChainReaction = false; // +0x357
	bool IsTiberium = false;         // +0x358
	bool HideIfNoOre = false;        // +0x359
	bool Bouncer = false;            // +0x35A
	bool Tiled = false;              // +0x35B
	bool ShouldUseCellDrawer = false; // +0x35C  YRpp's name: drawn with the palette and light of the cell (or building) it stands on
	bool UseNormalLight = false;     // +0x35D
	bool DemandLoad = false;         // +0x35E  the picture is loaded on the first GetImage (YRpp: not read from the INI)
	bool FreeLoad = false;           // +0x35F  YRpp's name: a picture loaded on demand is freed with its animation (not read from the INI)
	bool IsAnimatedTiberium = false; // +0x360
	bool AltPalette = false;         // +0x361
	bool Normalized = false;         // +0x362
	enum Layer Layer = Layer::Ground; // +0x364  YRpp Layer; where a free-standing animation is drawn
	bool DoubleThick = false;        // +0x368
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
	bool PsiWarning = false;         // +0x373
	bool ShouldFogRemove = false;    // +0x374

	// The index in AnimTypeClass::Array of the type with this ID
	// (case-insensitive), or -1 (also for a null ID).
	static int FindIndex(char const * id);

	// (?) The ID of the animation type at `index`; "" (the executable's
	// empty string, 0x889F64) for an index above the count (unsigned). Quirk
	// kept: the count itself passes the test and reads the word after the
	// last item. No caller in the executable.
	static char const * NameOf(int index);

	// (?) The same lookup for a name read from an INI key: the index of the
	// type whose ID is `id` (case-insensitive), or -1 for a null name, for
	// the name "<none>" and for a name no type has. Named by behavior.
	static int FindIndexUnlessNone(char const * id);

	// (?) Every type's art for `theater` (in ECX; a static): a type that
	// is not DemandLoad and is Theater frees a picture of its own and
	// fetches "<ID>.<the theater's extension>" (MixFileClass::Retrieve,
	// true), else "<ID>.SHP"; one that is NewTheater runs Load2DArt (slot
	// 40) with `theater`. A DemandLoad type that is Theater or NewTheater
	// frees a picture of its own and forgets it. An index outside the six
	// theaters has no extension here (the executable reads past the
	// table). Named by behavior; YRpp has none.
	static void Init(int theater);

	// All animation types: the DynamicVectorClass<AnimTypeClass*> at
	// 0x8B4150, which the INI constructor appends to.
	static DynamicVectorClass<AnimTypeClass *> Array; // 0x8B4150

	// Its Items and Count, as references (the converted code and the tests
	// that came before the vector name them).
	static AnimTypeClass **& ArrayItems; // 0x8B4154
	static int & ArrayCount;             // 0x8B4160
};
