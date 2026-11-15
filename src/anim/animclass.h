#pragma once

#include "audio/audiocontroller.h"
#include "bounce/bounceclass.h"
#include "object/objectclass.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"

class AnimTypeClass;
class HouseClass;
class BulletClass;
class LightConvertClass;

// A playing animation (YRpp AnimClass.h): an ObjectClass (0xAC bytes)
// followed by its stage counter and state, with the original offsets. The
// class is concrete: the slots its vtable (0x7E3354) overrides with bodies
// that are not converted yet run ObjectClass's bodies meanwhile (MERGE).
class AnimClass : public ObjectClass
{
public:
	// gamemd 0x426580 AnimClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Anim; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x1C8).
	// gamemd 0x426530 AnimClass::Size() const
	int Size() const override { return 0x1C8; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long GetClassID(ClassID * id) const override;

	// Slot 6 (+0x18), IPersistStream: notes in LightConvertIndex which
	// ColorScheme (searched from the last) has the animation's palette as
	// its LightConvert, -1 for none (or no palette), then
	// AbstractClass::Internal_Save.
	long Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14), IPersistStream: ObjectClass's Load (a failure is
	// answered as it is); both sound handles start afresh; the type, the
	// followed object, the attached bullet and the house are swizzled;
	// then the palette again: the colour scheme at LightConvertIndex (an
	// index past the list leaves LightConvert as read), or for a negative
	// index the first scheme of the palette PaletteName names
	// (ColorScheme::GeneratePalette), else none.
	long Load(IStream * stream) override;

	// Not game functions: the fields at their offsets in the saved image
	// (see AbstractClass::Pack_Image); the sound handles are not written.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 10 (+0x28): ObjectClass's part first. The object it followed
	// going away: it leaves the map (DisplayClass::Remove), the object is
	// told the animation is gone (slot 24), it follows nothing, cannot go
	// on (UnableToContinue) and is marked up (slot 73, Up). A type going
	// away is forgotten. Its attached bullet or its owner house going away:
	// AttachedBullet is cleared (for the house too: quirk kept) and the
	// animation is gone (slot 62).
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 13 (+0x34): ObjectClass's part, the followed object's id, the
	// palette fields, the depth adjustments, the loop delay, Accum, the
	// blitter flags and the state flags. RemainingIterations goes in as an
	// int whose upper three bytes the executable takes from whatever the
	// register held; here they are 0.
	void ComputeCRC(CRCEngine & crc) const override;

	// The tests' doubles: nothing but ObjectClass's construction and the
	// fields' defaults below (the animation is not listed in Array). The
	// executable's argument-free constructor, the one its class factory
	// makes a saved game's animations with, is ConstructNoInit.
	AnimClass() = default;

	// 0x422720, the class factory's constructor (CreateInstance 0x6C3A10)
	// run over an object the C++ default constructor made (ObjectClass's
	// part, 0x5F3900, ran there): the stage at 0 with its timer started now,
	// no type, followed object, palette or palette index (-1), TintColor
	// 1000, no depth adjustments, every state flag cleared but
	// RemainingIterations 1 and SkipProcessOnce, the tumble zeroed with
	// identity angles, Accum 0, no loop delay; the animation joins Array,
	// both sound handles are made again and it is flagged alive. Nothing
	// else is written (FlamingGuyCoords, PaletteName, TranslucencyLevel,
	// AttachedBullet, Owner, AnimFlags, IsInert, IsFogged and
	// FlamingGuyExpire keep what they hold: a loaded image fills them) and
	// no id is made.
	void ConstructNoInit();

	// Slot 8 (+0x20): the animation is announced as gone; in a game the
	// object it followed is put out (Extinguish, HasParachute cleared)
	// unless another animation follows it too, an IsVeins animation clears
	// CellFlag::AnimAttached on its cell, and it leaves the map
	// (ObjectClass's Limbo, then DisplayClass::Remove). Always: it leaves
	// the type listeners, its type frees a loaded picture
	// (FreeLoadedImage), both sounds stop looping, and it leaves Array (or,
	// with the unique id -2, the list at 0xA83E00); then ObjectClass's
	// destructor.
	~AnimClass() override;

