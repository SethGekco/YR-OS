#pragma once

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/indexclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class BuildingClass;
class HouseClass;
class ObjectTypeClass;
class TerrainClass;
struct IStream;

// What the fog of war keeps showing of an object that stood where the
// player can no longer see: 0x78 bytes, an AbstractClass (vtable 0x7E8B38,
// its 24 slots and one more). YRpp only names the class, so every field
// name here is chosen by behavior (?).
//
class FoggedObjectClass : public AbstractClass
{
public:
	// One picture the object draws (RTTI: FoggedObjectClass::DrawRecord),
	// 16 bytes; the vector's search (0x4D2CD0) compares the first two
	// dwords.
	struct DrawRecord
	{
		ObjectTypeClass * Type = nullptr; // +0x00 the type whose picture it is
		int Frame = 0;                    // +0x04 (?) a building's shape number; an animation's frame
		bool Flag08 = false;              // +0x08 (?) set for a firestorm wall and for a laser fence in frame 8 or 12
		int Unknown0C = 0;                // +0x0C an animation's ZAdjust; 0 for the building's own picture

		friend bool operator==(DrawRecord const & left, DrawRecord const & right)
		{
			return left.Type == right.Type && left.Frame == right.Frame;
		}
	};

	// The plain constructor: no kind, no owner, no pictures, the two
	// unknown words at +0x24 and +0x54 at -1, the flag at +0x74 set; the
	// object is listed in `Array` (when the vector takes it) but not in
	// `Index`.
	FoggedObjectClass();

	// (?) What the fog keeps of `building`: its owner, kind (Building),
	// position, the level of its cell and its redraw rectangle
	// (ObjectClass slot 75), with `flag` kept at +0x74. The object is
	// listed in `Array` and entered in `Index` under its key. The
	// building is marked IsFogged; its type and shape number are the
	// first picture (flagged for a FirestormWall type, or a LaserFence
	// type in fence frame 8 or 12), and every animation of the building
	// is marked IsFogged, widens the rectangle by its own (slot 74,
	// Drawing::Union's rule) and adds a picture: its type, its frame
	// (the animation's stage plus the type's Start) and its ZAdjust. Last
	// the rectangle is registered as dirty with the view and moved by the
	// view's position. Named by behavior.
	FoggedObjectClass(BuildingClass * building, bool flag);

	// Modelling: the overlay and the smudge constructors both take
	// (CoordStruct *, int, int) in the executable; these tags tell them
	// apart.
	struct OverlayTag {};
	struct SmudgeTag {};

	// (?) What the fog keeps of an overlay: kind Overlay, at `location`
	// (Location as given), the overlay `overlay` (+0x24) and its `frame`
	// (+0x2C), no owner, the level of the cell under it. The rectangle is
	// the cell's overlay picture and shadow joined (GetContainingRect and
	// ShapeRect, Drawing::Union's rule in line), moved by the view's
	// position (TacticalPos, the view read unchecked) less ViewBounds'
	// corner; nothing is registered as dirty. The object is listed in
	// `Array` and entered in `Index` under its key; no pictures. No caller
	// in the executable reaches it. Named by behavior.
	FoggedObjectClass(OverlayTag, CoordStruct const * location, int overlay, int frame);

	// (?) What the fog keeps of a smudge: kind Smudge, no overlay (+0x24
	// at -1), the smudge type `smudge` (+0x54) and its `frame` (+0x58),
	// the level of the cell under `location`. Location is `location`'s X
	// and Y at the height of that level (Level * the level height,
	// 0x8B3D68); the rectangle is 60 by 30 around the client point of it
	// (30 left, 15 up), moved by the view's position (TacticalPos, the
	// view read unchecked). Listed and indexed as the others; no pictures.
	// No caller in the executable reaches it. Named by behavior.
	FoggedObjectClass(SmudgeTag, CoordStruct const * location, int smudge, int frame);

	// (?) What the fog keeps of a terrain object: kind Terrain, its
	// position, the level of its cell, its redraw rectangle (ObjectClass
	// slot 75) moved by the view's position (TacticalPos, the view read
	// unchecked); listed in `Array`, then one picture (its type, frame 0,
	// unflagged, no ZAdjust), then entered in `Index`. The terrain object
	// itself is not marked. No caller in the executable reaches it. Named
	// by behavior.
	explicit FoggedObjectClass(TerrainClass * terrain);

