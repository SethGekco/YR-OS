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

// (?) Whether `object`'s type (slot 34, asked first) has the ID `id`
// (strcmp: case counts) while the object may be selected now (slot 79):
// false for a null `id`. A __fastcall (`object` in ECX, `id` in EDX). No
// caller in the executable. Named by behavior.
bool IsSelectableNamed(ObjectClass * object, char const * id);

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

// (?) When the select-by-type key went down (0xB0FE68, timeGetTime's
// milliseconds; BeginTypeSelect notes it). Named by behavior.
extern unsigned TypeSelectTime;  // 0xB0FE68

// (?) The select-by-type key going down (0x732CA0): unless
// TypeSelecting is set already, it is set and the time noted
// (TypeSelectTime). TypeSelectCommandClass::Execute calls it. Named by
// behavior.
void BeginTypeSelect();

// (?) The select-by-type key let go (0x732CC0): when TypeSelecting is
// set, it is cleared and, when the key was held at most 500 ms (the
// magnitude of the time since TypeSelectTime, as a signed number), the
// selection by type runs (TypeSelect) and the sidebar is redrawn
// (MapClass::RedrawSidebar(1) on the map object). Named by behavior.
void EndTypeSelect();

// (?) Whether `techno` is a combatant the combatant selection selects
// (0x7325C0, thiscall): not a building (slot 11), its techno type (slot
// 33) is IsSelectableCombatant (+0xDBC) and it may be selected now (slot
// 79). Named by behavior.
bool IsSelectableCombatant(TechnoClass * techno);

// (?) The select-combatants command (0x732280; `shiftUp` in CL, the
// command key's Shift bit clear; nothing for a multiplayer observer). The
// player's other selected objects are dropped
// (TacticalClass::DeselectForeignSingle). After this command
// (LastSelectionCommand 1) with TypeSelectWholeMap set, the player's
// living technos of the whole map (TechnoClass::Array, IsPlayersLiving)
// are the candidates; otherwise (TypeSelectWholeMap cleared unless the
// last command was this one) the player's living technos drawn this frame
// are, unless none of them is an unselected selectable combatant
// (IsSelectableCombatant, IsSelected +0x83 clear): then TypeSelectWholeMap
// is set and the whole map's are. With `shiftUp` the selection is dropped
// first (TacticalClass::UnselectAll); every candidate that
// IsSelectableCombatant takes is selected (slot 83). The message line
// says MSG:NothingSelected, MSG:SelAcrossMap or MSG:SelAcrossScreen as
// TypeSelect's does; LastSelectionCommand becomes 1 and
// SelectionCommandFlag is cleared. Named by behavior.
void CombatantSelect(bool shiftUp);

// (?) Whether `techno` exists, is alive (+0x90), is the player's (as
// IsPlayersLiving decides) and is not a building (slot 11): the filter the
// navigation commands hand ScreenTechnos (0x7335F0, a __fastcall whose
// EDX is not read). Named by behavior.
bool IsPlayersLivingUnit(TechnoClass * techno, int unused);

// (?) The technos drawn this frame (TacticalClass's selectables, the
// count read once; an object only with the techno flag, AbstractFlags bit
// 0) that `filter` takes (called with `parameter`), in a new list the
// caller deletes (0x731F70, a __fastcall: `filter` in ECX, `parameter` in
// EDX). Named by behavior.
DynamicVectorClass<ObjectClass *> * ScreenTechnos(bool (*filter)(TechnoClass *, int), int parameter);

// (?) The selected objects (ObjectClass::CurrentObjects, the count read
// once) that are technos (AbstractFlags bit 0), in a new list the caller
// deletes (0x732050). Named by behavior.
DynamicVectorClass<ObjectClass *> * SelectedTechnos();

// (?) The navigation commands' message (0x731D90, a __fastcall: `out` in
// ECX, 256 characters, `label` in EDX): MSG:NavEmpty when
// CommandSelection is empty or there is no label; otherwise the label
// upper-cased (_wcsupr) into MSG:NoUnitsSel when nothing is selected, or
// into MSG:UnitsWorth with the number of selected objects and the sum of
// what the selected technos' types (slot 34) cost their owners (slot 33,
// GetActualCost). CommandSelection is read unchecked (see FIX
// NavMessageNoSelection). Named by behavior.
void NavigationMessage(WideChar * out, WideChar const * label);

