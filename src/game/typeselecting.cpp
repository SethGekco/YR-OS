#include "game/typeselecting.h"

#include "library/beta4.h"
#include "library/gamma11.h"
#include "library/gamma5.h"
#include "library/delta6.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "core/basicstructures.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/time.h"
#include "platform/wprintf.h"
#include "object/objectclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "ui/inputmanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cstdarg>
#include <cstddef>
#include <cstring>

namespace Game {

bool TypeSelecting = false;

DynamicVectorClass<ObjectClass *> * CommandSelection = nullptr;

int LastSelectionCommand = 0;

bool SelectionCommandFlag = false;

bool TypeSelectWholeMap = false;

// gamemd 0x732D00 Game::IsTypeSelecting()
bool IsTypeSelecting()
{
	return TypeSelecting;
}

// gamemd 0x733160 Game::RemoveFromCommandSelection(ObjectClass *) (?)
void RemoveFromCommandSelection(ObjectClass * object)
{
	DynamicVectorClass<ObjectClass *> * const list = CommandSelection;
	if (list == nullptr) {
		return;
	}
	// Searched from the last entry down; the first match found that way
	// (the last one in the list) is removed with RemoveItem's body inline,
	// and only that one.
	for (int index = list->Count - 1; index >= 0; --index) {
		if (list->Items[index] == object) {
			list->RemoveItem(index);
			return;
		}
	}
}

// gamemd 0x731D00 Game::SetLastSelectionCommand(int) (?)
void SetLastSelectionCommand(int command)
{
	// A __fastcall with the value in ECX; the pseudocode shows no
	// parameter.
	LastSelectionCommand = command;
	SelectionCommandFlag = false;
}

// gamemd 0x731BF0 Game::AttackMoveRequested() (?)
bool AttackMoveRequested()
{
	if (SelectionCommandFlag) { // 0xB0FE58
		return true;
	}
	GameOptionsClass const & options = GameOptionsClass::Instance;
	bool const forceFire = InputManagerClass::IsKeyPressed(options.KeyForceFire1) // 0xA8EC00; 0x54F5C0
		|| InputManagerClass::IsKeyPressed(options.KeyForceFire2);          // 0xA8EC04
	bool const forceSelect = InputManagerClass::IsKeyPressed(options.KeyForceSelect1) // 0xA8EC08
		|| InputManagerClass::IsKeyPressed(options.KeyForceSelect2);              // 0xA8EC0C
	if (!forceFire || !forceSelect) {
		return false;
	}
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects; // 0xA8ECB8
	int const count = selected.Count; // read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = selected.Items[i];
		if (object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14 bit 1
			&& !static_cast<TechnoClass *>(object)->CanAttackOnTheMove()) { // slot 304
			return false;
		}
	}
	return true;
}

// gamemd 0x70F0B0 Game::AttackMoveAction(int, CellStruct const *, ObjectClass *) (?)
int AttackMoveAction(int action, CellStruct const * cell, ObjectClass * object)
{
	(void)cell;
	(void)object;
	bool const requested = AttackMoveRequested(); // 0x731BF0, asked for every action
	if (action == 1) {
		if (requested) {
			return 0x3E;
		}
	} else if (action == 5 && requested) {
		return 0x3F;
	}
	return action;
}

// gamemd 0x731CB0 Game::AttackMoveCursor() (?)
int AttackMoveCursor()
{
	return 0x47;
}

// gamemd 0x731CC0 Game::GuardAreaCursor() (?)
int GuardAreaCursor()
{
	return 0x16;
}

// gamemd 0x731CD0 Game::AttackMoveFrame() (?)
int AttackMoveFrame()
{
	return MapClass::MouseCursorFirstFrame(0x4D, false); // 0x5BDB90 (ECX = 0x87F7E8, unread)
}

// gamemd 0x731CE0 Game::GuardAreaFrame() (?)
int GuardAreaFrame()
{
	return MapClass::MouseCursorFirstFrame(0x4C, false); // 0x5BDB90 (ECX = 0x87F7E8, unread)
}

// gamemd 0x731CF0 Game::ClearSelectionCommandFlag() (?)
void ClearSelectionCommandFlag()
{
	SelectionCommandFlag = false; // 0xB0FE58
}

// gamemd 0x732770 Game::IsTypeSelectable(TechnoClass *, char const *) (?)
bool IsTypeSelectable(TechnoClass * techno, char const * id)
{
	if (techno == nullptr || !techno->IsAlive) { // +0x90
		return false;
	}
	bool const players = SessionClass::Instance.GameMode == 0 // 0xA8B238
		? techno->Owner->IsInPlayerControl // +0x21C, +0x1ED
		: techno->Owner->IsControlledByCurrentPlayer(); // 0x50B6F0
	return players && techno->IsTypeNamed(id); // 0x5F3E50
}

