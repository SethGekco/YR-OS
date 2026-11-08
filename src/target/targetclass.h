#pragma once

#include "abstract/abstractclass.h"
#include "cell/cellclass.h"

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
