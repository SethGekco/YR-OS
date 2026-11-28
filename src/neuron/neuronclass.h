#pragma once

#include "abstract/abstractclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"

// An abstract object of unknown use (YRpp NeuronClass.h: "not the
// slightest idea what this is good for"), 0x3C bytes: an AbstractClass
// followed by three pointers and a timer. Nothing in the executable makes
// one but its own constructor's callers; the class is here with its
// slots so that its lists and saves are complete.
class NeuronClass : public AbstractClass
{
public:
	// Three null pointers and the timer started now (StartTime only; the
	// timer's other words are not written in the original). The neuron
	// joins two notification lists: the one at 0xB0F5D8 (YRpp:
	// NotifyInvalidTeam) and the invalid-type one at 0xB0F670.
	NeuronClass();
	// Leaves both lists again (the invalid-type list first).
	~NeuronClass() override;

	// Slot 11 (+0x2C): mov eax, 0x3C.
	// gamemd 0x43A9A0 NeuronClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Neuron; }

	// Slot 12 (+0x30): the size the save code writes (0x38; quirk kept:
	// the object is 0x3C bytes, so the image ends after the timer's clock
	// word and its TimeLeft is never saved).
	// gamemd 0x43A9B0 NeuronClass::Size() const
	int Size() const override { return 0x38; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind
	// by; E_POINTER for null.
	long GetClassID(ClassID * id) const override;

	// Slots 5 and 6 (+0x14, +0x18), IPersistStream: the address and the
	// 0x38-byte image (AbstractClass::Internal_Load / Internal_Save), both
	// answering 0 for any success; after a load the three pointers are
	// swizzled (+0x28 first).
	long Load(IStream * stream) override;
	long Save(IStream * stream, int clearDirty) override;
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13 (+0x34): the base's values, then the frames since the timer
	// started.
	void ComputeCRC(CRCEngine & crc) const override;

	void * unknown_ptr_24 = nullptr; // +0x24
	void * unknown_ptr_28 = nullptr; // +0x28
	void * unknown_ptr_2C = nullptr; // +0x2C
	CDTimerClass unknown_timer_30;   // +0x30
};

// The neurons' owner (YRpp NeuronClass.h, "even more question marks"): a
// vtable (0x7E3E74), the neurons and two words after them (YRpp gives
// 0x18 bytes, but the code at 0x43A6B0 writes +0x1C and +0x20).
class BrainClass
{
public:
	// Not identified in the executable (YRpp's "constructor" 0x43A600 is
	// the destructor below): an empty list.
	BrainClass() = default;

	// Every neuron listed is destroyed (its deleting destructor) and its
	// entry cleared, then the list cleared (its slot 3) and its memory
	// freed. The count is read once, before the first neuron goes.
	virtual ~BrainClass();

	// YRpp: VectorClass<NeuronClass*>; the destructor reads the count at
	// +0x14, the DynamicVectorClass's.
	DynamicVectorClass<NeuronClass *> Neurons; // +0x04

	// (?) As the destructor without the freeing: every neuron listed is
	// destroyed (its deleting destructor, slot 8) and its entry cleared,
	// the count read once first; then the list cleared (its slot 3).
	// Named by behavior.
	void Clear();

	// (?) Clear, then the two words after the list set: +0x1C to `first`
	// and +0x20 to `limit`. Named by behavior.
	void Reset(int first, int limit);

	// (?) The brain's part of a save: the neuron count (4 bytes, the
	// stream's Write), then each neuron's own Save (slot 6, with
	// `clearDirty`) for as many as were counted. E_POINTER for a null
	// stream; the first failing answer (negative) is answered at once;
	// otherwise 0 (an S_FALSE from Write or a neuron counts as success).
	// A null entry is called through (a fault); FIX BrainSaveNullNeuron in
	// the body skips it. Named by behavior.
	long Save(IStream * stream, int clearDirty);

	int unknown_1C = 0; // +0x1C  (?) Reset's first argument
	// (?) The most neurons the brain takes: the adding code at 0x43A700
	// adds one only while the count is below it. Named by behavior.
	int MaxNeurons = 0; // +0x20
};
