#pragma once

// RTTI kinds (YRpp AbstractType); only the values the converted functions
// test are listed.
enum class AbstractType : int
{
	None = 0,
	Unit = 1,
	Aircraft = 2,
	Building = 6,
	Cell = 11,
	Infantry = 15,
	Abstract = 52,  // what TargetClass records for anything that is not a cell
};

// The root of the game object hierarchy, 0x24 bytes in the executable: the
// main vtable at +0x00, three COM interface vtables (IRTTITypeInfo at +0x04,
// then +0x08, +0x0C), then the fields the constructor at 0x410170 sets. Only
// the virtual functions the converted code calls are declared; the main
// vtable has eleven slots before WhatAmI (COM interfaces, Detach, ...) which
// are not modelled yet (MERGE: AbstractClass vtable).
class AbstractClass
{
public:
	virtual ~AbstractClass() = default;

	// Pure in the executable as well: slot 11 of the main vtable holds the
	// pure-call stub for AbstractClass itself.
	virtual AbstractType WhatAmI() const = 0; // vtable +0x2C (slot 11)

	// The id that saving and targeting use. In the executable this is slot 4
	// (+0x10) of the IRTTITypeInfo interface vtable at +0x04, a __stdcall
	// that receives the interface pointer; here it is a plain virtual.
	virtual int Fetch_ID() const;

	// `object` when it is one of the four TechnoClass kinds (unit, aircraft,
	// building, infantry), otherwise null. Null in gives null out (?).
	static AbstractClass * AsTechno(AbstractClass * object);

	int UniqueID; // +0x10  the constructor at 0x410170 sets it to -1
};
