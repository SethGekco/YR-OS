#pragma once

#include "runtime/vectorclass.h"

class AbstractClass;

// (?) The list that TriggerClass::Destroy and TagClass::Destroy append
// themselves to after setting their Destroyed flag; whatever drains it is
// not converted yet. A DynamicVectorClass<AbstractClass *> at 0xB0F698
// (items 0xB0F69C, capacity 0xB0F6A0, count 0xB0F6A8, increment 0xB0F6AC).
// Named by behavior; YRpp does not list the address.
extern DynamicVectorClass<AbstractClass *> DestroyedObjects;