namespace {

// The technos the two type selections take, collected into `found`: of the
// objects drawn this frame (technos only; their count read once, each
// added with 0x413A70), or with TypeSelectWholeMap of TechnoClass::Array
// (its count read once, AddItem's body in line).
void CollectTypeSelectable(DynamicVectorClass<TechnoClass *> & found, char const * id)
{
	if (!TypeSelectWholeMap) { // 0xB0FE64
		int const count = TacticalClass::Instance->GetSelectableCount(); // 0x887324; 0x6DC420
		for (int i = 0; i < count; ++i) {
			ObjectClass * const object = TacticalClass::GetSelectable(i); // 0x6DC430
			if (object == nullptr || (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) { // +0x14
				continue;
			}
			TechnoClass * techno = static_cast<TechnoClass *>(object);
			if (IsTypeSelectable(techno, id)) {
				found.AddItem(techno); // 0x413A70
			}
		}
	} else {
		int const count = TechnoClass::Array.Count; // 0xA8EC88
		for (int i = 0; i < count; ++i) {
			TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
			if (IsTypeSelectable(techno, id)) {
				found.AddItem(techno);
			}
		}
	}
}

} // namespace

// gamemd 0x7327D0 Game::UICommands_TypeSelect_7327D0(char const *)
void UICommands_TypeSelect_7327D0(char const * id)
{
	bool const feedback = TechnoClass::MoveFeedback; // 0x822CF2
	TechnoClass::MoveFeedback = false;
	// The executable allocates the list (operator new, 0x18 bytes; a failed
	// allocation is not handled) and deletes it through its vtable at the
	// end; a local list here.
	DynamicVectorClass<TechnoClass *> found;
	CollectTypeSelectable(found, id);
	int const count = found.Count; // read once
	for (int i = 0; i < count; ++i) {
		found.Items[i]->Select(); // slot 83
	}
	TechnoClass::MoveFeedback = feedback;
}

// gamemd 0x732600 Game::UICommands_TypeDeselect(char const *) (?)
void UICommands_TypeDeselect(char const * id)
{
	DynamicVectorClass<TechnoClass *> found; // allocated in the executable, as above
	CollectTypeSelectable(found, id);
	int const count = found.Count;
	for (int i = 0; i < count; ++i) {
		found.Items[i]->Deselect(); // slot 84
	}
}

// gamemd 0x732580 Game::IsPlayersLiving(TechnoClass *) (?)
bool IsPlayersLiving(TechnoClass * techno)
{
	if (techno == nullptr || !techno->IsAlive) { // +0x90
		return false;
	}
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		return techno->Owner->IsInPlayerControl; // +0x21C, +0x1ED
	}
	return techno->Owner->IsControlledByCurrentPlayer(); // 0x50B6F0
}

// gamemd 0x7342C0 Game::IsTechno(ObjectClass const *) (?)
bool IsTechno(ObjectClass const * object)
{
	return object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0; // +0x14
}

// gamemd 0x732C30 Game::IsOfNamedTypes(TechnoClass *, DynamicVectorClass<char const *> const &) (?)
bool IsOfNamedTypes(TechnoClass * techno, DynamicVectorClass<char const *> const & names)
{
	int const count = names.Count; // read once
	for (int i = 0; i < count; ++i) {
		// LIBRARY Beta4 fix 78 (NPatch Extended): buildings by type, the
		// war factories, shipyards and barracks of every side together.
		if (Library::Points && Library::Beta4::Type_Selects_Building(techno, names.Items[i])) {
			return true;
		}
		bool named;
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 GroupAs= (Ares 0.5): the type's group.
			named = Library::Gamma5::Group_Named(techno, names.Items[i]);
		} else {
			named = techno->IsTypeNamed(names.Items[i]); // 0x5F3E50
		}
		if (!named) {
			continue;
		}
		// LIBRARY Beta6 (NPSE 2.0): not an EMPed one (here and below).
		if (techno->CanBeSelectedNow() && !(Library::Points && Library::Beta4::Emp_Unpicked(techno))) { // slot 79
			return true;
		}
		// LIBRARY Delta6 BuildingTypeSelectable= (Phobos 0.5): any building.
		if (Library::Points && Library::Delta6::Type_Selects_Building(techno)) {
			return true;
		}
		if (techno->WhatAmI() == AbstractType::Building // slot 11
			&& techno->GetTechnoType()->UndeploysInto != nullptr) { // slot 33; +0x408
			return true;
		}
	}
	return false;
}

// gamemd 0x733C60 Game::IsSelectableNamed(ObjectClass *, char const *) (?)
// (?) no caller in the executable.
bool IsSelectableNamed(ObjectClass * object, char const * id)
{
	ObjectTypeClass const * const type = object->GetType(); // slot 34, before the test of `id`
	if (id == nullptr) {
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX TypeSelectableNullType: the executable reads the ID of a
		// null type (an object without one); this answers false.
		if (type == nullptr) {
			return false;
		}
	}
	if (std::strcmp(type->ID, id) != 0) { // +0x24; in line
		return false;
	}
	return object->CanBeSelectedNow() && !(Library::Points && Library::Beta4::Emp_Unpicked(object)); // slot 79
}

namespace {

// The ID `name` added to `names` unless listed already (strcmp in line;
// AddItem's body in line, its answer not read).
void AddNameOnce(DynamicVectorClass<char const *> & names, char const * name)
{
	for (int i = 0; i < names.Count; ++i) {
		if (std::strcmp(name, names.Items[i]) == 0) {
			return;
		}
	}
	names.AddItem(name);
}

// Whether `name` is in `names`.
bool Listed(DynamicVectorClass<char const *> const & names, char const * name)
{
	for (int i = 0; i < names.Count; ++i) {
		if (std::strcmp(name, names.Items[i]) == 0) {
			return true;
		}
	}
	return false;
}

} // namespace

