#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;
class BombClass;
class TechnoClass;

// Every planted bomb and every object that can see bombs (YRpp
// BombListClass.h). One instance, at 0x87F5D8.
class BombListClass
{
public:
	// Registers / forgets a bomb-detecting object.
	void AddDetector(TechnoClass * detector);
	void RemoveDetector(TechnoClass * detector);

	// An object is going away: it leaves the bomb list if it is a bomb,
	// and no bomb keeps it as its planter.
	void PointerGotInvalid(AbstractClass * invalid);

	DynamicVectorClass<BombClass *> Bombs;       // +0x00
	DynamicVectorClass<TechnoClass *> Detectors; // +0x18
	int UpdateDelay = 100;                       // +0x30

	static BombListClass Instance; // 0x87F5D8
};
