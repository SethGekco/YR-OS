#pragma once

#include "runtime/vectorclass.h"

class ObjectClass;

// One drawing layer: the objects drawn in it, kept in GetYSort order (YRpp
// LayerClass.h, a DynamicVectorClass<ObjectClass*>). Converted: Sort
// (0x551A30); Save and Load (0x551B20, 0x551B90) wait for IStream.
class LayerClass : public DynamicVectorClass<ObjectClass *>
{
public:
	// One bubble pass from the front: every neighbouring pair whose later
	// object sorts lower is swapped, so one pass moves an object by at most
	// one place.
	void Sort();
};