	// An animation of `type` at `coords` (YRpp's constructor). It gets a
	// new unique id, joins Array, is flagged alive and takes the type's
	// YSortAdjust; `zAdjust` 0 means the type's ZAdjust. A type with End
	// -1 learns its frame count from its picture here (halved for a type
	// with Shadow), and LoopEnd -1 becomes End. The frame timer starts
	// now at the type's Rate - a number drawn between RandomRate's two
	// ends when those are set and in order - scaled by the game speed for
	// a Normalized type. An Air or Top type is put at [General]
	// FlightLevel, any other on the ground. `reverse`, or the type's
	// Reverse, starts it on the frame before LoopEnd running backwards.
	//
	// Then it goes on the map at `coords` (Unlimbo). A Bouncer type
	// starts a tumble (Bounce) from where it is, 10 leptons up, with a
	// random velocity inside MaxXYVel sideways and between MinZVel and
	// the type's +0x320 upwards; an IsMeteor type instead starts 51 to 70
	// velocity steps back along a random velocity (Z speed MinZVel) and
	// tumbles in from there. Both set HasExtras. The type [General]
	// DropZoneAnim names uncovers DropZoneRadius cells around `coords`
	// for the player at this computer. RemainingIterations is the type's
	// LoopCount times `loopCount` (at least 1 each; the product is kept
	// as a byte and at least 1). With `loopDelay` 0 the animation starts
	// at once (Start).
	//
	// Without a type the animation removes itself again (the body of
	// UnInit, inlined).
	AnimClass(AnimTypeClass * type, CoordStruct const & coords, int loopDelay, int loopCount, unsigned flags,
		int zAdjust, bool reverse);

	// Slot 53 (+0xD4): an animation of an IsVeins type first clears
	// CellFlag::AnimAttached on the cell under it; then ObjectClass's
	// Limbo, and when that worked the map forgets the animation
	// (DisplayClass::Remove). The answer is ObjectClass's.
	bool Limbo() override;

	// Slot 62 (+0xF8): the object the animation follows is told it is
	// leaving (the owner's slot 24, AbstractClass's "pointer expired"
	// family; see the definition), the animation lets go of it
	// (SetOwnerObject(null)), its start sound stops looping, the type's
	// StopSound is played where the animation is unless it is inert, and
	// ObjectClass's UnInit removes it.
	void UnInit() override;

	// The animation begins playing (YRpp's name): it is redrawn
	// (Mark(Change)), the type's Report sound plays at its place (an
	// inert animation, or a type without one, silences the start sound
	// instead) and the stop sound is silenced. A type whose
	// MiddleFrameIndex is 0 has its Middle now. Unless inert, a
	// TiberiumChainReaction type on a cell holding ore takes all the ore
	// there (CellClass::ReduceTiberium), one time in three leaves one of
	// the ore's Debris animations 10 leptons up, damages the area with
	// [CombatDamage] TiberiumExplosionDamage and C4Warhead
	// (MapClass::DamageArea) and has the cell and the zones around it
	// worked out afresh.
	void Start();

	// The animation reaches its middle frame (YRpp's name): the type's
	// particles are spawned at its place (SpawnsParticle, NumParticles
	// times, through ParticleSystemClass::Instance), and an animation
	// less than 30 leptons above the ground leaves its mark: a Scorch
	// type a burn (always, or one time in two when the type is also
	// Crater), a Crater type takes 6 units of the ore under it and
	// leaves a crater (a 300-lepton big one with ForceBigCraters). The
	// mark's size is that of the type's middle frame, measured on first
	// use (30 x 30 without a picture).
	void Middle();

