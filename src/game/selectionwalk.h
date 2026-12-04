#pragma once

#include "runtime/vectorclass.h"

#include <cstdint>

class ObjectClass;

// (?) Three walks over a list of objects (0x732110, 0x732190, 0x7321D0,
// beside the selection code of game/typeselecting.cpp): each is a
// __fastcall with the list in ECX and the callback in EDX, one more word
// on the stack handed to the callback as its second (EDX) argument, the
// item its first (ECX). The count is read once, before the walk; the
// items pointer every round. None has a caller in the executable. Named
// by behavior; the element type is taken from the neighbours.
namespace Game {

using ObjectAction = void (*)(ObjectClass * object, std::intptr_t argument);
using ObjectTest = bool (*)(ObjectClass * object, std::intptr_t argument);

// (?) `action` on each item in turn.
void For_Each_Object(DynamicVectorClass<ObjectClass *> const & list, ObjectAction action, std::intptr_t argument);

// (?) `action` (with `actionArgument`) on each item for which `test`
// (with `testArgument`) holds (0x732140: the list in ECX, the test in EDX,
// then the action, the test's word and the action's word on the stack).
void For_Each_Object_If(DynamicVectorClass<ObjectClass *> const & list, ObjectTest test, ObjectAction action,
	std::intptr_t testArgument, std::intptr_t actionArgument);

// (?) True when `test` holds for every item (stopping at the first that
// fails); true for an empty list.
bool All_Objects(DynamicVectorClass<ObjectClass *> const & list, ObjectTest test, std::intptr_t argument);

// (?) True when `test` holds for some item (stopping at the first that
// does); false for an empty list.
bool Any_Object(DynamicVectorClass<ObjectClass *> const & list, ObjectTest test, std::intptr_t argument);

} // namespace Game
