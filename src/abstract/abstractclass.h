#pragma once

// RTTI kinds (YRpp AbstractType); only the values the converted functions
// test are listed.
enum class AbstractType : int
{
	None = 0,
	Unit = 1,
	Aircraft = 2,
	Building = 6,
	Infantry = 15,
};

// The root of the game object hierarchy. Only the virtual function the
// converted code calls is declared; the original's vtable has eleven slots
// before it (COM interfaces, Detach, ...) which are not modelled yet
// (MERGE: AbstractClass vtable).
class AbstractClass
{
public:
	virtual ~AbstractClass() = default;

	virtual AbstractType WhatAmI() const = 0; // vtable +0x2C (slot 11)

	// `object` when it is one of the four TechnoClass kinds (unit, aircraft,
	// building, infantry), otherwise null. Null in gives null out (?).
	static AbstractClass * AsTechno(AbstractClass * object);
};
