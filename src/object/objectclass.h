#pragma once

#include "abstract/abstractclass.h"

class HouseClass;
class ObjectTypeClass;

// The three health bands (YRpp HealthState), as GetHealthStatus numbers
// them.
enum class HealthState : int
{
	Red = 0,
	Yellow = 1,
	Green = 2,
};

// An object that can stand on the map. Only what the converted functions
// touch is declared (MERGE: ObjectClass vtable and fields). The main
// vtable continues AbstractClass's 24 slots; the two pure virtuals here are
// the slots the converted code calls, pure in the executable as well.
class ObjectClass : public AbstractClass
{
public:
	virtual HouseClass * GetOwningHouse() const = 0; // vtable +0x3C (slot 15)

	// The type this object is an instance of.
	virtual ObjectTypeClass * GetType() const = 0;   // vtable +0x88 (slot 34)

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

	// Next object in the same cell (or transport): a singly linked list
	// threaded through the objects themselves.
	ObjectClass * NextObject = nullptr; // +0x30
	int Health = 0;                     // +0x6C
};