// gamemd 0x732D10 Game::SelectedTypeNames() (?)
DynamicVectorClass<char const *> * SelectedTypeNames()
{
	// The VectorClass constructor's copy (0x7343E0) and the dynamic
	// vector's fields in line in the executable.
	auto * const names = new DynamicVectorClass<char const *>;
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		char const * id = object->GetType()->ID; // slot 34; +0x24
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 GroupAs= (Ares 0.5): the type's group.
			id = Library::Gamma5::Group_Name(object->GetType());
		}
		if (Listed(*names, id)) {
			continue; // its type's deploy types are not looked at again
		}
		names->AddItem(id);
		// The techno type is read unchecked in the original (a fault for a
		// selected object that is no techno); such an object adds only its
		// own type here.
		TechnoTypeClass * const type = object->GetTechnoType(); // slot 33
		if (type == nullptr) {
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 [General] TypeSelectUseDeploy=, GroupAs= (Ares
			// 0.5): the deploy types' groups, or none. Beta4 fix 45 (NPatch
			// Extended): none.
			if (!Library::Gamma5::Type_Select_Use_Deploy() || Library::Beta4::Fix(45)) {
				continue;
			}
		}
		if (type->DeploysInto != nullptr) { // +0x404
			if constexpr (Library::Points) {
				AddNameOnce(*names, Library::Gamma5::Group_Name(type->DeploysInto));
			} else {
				AddNameOnce(*names, type->DeploysInto->ID);
			}
		}
		if (type->UndeploysInto != nullptr) { // +0x408
			if constexpr (Library::Points) {
				AddNameOnce(*names, Library::Gamma5::Group_Name(type->UndeploysInto));
			} else {
				AddNameOnce(*names, type->UndeploysInto->ID);
			}
		}
	}
	return names;
}

namespace {

// UICmnds.cpp, the source file the messages name to the string table.
char const UICommandsSource[] = "D:\\ra2mdpost\\UICmnds.cpp"; // 0x845598

// wcscpy (0x7CA489), cut at the buffer's end (the original has no bound;
// the messages are short).
template <std::size_t N>
void CopyText(WideChar (&out)[N], WideChar const * text)
{
	std::size_t i = 0;
	for (; i + 1 < N && text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// Every techno of TechnoClass::Array (its count read once) IsPlayersLiving
// takes, into `found` (0x413A70).
void CollectPlayersLiving(DynamicVectorClass<TechnoClass *> & found)
{
	int const count = TechnoClass::Array.Count; // 0xA8EC88
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (IsPlayersLiving(techno)) {
			found.AddItem(techno);
		}
	}
}

} // namespace

// gamemd 0x732950 Game::TypeSelect() (?)
void TypeSelect()
{
	if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
		return;
	}
	TacticalClass::Instance->DeselectForeignSingle(); // 0x887324; 0x6DA770
	if (LastSelectionCommand != 2) { // 0xB0FE54
		TypeSelectWholeMap = false; // 0xB0FE64
	}
	DynamicVectorClass<char const *> * const names = SelectedTypeNames(); // 0x732D10
	// The executable allocates the lists (operator new, 0x18 bytes; a
	// failed allocation is not handled) and deletes them through their
	// vtables at the end.
	DynamicVectorClass<TechnoClass *> * found = new DynamicVectorClass<TechnoClass *>; // 0x40BD00 in line
	if (TypeSelectWholeMap) {
		CollectPlayersLiving(*found);
	} else {
		// The player's technos drawn this frame (the count read once).
		int const count = TacticalClass::Instance->GetSelectableCount(); // 0x6DC420
		for (int i = 0; i < count; ++i) {
			ObjectClass * const object = TacticalClass::GetSelectable(i); // 0x6DC430
			if (IsTechno(object) && IsPlayersLiving(static_cast<TechnoClass *>(object))) { // 0x7342C0, 0x732580
				found->AddItem(static_cast<TechnoClass *>(object)); // 0x413A70
			}
		}
		// One of them of a selected type and not selected keeps the
		// selection to the screen; otherwise it widens to the whole map.
		bool unselected = false;
		int const listed = found->Count; // read once
		for (int i = 0; i < listed; ++i) {
			TechnoClass * const techno = found->Items[i];
			if (IsOfNamedTypes(techno, *names) && !techno->IsSelected) { // 0x732C30; +0x83
				unselected = true;
				break;
			}
		}
		if (!unselected) {
			TypeSelectWholeMap = true;
		}
		if (!unselected || TypeSelectWholeMap) {
			delete found;
			found = new DynamicVectorClass<TechnoClass *>; // 0x7342D0
			CollectPlayersLiving(*found);
		}
	}
	int const count = found->Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = found->Items[i];
		if (IsOfNamedTypes(techno, *names)) {
			techno->Select(); // slot 83
		}
	}

	WideChar text[256]; // 0x200 bytes
	WideChar const * message;
	if (ObjectClass::CurrentObjects.Count == 0) { // 0xA8ECC8
		message = StringTable::LoadString("MSG:NothingSelected", nullptr, UICommandsSource, 0x3F1); // 0x845584; 0x734E60
	} else if (TypeSelectWholeMap) {
		message = StringTable::LoadString("MSG:SelAcrossMap", nullptr, UICommandsSource, 0x3F3); // 0x8455C8
	} else {
		message = StringTable::LoadString("MSG:SelAcrossScreen", nullptr, UICommandsSource, 0x3F5); // 0x8455B4
	}
	CopyText(text, message);
	int const scheme = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // 0xA83D4C; +0x16054
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, 0xF0, true); // 0xA8BC60; 0x5D3BA0
	LastSelectionCommand = 2;     // 0xB0FE54
	SelectionCommandFlag = false; // 0xB0FE58
	delete names;
	delete found;
}

unsigned TypeSelectTime = 0;  // 0xB0FE68

// gamemd 0x732CA0 Game::BeginTypeSelect() (?)
void BeginTypeSelect()
{
	if (!TypeSelecting) { // 0xB0FE65
		TypeSelecting = true;
		TypeSelectTime = Platform_TimeGetTime(); // 0x7E1530
	}
}

