#include "layer/logicclass.h"

#include "object/objectclass.h"

LogicClass LogicClass::Instance;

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
