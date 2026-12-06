#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;

// (?) The list that TriggerClass::Destroy and TagClass::Destroy append
// themselves to after setting their Destroyed flag (and the disk laser);
// AbstractClass::RemoveAllInactive (0x725C70, abstract/abstractremove.cpp)
// deletes the dead ones. A DynamicVectorClass<AbstractClass *> at 0xB0F698
// (items 0xB0F69C, capacity 0xB0F6A0, count 0xB0F6A8, increment 0xB0F6AC).
// Named by behavior; YRpp does not list the address.
extern DynamicVectorClass<AbstractClass *> DestroyedObjects;
