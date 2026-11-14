#pragma once

#include "layer/layerclass.h"

class AbstractClass;
class TagClass;

// The list of objects whose logic runs every frame (YRpp LogicClass, a
// LayerClass). Converted: RemoveObject, AddObject, PointerGotInvalid; Update
// (0x55AFB0) is not (MERGE: LogicClass).
class LogicClass : public LayerClass
{
public:
	// Slot 0 (+0x00), the deleting destructor: the same body as
	// LayerClass's (the vector's destructor in line).
	~LogicClass() override;

	// The one instance (YRpp LogicClass::Instance).
	static LogicClass Instance; // 0x87F778

	// The tags the frame's logic raises its own events on (LogicClass::Update
	// walks it first; a tag whose type's flags have bit 0x10 is listed). The
	// generated vector at 0x8B40C8, under a name chosen by behavior.
	static DynamicVectorClass<TagClass *> & LogicTags; // 0x8B40C8

	// (?) Where LogicClass::Update (0x55AFB0) stands in LogicTags while it
	// walks them; the tag destructor pulls it back so that the walk does
	// not skip a tag. Named by behavior.
	static int LogicTagIndex; // 0xA83CDC

	// Slot 7 (+0x1C): true at once for an object already in the list (its
	// IsInLogic flag); else LayerClass::AddObject, setting the flag when
	// that succeeds.
	bool AddObject(ObjectClass * object, bool sorted) override;

	// Slot 10 (+0x28): a tag that is going away is taken out of LogicTags,
	// every occurrence of it. Anything that is not a tag, and null, changes
	// nothing; the second parameter is not read.
	virtual void PointerGotInvalid(AbstractClass * object, bool removed);

	// Takes `object` out of the list when it is in it (its IsInLogic
	// flag), closing the gap, and clears the flag.
	void RemoveObject(ObjectClass * object);
};
