// FootClass::ObjectClickedAction and CellClickedAction (slots 81 and 80):
// the player's click on an object or a cell with a foot selected, and the
// cell a click sends the foot to (wave 16b, lower range). Read in the
// disassembly of 0x4D74E0 (the switch's tables at 0x4D7CD0 and 0x4D7D04),
// 0x4D7D50 (tables at 0x4D8244 and 0x4D8270) and 0x4DE1D0.
#include "foot/footclass.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bomb/bombclass.h"
#include "cell/cellclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "target/targetclass.h"
#include "terrain/veinholemonsterclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"

namespace {

// The actions (YRpp's Action names, GeneralDefinitions.h) the switch reads.
int const ActionMove = 1;
int const ActionNoMove = 2;
int const ActionEnter = 3;
int const ActionSelfDeploy = 4;
int const ActionAttack = 5;
int const ActionHarvest = 6;
int const ActionCapture = 9;
int const ActionRepair = 11;
int const ActionSabotage = 16;
int const ActionGuardArea = 26;
int const ActionEnterTunnel = 35;
int const ActionPatrolWaypoint = 51;
int const ActionAreaAttack = 52;
int const ActionIvanBomb = 53;
int const ActionNoIvanBomb = 54;
int const ActionDetonate = 55;
int const ActionDetonateAll = 56;
int const ActionAttackSupport = 59;
int const ActionAttackMoveNav = 62;
int const ActionAttackMoveTar = 63;
int const ActionDemolish = 64;
int const ActionAirstrike = 71;

// YRpp's Ability::C4.
int const AbilityC4 = 14;

// A coordinate's cell: leptons divided by 256 rounding toward zero (cdq,
// and 0xFF, add, sar 8).
CellStruct CellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The bridge-head bit of a cell's flags (+0x140, bit 8).
bool IsBridgeHead(CellStruct const & cell)
{
	return (MapClass::Instance.GetCellAt(cell)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // 0x5657A0
}

bool SameCell(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// The middle of `cell` put on the floor there (GetZPos), raised by the
// bridge height over a bridge head (the foot code's copy at 0x8B3DF4, one
// variable here).
CoordStruct OnFloor(CellStruct const & cell)
{
	CoordStruct coords{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
	coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
	if ((MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Flags // 0x565730; +0x140
			& static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		coords.Z += Unsorted::BridgeHeight;
	}
	return coords;
}

// The MoveFlash animation at the middle of `cell` (defined below
// CellClickedAction, its caller).
void ShowMoveFlash(CellStruct const & cell);

} // namespace

// gamemd 0x4D74E0 FootClass::ObjectClickedAction(Action, ObjectClass *, bool)
// (Ghidra's FUN_004D74E0; the name is the slot's in YRpp's ObjectClass.h)
bool FootClass::ObjectClickedAction(int action, ObjectClass * target, bool unknown)
{
	if (Berzerk) { // +0x298
		return false;
	}
	if (DirectRockerLinkedUnit != nullptr && !GetTechnoType()->Pushy) { // +0x2A8; slot 33, +0x692
		return false;
	}

	switch (action) {
	case ActionGuardArea:
		if (!IsActive() || !IsControllable()) { // slots 39, 40
			return false;
		}
		if (((WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(this)->Type->C4) // slot 11; +0x6C0, +0xEC2
				|| HasAbility(AbilityC4)) // 0x70D0D0
			&& [target]() {
				if constexpr (Fixes::Enabled) {
					// FIX FootClickNoObject: the executable asks a null
					// object its kind here (GuardArea with C4) and reads
					// its position (NoMove, Move, AttackMoveNav); this
					// takes it as no building and orders no move (false).
					if (target == nullptr) {
						return false;
					}
				}
				return target->WhatAmI() == AbstractType::Building; // slot 11
			}()
			&& !Owner->IsAlliedWith(target)) { // +0x21C; 0x4F9A90
			ClickedMission(Mission::Sabotage, nullptr, target, nullptr); // slot 222
			return true;
		}
		ClickedMission(Mission::Area_Guard, target, nullptr, nullptr);
		return true;

	case ActionSelfDeploy:
	case ActionAreaAttack:
	case ActionDetonateAll:
		ClickedMission(Mission::Unload, nullptr, nullptr, nullptr);
		return true;

	case ActionDetonate: {
		// The bomb's owner sets the detonation off (+0x38, +0x28, +0x30);
		// queued on OutList unless it holds 128 (in line).
		TargetClass const self(this); // 0x6E6AB0
		EventClass const event(AttachedBomb->OwnerHouse->ArrayIndex, EventType::Detonate, self.m_ID, self.m_RTTI); // 0x4C65E0
		EventClass::OutList.Add(event); // 0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54
		return true;
	}

	case ActionAttack:
	case ActionIvanBomb:
	case ActionAttackMoveTar:
	case ActionDemolish:
	case ActionAirstrike:
		if (!IsActive()) { // slot 39
			return false;
		}
		ClickedMission(Mission::Attack, target, nullptr, nullptr);
		return true;

	case ActionEnter:
		if (IsControllable() && target != nullptr && AbstractClass::AsTechno(target) != nullptr) { // slot 40; 0x40DD70
			ClickedMission(Mission::Enter, nullptr, target, nullptr);
			return true;
		}
		return false;

	case ActionCapture:
		if (!IsControllable()) {
			return false;
		}
		ClickedMission(Mission::Capture, nullptr, target, nullptr);
		return true;

	case ActionRepair:
		if (!IsControllable()) {
			return false;
		}
		ClickedMission(Mission::Eaten, nullptr, target, nullptr);
		return true;

	case ActionSabotage:
		if (!IsControllable()) {
			return false;
		}
		ClickedMission(Mission::Sabotage, nullptr, target, nullptr);
		return true;

	case ActionPatrolWaypoint:
	case ActionNoIvanBomb:
		return false;

	case ActionAttackSupport: {
		// Weapon 0 (slot 254) heals: Area_Guard, else Guard, of itself.
		WeaponStruct const * const weapon = GetWeapon(0);
		bool const heals = weapon != nullptr && weapon->WeaponType != nullptr && weapon->WeaponType->Damage < 0; // +0xA4
		ClickedMission(heals ? Mission::Area_Guard : Mission::Guard, this, nullptr, nullptr);
		return true;
	}

	case ActionNoMove:
	case ActionMove:
	case ActionAttackMoveNav:
		break;

	default:
		return true;
	}

	// NoMove, Move and AttackMoveNav: the foot is sent to the object, or to
	// a cell near it. The executable reads a null object's position.
	if (action == ActionNoMove) {
		if constexpr (Fixes::Enabled) {
			// FIX FootClickNoObject (as above)
			if (target == nullptr) {
				return false;
			}
		}
		// A shrouded object is no destination for a type that may not move
		// into the shroud.
		CoordStruct buffer;
		if (MapClass::Instance.IsLocationShrouded(*target->GetCoords(&buffer)) // slot 18; 0x586360
			&& !GetTechnoType()->MoveToShroud) { // slot 33, +0xC8D
			return false;
		}
	}
	if (!IsControllable()) { // slot 40
		return false;
	}
	if constexpr (Fixes::Enabled) {
		// FIX FootClickNoObject (as above)
		if (target == nullptr) {
			return false;
		}
	}

	AbstractClass * destination = target;
	CoordStruct buffer;
	CoordStruct where = *target->GetCoords(&buffer); // slot 18
	// Put on the floor when not above it (GetZPos, 0x578080, asked again
	// for the value).
	if (!(where.Z > MapClass::Instance.GetZPos(where))) {
		where.Z = MapClass::Instance.GetZPos(where);
	}
	// A subterranean type (unless the rules allow shrouded subterranean
	// moves, +0x17EF of 0x8871E0) or an aircraft is not sent into the
	// shroud: the click is taken, nothing ordered.
	if (((GetTechnoType()->IsSubterranean && !RulesClass::Instance->AllowShroudedSubteranneanMoves) // +0xD2C
			|| WhatAmI() == AbstractType::Aircraft)
		&& MapClass::Instance.IsLocationShrouded(where)) {
		return true;
	}

	int movementZone = GetTechnoType()->MovementZone; // +0x5B4
	CoordStruct heading;
	CellStruct const targetCell = CellOf(*target->GetDestination(&heading, nullptr)); // slot 19
	bool const usable = MapClass::Instance.IsWithinUsableArea(targetCell, true); // 0x578460
	CoordStruct own;
	CoordStruct const * const ownDestination = GetDestination(&own, nullptr);
	CellClass * const ownCell = MapClass::Instance.GetTargetCell(Point2D{ownDestination->X, ownDestination->Y}); // 0x565730
	if (movementZone == static_cast<int>(MovementZone::Subterrannean)) {
		movementZone = static_cast<int>(MovementZone::Normal);
	} else if (movementZone == static_cast<int>(MovementZone::Fly)) {
		movementZone = static_cast<int>(MovementZone::Infantry);
	}
	MovementZone const zoneKind = static_cast<MovementZone>(movementZone);
	// In the air, subterranean, a jumpjet infantry or an aircraft.
	bool const lifted = IsInAir() // slot 21
		|| GetTechnoType()->IsSubterranean
		|| (WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(this)->Type->JumpJet) // +0x6C0, +0xD94
		|| WhatAmI() == AbstractType::Aircraft;
	bool const onBridge = IsOnBridge(nullptr); // slot 47
	CoordStruct middle{targetCell.X * 256 + 128, targetCell.Y * 256 + 128, 0};
	middle.Z = MapClass::Instance.GetZPos(middle);
	bool const shrouded = MapClass::Instance.IsLocationShrouded(middle);
	// Either force-move key (GameOptionsClass +0x98, +0x9C; the second is
	// asked only when the first is not down), unless `unknown`.
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	bool const forceMove = !unknown
		&& (InputManagerClass::IsKeyPressed(options.KeyForceMove1) // 0x54F5C0; 0xA8EBF8
			|| InputManagerClass::IsKeyPressed(options.KeyForceMove2)); // 0xA8EBFC

	CellStruct const none{0, 0};
	if (lifted && action == ActionNoMove) {
		// The nearest place around the object in any zone; a subterranean
		// type below the ground needs one it can burrow in.
		bool const burrow = GetTechnoType()->IsSubterranean && GetHeight() < 0; // slot 114
		CellStruct found;
		MapClass::Instance.NearByLocation(found, targetCell, GetTechnoType()->SpeedType, -1, zoneKind, // 0x56DC20; +0x67C
			IsBridgeHead(targetCell), 1, 1, false, true, burrow, true, none, false, false);
		if (!SameCell(found, Jumpjet_NoCell)) { // 0x8B3D88
			destination = MapClass::Instance.GetCellAt(found);
		}
	} else {
		bool reached = false;
		if (usable) {
			if (lifted) {
				reached = true;
			} else if (!shrouded && action != ActionNoMove && !(forceMove && WhatAmI() == AbstractType::Infantry)) {
				reached = MapClass::Instance.AreCellsInSameZone(&ownCell->MapCoords, &targetCell, movementZone, onBridge, // 0x56D100; +0x24
					IsBridgeHead(targetCell), false);
			}
		}
		if (!reached) {
			// The nearest place around the object in the foot's own zone.
			int const zone = MapClass::Instance.GetMovementZoneType(ownCell->MapCoords, zoneKind, onBridge); // 0x56D230
			CellStruct found;
			MapClass::Instance.NearByLocation(found, targetCell, GetTechnoType()->SpeedType, zone, zoneKind,
				IsBridgeHead(targetCell), 1, 1, false, true, false, true, none, false, false);
			if (!SameCell(found, Jumpjet_NoCell)) {
				destination = MapClass::Instance.GetCellAt(found);
			}
		}
	}

	// Sent to a cell near the object: the object's own cell is the
	// nearest-cell argument.
	CellClass * nearest = nullptr;
	if (destination != target) {
		CoordStruct at;
		nearest = MapClass::Instance.GetCellAt(CellOf(*target->GetCoords(&at)));
	}
	ClickedMission(Mission::Move, nullptr, destination, nearest); // slot 222
	return true;
}

// gamemd 0x4DE1D0 FootClass::FindMoveCell(CellStruct *, CellStruct const *, bool) const (?)
// (Ghidra's FUN_004DE1D0; named by behavior)
CellStruct * FootClass::FindMoveCell(CellStruct * result, CellStruct const * cell, bool checkFog) const
{
	int const action = MouseOverCell(cell, checkFog, false); // slot 28
	bool const usable = MapClass::Instance.IsWithinUsableArea(*cell, true); // 0x578460
	CoordStruct const floor = OnFloor(*cell);
	if (!GetTechnoType()->MoveToShroud && MapClass::Instance.IsLocationShrouded(floor)) { // slot 33, +0xC8D; 0x586360
		*result = Jumpjet_NoCell; // 0x8B3D88
		return result;
	}
	CellStruct const clicked = *cell;
	CoordStruct buffer;
	CoordStruct const * const ownDestination = GetDestination(&buffer, nullptr); // slot 19
	CellClass * const ownCell = MapClass::Instance.GetTargetCell(Point2D{ownDestination->X, ownDestination->Y}); // 0x565730
	// A flyer counts as infantry only while an ion storm keeps the
	// owner's ion-sensitive units off (0x53A130).
	int movementZone = GetTechnoType()->MovementZone; // +0x5B4
	if (movementZone == static_cast<int>(MovementZone::Subterrannean)) {
		movementZone = static_cast<int>(MovementZone::Normal);
	} else if (movementZone == static_cast<int>(MovementZone::Fly) && Owner->IonSensitivesShouldBeOffline()) { // +0x21C
		movementZone = static_cast<int>(MovementZone::Infantry);
	}
	MovementZone const zoneKind = static_cast<MovementZone>(movementZone);
	// In the air, subterranean, a JumpJet infantry outside an ion storm,
	// or an aircraft.
	bool const lifted = IsInAir() // slot 21
		|| GetTechnoType()->IsSubterranean // +0xD2C
		|| (WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass const *>(this)->Type->JumpJet // +0x6C0, +0xD94
			&& !Owner->IonSensitivesShouldBeOffline())
		|| WhatAmI() == AbstractType::Aircraft;
	bool const onBridge = IsOnBridge(nullptr); // slot 47
	bool const shrouded = MapClass::Instance.IsLocationShrouded(OnFloor(*cell)); // asked again

	CellStruct const none{0, 0};
	CellStruct found;
	if (lifted && action == ActionNoMove) {
		// The nearest place in any zone; a subterranean type below the
		// ground needs one it can burrow in.
		bool const burrow = GetTechnoType()->IsSubterranean && GetHeight() < 0; // slot 114
		MapClass::Instance.NearByLocation(found, *cell, GetTechnoType()->SpeedType, -1, zoneKind, // 0x56DC20; +0x67C
			IsBridgeHead(*cell), 1, 1, false, true, burrow, true, none, false, false);
		*result = found;
		return result;
	}
	bool reached = false;
	if (usable && !shrouded) {
		if (lifted) {
			reached = true;
		} else if (GetTechnoType()->Teleporter && action != ActionNoMove) { // +0xCD4
			reached = true;
		} else {
			reached = MapClass::Instance.AreCellsInSameZone(&ownCell->MapCoords, &clicked, movementZone, onBridge, // 0x56D100
				IsBridgeHead(*cell), false);
		}
	}
	if (reached) {
		*result = clicked;
		return result;
	}
	// The nearest place in the foot's own zone.
	int const zone = MapClass::Instance.GetMovementZoneType(ownCell->MapCoords, zoneKind, onBridge); // 0x56D230
	MapClass::Instance.NearByLocation(found, *cell, GetTechnoType()->SpeedType, zone, zoneKind, IsBridgeHead(*cell),
		1, 1, false, true, false, true, none, false, false);
	*result = found;
	return result;
}

// gamemd 0x4D7D50 FootClass::CellClickedAction(Action, CellStruct *, CellStruct *, bool)
// (Ghidra's FUN_004D7D50; the name is the slot's in YRpp's ObjectClass.h)
bool FootClass::CellClickedAction(int, CellStruct * cell, CellStruct * cell2, bool unknown)
{
	if (Berzerk) { // +0x298
		return false;
	}
	if (DirectRockerLinkedUnit != nullptr && !GetTechnoType()->Pushy) { // +0x2A8; slot 33, +0x692
		return false;
	}
	// The action passed is not read: the foot asks its own (slot 28).
	int const action = MouseOverCell(cell, false, unknown);
	if (!MapClass::Instance.IsWithinUsableArea(*cell, true) && action != ActionNoMove) { // 0x578460
		return false;
	}
	MapClass & map = MapClass::Instance;
	switch (action) {
	case ActionPatrolWaypoint: {
		if (!IsControllable()) { // slot 40
			return false;
		}
		// The cell found is used as it is (the "no cell" cell included).
		CellStruct found;
		FindMoveCell(&found, cell, false); // 0x4DE1D0
		ClickedMission(Mission::Patrol, nullptr, map.GetCellAt(found), nullptr); // 0x5657A0; slot 222
		return true;
	}
	case ActionGuardArea:
		if (!IsActive() && !IsEngineer()) { // slots 39, 204
			return false;
		}
		if (!IsControllable()) {
			return false;
		}
		ClickedMission(Mission::Area_Guard, map.GetCellAt(*cell), nullptr, nullptr);
		return true;
	case ActionHarvest:
		ClickedMission(Mission::Harvest, nullptr, map.GetCellAt(*cell), nullptr);
		return true;
	case ActionMove:
	case ActionAttackMoveNav:
		if (TechnoClass::MoveFeedback) { // 0x822CF2
			ShowMoveFlash(*cell);
		}
		[[fallthrough]];
	case ActionNoMove: {
		CellStruct found;
		FindMoveCell(&found, cell, false);
		if (SameCell(found, Jumpjet_NoCell)) { // 0x8B3D88
			return false;
		}
		CellClass * const nearest = map.GetCellAt(*cell2);
		ClickedMission(Mission::Move, nullptr, map.GetCellAt(found), nearest);
		return true;
	}
	case ActionAttack:
	case ActionAttackMoveTar: {
		// A live veinhole monster on the cell is the target, else the cell.
		VeinholeMonsterClass * const monster = VeinholeMonsterClass::GetVeinholeMonsterFrom(cell); // 0x74CD60
		if (monster != nullptr && !monster->IsDead && monster->Health > 0) { // +0x100, +0x6C
			ClickedMission(Mission::Attack, monster, nullptr, nullptr);
			return true;
		}
		ClickedMission(Mission::Attack, map.GetCellAt(*cell), nullptr, nullptr);
		return true;
	}
	case ActionCapture:
		if (!IsControllable()) {
			return false;
		}
		ClickedMission(Mission::Capture, nullptr, map.GetCellAt(*cell), nullptr);
		return true;
	case ActionEnter:
		if (!IsControllable()) {
			return false;
		}
		ClickedMission(Mission::Enter, nullptr, map.GetCellAt(*cell), nullptr);
		return true;
	case ActionSabotage:
		ClickedMission(Mission::Sabotage, nullptr, map.GetCellAt(*cell), nullptr);
		return true;
	case ActionEnterTunnel: {
		// To the cell beyond the far end of the tube: the far end's tube
		// (the one of the exit cell) faces away by its ExitFace (+0x2C),
		// the step AdjacentCell[(ExitFace - 4) & 7] (0x89F688). The
		// executable reads through a missing tube of the cell or the exit.
		TubeClass const * const tube = map.GetCellAt(*cell)->GetTunnel(); // 0x484F20
		if constexpr (Fixes::Enabled) {
			// FIX FootClickNoTube: the executable reads the exit cell or
			// the ExitFace through a missing tube; this orders nothing
			// (true).
			if (tube == nullptr) {
				return true;
			}
		}
		CellStruct const exit = tube->ExitCell; // +0x28
		TubeClass const * const far = map.GetCellAt(exit)->GetTunnel();
		if constexpr (Fixes::Enabled) {
			// FIX FootClickNoTube (as above)
			if (far == nullptr) {
				return true;
			}
		}
		CellStruct const & step = Unsorted::AdjacentCell[(far->ExitFace - 4) & 7];
		CellStruct const beyond{static_cast<short>(exit.X + step.X), static_cast<short>(exit.Y + step.Y)};
		ClickedMission(Mission::Move, nullptr, map.GetCellAt(beyond), nullptr);
		return true;
	}
	default:
		return true;
	}
}

namespace {

// The MoveFlash animation at the middle of `cell` (on the floor). In a
// network game (neither a campaign nor a skirmish) it is this computer's
// alone: the scenario's last unique id (+0x214) is -3 while it is made,
// so it gets the id -2, it moves from AnimClass::Array to the list at
// 0xA83E00 (FindItemIndex and RemoveItem, AddItem, in line), and the
// type's YSortAdjust (+0x340) is set to -5000 for good (kept). Without a
// MoveFlash type the executable makes a flash that removes itself, and in
// a network game writes through the null type.
void ShowMoveFlash(CellStruct const & cell)
{
	CoordStruct const at = OnFloor(cell);
	AnimTypeClass * const type = RulesClass::Instance->MoveFlash; // 0x8871E0, +0xBB4
	if constexpr (Fixes::Enabled) {
		// FIX FootClickNoFlash: the executable makes a flash of no type
		// (one that removes itself) and in a network game writes the
		// YSortAdjust through the null type; this makes no flash.
		if (type == nullptr) {
			return;
		}
	}
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	int const mode = SessionClass::Instance.GameMode;         // 0xA8B238
	bool const local = mode != static_cast<int>(GameMode::Campaign) && mode != static_cast<int>(GameMode::Skirmish);
	int const lastId = scenario->UniqueID; // +0x214
	if (local) {
		scenario->UniqueID = -3;
		type->YSortAdjust = -5000; // 0xFFFFEC78
	}
	AnimClass * const flash = new AnimClass(type, at, 0, 1, 0x600, 0, false); // 0x421EA0
	if (local) {
		scenario->UniqueID = lastId;
		int const index = AnimClass::Array.FindItemIndex(flash); // 0xA8E9A8, slot 4
		if (index != -1 && index < AnimClass::Array.Count) {
			AnimClass::Array.RemoveItem(index);
		}
		InitialValues::g_a83e00.AddItem(flash); // 0xA83E00
	}
}

} // namespace