	// Slot 23 (+0x5C): the animation's frame (src/anim/animupdate.cpp).
	// The start sound follows it; a burning infantryman runs
	// (UpdateFlamingGuy, then ObjectClass's Update); PsiWarning, the rules'
	// Behind animation and HideIfNoOre decide Invisible; a MakeInfantry
	// animation holds its sub-cell. A tumble that bounced or hit this frame
	// (AnimExtras 1 or 2) splashes in water (the last SplashList entry for
	// IsMeteor, else Wake and the first), else plays ExpireAnim with
	// damage and a flash; out of water (or high) it leaves its Spawns
	// (two draws of 0..SpawnCount) and, IsTiberium, seeds ore around it;
	// then it is gone. Otherwise the trailer, the drop zone check, the
	// wait states (UnableToContinue, SkipProcessOnce, LoopDelay), the
	// animated-ore check, the frame step, damage over time (Accum), the
	// middle frame, PingPong, and at the end of a run another loop, the
	// Next type, an infantryman (MakeInfantry) or the end (TimeToDie,
	// UnInit).
	void Update() override;

	// Slot 65 (+0x104): nothing (false) while the animation waits out its
	// LoopDelay; else ObjectClass's body.
	bool DrawIfVisible(RectangleStruct * bounds, bool force, unsigned unknown) override;

	// Slot 69 (+0x114): nothing below the minimum frame rate for a type of
	// DetailLevel above 1, for an Invisible animation, a type above the
	// options' DetailLevel, a fogged one whose type ShouldFogRemove, or no
	// picture (slot 27). The frame is Start plus the stage; the flags
	// AnimFlags, translucent under a temporal (4, DoubleThick 6), and,
	// within the options' TranslucencyDetailLevel, by the type's fading
	// (Translucent: past 0.6, 0.4, 0.2 of End), its Translucency (25, 50,
	// 75) or TranslucencyLevel (nothing from 15 or 16 up); 0x800 unless
	// shadowed (1). The palette and brightness: a veins type the player's
	// colour scheme's (the terrain light under it), a tile animation the
	// cell's (made when missing), else LightConvert (TintColor), else
	// ANIM.PAL or AltPalette's first scheme (the normal light), unless
	// UseNormalLight (1000). A tumbler (HasExtras) draws its ground
	// picture (0x2601) first. A building's animation is tinted with
	// LaserTargetColor under an airstrike and ForceShieldColor when force
	// shielded; never on a shrouded cell. Then a Tiled type draws a column
	// up past the screen's top through ANIM.PAL, a Flat one once (3 closer,
	// gradient 0), any other once (2 closer, gradient 2) and its Shadow
	// half the frames on at `location`.
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Slot 60 (+0xF0): sets the animation's sub-cell bit
	// (CellClass::OccupationBitOfPosition, as a byte: none for a bit of 8
	// or more) in the bridge's flags when the position is at least the
	// bridge height over the ground of a bridge head cell, else in the
	// ground's, and makes the owner's house (slot 14) that chain's
	// infantry owner.
	void MarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 61 (+0xF4): the same as InfantryClass's: clears the animation's
	// sub-cell bit (CellClass::OccupationBitOfPosition) from the ground's
	// or the bridge's flags and, with none of bits 2..4 left, forgets the
	// infantry owner of that chain.
	void UnmarkAllOccupationBits(CoordStruct const & coords) override;

	// Slot 73 (+0x124): ObjectClass's Mark.
	bool Mark(MarkType mark) override;

	// Slot 18 (+0x48): the position, added to the owner object's when the
	// animation follows one.
	CoordStruct * GetCoords(CoordStruct * result) const override;

	// Slot 34 (+0x88).
	ObjectTypeClass * GetType() const override;

	// Slot 46 (+0xB8): ObjectClass's key plus YSortAdjust.
	int GetYSort() const override;

	// Slot 116 (+0x1D0): Location.Z, plus the owner object's Location.Z
	// when the animation is attached to one.
	// gamemd 0x425630 AnimClass::GetZ() const
	int GetZ() const override
	{
		if (OwnerObject != nullptr) {
			return Location.Z + OwnerObject->Location.Z;
		}
		return Location.Z;
	}

