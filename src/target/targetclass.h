#pragma once

#include "core/basicstructures.h"

// MERGE: AbstractClass and CellClass belong to the 0x401000-0x5fffff
// conversion, which declares them in src/abstract/abstractclass.h (AbstractType
// without Cell = 11 and Abstract = 52, AbstractClass without Fetch_ID) and
// src/cell/cellclass.h (CellClass not derived from AbstractClass). Declared
// here only as far as TargetClass's constructor uses them: two virtuals
// (What_Am_I in the game's main vtable, Fetch_ID in the IRTTITypeInfo
// interface at +0x04) and CellClass::MapCoords at +0x24. To merge: add the two
// enum values and Fetch_ID there, derive CellClass from AbstractClass, and
// replace this block with the two includes. The slot order below is not the
// executable's.
enum class AbstractType : int
{
	Cell = 11,
	Abstract = 52,
};

class AbstractClass
{
public:
	virtual ~AbstractClass() = default;
	virtual AbstractType WhatAmI() const = 0;
	virtual int Fetch_ID() const = 0;
};

class CellClass : public AbstractClass
{
public:
	CellStruct MapCoords;  // +0x24
};

// A saveable reference to a game object or a cell: 5 bytes, an id and the
// kind of thing it names. Names from YRpp's TargetClass.h; converted from
// the function at 0x6E6AB0.
#pragma pack(push, 1)
class TargetClass
{
public:
	// A cell is encoded as X + 1000 * Y with kind Cell; anything else by its
	// Fetch_ID() with kind Abstract; null as {0, 0}.
	explicit TargetClass(AbstractClass * item);

	int m_ID;              // +0x00
	unsigned char m_RTTI;  // +0x04
};
#pragma pack(pop)
