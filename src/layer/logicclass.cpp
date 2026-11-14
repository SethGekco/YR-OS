#include "layer/logicclass.h"

#include "game/initialvalues.h"
#include "object/objectclass.h"
#include "trigger/tagclass.h"

LogicClass LogicClass::Instance;

DynamicVectorClass<TagClass *> & LogicClass::LogicTags = InitialValues::g_8b40c8;
int LogicClass::LogicTagIndex = 0;

// gamemd 0x55BAE0 LogicClass::RemoveObject(ObjectClass*)
void LogicClass::RemoveObject(ObjectClass * object)
{
	if (!object->IsInLogic) { // +0x98
		return;
	}
	// DynamicVectorClass::RemoveItem inlined: the index through the
	// FindItemIndex slot, then the tail moved down by one.
	int const index = FindItemIndex(object);
	if (index != -1 && index < Count) {
		--Count;
		for (int i = index; i < Count; ++i) {
			Items[i] = Items[i + 1];
		}
	}
	object->IsInLogic = false;
}

// gamemd 0x55BAA0 LogicClass::AddObject(ObjectClass*, bool)
bool LogicClass::AddObject(ObjectClass * object, bool sorted)
{
	if (object->IsInLogic) { // +0x98
		return true;
	}
	if (LayerClass::AddObject(object, sorted)) {
		object->IsInLogic = true;
		return true;
	}
	return false;
}

// gamemd 0x55B880 LogicClass::PointerGotInvalid(AbstractClass*, bool)
void LogicClass::PointerGotInvalid(AbstractClass * object, bool /*removed*/)
{
	if (object == nullptr || object->WhatAmI() != AbstractType::Tag) {
		return;
	}
	// Every entry is compared (not FindItemIndex): after a removal the same
	// index is looked at again, so a tag listed twice leaves twice.
	for (int index = 0; index < LogicTags.Count; ++index) {
		if (LogicTags.Items[index] == object) {
			if (index < LogicTags.Count) {
				--LogicTags.Count;
				for (int i = index; i < LogicTags.Count; ++i) {
					LogicTags.Items[i] = LogicTags.Items[i + 1];
				}
			}
			--index;
		}
	}
}

// gamemd 0x40CC20 LogicClass::~LogicClass() (deleting)
LogicClass::~LogicClass()
{
	// The executable puts back the vector's vtable (0x7E192C), frees Items
	// when IsAllocated, clears IsAllocated and Capacity, and frees the
	// object for the deleting call: VectorClass's destructor here.
}