	// Slot 122 (+0x1E8), AnimClass's own (YRpp AnimExtras): the tumble's
	// frame (Bounce.Update), with an IsMeteor type's Z speed raised by the
	// Gravity again (to a float). After a bounce: the type's BounceAnim
	// (once, 0x600, at slot 18's position) and every object on the cell
	// under the tumble within DamageRadius (the sum of the X and Y
	// distances) takes the type's Damage with its Warhead, at
	// TacticalClass::AdjustForZ of that distance; on impact the animation
	// is gone (slot 62). Then it moves to the tumble's position (slot
	// 109). Answers Update's status.
	virtual int AnimExtras();

	// Slot 123 (+0x1EC), AnimClass's own: the type's End frame.
	virtual int GetEnd() const;

	// Slots of ObjectClass's vtable src/object/objectclass.h does not
	// declare yet; plain methods here (MERGE).
	//
	// Slot 30 (+0x78): Ground when following an object, else the type's
	// Layer, else Air without a type.
	Layer InWhichLayer() const;
	// Slot 66 (+0x108): a one-cell footprint: the (0x7FFF, 0x7FFF)
	// terminator alone.
	CellStruct * GetFoundationData(bool includeBib) const;

	// Attaches the animation to `owner` (null: to nothing). Leaving an
	// owner turns the animation's position back into a map position and,
	// when no other animation follows that owner, tells the owner it burns
	// no longer (its slot 95) and clears its HasParachute; joining one
	// makes the position relative to the owner's and sets the owner's
	// HasParachute. The animation is taken out of and put back into the
	// drawing layers around each change, as its layer depends on having an
	// owner.
	void SetOwnerObject(ObjectClass * owner);

	// (?) Sets and clears PowerOff. Named by behavior.
	// gamemd 0x425260 AnimClass::PowerDown() (?)
	void PowerDown() { PowerOff = true; }
	// gamemd 0x425270 AnimClass::PowerUp() (?)
	void PowerUp() { PowerOff = false; }

	// Every animation in play (YRpp AnimClass::Array): the constructor
	// enters them; the destructor that takes them out is not converted.
	static DynamicVectorClass<AnimClass *> & Array; // 0xA8E9A8

	// (?) Gives every animation of an animated-tiberium type
	// (IsAnimatedTiberium) the palette of the ore under it again (a
	// static): the cell at its Location (MapClass::GetTargetCell), that
	// cell's tiberium (GetContainedTiberiumIndex), the colour scheme of
	// the tiberium's Color, its LightConvert. Nothing for a cell without
	// tiberium or a null tiberium entry. Named by behavior; a loaded game
	// calls it.
	static void Reset_Tiberium_LightConvert();

	// (?) Whether a burning infantryman's animation may run into `cell`.
	// Over a bridge head, when the animation is more than two levels above
	// the cell's ground, the bridge must carry no building, object or
	// vehicle (AltOccupationFlags 0xE0). Otherwise the ground must not be
	// Rock, Tunnel or Wall, carry no wall overlay and no building, object
	// or vehicle, and stand no more than two levels above the animation.
	// Named by behavior.
	bool CanFlamingGuyEnter(CellStruct const & cell) const;

	// (?) Where a burning infantryman's animation runs next: toward the
	// nearest water cell within 5 cells (one without a bridge head on it,
	// west or north of it; cells south or east of its own count 3 nearer),
	// one step diagonally, else straight across, else straight down, when
	// CanFlamingGuyEnter takes that cell. Otherwise a random neighbour it
	// may enter, tried clockwise from a random direction; otherwise the
	// zero coordinates. Answers the centre of the cell, at height 0, in
	// `result`. Named by behavior.
	CoordStruct * FindFlamingGuyStep(CoordStruct * result) const;

