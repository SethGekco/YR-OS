#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class BuildingClass;
class ObjectClass;
class TechnoClass;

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

// (?) The action a click becomes once the attack-move keys are read
// (AttackMoveRequested): Move (1) becomes AttackMoveNav (0x3E) and Attack
// (5) AttackMoveTar (0x3F) while they ask for it; anything else stays.
// `cell` and `object` are not read. A __fastcall (`action` in ECX, `cell`
// in EDX). Named by behavior; DisplayClass::ConvertAction asks it.
int AttackMoveAction(int action, CellStruct const * cell, ObjectClass * object);

// (?) The cursors of two actions, constants in the executable (mov eax,
// imm; ret): 0x47 for the attack-move actions (0x3E, 0x3F) and 0x16 for
// GuardArea (0x1A). Named by behavior.
int AttackMoveCursor();
int GuardAreaCursor();

// (?) The first frames of two cursors in the mouse shape (thiscall on the
// map object, 0x87F7E8, which the callee does not read):
// MapClass::MouseCursorFirstFrame(0x4D, false) for AttackMoveFrame
// (0x731CD0) and (0x4C, false) for GuardAreaFrame (0x731CE0), the
// cursors' normal (not minimap) frames. The planning paths draw them on
// their midpoints (Planning::OrderCursorFrame). Named by behavior.
int AttackMoveFrame();
int GuardAreaFrame();

// (?) Clears SelectionCommandFlag (its whole body). Named by behavior;
// DisplayClass::LeftMouseButtonUp calls it on every way out.
void ClearSelectionCommandFlag();

// (?) Set by the select-same-type command (0x732280) when it widens to the
// whole map (a second press), cleared when it does not: the type
// selections below then walk every techno (TechnoClass::Array) instead of
// the objects drawn this frame (TacticalClass's selectables). Named by
// behavior.
extern bool TypeSelectWholeMap;  // 0xB0FE64

// (?) Whether `techno` is one the type selections take for the type named
// `id`: it exists and is alive, its house is the player's (in a campaign
// IsInPlayerControl, else IsControlledByCurrentPlayer) and its type is
// named `id` (ObjectClass::IsTypeNamed). A __fastcall (`techno` in ECX,
// `id` in EDX). Named by behavior.
bool IsTypeSelectable(TechnoClass * techno, char const * id);

// Selects (slot 83) every techno IsTypeSelectable takes for `id`: of the
// objects drawn this frame (technos only), or with TypeSelectWholeMap of
// all technos. The ones found are collected first, then selected in that
// order, with TechnoClass::MoveFeedback off meanwhile (restored after).
// A __fastcall with `id` in ECX. YRpp: UICommands_TypeSelect_7327D0.
void UICommands_TypeSelect_7327D0(char const * id);

// (?) The same, deselecting (slot 84); MoveFeedback is not touched.
// Named by behavior.
void UICommands_TypeDeselect(char const * id);

// (?) Whether `techno` exists, is alive (IsAlive) and is the player's (in
// a campaign its house's IsInPlayerControl, else
// IsControlledByCurrentPlayer). A __fastcall whose EDX (0 at every call)
// is not read. Named by behavior.
bool IsPlayersLiving(TechnoClass * techno);

// (?) Whether `object` exists and is a techno (AbstractFlags bit 0, +0x14).
// Named by behavior.
bool IsTechno(ObjectClass const * object);

// (?) Whether `techno`'s type is named by one of `names`
// (ObjectClass::IsTypeNamed, asked name by name) while the techno may be
// selected now (slot 79) or is a building whose type undeploys into a
// vehicle (UndeploysInto). A __fastcall (`techno` in ECX, `names` in
// EDX). Named by behavior.
bool IsOfNamedTypes(TechnoClass * techno, DynamicVectorClass<char const *> const & names);

// (?) The type IDs of the selected objects (ObjectClass::CurrentObjects,
// its count read once), each once (compared as strings), in a new list the
// caller deletes: for each object its type's (slot 34) ID unless listed
// already, then those of its techno type's DeploysInto and UndeploysInto
// (+0x404, +0x408) when it has them and they are not listed. An object
// whose own type was listed already adds nothing. Named by behavior.
DynamicVectorClass<char const *> * SelectedTypeNames();

// (?) The command bar's select-by-type button (UICmnds.cpp; nothing for a
// multiplayer observer): the player's other selected objects are dropped
// (TacticalClass::DeselectForeignSingle) and, unless the last selection
// command was this one (LastSelectionCommand 2), TypeSelectWholeMap is
// cleared. Then every techno of the player's alive of a selected type
// (SelectedTypeNames, IsOfNamedTypes) is selected (slot 83): of those
// drawn this frame (technos only), unless all of those are selected
// already or TypeSelectWholeMap is set, in which case of all technos (and
// TypeSelectWholeMap is set). The message line says MSG:NothingSelected
// (nothing selected), MSG:SelAcrossMap or MSG:SelAcrossScreen for 0xF0
// frames in the player's colour scheme (3 without a player);
// LastSelectionCommand becomes 2 and SelectionCommandFlag is cleared.
// Named by behavior.
void TypeSelect();

// (?) Keeps `building` as the object a sidebar tab follows
// (TechnoClass::SidebarTabObjects): [1] for a defense (its type's BuildCat
// 5), [0] otherwise. A thiscall on the building (its type read
// unchecked; StripClass::AI calls it for a building just finished). Named
// by behavior.
void SetSidebarTabObject(BuildingClass * building);

} // namespace Game
