#pragma once

#include "abstract/abstractclass.h"
#include "runtime/structures.h"

class CellClass;
class HouseClass;
class ObjectTypeClass;
class TagClass;
class TechnoTypeClass;

// The three health bands (YRpp HealthState), as GetHealthStatus numbers
// them.
enum class HealthState : int
{
	Red = 0,
	Yellow = 1,
	Green = 2,
};

// An object that can stand on the map, 0xAC bytes in the executable. Only
// what the converted functions touch is declared (MERGE: ObjectClass
// vtable and fields). The main vtable continues AbstractClass's 24 slots;
// the slot offsets are given on each virtual. GetOwningHouse and GetType
// are pure in the executable as well.
class ObjectClass : public AbstractClass
{
public:
	virtual HouseClass * GetOwningHouse() const = 0; // vtable +0x3C (slot 15)

	// Copies Location to `result` and returns it.
	virtual CoordStruct * GetCoords(CoordStruct * result) const; // vtable +0x48 (slot 18)

	// ObjectClass's own answer is null (the function behind this slot,
	// 0x5F6BC0, is vtable-only: xor eax, eax; ret).
	virtual TechnoTypeClass * GetTechnoType() const { return nullptr; } // vtable +0x84 (slot 33)

	// The type this object is an instance of.
	virtual ObjectTypeClass * GetType() const = 0;   // vtable +0x88 (slot 34)

	// Where the object is drawn: GetCoords for an ObjectClass.
	virtual CoordStruct * GetRenderCoords(CoordStruct * result) const; // vtable +0xAC (slot 43)

	// The drawing order key: the render position's Y plus its X.
	virtual int GetYSort() const; // vtable +0xB8 (slot 46)

	// The map cell under Location (MapClass::InvalidCell off the map).
	virtual CellClass * GetCell() const; // vtable +0x1BC (slot 111)

	// Location.Z (the function behind this slot, 0x5F5F30, is vtable-only:
	// mov eax, [ecx+0xA4]; ret).
	virtual int GetZ() const { return Location.Z; } // vtable +0x1D0 (slot 116)

	// (?) Health over the type's Strength, as the x87 divides it. Named by
	// behavior (YRpp does not list 0x5F5C60); the other health functions
	// below inline the same quotient.
	double GetHealthPercentage() const;

	// Health = Strength * percentage truncated, at least 1; zero or less
	// (or a NaN) empties it.
	void SetHealthPercentage(double percentage);

	// The band of the health fraction against [AudioVisual] ConditionRed
	// and ConditionYellow: red at or below ConditionRed with some health
	// left, yellow above red up to ConditionYellow, green above that.
	bool IsRedHP() const;
	bool IsYellowHP() const;
	bool IsGreenHP() const;
	HealthState GetHealthStatus() const;

	// The level of the cell under the object, plus the four levels of a
	// bridge when the object stands on one.
	int GetCellLevel() const;

	// Next object in the same cell (or transport): a singly linked list
	// threaded through the objects themselves.
	ObjectClass * NextObject = nullptr; // +0x30
	TagClass * AttachedTag = nullptr;   // +0x34
	int Health = 0;                     // +0x6C
	bool IsOnMap = false;               // +0x74  placed on the map
	bool OnBridge = false;              // +0x8C
	CoordStruct Location{};             // +0x9C  position in leptons
};