// gamemd 0x732CC0 Game::EndTypeSelect() (?)
void EndTypeSelect()
{
	if (!TypeSelecting) { // 0xB0FE65
		return;
	}
	TypeSelecting = false;
	// The difference taken as a signed number and its magnitude
	// (cdq, xor, sub): a clock that went back counts as well.
	int const held = static_cast<int>(Platform_TimeGetTime() - TypeSelectTime); // 0x7E1530; 0xB0FE68
	int const magnitude = held < 0 ? -held : held;
	if (magnitude <= 0x1F4) {
		TypeSelect(); // 0x732950
		MapClass::Instance.RedrawSidebar(1); // 0x87F7E8; 0x4F42F0
	}
}

// gamemd 0x7325C0 Game::IsSelectableCombatant(TechnoClass *) (?)
bool IsSelectableCombatant(TechnoClass * techno)
{
	if (techno->WhatAmI() == AbstractType::Building) { // slot 11
		return false;
	}
	return techno->GetTechnoType()->IsSelectableCombatant // slot 33; +0xDBC
		&& techno->CanBeSelectedNow() && !(Library::Points && Library::Beta4::Emp_Unpicked(techno)); // slot 79
}

// gamemd 0x732280 Game::CombatantSelect(bool) (?)
void CombatantSelect(bool shiftUp)
{
	if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
		return;
	}
	TacticalClass::Instance->DeselectForeignSingle(); // 0x887324; 0x6DA770
	// The executable allocates the lists (operator new, 0x18 bytes; a
	// failed allocation is not handled) and deletes them through their
	// vtables at the end.
	DynamicVectorClass<TechnoClass *> * found = nullptr;
	bool wholeMap = false;
	if (LastSelectionCommand == 1 && TypeSelectWholeMap) { // 0xB0FE54, 0xB0FE64
		found = new DynamicVectorClass<TechnoClass *>; // 0x40BD00 in line
		CollectPlayersLiving(*found);
	} else {
		if (LastSelectionCommand != 1) {
			TypeSelectWholeMap = false;
		}
		found = new DynamicVectorClass<TechnoClass *>;
		int const count = TacticalClass::Instance->GetSelectableCount(); // 0x6DC420
		for (int i = 0; i < count; ++i) {
			ObjectClass * const object = TacticalClass::GetSelectable(i); // 0x6DC430
			if (IsTechno(object) && IsPlayersLiving(static_cast<TechnoClass *>(object))) { // 0x7342C0, 0x732580
				found->AddItem(static_cast<TechnoClass *>(object)); // 0x413A70
			}
		}
		// An unselected combatant on the screen keeps the selection there
		// (or, with TypeSelectWholeMap, which cannot be set here, widens
		// it); none widens it to the whole map.
		bool unselected = false;
		int const listed = found->Count; // read once
		for (int i = 0; i < listed; ++i) {
			TechnoClass * const techno = found->Items[i];
			// IsSelectableCombatant's three questions in line.
			if (techno->WhatAmI() != AbstractType::Building && techno->GetTechnoType()->IsSelectableCombatant
				&& techno->CanBeSelectedNow() && !(Library::Points && Library::Beta4::Emp_Unpicked(techno))
				&& !techno->IsSelected) { // slots 11, 33, 79; +0xDBC, +0x83
				unselected = true;
				break;
			}
		}
		if (!unselected) {
			TypeSelectWholeMap = true;
			wholeMap = true;
		} else if (TypeSelectWholeMap) {
			wholeMap = true;
		}
	}
	if (wholeMap) {
		delete found;
		found = new DynamicVectorClass<TechnoClass *>; // 0x7342D0
		CollectPlayersLiving(*found);
	}
	if (shiftUp) {
		TacticalClass::Instance->UnselectAll(); // 0x887324; 0x6DA740
	}
	int const count = found->Count; // read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = found->Items[i];
		if (IsSelectableCombatant(techno)) { // 0x7325C0
			techno->Select(); // slot 83
		}
	}

	WideChar text[256]; // 0x200 bytes
	WideChar const * message;
	if (ObjectClass::CurrentObjects.Count == 0) { // 0xA8ECC8
		message = StringTable::LoadString("MSG:NothingSelected", nullptr, UICommandsSource, 0x3F1); // 0x845584; 0x734E60
	} else if (TypeSelectWholeMap) {
		message = StringTable::LoadString("MSG:SelAcrossMap", nullptr, UICommandsSource, 0x3F3); // 0x8455C8
	} else {
		message = StringTable::LoadString("MSG:SelAcrossScreen", nullptr, UICommandsSource, 0x3F5); // 0x8455B4
	}
	CopyText(text, message);
	int const scheme = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // 0xA83D4C; +0x16054
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, 0xF0, true); // 0xA8BC60; 0x5D3BA0
	delete found;
	LastSelectionCommand = 1;     // 0xB0FE54
	SelectionCommandFlag = false; // 0xB0FE58
}

// gamemd 0x7335F0 Game::IsPlayersLivingUnit(TechnoClass *, int) (?)
bool IsPlayersLivingUnit(TechnoClass * techno, int unused)
{
	(void)unused;
	if (techno == nullptr || !techno->IsAlive) { // +0x90
		return false;
	}
	bool const players = SessionClass::Instance.GameMode == 0 // 0xA8B238
		? techno->Owner->IsInPlayerControl // +0x21C, +0x1ED
		: techno->Owner->IsControlledByCurrentPlayer(); // 0x50B6F0
	return players && techno->WhatAmI() != AbstractType::Building; // slot 11
}

// gamemd 0x731F70 Game::ScreenTechnos(bool (*)(TechnoClass *, int), int) (?)
DynamicVectorClass<ObjectClass *> * ScreenTechnos(bool (*filter)(TechnoClass *, int), int parameter)
{
	auto * const list = new DynamicVectorClass<ObjectClass *>; // 0x7E17AC; the fields in line
	int const count = TacticalClass::Instance->GetSelectableCount(); // 0x887324; 0x6DC420
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = TacticalClass::GetSelectable(i); // 0x6DC430
		if (IsTechno(object) && filter(static_cast<TechnoClass *>(object), parameter)) { // +0x14 bit 0
			list->AddItem(object); // AddItem's body in line
		}
	}
	return list;
}

