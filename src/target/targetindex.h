#pragma once

#include "runtime/indexclass.h"

class AbstractClass;

// The id-to-object registry a TargetClass is resolved through: every live
// AbstractClass is entered under its Fetch_ID(), and the As_* functions
// look the id up and cast. YRpp lists it as AbstractClass::TargetIndex, an
// IndexClass<int, int> at 0xB0E840 (items 0xB0E840, count 0xB0E844, sorted
// 0xB0E84C, archive 0xB0E850); it lives here because the AbstractClass
// header belongs to another conversion range. A missing id answers the
// IndexClass's static zero (0xB78828), a null pointer.
extern IndexClass<AbstractClass *> TargetIndex;