	// (?) A burning infantryman's animation, each frame (AnimClass::Update
	// calls it): runs 18 leptons a frame toward FlamingGuyCoords, picks the
	// next cell on arrival (FindFlamingGuyStep), at most 7 times, and
	// burns out (FlamingGuyExpire, the last frames from 8 *
	// RunningFrames + 1) with nowhere to go or in water. On a bridge deck
	// with no bridge head under it, west or north of it, it falls
	// (IsFallingDown). The frame shows the direction it runs in (8
	// facings of RunningFrames frames); once burnt out the animation ends
	// half way through its shape. Named by behavior.
	void UpdateFlamingGuy();

	// (?) Lets every animation that follows `owner` end after its current
	// loop (RemainingIterations 0); nothing for a null owner. A static that
	// takes the owner in ecx; a terrain object that stops burning calls it
	// (TerrainClass::ReceiveDamage, 0x71B920). Named by behavior.
	static void EndAnimsFollowing(ObjectClass * owner);

	// (?) Stores the bullet the animation belongs to (AttachedBullet) and
	// the house it is drawn for (Owner). Named by behavior.
	void SetAttachedBullet(BulletClass * bullet);
	void SetOwnerHouse(HouseClass * house);

	// Names from YRpp's AnimClass.h.
	StageClass Animation;             // +0xAC  Value is the current frame
	AnimTypeClass * Type = nullptr;   // +0xC8
	ObjectClass * OwnerObject = nullptr; // +0xCC  the object the animation follows
	int unknown_D0 = 0;               // +0xD0  YRpp: only set in the constructor (-1) and destructor
	LightConvertClass * LightConvert = nullptr; // +0xD4  the palette it is drawn with (a building's, an ore's)
	int LightConvertIndex = 0;        // +0xD8  the constructor stores -1
	char PaletteName[0x20] = {};      // +0xDC
	int TintColor = 0;                // +0xFC  the constructor stores 1000
	int ZAdjust = 0;                  // +0x100
	int YSortAdjust = 0;              // +0x104  the type's YSortAdjust
	CoordStruct FlamingGuyCoords{};   // +0x108
	int FlamingGuyRetries = 0;        // +0x114
	bool IsBuildingAnim = false;      // +0x118
	bool UnderTemporal = false;       // +0x119  the building it belongs to is being warped out
	bool Paused = false;              // +0x11A  does not advance or deal damage
	bool Unpaused = false;            // +0x11B  set when unpaused
	int PausedAnimFrame = 0;          // +0x11C  the frame it was paused at
	bool Reverse = false;             // +0x120  played from the end to the start
	BounceClass Bounce;               // +0x128  the tumble of a Bouncer or IsMeteor type
	unsigned char TranslucencyLevel = 0; // +0x178
	bool TimeToDie = false;           // +0x179
	BulletClass * AttachedBullet = nullptr; // +0x17C
	HouseClass * Owner = nullptr;      // +0x180  the house whose colours it is drawn in (YRpp: used for remap)
	int LoopDelay = 0;                // +0x184  the constructor's `loopDelay`; 0 starts the animation at once
	double Accum = 0.0;               // +0x188  the constructor stores 1.0
	unsigned AnimFlags = 0;           // +0x190  the constructor's `flags` (blitter flags)
	bool HasExtras = false;           // +0x194  a Bouncer or IsMeteor type: Bounce is in use
	unsigned char RemainingIterations = 0; // +0x195  loops left before the animation removes itself
	bool UseCellLightConvert = false; // +0x196  set on tile animations
	bool DeleteOnMapCleanup = false;  // +0x197  set on tile animations
	bool IsInert = false;             // +0x198  YRpp's name: no sounds, no damage, no chain reaction
	bool IsFogged = false;            // +0x199  its building is shown by a FoggedObjectClass
	bool FlamingGuyExpire = false;    // +0x19A
	bool UnableToContinue = false;    // +0x19B
	bool SkipProcessOnce = false;     // +0x19C  the constructor sets it
	bool Invisible = false;           // +0x19D
	bool PowerOff = false;            // +0x19E  a powered animation without power
	AudioController StartSoundAudioController; // +0x1A0
	AudioController StopSoundAudioController;  // +0x1B4
};
