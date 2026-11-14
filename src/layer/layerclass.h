#pragma once

#include "runtime/vectorclass.h"

class ObjectClass;
struct IStream;

// One drawing layer: the objects drawn in it, kept in GetYSort order (YRpp
// LayerClass.h, a DynamicVectorClass<ObjectClass*>). Converted: Sort
// (0x551A30), AddObject (0x5519B0) with its sorted insertion (0x551A90),
// the two small slots, Save and Load.
class LayerClass : public DynamicVectorClass<ObjectClass *>
{
public:
	// Slot 0 (+0x00), the deleting destructor: the vector's destructor in
	// line (the storage freed when the layer owns it, IsAllocated and
	// Capacity cleared), which the base classes do here.
	~LayerClass() override;

	// Slot 7 (+0x1C): appends `object`, or with `sorted` inserts it in
	// front of the first object that sorts after it. False when the vector
	// is full and cannot grow.
	virtual bool AddObject(ObjectClass * object, bool sorted);

	// Slot 8 (+0x20): empties the layer through the Clear slot.
	virtual void RemoveAll();

	// Slot 9 (+0x24): does nothing in either class (YRpp's name).
	virtual void vt_entry_24();

	// AddObject's sorted half: grows the vector when it is full, then puts
	// `object` at the index of the first entry whose SortsAfter(object)
	// holds (the end when none does), moving the tail up by one.
	bool AddSorted(ObjectClass * object);

	// One bubble pass from the front: every neighbouring pair whose later
	// object sorts lower is swapped, so one pass moves an object by at most
	// one place.
	void Sort();

	// The count, then every object as the four-byte pointer a saved game
	// holds. 0 when written, E_POINTER without a stream, else the failed
	// write's HRESULT.
	long Save(IStream * stream);

	// Reads a count and that many pointers, appended to the layer, then
	// hands the first `count` entries to the swizzle manager. 0 when read,
	// E_POINTER without a stream, else the failed read's HRESULT.
	long Load(IStream * stream);
};