// (?) The bands the health and veterancy navigation stepped to last
// (0x845560 and 0x845564, -1 in the executable's data): the commands
// cycle 0, 1, 2 from there. Named by behavior.
extern int LastHealthLevel;     // 0x845560
extern int LastVeterancyLevel;  // 0x845564

// (?) The health navigation (0x733380; `shiftUp` in CL; nothing for a
// multiplayer observer). Unless it ran last (LastSelectionCommand 3), the
// old CommandSelection is deleted and the selected technos become it
// (SelectedTechnos), or, when none is selected, the player's living units
// drawn this frame (ScreenTechnos with IsPlayersLivingUnit); the selection
// is dropped (TacticalClass::UnselectAll) and the band is 0 (Red). After
// itself the band steps from LastHealthLevel (-1 to 0, 0 to 1, 1 to 2,
// anything else to 0) and `shiftUp` drops the selection. Every object of
// CommandSelection (its count read once) whose GetHealthStatus is the band
// is selected (slot 83). The label is MSG:Critical, MSG:HeavilyDamaged or
// MSG:Healthy for the band, MSG:Mixed when a selected techno (now) is in
// another band; the message line shows NavigationMessage's text for 0xF0
// frames in the player's colour scheme (3 without a player).
// LastHealthLevel keeps the band, LastSelectionCommand becomes 3 while
// CommandSelection has objects (0 otherwise), and SelectionCommandFlag is
// cleared. CommandSelection is read unchecked (see FIX
// NavigateNoSelection). Named by behavior.
void HealthNav(bool shiftUp);

// (?) The veterancy navigation (0x7336C0): HealthNav's body with the
// rank (VeterancyStruct::GetRemainingLevel of +0x150: 0 elite, 1 veteran,
// 2 rookie) in place of the health band, LastVeterancyLevel, the labels
// MSG:Elite, MSG:Veteran and MSG:LittleExperience, and
// LastSelectionCommand 4. Named by behavior.
void VeterancyNav(bool shiftUp);

// (?) Keeps `building` as the object a sidebar tab follows
// (TechnoClass::SidebarTabObjects): [1] for a defense (its type's BuildCat
// 5), [0] otherwise. A thiscall on the building (its type read
// unchecked; StripClass::AI calls it for a building just finished). Named
// by behavior.
void SetSidebarTabObject(BuildingClass * building);


// (?) Clears SelectionCommandFlag: the same instructions as
// ClearSelectionCommandFlag, laid out after BeginAttackMove (0x731AF0,
// which sets it). No caller. Named by behavior.
void EndAttackMove();

// (?) The select commands' message into `out` (a __fastcall, `out` in
// ECX; wcscpy, cut here at 256 characters): MSG:NothingSelected when
// nothing is selected, else MSG:SelAcrossMap with TypeSelectWholeMap or
// MSG:SelAcrossScreen (what TypeSelect and CombatantSelect show, there in
// line). No caller. Named by behavior.
void SelectionMessage(WideChar * out);

// (?) ScreenTechnos over every techno (TechnoClass::Array, the count read
// once) instead of those drawn this frame, without the techno flag test:
// the ones `filter` takes (called with `parameter`), in a new list the
// caller deletes (a __fastcall: `filter` in ECX, `parameter` in EDX). No
// caller. Named by behavior.
DynamicVectorClass<ObjectClass *> * MapTechnos(bool (*filter)(TechnoClass *, int), int parameter);

// (?) The index of the first of `names` equal to `name` (strcmp: case
// counts; the count read again every step), -1 when none is (a
// __fastcall: `names` in ECX, `name` in EDX). Named by behavior.
int FindName(DynamicVectorClass<char const *> const & names, char const * name);

