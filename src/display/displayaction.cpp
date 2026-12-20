// DisplayClass's mouse actions on the battlefield (wave 15b, lower range):
// the cursor an action shows (ConvertAction), the mouse palette's
// planning-path colours, and what a click does (LeftMouseButtonUp, the
// selection's orders, the band's selection).

#include "display/displayclass.h"

#include "abstract/abstractclass.h"
#include "audio/voxclass.h"
#include "beacon/beaconmanagerclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "house/houseclass.h"
#include "library/alpha2.h"
#include "library/alpha7.h"
#include "library/beta4.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/waypointpathclass.h"
#include "object/objectclass.h"
#include "planning/planningtokenclass.h"
#include "session/sessionclass.h"
#include "super/superweapontypeclass.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

namespace {

// The mouse palette's 16-bit colours (its PaletteData).
unsigned short * MouseColors()
{
	return static_cast<unsigned short *>(WWMouseClass::MousePalette->PaletteData); // 0x87F6C8; +0x174
}

// The first of a planning path's eight colours: path % 12 times 8, 0 for
// -1.
int PathColorBase(int pathIndex)
{
	return pathIndex == -1 ? 0 : pathIndex % 12 * 8;
}

// Colours 1 to 8 of the mouse palette from WAYPOINT.PAL, from `base` on
// (the loop ColorMouseForPath and ConvertAction share).
void ColorMouseFrom(int base)
{
	unsigned short * const colors = MouseColors();
	for (int i = 0; i < 8; ++i) {
		// The index is (i + base) % 256 with the sign of the dividend. A
		// path below -1 (none in the game: the paths are -1 to 11) would
		// read before the table in the executable, into the palette at
		// 0x884E80; here it wraps into the table.
		int index = (i + base) % 256;
		if (index < 0) {
			index += 256;
		}
		ColorStruct const & color = FileSystem::WAYPOINT_PAL[index]; // 0x885180
		colors[i + 1] = static_cast<unsigned short>(Drawing::RGB_To_Int(color.R, color.G, color.B));
	}
}

} // namespace

// gamemd 0x4AEA20 DisplayClass::ColorMouseForPath(int) (?)
void DisplayClass::ColorMouseForPath(int pathIndex)
{
	ColorMouseFrom(PathColorBase(pathIndex));
}