	// Slot 8 (+0x20): the object leaves `Array` (found through the
	// vector's FindItemIndex slot) and one entry of `Index` is removed:
	// the one the search for this object's key lands on, which among
	// objects of the same kind on the same cell need not be this object's
	// (quirk kept). A fogged building clears the fog marks of the
	// building standing on its cell now (IsFogged, and each of its
	// animations' IsFogged). With a tactical view the picture's rectangle
	// (Bounds, moved back by the view's position) is registered as dirty.
	~FoggedObjectClass() override;

	// (?) What the executable's no-init constructor (0x4D0860) does:
	// AbstractClass's (0x4101C0), then DrawRecords made an empty list as
	// DynamicVectorClass's constructor makes one (what it held forgotten,
	// nothing freed; a growth of 10) and the four vtable words.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// Slot 3 (+0x0C), IPersist: the class id
	// {1C470B0E-69D7-11D2-B8F2-006008C809ED}; E_POINTER without `id`.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), IPersistStream: AbstractClass's part (the object's
	// image), the owner's pointer handed to the swizzle manager, then the
	// number of pictures (four bytes) and that many 16-byte records, each
	// added to DrawRecords with its type pointer swizzled; last the object
	// is entered in `Index` under its key. A failed read is answered as it
	// is; otherwise the answer is that of the last read.
	//
	// The pictures the image carried are dropped (the vector is made
	// anew) before the records are read. A record the vector refuses
	// makes the executable swizzle the record before the end again (with
	// an empty vector the word before the block); FIX
	// FoggedLoadRefusedRecord in the body swizzles only a record that was
	// added.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18), IPersistStream: AbstractClass's part, the number of
	// pictures, each record. A failed first or second write is answered
	// as it is; quirk kept: a record that fails to write ends the writing
	// and the answer is still 0.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 11 (+0x2C). 0x4D27B0: mov eax, 0x3D.
	// gamemd 0x4D27B0 FoggedObjectClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::FoggedObject; }

	// Slot 12 (+0x30): the object's size, 0x78 bytes.
	// gamemd 0x4D27C0 FoggedObjectClass::Size() const
	int Size() const override { return 0x78; }

	// Slot 13 (+0x34): AbstractClass's part, then the words at +0x24 and
	// +0x2C, the kind, the position, the rectangle, the level, the words
	// at +0x54 and +0x58 and the number of pictures. The owner is left
	// out.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 24 (+0x60), the class's own: the cell of Location (each
	// coordinate over 256 toward zero, cut to a word).
	virtual CellStruct * GetMapCoords(CellStruct * result) const;

	// (?) The cells a fogged building covers: the foundation list (cell
	// offsets ended by (0x7FFF, 0x7FFF)) of the type of its first picture,
	// without the bib; null for every other kind. Named by behavior.
	CellStruct * GetFoundationData() const;

	// (?) The type of the first picture (DrawRecords +0x5C, Count +0x6C),
	// null without a picture. Named by behavior.
	ObjectTypeClass * GetFirstPictureType() const;

	// (?) Every cell under a fogged object gets CellFlag::Fogged: for a
	// building with a foundation (GetFoundationData) each cell of it from
	// the object's cell (slot 24), for anything else the cell of Location.
	// The main loop runs it before drawing the map. Named by behavior.
	static void MarkFoggedCells();