// gamemd 0x732050 Game::SelectedTechnos() (?)
DynamicVectorClass<ObjectClass *> * SelectedTechnos()
{
	auto * const list = new DynamicVectorClass<ObjectClass *>; // 0x7E17AC; the fields in line
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (IsTechno(object)) { // +0x14 bit 0
			list->AddItem(object); // AddItem's body in line
		}
	}
	return list;
}

namespace {

// wcscpy (0x7CA489) cut at `capacity` characters with the NUL (the
// original has no bound).
void CopyBounded(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t i = 0;
	for (; i + 1 < capacity && text[i] != 0; ++i) {
		out[i] = text[i];
	}
	out[i] = 0;
}

// swprintf (0x7CA564) into the 256 characters of a message.
void FormatMessage(WideChar * out, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 256, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x731D90 Game::NavigationMessage(WideChar *, WideChar const *) (?)
void NavigationMessage(WideChar * out, WideChar const * label)
{
	// CommandSelection is read unchecked.
	bool empty = false;
	if constexpr (Fixes::Enabled) {
		// FIX NavMessageNoSelection: the executable reads
		// CommandSelection's Count unchecked (through null after
		// DeleteCommandSelection); this reads a null one as empty.
		empty = CommandSelection == nullptr;
	}
	if (empty || CommandSelection->Count == 0 || label == nullptr) { // 0xB0FE6C, +0x10
		CopyBounded(out, 256, StringTable::LoadString("MSG:NavEmpty", nullptr, UICommandsSource, 0x3FE)); // 0x8455DC
		return;
	}
	WideChar name[100]; // 200 bytes on the stack
	CopyBounded(name, 100, label); // 0x7CA489
	// _wcsupr (0x7DDCD6): the C locale's fast path, a to z only.
	for (int i = 0; name[i] != 0; ++i) {
		if (name[i] >= 'a' && name[i] <= 'z') {
			name[i] = static_cast<WideChar>(name[i] - ('a' - 'A'));
		}
	}
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	if (count == 0) {
		FormatMessage(out, StringTable::LoadString("MSG:NoUnitsSel", nullptr, UICommandsSource, 0x408), name); // 0x8455FC
		return;
	}
	int worth = 0;
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (IsTechno(object)) { // +0x14 bit 0
			HouseClass * const owner = static_cast<TechnoClass *>(object)->Owner; // +0x21C
			// LIBRARY Gamma11 FakeOf= (Ares 2.0): the named type's price.
			worth += Library::Points ? Library::Gamma11::Shown_Cost(object, owner)
									 : object->GetType()->GetActualCost(owner); // slot 34, type slot 33
		}
	}
	FormatMessage(out, StringTable::LoadString("MSG:UnitsWorth", nullptr, UICommandsSource, 0x41C), count, name, worth); // 0x8455EC
}

int LastHealthLevel = -1;     // 0x845560
int LastVeterancyLevel = -1;  // 0x845564

namespace {

// The band after `last` (-1 to 0, 0 to 1, 1 to 2, anything else to 0:
// the neg / sbb / and 0xFE / add 2 of the executable).
int NextLevel(int last)
{
	if (last == -1) {
		return 0;
	}
	if (last == 0) {
		return 1;
	}
	return last == 1 ? 2 : 0;
}

// What the health and veterancy navigation share (0x733380 and 0x7336C0
// are the same instructions around their band's question); `command` is
// the LastSelectionCommand they keep (3, 4), `labels` the three labels'
// names and string-table lines, `mixedLine` the line of MSG:Mixed.
struct NavigationKind
{
	int Command;
	int & LastLevel;
	int (*Level)(ObjectClass * object);
	char const * Labels[3];
	int Lines[3];
	int MixedLine;
};

void Navigate(NavigationKind const & kind, bool shiftUp)
{
	if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
		return;
	}
	int level = 0;
	if (LastSelectionCommand != kind.Command) { // 0xB0FE54
		if (CommandSelection != nullptr) { // 0xB0FE6C
			delete CommandSelection; // slot 0 with 1
			CommandSelection = nullptr;
		}
		CommandSelection = SelectedTechnos(); // 0x732050
		if (CommandSelection->Count == 0) {
			delete CommandSelection;
			CommandSelection = nullptr;
			CommandSelection = ScreenTechnos(IsPlayersLivingUnit, 0); // 0x731F70 with 0x7335F0
		}
		TacticalClass::Instance->UnselectAll(); // 0x887324; 0x6DA740
		level = 0;
	} else {
		level = NextLevel(kind.LastLevel); // 0x845560 / 0x845564
		if (shiftUp) {
			TacticalClass::Instance->UnselectAll();
		}
	}
	// CommandSelection is read unchecked (through null when
	// DeleteCommandSelection ran since; see FIX NavigateNoSelection in
	// HealthNav).
	DynamicVectorClass<ObjectClass *> * const list = CommandSelection;
	int listed = 0;
	if constexpr (Fixes::Enabled) {
		listed = list != nullptr ? list->Count : 0; // FIX NavigateNoSelection
	} else {
		listed = list->Count; // read once
	}
	for (int i = 0; i < listed; ++i) {
		ObjectClass * const object = list->Items[i];
		if (kind.Level(object) == level) {
			object->Select(); // slot 83
		}
	}
	WideChar const * label = u""; // 0x887734
	if (level >= 0 && level <= 2) {
		label = StringTable::LoadString(kind.Labels[level], nullptr, UICommandsSource, kind.Lines[level]); // 0x734E60
	}
	DynamicVectorClass<TechnoClass *> * const selected = new DynamicVectorClass<TechnoClass *>; // 0x7342D0
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (IsTechno(object)) { // +0x14 bit 0
			selected->AddItem(static_cast<TechnoClass *>(object)); // 0x413A70
		}
	}
	int const technos = selected->Count; // read once
	for (int i = 0; i < technos; ++i) {
		if (kind.Level(selected->Items[i]) != level) {
			label = StringTable::LoadString("MSG:Mixed", nullptr, UICommandsSource, kind.MixedLine); // 0x84560C
			break;
		}
	}
	delete selected;
	WideChar text[256]; // 0x200 bytes
	NavigationMessage(text, label); // 0x731D90
	int const scheme = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // 0xA83D4C; +0x16054
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, 0xF0, true); // 0xA8BC60; 0x5D3BA0
	kind.LastLevel = level;
	LastSelectionCommand = 0;
	if (CommandSelection != nullptr && CommandSelection->Count != 0) { // read unchecked in the original
		LastSelectionCommand = kind.Command;
	}
	SelectionCommandFlag = false; // 0xB0FE58
}