// gamemd 0x4AAE90 DisplayClass::ConvertAction(CellStruct const &, bool, ObjectClass *, Action, bool)
bool DisplayClass::ConvertAction(CellStruct const & cell, bool shrouded, ObjectClass * object, int action, bool miniMap)
{
	AbstractClass * under = nullptr; // what the mouse is over: the object, else the cell
	unknown_bool_11D0 = false; // +0x11D0
	if (object != nullptr) {
		under = object;
		TechnoClass * const techno = AbstractClass::AsTechno(object); // 0x40DD70
		if (techno != nullptr
			&& (techno->WhatAmI() != AbstractType::Building // slot 11
				|| !static_cast<BuildingClass *>(techno)->Type->InvisibleInGame) // +0x520, +0x1701
			&& !Unsorted::ArmageddonMode) { // 0xA8ED6B
			techno->IsMouseHovering = true; // +0x431
		}
	} else if (cell.X != InitialValues::g_8a03f8 || cell.Y != InitialValues::g_8a03fa) { // 0x8A03F8
		under = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	}

	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	// In planning mode the waypoint being moved follows the mouse onto a
	// usable cell that has no waypoint, at the ground's height (a bridge
	// head's one bridge higher).
	if (PlanningMode && unknown_11BC != nullptr // +0x11B3; +0x11BC
		&& player->GetPlanningWaypointAt(&cell) == nullptr // 0x5023B0
		&& MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
		WaypointClass * const moved = unknown_11BC;
		moved->X = cell.X * 256 + 128;
		moved->Y = cell.Y * 256 + 128;
		moved->Unknown_08 = 0;
		int const bridge = (MapClass::Instance.GetCellAt(cell)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140
			? InitialValues::g_8a0730 : 0; // 0x8A0730
		CoordStruct const where{moved->X, moved->Y, moved->Unknown_08};
		moved->Unknown_08 = bridge + MapClass::Instance.GetZPos(where); // 0x578080
	}

	// Over a planning waypoint the moves and attacks become the planning
	// actions.
	int mapped = action;
	if (player->GetPlanningWaypointAt(&cell) != nullptr) {
		switch (action) {
		case 1:
		case 2:
			mapped = 0x2D;
			break;
		case 5:
		case 6:
			mapped = 0x31;
			break;
		case 3:
		case 9:
		case 0xB:
			mapped = 0x32;
			break;
		default:
			break;
		}
	}

	// The mouse palette's colour 1, saved once (all three components zero
	// mean not yet).
	if (SavedMouseColor.R == 0 && SavedMouseColor.G == 0 && SavedMouseColor.B == 0) { // +0x11CC..+0x11CE
		unsigned const pixel = MouseColors()[1];
		SavedMouseColor.R = static_cast<unsigned char>( // 0x8A0DD0, 0x8A0DD4
			static_cast<unsigned char>(pixel >> (Drawing::RedShiftLeft & 0x1F)) << (Drawing::RedShiftRight & 0x1F));
		SavedMouseColor.G = static_cast<unsigned char>( // 0x8A0DE0, 0x8A0DE4
			static_cast<unsigned char>(pixel >> (Drawing::GreenShiftLeft & 0x1F)) << (Drawing::GreenShiftRight & 0x1F));
		SavedMouseColor.B = static_cast<unsigned char>( // 0x8A0DD8, 0x8A0DDC
			static_cast<unsigned char>(pixel >> (Drawing::BlueShiftLeft & 0x1F)) << (Drawing::BlueShiftRight & 0x1F));
	}

	switch (mapped) {
	case 0x2A:
	case 0x2B:
	case 0x2F:
		// The selected path's colours.
		ColorMouseFrom(PathColorBase(player->SelectedPathIndex)); // +0x20C
		break;
	case 0x2C:
	case 0x2D:
	case 0x2E:
	case 0x31:
	case 0x32:
	case 0x33: {
		// The waypoint's path's colours; outside planning mode it becomes
		// the selected path. (The waypoint's index lands in the stack
		// word of `action`, read no more.)
		int pathIndex = -1;
		unsigned char waypointIndex = 0;
		player->GetPlanningWaypointProperties(player->GetPlanningWaypointAt(&cell), pathIndex, waypointIndex); // 0x502460
		if (!PlanningMode) {
			player->SelectedPathIndex = pathIndex;
		}
		ColorMouseFrom(PathColorBase(pathIndex));
		break;
	}
	default:
		// Quirk kept: colour 1 is given the saved colour back, and the
		// loop overwrites it at once with WAYPOINT.PAL's first colour.
		MouseColors()[1] = static_cast<unsigned short>(
			Drawing::RGB_To_Int(SavedMouseColor.R, SavedMouseColor.G, SavedMouseColor.B));
		ColorMouseFrom(0);
		if (!PlanningMode) {
			player->SelectedPathIndex = -1;
		}
		break;
	}

	int const result = Game::AttackMoveAction(mapped, &cell, object); // 0x70F0B0
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 [MousePointers] (1.05): a custom action's cursor,
		// shrouded or not (as the superweapons' own).
		int const custom = Library::Alpha2::Custom_Cursor(result);
		if (custom != -1) {
			return SetCursor(custom, miniMap);
		}
		// Alpha7 weapon Cursor= (CE): an attack's cursor, the selected
		// techno's primary weapon's.
		int const weapon = Library::Alpha7::Weapon_Cursor(result);
		if (weapon != -1) {
			return SetCursor(weapon, miniMap);
		}
		// Gamma2 Multi Engineer (Ares 0.2): an engineer that would damage
		// the building rather than capture it.
		if (result == 9 && Library::Gamma2::Engineer_Damage_Cursor(object)) {
			return SetCursor(Library::Gamma2::EngineerDamageCursorId, miniMap);
		}
		// Gamma6 TogglePowerCursor=, TogglePowerNoCursor= (Ares 0.8).
		int const toggle = Library::Gamma6::Toggle_Cursor(result);
		if (toggle != -1) {
			return SetCursor(toggle, miniMap);
		}
		// Gamma9 named cursors (Ares 0.D): the types', weapons' and Ares'
		// own.
		int const named = Library::Gamma9::Action_Cursor(result, object, under, shrouded);
		if (named != -1) {
			return SetCursor(named, miniMap);
		}
	}
	if (shrouded) {
		switch (result) {
		case 0x1F:
		case 0x24:
			return SetCursor(0x1A, miniMap); // slot 18
		case 0x1A:
			return SetCursor(Game::GuardAreaCursor(), miniMap); // 0x731CC0
		case 0xA:
		case 0xF:
		case 0x20:
			return SetCursor(0x23, miniMap);
		case 0x32:
			// Two cursors in a row; the second one's answer.
			SetCursor(0x3C, miniMap);
			return SetCursor(0x4E, miniMap);
		case 0x3C:
			return SetCursor(0x4E, miniMap);
		case 2: {
			// Moving into the shroud: allowed when the first selected
			// object is a techno whose type has MoveToShroud.
			ObjectClass * const first = ObjectClass::CurrentObjects.Count != 0 // 0xA8ECC8
				? ObjectClass::CurrentObjects.Items[0] : nullptr; // 0xA8ECBC
			if (first != nullptr && (first->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
				&& first->GetTechnoType()->MoveToShroud) { // slot 33; +0xC8D
				return SetCursor(0x12, miniMap);
			}
			return SetCursor(0x13, miniMap);
		}
		case 1:
		case 5:
			return SetCursor(0x12, miniMap);
		case 0x11:
		case 0x1B:
		case 0x21:
		case 0x22:
		case 0x2A:
		case 0x2B:
		case 0x2C:
		case 0x2D:
		case 0x2E:
		case 0x2F:
		case 0x31:
		case 0x33:
			return SetCursor(0x3C, miniMap);
		case 0x1E:
			return SetCursor(0x1C, miniMap);
		case 0x39:
			return SetCursor(0x3B, miniMap);
		case 0x3D:
			return SetCursor(0x11, miniMap);
		case 0xC:
		case 0xD:
		case 0xE:
			return SetCursor(0x20, miniMap);
		case 0x14:
			return SetCursor(0x35, miniMap);
		case 0x25:
			return SetCursor(0x39, miniMap);
		case 0x45:
			return SetCursor(0x4F, miniMap);
		case 0x46:
			return SetCursor(0x50, miniMap);
		case 0x26:
			return SetCursor(0x32, miniMap);
		case 0x27:
		case 0x28:
			return SetCursor(0x3A, miniMap);
		case 0x29:
		case 0x41:
			return SetCursor(0x2F, miniMap);
		case 0x42:
			return SetCursor(0x53, miniMap);
		case 0x43:
			return SetCursor(0x55, miniMap);
		case 0x44:
			return SetCursor(0x51, miniMap);
		case 0x48:
			return SetCursor(0x54, miniMap);
		case 0x3E:
		case 0x3F:
			return SetCursor(Game::AttackMoveCursor(), miniMap); // 0x731CB0
		default:
			return SetCursor(0, miniMap);
		}
	}
	switch (result) {
	case 0x1F:
		return SetCursor(0x1A, miniMap);
	case 0xF:
	case 0x20:
		return SetCursor(0x23, miniMap);
	case 1:
		return SetCursor(0x12, miniMap);
	case 0x11:
	case 0x1B:
	case 0x21:
	case 0x22:
	case 0x2A:
	case 0x2B:
	case 0x2C:
	case 0x2D:
	case 0x2E:
	case 0x2F:
	case 0x31:
	case 0x32:
	case 0x33:
		return SetCursor(0x3C, miniMap);
	case 0x1E:
		return SetCursor(0x1C, miniMap);
	case 0x39:
		return SetCursor(0x3B, miniMap);
	case 0x1D:
		return SetCursor(0x21, miniMap);
	case 7:
	case 8:
	case 0x3D:
		return SetCursor(0x11, miniMap);
	case 0x1A:
		return SetCursor(Game::GuardAreaCursor(), miniMap);
	case 5: {
		// An attack: its own cursor when the one selected object, a
		// techno, is close enough to what the mouse is over.
		ObjectClass * const first = ObjectClass::CurrentObjects.Count == 1 // 0xA8ECC8
			? ObjectClass::CurrentObjects.Items[0] : nullptr;
		if (under != nullptr && first != nullptr
			&& (first->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
			&& static_cast<TechnoClass *>(first)->IsCloseEnoughToAttack(under)) { // slot 235
			return SetCursor(0x14, miniMap);
		}
		return SetCursor(0x15, miniMap);
	}
	case 6:
		return SetCursor(0x15, miniMap);
	case 3:
	case 9:
	case 0xB:
	case 0x23:
		return SetCursor(0x19, miniMap);
	case 0xE:
		return SetCursor(0x20, miniMap);
	case 4:
	case 0x34:
		return SetCursor(0x1B, miniMap);
	case 0x35:
		return SetCursor(0x26, miniMap);
	case 2:
	case 0x36:
		return SetCursor(0x13, miniMap);
	case 0x10:
	case 0x37:
	case 0x38:
	case 0x40:
		return SetCursor(0x34, miniMap);
	case 0x47:
		return SetCursor(0x52, miniMap);
	case 0xA:
		return SetCursor(0x22, miniMap);
	case 0xD:
		return SetCursor(0x1F, miniMap);
	case 0xC:
		return SetCursor(0x1E, miniMap);
	case 0x14:
		return SetCursor(0x35, miniMap);
	case 0x25:
		return SetCursor(0x39, miniMap);
	case 0x45:
		return SetCursor(0x4F, miniMap);
	case 0x46:
		return SetCursor(0x50, miniMap);
	case 0x26:
		return SetCursor(0x32, miniMap);
	case 0x27:
	case 0x28:
		return SetCursor(0x3A, miniMap);
	case 0x29:
	case 0x41:
		return SetCursor(0x2F, miniMap);
	case 0x42:
		return SetCursor(0x53, miniMap);
	case 0x43:
		return SetCursor(0x55, miniMap);
	case 0x44:
		return SetCursor(0x51, miniMap);
	case 0x48:
		return SetCursor(0x54, miniMap);
	case 0x3C:
		return SetCursor(0x4E, miniMap);
	case 0x3E:
	case 0x3F:
		return SetCursor(Game::AttackMoveCursor(), miniMap);
	case 0x1C:
		// No cursor is set. The executable returns the jump table's index
		// (the action less one, 0x1B) in EAX: true.
		return true;
	default:
		return SetCursor(0, miniMap);
	}
}

namespace {

// Queues `event` on EventClass::OutList when there is room (QueueClass::Add,
// in line in the executable).
void Queue(EventClass const & event)
{
	EventClass::OutList.Add(event); // 0xA802C8
}

// An event of the player's house about `object` (its TargetClass).
EventClass TargetEvent(EventType type, ObjectClass * object)
{
	TargetClass const target(object); // 0x6E6AB0
	return EventClass(HouseClass::CurrentPlayer->ArrayIndex, type, target.m_ID, target.m_RTTI); // 0x4C65E0; +0x30
}

// Selects `object` the way a click does: by its type while selecting by
// type, else itself (slot 83).
void SelectClicked(ObjectClass * object)
{
	if (Game::IsTypeSelecting()) { // 0x732D00
		Game::UICommands_TypeSelect_7327D0(object->GetType()->ID); // 0x7327D0; slot 34, +0x24
	} else {
		object->Select(); // slot 83
	}
}

} // namespace

// gamemd 0x4AC2B0 DisplayClass::SelectBandObject(ObjectClass *) (?)
void DisplayClass::SelectBandObject(ObjectClass * object)
{
	HouseClass * const owner = object->GetOwningHouse(); // slot 15
	if (owner != nullptr && owner->IsControlledByCurrentPlayer() // 0x50B6F0
		&& object->CanBeSelected() && object->CanBeSelectedNow() // slots 78, 79
		// LIBRARY Beta6 (NPSE 2.0): not an EMPed object.
		&& !(Library::Points && Library::Beta4::Emp_Unpicked(object))
		&& !object->InLimbo // +0x81
		&& object->Select()) { // slot 83
		TechnoClass::MoveFeedback = false; // 0x822CF2
	}
}

// gamemd 0x4AE750 DisplayClass::OrderSelection(ObjectClass *, CellStruct, Action) (?)
void DisplayClass::OrderSelection(ObjectClass * object, CellStruct cell, int action)
{
	if (Unsorted::ArmageddonMode) { // 0xA8ED6B
		return;
	}
	CellStruct clamped;
	cell = *MapClass::Instance.ClampToUsableArea(&clamped, &cell); // 0x586E50
	int pathIndex = -1;
	// Only the low byte is written; slot 105 reads only that byte.
	unsigned char waypointIndex = 0;
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
	WaypointClass * const waypoint = player->GetPlanningWaypointAt(&cell); // 0x5023B0
	if (waypoint != nullptr) {
		player->GetPlanningWaypointProperties(waypoint, pathIndex, waypointIndex); // 0x502460
	}
	DynamicVectorClass<ObjectClass *> & selected = ObjectClass::CurrentObjects; // 0xA8ECBC, count 0xA8ECC8
	for (int i = 0; i < selected.Count; ++i) {
		// Unchecked in the executable: the list holds no null entry.
		selected.Items[i]->AssignPlanningPath(pathIndex, static_cast<signed char>(waypointIndex)); // slot 105
		ObjectClass * const entry = selected.Items[i];
		if (entry != nullptr && (entry->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
			static_cast<FootClass *>(entry)->unknown_bool_430 = false; // +0x430
		}
	}
	if (object != nullptr) {
		for (int i = 0; i < selected.Count; ++i) {
			ObjectClass * const doer = selected.Items[i];
			// LIBRARY Gamma7 manual control (Ares 0.A, 0.B), as the cursor.
			doer->ObjectClickedAction(Library::Points ? Library::Gamma7::Manual_Object_Action(doer, object)
				: doer->MouseOverObject(object, false), object, false); // slots 29, 81
			TechnoClass::MoveFeedback = false; // 0x822CF2
		}
	} else if (action == 1 || action == 0x33) {
		for (int i = 0; i < selected.Count; ++i) {
			ObjectClass * const doer = selected.Items[i];
			doer->CellClickedAction(Library::Points ? Library::Gamma7::Manual_Cell_Action(doer, &cell, false)
				: doer->MouseOverCell(&cell, false, false), &cell, &cell, false); // slots 28, 80; LIBRARY Gamma7
			TechnoClass::MoveFeedback = false;
		}
	} else if (action == 2) {
		// The count is read once here (the other loops read it each time).
		int const count = selected.Count;
		for (int i = 0; i < count; ++i) {
			ObjectClass * const doer = selected.Items[i];
			doer->CellClickedAction(Library::Points ? Library::Gamma7::Manual_Cell_Action(doer, &cell, false)
				: doer->MouseOverCell(&cell, false, false), &cell, &cell, false); // LIBRARY Gamma7
			TechnoClass::MoveFeedback = false;
		}
	} else {
		for (int i = 0; i < selected.Count; ++i) {
			CellStruct none(-1, -1); // made again for every object
			ObjectClass * const doer = selected.Items[i];
			doer->CellClickedAction(Library::Points ? Library::Gamma7::Manual_Cell_Action(doer, &cell, false)
				: doer->MouseOverCell(&cell, false, false), &cell, &none, false); // LIBRARY Gamma7
			TechnoClass::MoveFeedback = false;
		}
	}
	TechnoClass::MoveFeedback = true;
}

// gamemd 0x4AB9B0 DisplayClass::LeftMouseButtonUp(CoordStruct const &, CellStruct const &, ObjectClass *, Action, unsigned)
void DisplayClass::LeftMouseButtonUp(CoordStruct const & coords, CellStruct const & cell, ObjectClass * object, int action,
	bool miniMap)
{
	(void)coords;
	// An object the player cannot see counts as none.
	if (object != nullptr && Game::ScenarioStarted && Game::IsActive && !Unsorted::ArmageddonMode // 0xA8ED5C, 0xA8E9A0, 0xA8ED6B
		&& object->VisualCharacter(0, nullptr) == 5) { // slot 26
		object = nullptr;
	}
	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C

	if (CurrentBuilding != nullptr) { // +0x11A4
		// Placing a building.
		CellStruct const at(static_cast<short>(cell.X + CurrentFoundation_TopLeftOffset.X), // +0x1178
			static_cast<short>(cell.Y + CurrentFoundation_TopLeftOffset.Y));
		if (CurrentBuildingType->WhatAmI() == AbstractType::BuildingType) { // +0x11A8; slot 11
			CellStruct center = at;
			PlacementNearBase = PassesProximityCheck(CurrentBuildingType, CurrentBuildingOwnerArrayIndex, // 0x4A8EB0; +0x1180
				CurrentFoundation_Data, &center); // +0x11AC, +0x117C
		}
		if (CurrentBuildingType->WhatAmI() == AbstractType::BuildingType && object != nullptr
			&& object->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(object)->CanTakeUpgrade( // 0x452670
				static_cast<BuildingTypeClass const *>(CurrentBuildingType), player)) {
			PlacementNearBase = true;
		}
		if (!PlacementNearBase || !PlacementUnshrouded) { // +0x1180, +0x1181
			VoxClass::Play("EVA_CannotDeployHere", -1, -1); // 0x752700; 0x82012C
			Game::ClearSelectionCommandFlag(); // 0x731CF0
			return;
		}
		TechnoTypeClass const * const techno = dynamic_cast<TechnoTypeClass const *>(CurrentBuildingType); // 0x7CAAE4
		bool const naval = techno != nullptr && techno->Naval; // +0xCCE
		CellStruct const place = at;
		Queue(EventClass(player->ArrayIndex, EventType::Place, CurrentBuilding->WhatAmI(), // 0x4C6AE0; +0x30
			CurrentBuildingType->GetArrayIndex(), naval ? 1 : 0, place)); // slot 16
		TechnoClass * const building = CurrentBuilding != nullptr && CurrentBuilding->WhatAmI() == AbstractType::Building
			? static_cast<TechnoClass *>(CurrentBuilding) : nullptr;
		TechnoClass::ClearSidebarTabObject(building); // 0x734270
		if (Unsorted::ArmageddonMode) {
			Game::ClearSelectionCommandFlag();
			return;
		}
		CurrentBuildingTypeCopy = CurrentBuildingType; // +0x1194
		CurrentBuildingCopy = CurrentBuilding; // +0x1190
		CurrentFoundationCopy_CenterCell = cell; // +0x1182
		CurrentFoundationCopy_TopLeftOffset = CurrentFoundation_TopLeftOffset; // +0x1186
		CurrentFoundationCopy_Data = CurrentFoundation_Data; // +0x118C
		CurrentBuildingOwnerArrayIndexCopy = CurrentBuildingOwnerArrayIndex; // +0x1198
		// The rest goes through the global map object (0x87F7E8), this
		// one in the game.
		if (CurrentBuildingType != nullptr) {
			Instance.SetActiveFoundationCopy(CurrentBuildingType->GetFoundationData(true)); // slot 36; 0x4A8D50
		}
		Instance.SetActiveFoundation(nullptr); // 0x4A8BF0
		Instance.CurrentBuilding = nullptr; // 0x88098C
		Instance.CurrentBuildingType = nullptr; // 0x880990
		Instance.CurrentBuildingOwnerArrayIndex = -1; // 0x880994
		Game::ClearSelectionCommandFlag();
		return;
	}

	if (DraggingRectangle) { // +0x11CF
		// The selection band ends.
		bool goOn = false;
		TacticalClass::Instance->Redrawing = true; // 0x887324; +0xD7D
		if (!InputManagerClass::IsKeyPressed(0x10)) { // 0x54F5C0 on 0x87F770
			if (TacticalClass::Instance->IsAnySelectableInBand()) { // 0x6DA080
				MapClass::UnselectAll(); // 0x48DC90
			} else {
				goOn = true;
			}
		}
		TacticalClass::Instance->SelectBand(&DisplayClass::SelectBandObject); // 0x6D9FF0, 0x4AC2B0
		TechnoClass::StartTimer_B0EA80(); // 0x70D150
		DraggingRectangle = false;
		SetCursor(0, miniMap); // slot 18
		unknown_bool_11D0 = false; // +0x11D0
		BandJustEnded = true; // 0xA8ED9D
		if (!goOn) {
			Game::ClearSelectionCommandFlag();
			return;
		}
	}

	bool order = false; // straight to OrderSelection
	bool select = false; // select `object` first
	if (action == 8) {
		if (object != nullptr && ObjectClass::CurrentObjects.Count != 0 // 0xA8ECC8
			&& ObjectClass::CurrentObjects.Items[0]->GetOwningHouse()->IsControlledByCurrentPlayer()) { // slot 15; 0x50B6F0
			// The object's selection is toggled.
			if (object->IsSelected) { // +0x83
				if (Game::IsTypeSelecting()) {
					Game::UICommands_TypeDeselect(object->GetType()->ID); // 0x732600
				} else {
					object->Deselect(); // slot 84
				}
			} else {
				SelectClicked(object);
			}
			order = true;
		} else {
			action = 7;
			if (object == nullptr) {
				unknown_bool_11D0 = false;
				Game::ClearSelectionCommandFlag();
				return;
			}
			select = true;
		}
	} else if (action == 7) {
		if (object == nullptr) {
			unknown_bool_11D0 = false;
			Game::ClearSelectionCommandFlag();
			return;
		}
		select = true;
	} else if (action == 0) {
		if (object == nullptr || !object->CanBeSelected() || object->IsSelected) { // slot 78
			unknown_bool_11D0 = false;
			Game::ClearSelectionCommandFlag();
			return;
		}
		select = true;
	}

	if (select) {
		// Not another house's fully faded building the player's sensors
		// do not see.
		if (object->WhatAmI() != AbstractType::Building
			|| static_cast<BuildingClass *>(object)->Owner->IsControlledByCurrentPlayer() // +0x21C
			|| static_cast<BuildingClass *>(object)->Translucency != 0xF // +0x6ED
			|| static_cast<BuildingClass *>(object)->IsSensorVisibleToPlayer()) { // slot 202
			MapClass::UnselectAll();
			SelectClicked(object);
			SetCursor(0, miniMap);
			TechnoClass::StartTimer_B0EA80();
		}
	}

	if (!order) {
		if (action == 0x3D) {
			// A beacon at the cell's centre, at the cell's height.
			int const z = MapClass::Instance.GetCellAt(cell)->Level * InitialValues::g_8a0740; // 0x5657A0; +0x11B; 0x8A0740
			BeaconManagerClass::Instance.SelectBeaconAt(cell.X * 256 + 128, cell.Y * 256 + 128, z); // 0x89C3B0, 0x430F70
			unknown_bool_11D0 = false;
			Game::ClearSelectionCommandFlag();
			return;
		}
		if (action == 0 || action == 7) {
			unknown_bool_11D0 = false;
			Game::ClearSelectionCommandFlag();
			return;
		}
		switch (action) {
		case 8:
		case 0xA:
		case 0xC:
		case 0xD:
		case 0xE:
		case 0xF:
		case 0x21:
		case 0x22:
		case 0x14:
		case 0x25:
		case 0x45:
		case 0x46:
		case 0x26:
		case 0x27:
		case 0x28:
		case 0x29:
		case 0x41:
		case 0x42:
		case 0x43:
		case 0x44:
		case 0x48:
		case 0x3A:
		case 0x3C:
			break;
		default: {
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 [MousePointers] (1.05): a custom action
				// skips the planning checks, as the superweapons' own.
				if (Library::Alpha2::Custom_Cursor(action) != -1) {
					break;
				}
			}
			// Both planning checks are asked, the first one first.
			bool const first = Planning::IsSelectionHomogeneous(); // 0x639040
			bool const second = Planning::IsWithinPlannerMaximum(); // 0x639130
			if (!first || !second) {
				unknown_bool_11D0 = false;
				Game::ClearSelectionCommandFlag();
				return;
			}
			break;
		}
		}
	}

	OrderSelection(object, cell, action); // 0x4AE750
	TechnoClass::StartTimer_B0EA80();
	if (action == 0x21) {
		// The power of a building toggled.
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): nothing on an empty cell.
			if (!Library::Gamma1::Toggles_Nothing(object) && object->WhatAmI() == AbstractType::Building) {
				Queue(TargetEvent(static_cast<BuildingClass *>(object)->HasPower ? EventType::PowerOff : EventType::PowerOn,
					object));
			}
		} else {
			if (object->WhatAmI() == AbstractType::Building) {
				Queue(TargetEvent(static_cast<BuildingClass *>(object)->HasPower ? EventType::PowerOff : EventType::PowerOn, // +0x660
					object));
			}
		}
	} else if (action == 0x3C) {
		if (SessionClass::Instance.MultiplayerObserver == 0) { // 0xA8B538
			int const z = MapClass::Instance.GetCellAt(cell)->Level * InitialValues::g_8a0740;
			BeaconManagerClass::Instance.PlaceBeacon(player->ArrayIndex, // 0x430BA0
				CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, z}, -1);
		}
		Instance.SetPlaceBeaconMode(0); // 0x4AC960
		SetCursor(0, miniMap);
	} else if (action == 0xA) {
		if (object->WhatAmI() == AbstractType::Building) {
			Queue(TargetEvent(EventType::Repair, object));
		}
	} else if (action == 0xD) {
		// A unit or an aircraft sold.
		if (object != nullptr) {
			int const kind = static_cast<int>(object->WhatAmI());
			if (kind > 0 && kind <= 2) {
				Queue(TargetEvent(EventType::Sell, object));
			}
		}
	} else if (action == 0xC) {
		if (object != nullptr) {
			Queue(TargetEvent(EventType::Sell, object));
		} else {
			Queue(EventClass(player->ArrayIndex, EventType::SellCell, cell)); // 0x4C6650
		}
	}
	// A superweapon fired by this action.
	SuperWeaponTypeClass * const super = SuperWeaponTypeClass::FindFirstOfAction(action); // 0x6CEEB0
	if (super != nullptr) {
		Queue(EventClass(player->ArrayIndex, EventType::SpecialPlace, super->ArrayIndex, cell)); // 0x4C6B60; +0x98
	}
	unknown_bool_11D0 = false;
	Game::ClearSelectionCommandFlag();
}