// (?) Calls `action` with `parameter` for every techno the type selections
// take for `id` (IsTypeSelectable, collected as UICommands_TypeSelect_7327D0
// does: of the objects drawn this frame, or of the whole map with
// TypeSelectWholeMap), in the order collected, the count read once (a
// __fastcall: `id` in ECX, `action` in EDX, `parameter` on the stack). No
// caller. Named by behavior.
void ForEachTypeSelectable(char const * id, void (*action)(TechnoClass *, int), int parameter);

// (?) What the navigation commands do first (there in line): the old
// CommandSelection deleted, the selected technos become it
// (SelectedTechnos), or, when none is selected, the player's living units
// drawn this frame (ScreenTechnos with IsPlayersLivingUnit). The empty
// list is held in CommandSelection while it is deleted (a quirk). No
// caller. Named by behavior.
void RebuildCommandSelection();

// (?) The labels of the health and veterancy bands HealthNav and
// VeterancyNav show (there in line): 0 MSG:Critical, 1
// MSG:HeavilyDamaged, 2 MSG:Healthy, and 0 MSG:Elite, 1 MSG:Veteran, 2
// MSG:LittleExperience; any other level the empty wide string (0x887734).
// A __fastcall with `level` in ECX. No caller. Named by behavior.
WideChar const * HealthLabel(int level);
WideChar const * VeterancyLabel(int level);

// (?) The band after `last` the navigation commands step to (there in
// line): -1 to 0, 0 to 1, 1 to 2, anything else to 0. Two copies of the
// same instructions (0x7336A0 and 0x733990), `last` in ECX. No caller.
// Named by behavior.
int NextHealthLevel(int last);
int NextVeterancyLevel(int last);

// (?) The total cost and the type ID the value navigation (ValueNav) showed
// last: 0xB0FE70, and the 100 bytes at 0xB0FD70 (a double follows at
// 0xB0FDD8). Named by behavior.
extern int LastValueTotal;
extern char LastValueName[100];

// (?) The type IDs of `objects` (slot 34, the type's ID +0x24), each once
// (strcmp: case counts), in a new list the caller deletes (its constructor
// and AddItem in line; vtable 0x7EE0B4). A __fastcall with `objects` in
// ECX. No caller. Named by behavior.
DynamicVectorClass<char const *> * DistinctTypeNames(DynamicVectorClass<ObjectClass *> const * objects);

// (?) The type of `objects` the value navigation steps to (0x733E10): the
// objects' type IDs each once (FindName, AddItem), each with the total of
// its objects' actual costs for their owners (type slot 33 with the
// techno's Owner); then, with a `last` name, the greatest total below
// `below` of a type not named `last` (strcmp), into `total`; when there is
// none (or without `last`) the greatest total of all (0 when none is
// above 0), the first of equal totals. Answers a new block of 100 bytes
// (operator new; the caller frees it) with that type's ID, or `last` when
// no total is above 0; with neither, the block is not written (the heap's
// bytes; FIX ValueNavNoName). A __fastcall: `objects` ECX, `last` EDX,
// `below` and `total` on the stack. Named by behavior.
char * NextValueType(DynamicVectorClass<ObjectClass *> const * objects, char const * last, int below, int * total);

// (?) The value navigation (0x7339B0): nothing for an observer. A first
// press (LastSelectionCommand not 5) makes CommandSelection afresh as
// HealthNav does, unselects all and steps to the type of the greatest
// total cost; a press after one steps from LastValueName to the next lower
// total below LastValueTotal (and unselects all when `shiftUp`). The
// objects of CommandSelection of that type that may be selected now (slot
// 79) are selected (slot 83); the message (NavigationMessage) names
// MSG:Mixed when a selected techno is not of the type (IsSelectableNamed),
// else the UI name of the first selected object's type; then
// LastValueTotal, LastValueName (strcpy, unbounded), LastSelectionCommand
// 5 when anything is selected (else 0) and SelectionCommandFlag cleared.
// A __fastcall with `shiftUp` in CL. No caller. Named by behavior.
void ValueNav(bool shiftUp);

} // namespace Game