int HealthLevel(ObjectClass * object)
{
	return static_cast<int>(object->GetHealthStatus()); // 0x5F5DD0
}

int VeterancyLevel(ObjectClass * object)
{
	// The objects are technos (the lists take only those); +0x150.
	return static_cast<TechnoClass *>(object)->Veterancy.GetRemainingLevel(); // 0x750030
}

} // namespace

// gamemd 0x733380 Game::HealthNav(bool) (?)
void HealthNav(bool shiftUp)
{
	NavigationKind const kind{3, LastHealthLevel, HealthLevel,
		{"MSG:Critical", "MSG:HeavilyDamaged", "MSG:Healthy"}, // 0x845638, 0x845624, 0x845618
		{0x644, 0x646, 0x648}, 0x62F};
	// FIX NavigateNoSelection: the executable reads CommandSelection
	// unchecked (through null when DeleteCommandSelection ran since); this
	// reads a null one as empty (VeterancyNav too).
	Navigate(kind, shiftUp);
}

// gamemd 0x7336C0 Game::VeterancyNav(bool) (?)
void VeterancyNav(bool shiftUp)
{
	NavigationKind const kind{4, LastVeterancyLevel, VeterancyLevel,
		{"MSG:Elite", "MSG:Veteran", "MSG:LittleExperience"}, // 0x84566C, 0x845660, 0x845648
		{0x68E, 0x690, 0x692}, 0x67A};
	Navigate(kind, shiftUp);
}

// gamemd 0x734250 Game::SetSidebarTabObject(BuildingClass *) (?)
void SetSidebarTabObject(BuildingClass * building)
{
	if (building->Type->BuildCat == 5) { // +0x520; +0xE08
		TechnoClass::SidebarTabObjects[1] = building; // 0xB0FE60
		return;
	}
	TechnoClass::SidebarTabObjects[0] = building; // 0xB0FE5C
}


// gamemd 0x731BE0 Game::EndAttackMove() (?)
void EndAttackMove()
{
	// The same instructions as ClearSelectionCommandFlag (0x731CF0).
	SelectionCommandFlag = false; // 0xB0FE58
}

// gamemd 0x731D10 Game::SelectionMessage(WideChar *) (?)
void SelectionMessage(WideChar * out)
{
	// A __fastcall with `out` in ECX; wcscpy (0x7CA489) has no bound, the
	// callers give 256 characters.
	WideChar const * message;
	if (ObjectClass::CurrentObjects.Count == 0) { // 0xA8ECC8
		message = StringTable::LoadString("MSG:NothingSelected", nullptr, UICommandsSource, 0x3F1); // 0x845584; 0x734E60
	} else if (TypeSelectWholeMap) { // 0xB0FE64
		message = StringTable::LoadString("MSG:SelAcrossMap", nullptr, UICommandsSource, 0x3F3); // 0x8455C8
	} else {
		message = StringTable::LoadString("MSG:SelAcrossScreen", nullptr, UICommandsSource, 0x3F5); // 0x8455B4
	}
	CopyBounded(out, 256, message);
}

// gamemd 0x731EB0 Game::MapTechnos(bool (*)(TechnoClass *, int), int) (?)
DynamicVectorClass<ObjectClass *> * MapTechnos(bool (*filter)(TechnoClass *, int), int parameter)
{
	auto * const list = new DynamicVectorClass<ObjectClass *>; // 0x7E17AC; the fields in line
	int const count = TechnoClass::Array.Count; // 0xA8EC88, read once
	for (int i = 0; i < count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i]; // 0xA8EC7C
		if (filter(techno, parameter)) { // ECX techno, EDX parameter; no techno test here
			ObjectClass * const object = techno;
			list->AddItem(object); // AddItem's body in line
		}
	}
	return list;
}

