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

// (?) Which of the selection commands ran last: 0x732280 stores 1,
// 0x732950 stores 2, 0x733380 stores 0 or 3, and everything that drops the
// selection (MapClass::UnselectAll, 0x6DA740) stores 0.
extern int LastSelectionCommand;  // 0xB0FE54

// (?) Set by 0x731AF0 when every selected object passes its vtable slot
// +0x4C0, cleared by 0x731CF0 and by SetLastSelectionCommand; 0x731BF0
// tests it.
extern bool SelectionCommandFlag;  // 0xB0FE58

// Stores `command` in LastSelectionCommand and clears
// SelectionCommandFlag.
void SetLastSelectionCommand(int command);

// (?) Whether the player asks for an attack-move: SelectionCommandFlag is
// set, or both a force-fire key and a force-select key are down
// (GameOptionsClass KeyForceFire1/2 and KeyForceSelect1/2, each pair asked
// with InputManagerClass::IsKeyPressed, the second key only when the first
// is up) and every selected techno can attack on the move (slot 304; other
// objects and null entries are passed over). Named by behavior.
bool AttackMoveRequested();

} // namespace Game