	// (?) The fogged objects that lie in `area` (a rectangle of the
	// screen) drawn onto DSurface::Temp; TacticalClass::RedrawFoggedObjects
	// runs it for the view and for each dirty rectangle. Nothing without a
	// game window. For each entry of `Index` in turn (sorted first, again
	// on every pass, unless it is sorted already; the count re-read on
	// every pass) whose flag at +0x74 is set and whose Bounds, moved from
	// the map onto the screen (less TacticalPos, plus ViewBounds' corner),
	// overlap `area`, by kind:
	//  - an overlay: the cell under Location briefly holds the object's
	//    overlay (+0x24) and frame (+0x2C, a byte) and draws its overlay
	//    and then its shadow (CellClass::DrawOverlay, DrawOverlayShadow)
	//    at the client point of the cell's corner, 30 pixels left; the
	//    cell's own overlay and frame are put back;
	//  - a terrain object: the first picture's type and frame at Location,
	//    through the cell's light (made first when missing) at its terrain
	//    light, 4 closer than the height's, gradient 2, flags 0x4E00; with
	//    TechnoClass::DrawShadows its shadow (frame plus half the shape's
	//    frames) 2 closer, gradient 0, 1000, flags 0x4601;
	//  - a smudge: SmudgeTypeClass number +0x54's picture, frame +0x58, at
	//    Bounds' corner on the screen 30 pixels right, through the cell's
	//    light as it is at its terrain light, the height's depth, gradient
	//    2, flags 0xE00;
	//  - a building: the first picture is the building type's (see the
	//    definition), the others are its animations, each drawn when the
	//    type is an AnimType at most GameOptions' detail level and has a
	//    shape, at the client point of Location less (128, 128), through
	//    the owner's colour scheme's light when ShouldUseCellDrawer (else
	//    ANIM.PAL), at 1000 with UseNormalLight (else the cell's normal
	//    light), ZAdjust - height - 2 closer, gradient 2 (0 when Flat),
	//    flags 0x2E00.
	// Points are relative to `area`'s corner, as CC_Draw_Shape takes them.
	// Kept: an InvisibleInGame building type ends the object's drawing,
	// its animations too. Guards (the original reads through them): no
	// tactical view, an empty entry, a record without a type, a terrain
	// object without pictures, a smudge number out of range, an owner or
	// colour scheme missing (no house palette), no DSurface::Temp, a null
	// palette or a building picture without a shape draws nothing there.
	static void DrawIn(RectangleStruct const & area);

	// (?) The key an object of `kind` at `cell` has in `Index`:
	// 0x7FFFFFFF - 37962 * x - 37814 * y - kind, in wrapping arithmetic.
	// Inlined wherever the executable needs it; named by behavior.
	static int IndexKey(CellStruct cell, AbstractType kind);

	// The object's image for AbstractClass::Internal_Save / Internal_Load.
	// The vector's part of the image (+0x5C .. +0x73) carries only its
	// capacity, flags, count and step; Load makes the vector anew.
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Every fogged object (the vector at 0x8B3D10), and the same objects
	// by key (the table at 0x8B3CC0), which the fog code looks an object
	// up in by cell and kind. Named by behavior.
	static DynamicVectorClass<FoggedObjectClass *> Array;
	static IndexClass<FoggedObjectClass *> Index;

	int unknown_24 = -1;                           // +0x24
	HouseClass * Owner = nullptr;                  // +0x28 (?) the covered object's house
	int unknown_2C = 0;                            // +0x2C
	AbstractType CoveredType = AbstractType::None; // +0x30 (?) the kind of the object under the fog
	CoordStruct Location{};                        // +0x34 (?) where it stood
	RectangleStruct Bounds{};                      // +0x40 (?) the picture's rectangle on the map, in pixels
	int Level = 0;                                 // +0x50 (?) the level of the cell it stood on
	int unknown_54 = -1;                           // +0x54
	int unknown_58 = 0;                            // +0x58
	DynamicVectorClass<DrawRecord> DrawRecords;    // +0x5C (?) its pictures
	bool unknown_74 = true;                        // +0x74
};

// The vector of pictures constructs its records (all zero), in the
// caller's buffer too; a block that could not be had is recorded as owned
// and null.
template<>
VectorClass<FoggedObjectClass::DrawRecord>::VectorClass(int capacity, FoggedObjectClass::DrawRecord * items);

// Slot 2 of both vectors of pictures: as the template's, but every record
// of the new storage is constructed (all zero) first, the caller's buffer
// too, before the old records that fit are copied in.
template<>
bool VectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int capacity, FoggedObjectClass::DrawRecord * items);
template<>
bool DynamicVectorClass<FoggedObjectClass::DrawRecord>::SetCapacity(int capacity, FoggedObjectClass::DrawRecord * items);