// gamemd 0x732210 Game::FindName(DynamicVectorClass<char const *> const &, char const *) (?)
int FindName(DynamicVectorClass<char const *> const & names, char const * name)
{
	// The count is read again every step; strcmp in line (case counts).
	for (int i = 0; i < names.Count; ++i) {
		if (std::strcmp(name, names.Items[i]) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x732FF0 Game::ForEachTypeSelectable(char const *, void (*)(TechnoClass *, int), int) (?)
void ForEachTypeSelectable(char const * id, void (*action)(TechnoClass *, int), int parameter)
{
	// The executable allocates the list (operator new, 0x18 bytes; a failed
	// allocation is not handled) and deletes it through its vtable at the
	// end; a local list here, as in UICommands_TypeSelect_7327D0.
	DynamicVectorClass<TechnoClass *> found;
	CollectTypeSelectable(found, id);
	int const count = found.Count; // read once
	for (int i = 0; i < count; ++i) {
		action(found.Items[i], parameter); // ECX techno, EDX parameter
	}
}

// gamemd 0x7331B0 Game::RebuildCommandSelection() (?)
void RebuildCommandSelection()
{
	if (CommandSelection != nullptr) { // 0xB0FE6C
		delete CommandSelection; // slot 0 with 1
		CommandSelection = nullptr;
	}
	DynamicVectorClass<ObjectClass *> * list = SelectedTechnos(); // 0x732050's body in line
	if (list->Count == 0) {
		// Quirk kept: the empty list is stored in CommandSelection while it
		// is deleted, then the global is cleared.
		CommandSelection = list;
		delete list;
		CommandSelection = nullptr;
		list = ScreenTechnos(IsPlayersLivingUnit, 0); // 0x731F70 with 0x7335F0, both in line
	}
	CommandSelection = list;
}

namespace {

// HealthLabel and VeterancyLabel: the same instructions on their three
// labels and string-table lines; any other level answers the empty wide
// string at 0x887734.
WideChar const * LevelLabel(int level, char const * const (&labels)[3], int const (&lines)[3])
{
	if (level < 0 || level > 2) {
		return u""; // 0x887734
	}
	return StringTable::LoadString(labels[level], nullptr, UICommandsSource, lines[level]); // 0x734E60
}

} // namespace

// gamemd 0x733640 Game::HealthLabel(int) (?)
WideChar const * HealthLabel(int level)
{
	static char const * const labels[3] = {"MSG:Critical", "MSG:HeavilyDamaged", "MSG:Healthy"}; // 0x845638, 0x845624, 0x845618
	static int const lines[3] = {0x644, 0x646, 0x648};
	return LevelLabel(level, labels, lines);
}

// gamemd 0x733930 Game::VeterancyLabel(int) (?)
WideChar const * VeterancyLabel(int level)
{
	static char const * const labels[3] = {"MSG:Elite", "MSG:Veteran", "MSG:LittleExperience"}; // 0x84566C, 0x845660, 0x845648
	static int const lines[3] = {0x68E, 0x690, 0x692};
	return LevelLabel(level, labels, lines);
}

int LastValueTotal = 0;      // 0xB0FE70
char LastValueName[100] = {}; // 0xB0FD70

// gamemd 0x733CD0 Game::DistinctTypeNames(DynamicVectorClass<ObjectClass *> const *) (?)
DynamicVectorClass<char const *> * DistinctTypeNames(DynamicVectorClass<ObjectClass *> const * objects)
{
	// operator new (0x18 bytes) and the constructor in line (vtable
	// 0x7EE0B4, CapacityIncrement 10); a failed allocation is not handled.
	auto * const names = new DynamicVectorClass<char const *>;
	int const count = objects->Count; // +0x10, read once
	for (int i = 0; i < count; ++i) {
		char const * const id = objects->Items[i]->GetType()->ID; // slot 34; +0x24
		bool listed = false;
		int const known = names->Count; // read once
		for (int j = 0; j < known; ++j) {
			if (std::strcmp(id, names->Items[j]) == 0) { // in line
				listed = true;
				break;
			}
		}
		if (!listed) {
			names->AddItem(id); // AddItem's body in line
		}
	}
	return names;
}

// gamemd 0x733E10 Game::NextValueType(DynamicVectorClass<ObjectClass *> const *, char const *, int, int *) (?)
char * NextValueType(DynamicVectorClass<ObjectClass *> const * objects, char const * last, int below, int * total)
{
	// The lists: operator new (0x18 bytes each; a failed allocation is not
	// handled), deleted through their vtables at the end.
	auto * const names = new DynamicVectorClass<char const *>(0, nullptr); // 0x734330
	int const count = objects->Count; // read once
	for (int i = 0; i < count; ++i) {
		char const * const id = objects->Items[i]->GetType()->ID; // slot 34; +0x24
		if (FindName(*names, id) == -1) { // 0x732210
			names->AddItem(id); // 0x734390
		}
	}
	auto * const totals = new DynamicVectorClass<int>; // 0x477BE0 with (0, null), vtable 0x7E4E78, CapacityIncrement 10
	int const kinds = names->Count; // read once
	for (int i = kinds; i > 0; --i) {
		totals->AddItem(0); // AddItem's body in line
	}
	int const objectCount = objects->Count; // read again
	for (int i = 0; i < objectCount; ++i) {
		ObjectClass * const object = objects->Items[i];
		char const * const id = object->GetType()->ID; // slot 34
		int index = -1;
		int const known = names->Count; // read once
		for (int j = 0; j < known; ++j) {
			if (std::strcmp(id, names->Items[j]) == 0) { // in line
				index = j;
				break;
			}
		}
		// The objects are technos (CommandSelection holds only those):
		// the owner (+0x21C) and the sum so far are read before the cost.
		HouseClass * const owner = static_cast<TechnoClass *>(object)->Owner;
		int const sum = totals->Items[index];
		totals->Items[index] = object->GetType()->GetActualCost(owner) + sum; // slot 34, type slot 33
	}
	int best = -1;
	*total = 0;
	bool found = false;
	if (last != nullptr) {
		for (int i = 0; i < kinds; ++i) {
			int const value = totals->Items[i];
			if (std::strcmp(last, names->Items[i]) != 0 && value < below && *total < value) {
				*total = value;
				best = i;
			}
		}
		found = *total != 0;
	}
	if (!found) {
		int most = 0;
		best = -1;
		for (int i = 0; i < kinds; ++i) {
			if (most < totals->Items[i]) {
				most = totals->Items[i];
				best = i;
			}
		}
		*total = most;
	}
	char const * const source = best != -1 ? names->Items[best] : last;
	char * const name = new char[100]; // operator new (0x7C8E17), not zeroed
	if (source != nullptr) {
		std::strcpy(name, source); // in line
	} else if constexpr (Fixes::Enabled) {
		// FIX ValueNavNoName: with no name and no total the executable
		// answers the heap's bytes (ValueNav copies them into
		// LastValueName unbounded); an empty name here.
		name[0] = 0;
	}
	delete names;  // slot 0 with 1
	delete totals; // slot 0 with 1
	return name;
}

// gamemd 0x7339B0 Game::ValueNav(bool) (?)
void ValueNav(bool shiftUp)
{
	if (SessionClass::Instance.MultiplayerObserver != 0) { // 0xA8B538
		return;
	}
	DynamicVectorClass<ObjectClass *> empty;
	char * name = nullptr;
	int total = 0;
	if (LastSelectionCommand == 5) { // 0xB0FE54
		// CommandSelection is read unchecked (through null when
		// DeleteCommandSelection ran since).
		DynamicVectorClass<ObjectClass *> const * list = CommandSelection;
		if constexpr (Fixes::Enabled) {
			// FIX ValueNavNoSelection: a null CommandSelection reads as
			// an empty list.
			if (list == nullptr) {
				list = &empty;
			}
		}
		name = NextValueType(list, LastValueName, LastValueTotal, &total); // 0x733E10; EDX 0xB0FD70, 0xB0FE70
		if (shiftUp) {
			TacticalClass::Instance->UnselectAll(); // 0x887324; 0x6DA740
		}
	} else {
		if (CommandSelection != nullptr) {
			delete CommandSelection; // slot 0 with 1
			CommandSelection = nullptr;
		}
		CommandSelection = SelectedTechnos(); // 0x732050
		if (CommandSelection->Count == 0) {
			delete CommandSelection;
			CommandSelection = nullptr;
			CommandSelection = ScreenTechnos(IsPlayersLivingUnit, 0); // 0x731F70 with 0x7335F0
		}
		TacticalClass::Instance->UnselectAll();
		name = NextValueType(CommandSelection, nullptr, 0x7FFFFFFF, &total);
	}
	DynamicVectorClass<ObjectClass *> * list = CommandSelection; // read again, unchecked
	if constexpr (Fixes::Enabled) {
		if (list == nullptr) {
			list = &empty; // FIX ValueNavNoSelection
		}
	}
	int const listed = list->Count; // read once
	for (int i = 0; i < listed; ++i) {
		ObjectClass * const object = list->Items[i];
		char const * const id = object->GetType()->ID; // slot 34 asked first
		if (name != nullptr && std::strcmp(id, name) == 0 && object->CanBeSelectedNow()
			&& !(Library::Points && Library::Beta4::Emp_Unpicked(object))) { // slot 79
			object->Select(); // slot 83
		}
	}
	auto * const selected = new DynamicVectorClass<TechnoClass *>(0, nullptr); // 0x7342D0
	int const count = ObjectClass::CurrentObjects.Count; // 0xA8ECC8, read once
	for (int i = 0; i < count; ++i) {
		ObjectClass * const object = ObjectClass::CurrentObjects.Items[i]; // 0xA8ECBC
		if (IsTechno(object)) { // +0x14 bit 0
			TechnoClass * const techno = static_cast<TechnoClass *>(object);
			selected->AddItem(techno); // 0x413A70
		}
	}
	WideChar const * label = nullptr;
	bool mixed = false;
	int const technos = selected->Count; // read once
	for (int i = 0; i < technos; ++i) {
		if (!IsSelectableNamed(selected->Items[i], name)) { // 0x733C60
			label = StringTable::LoadString("MSG:Mixed", nullptr, UICommandsSource, 0x6C3); // 0x84560C; 0x734E60
			mixed = label != nullptr;
			break;
		}
	}
	if (!mixed && ObjectClass::CurrentObjects.Count > 0) {
		// The first selected object's type, techno or not.
		label = ObjectClass::CurrentObjects.Items[0]->GetType()->UIName; // slot 34; +0x60
	}
	WideChar text[256]; // 0x200 bytes
	NavigationMessage(text, label); // 0x731D90
	int const scheme = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // 0xA83D4C; +0x16054
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, 0xF0, true); // 0xA8BC60; 0x5D3BA0
	LastValueTotal = total; // 0xB0FE70
	std::strcpy(LastValueName, name); // 0xB0FD70, in line and unbounded (name is never null here)
	delete[] name; // 0x7C8B3D
	LastSelectionCommand = 0;
	if (selected->Count != 0) {
		LastSelectionCommand = 5;
	}
	SelectionCommandFlag = false; // 0xB0FE58
	delete selected; // slot 0 with 1
}

// gamemd 0x7336A0 Game::NextHealthLevel(int) (?)
int NextHealthLevel(int last)
{
	return NextLevel(last); // the same instructions as NextVeterancyLevel
}

// gamemd 0x733990 Game::NextVeterancyLevel(int) (?)
int NextVeterancyLevel(int last)
{
	return NextLevel(last);
}

} // namespace Game

// The vector of names the type cycling builds (0x733E10 calls the
// constructor): DynamicVectorClass<char const *>'s own copy of the
// template body (vtables 0x7EE0D4, then 0x7EE0B4).
// gamemd 0x734330 DynamicVectorClass<char const *>::DynamicVectorClass(int, char const * *)
template DynamicVectorClass<char const *>::DynamicVectorClass(int, char const * *);
