#pragma once

#include "object/objectclass.h"
#include "runtime/vectorclass.h"
#include "stage/stageclass.h"

class AnimTypeClass;
class HouseClass;
class BulletClass;

// A playing animation (YRpp AnimClass.h): an ObjectClass (0xAC bytes)
// followed by its stage counter and state. Only the fields the converted
// functions touch are declared, with their original offsets (MERGE: the
// constructor, Update, the vtable; the ObjectClass virtuals stay pure).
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

	// Slots 53 and 62 (+0xD4, +0xF8). Pure: AnimClass's bodies (0x425530,
	// 0x4255B0) are not converted.
	bool Limbo() override = 0;
	void UnInit() override = 0;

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

	// Every animation in play (YRpp AnimClass::Array). The constructor
	// that enters them is not converted.
	static DynamicVectorClass<AnimClass *> & Array; // 0xA8E9A8

	// (?) Stores the bullet the animation belongs to (AttachedBullet) and
	// the house it is drawn for (Owner). Named by behavior.
	void SetAttachedBullet(BulletClass * bullet);
	void SetOwnerHouse(HouseClass * house);

	StageClass Animation;             // +0xAC  Value is the current frame
	AnimTypeClass * Type = nullptr;   // +0xC8
	ObjectClass * OwnerObject = nullptr; // +0xCC  the object the animation follows
	int ZAdjust = 0;                  // +0x100
	int YSortAdjust = 0;              // +0x104  the type's YSortAdjust
	bool IsBuildingAnim = false;      // +0x118
	bool UnderTemporal = false;       // +0x119  the building it belongs to is being warped out
	bool Paused = false;              // +0x11A  does not advance or deal damage
	bool Unpaused = false;            // +0x11B  set when unpaused
	int PausedAnimFrame = 0;          // +0x11C  the frame it was paused at
	BulletClass * AttachedBullet = nullptr; // +0x17C
	HouseClass * Owner = nullptr;      // +0x180  the house whose colours it is drawn in (YRpp: used for remap)
	unsigned char RemainingIterations = 0; // +0x195  loops left before the animation removes itself
	bool IsFogged = false;            // +0x199  its building is shown by a FoggedObjectClass
	bool PowerOff = false;            // +0x19E  a powered animation without power
};