#include "game/gameoptionsclass.h"
#include "overlaytype/overlaytypeclass.h"

// gamemd 0x692610 DisplayClass::DecideAction(const CellStruct&, ObjectClass*, DWORD)
int DisplayClass::DecideAction(CellStruct const & cell, ObjectClass * object, unsigned flags)
{
	DisplayClass const & display = Instance; // the fields by their addresses (0x87F7E8 + offset)
	int action = 0;
	if (ObjectClass::CurrentObjects.Count != 0) { // 0xA8ECC8
		// Not checked for null: with a selection SelectedObjectFor answers
		// one of it (0x5353D0, a __fastcall).
		// LIBRARY Gamma7 manual control (Ares 0.A, 0.B): the actions the
		// player may not take filtered.
		if (object != nullptr) {
			return Library::Points ? Library::Gamma7::Manual_Object_Action(ObjectClass::SelectedObjectFor(nullptr, object), object)
				: ObjectClass::SelectedObjectFor(nullptr, object)->MouseOverObject(object, false); // slot 29
		}
		return Library::Points
			? Library::Gamma7::Manual_Cell_Action(ObjectClass::SelectedObjectFor(&cell, nullptr), &cell, (flags & 0xFF) != 0)
			: ObjectClass::SelectedObjectFor(&cell, nullptr)->MouseOverCell(&cell, (flags & 0xFF) != 0, false); // slot 28
	}

	HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C, read at each use
	bool seen = true;
	TechnoClass * const techno = AbstractClass::AsTechno(object); // 0x40DD20
	if (techno != nullptr && !techno->IsOwnedByCurrentPlayer) { // +0x41A
		bool hidden = false;
		if (techno->CloakState == 2) { // +0x220
			CoordStruct where;
			techno->GetCoords(&where); // slot 18
			hidden = !MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->IsSensedByHouse(player->ArrayIndex); // 0x565730, 0x4870D0; +0x30
		}
		if (!hidden && techno->GetTechnoType()->Invisible) { // slot 33; +0xC9A
			hidden = true;
		}
		seen = !hidden;
	}

	bool tellApart = true;
	if (object != nullptr && object->WhatAmI() == AbstractType::Building) { // slot 11
		BuildingClass const * const building = static_cast<BuildingClass const *>(object);
		if (!building->IsOwnedByCurrentPlayer && building->Translucency == 0x0F) { // +0x41A, +0x6ED
			// The techno above is this building.
			CoordStruct where;
			techno->GetCoords(&where);
			tellApart = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->IsSensedByHouse(player->ArrayIndex);
		}
	}
	if (tellApart && seen) {
		if (object != nullptr && object->CanBeSelected() // slot 78
			&& (object->WhatAmI() != AbstractType::Building || !static_cast<BuildingClass const *>(object)->IsFogged) // +0x6E7
			&& (techno == nullptr || !techno->Spawned)) { // +0x3D4
			action = 7;
		}
		CellClass const * const there = MapClass::Instance.GetCellAt(cell); // 0x5657A0
		if (BeaconManagerClass::Instance.BeaconAt(cell.X * 256 + 128, cell.Y * 256 + 128, there->Level * InitialValues::g_b056c0) != nullptr) { // 0x89C3B0, 0x431090; +0x11B, 0xB056C0
			action = 0x3D;
		}
	}

	if (display.RepairMode) { // 0x880998, +0x11B0
		action = 0xF;
		if (object != nullptr && object->GetOwningHouse() != nullptr && object->GetOwningHouse()->IsControlledByCurrentPlayer() // slot 15 twice; 0x50B6F0
			&& object->CanBeRepaired()) { // slot 37
			action = 10;
		}
	}

	if (display.PowerToggleMode) { // 0x88099A, +0x11B2
		action = 0x22;
		if (object != nullptr && object->GetOwningHouse() != nullptr && object->GetOwningHouse()->IsControlledByCurrentPlayer()
			&& object->WhatAmI() == AbstractType::Building && object->CanBeSelected() && !object->IsStrange()) { // slots 11, 78, 32
			BuildingTypeClass const * const type = static_cast<BuildingClass const *>(object)->Type; // +0x520
			if (type->TogglePower && (type->Drain > 0 || type->Powered)) { // +0x154A, +0xEE4, +0x1573
				action = 0x21;
			}
		}
	}

	WaypointClass * const waypoint = HouseClass::CurrentPlayer->GetPlanningWaypointAt(&cell); // 0x5023B0
	if (display.PlanningMode) { // 0x88099B, +0x11B3
		bool const force = InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceSelect1) // 0x54F5C0; 0xA8EC08
			|| InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceSelect2);          // 0xA8EC0C
		int pathIndex = -1;                // the first argument's slot
		unsigned char waypointIndex = 0;   // the second argument's slot, not set when there is no waypoint
		if (waypoint != nullptr) {
			HouseClass::CurrentPlayer->GetPlanningWaypointProperties(waypoint, pathIndex, waypointIndex); // 0x502460
		}
		if (display.unknown_11BC != nullptr) { // 0x8809A4, +0x11BC
			action = 0x30;
		} else if (force && waypoint != nullptr && pathIndex == HouseClass::CurrentPlayer->SelectedPathIndex // +0x20C
			&& HouseClass::CurrentPlayer->SelectedPathHasRoom() // 0x5090F0
			&& HouseClass::CurrentPlayer->PlanningPaths[pathIndex]->GetWaypointAfter(waypoint) != nullptr) { // +0x210; 0x763BA0
			action = 0x2F;
		} else if (waypoint != nullptr) {
			action = 0x2E;
		} else if (HouseClass::CurrentPlayer->SelectedPathIndex != -1 && HouseClass::CurrentPlayer->SelectedPathHasRoom()
			&& MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
			action = 0x2A;
		} else {
			action = 0x2B;
		}
	}

	if (display.PlaceBeaconMode) { // 0x88099C, +0x11B4
		action = 0x3C;
	}

	if (display.SellMode) { // 0x880999, +0x11B1
		if (object != nullptr && object->GetOwningHouse() != nullptr && object->GetOwningHouse()->IsControlledByCurrentPlayer()
			&& object->CanBeSold()) { // slot 38
			action = object->WhatAmI() == AbstractType::Building && !object->IsStrange() ? 0xC : 0xE;
		} else {
			CoordStruct at{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
			at.Z = MapClass::Instance.GetZPos(at); // 0x578080
			action = 0xE;
			if (!MapClass::Instance.IsLocationShrouded(at) && !MapClass::Instance.IsLocationFogged(at)) { // 0x586360, 0x5865E0
				// The cell asked for anew for each field (0x5657A0).
				CellClass const * const there = MapClass::Instance.GetCellAt(cell);
				if (there->OverlayTypeIndex != -1 && OverlayTypeClass::ArrayItems[there->OverlayTypeIndex]->Wall // +0x44; 0xA83D84, +0x2A8
					&& there->WallOwnerIndex != -1 // +0x50
					&& HouseClass::ArrayItems[there->WallOwnerIndex]->IsControlledByCurrentPlayer()) { // 0xA8022C
					action = 0xC;
				}
			}
		}
	}

	if (display.CurrentSWTypeIndex != -1) { // 0x8809A0, +0x11B8
		int aimed = SuperWeaponTypeClass::ArrayItems[display.CurrentSWTypeIndex]->MouseOverObject(cell, object); // 0xA8E334; slot 27
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 Action=Custom, SW.FireIntoShroud= (Ares 0.1):
			// the weapon's "cannot" action.
			aimed = Library::Gamma1::Super_Action(SuperWeaponTypeClass::ArrayItems[display.CurrentSWTypeIndex], cell,
				aimed);
		}
		if (aimed != 0) {
			action = aimed;
		}
	}
	if (action == 0 && waypoint != nullptr) {
		action = 0x2C;
	}
	if (display.CurrentBuildingType != nullptr) { // 0x880990, +0x11A8
		return 0;
	}
	return action;
}

// gamemd 0x4AE9B0 DisplayClass::PlanningAction(Action, CellStruct *) (?)
int DisplayClass::PlanningAction(int action, CellStruct const * cell)
{
	if (HouseClass::CurrentPlayer->GetPlanningWaypointAt(cell) == nullptr) { // 0xA83D4C; 0x5023B0
		return action;
	}
	// The index table at 0x4AEA08 (eleven bytes, actions 1 .. 0xB) into
	// the jump table at 0x4AE9F8.
	switch (action) {
	case 1:
	case 2:
		return 0x2D;
	case 5:
	case 6:
		return 0x31;
	case 3:
	case 9:
	case 0xB:
		return 0x32;
	default:
		return action;
	}
}
