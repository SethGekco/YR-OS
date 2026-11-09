#pragma once

#include "layer/layerclass.h"

// The list of objects whose logic runs every frame (YRpp LogicClass, a
// LayerClass). Only RemoveObject is converted (MERGE: LogicClass).
class LogicClass : public LayerClass
{
public:
	// The one instance (YRpp LogicClass::Instance).
	static LogicClass Instance; // 0x87F778

	// Takes `object` out of the list when it is in it (its IsInLogic
	// flag), closing the gap, and clears the flag.
	void RemoveObject(ObjectClass * object);
};
