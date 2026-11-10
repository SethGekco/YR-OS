#pragma once

#include "runtime/vectorclass.h"

class ObjectClass;

// Whether the player is in select-by-type mode (the T key / double click
// that selects every unit of a kind). YRpp: Unsorted::TypeSelecting at
// 0xB0FE65 and Game::IsTypeSelecting. Converted from gamemd 0x732D00.
namespace Game {

bool IsTypeSelecting();

extern bool TypeSelecting;  // 0xB0FE65

// (?) The list the selection commands of UICmnds.cpp work from (0x733380
// and 0x7336C0 build it from the selected objects and walk it by rank;
// 0x730970 deletes it); null until one of them ran.
extern DynamicVectorClass<ObjectClass *> * CommandSelection;  // 0xB0FE6C

// Takes an object that is going away out of CommandSelection
// (AbstractClass::AnnounceExpiredPointer calls it for every techno).
void RemoveFromCommandSelection(ObjectClass * object);

} // namespace Game
