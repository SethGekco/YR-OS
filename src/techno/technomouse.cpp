#include "techno/technoclass.h"

#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "aircraft/aircraftclass.h"
#include "bomb/bombclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "foot/footclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "terrain/veinholemonsterclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// The cursor's answers (slots 28 and 29) return Action values as ints
// (YRpp's Action names): None 0, Move 1, NoMove 2, Self_Deploy 4,
// Attack 5, Select 7, ToggleSelect 8, GuardArea 26 (0x1A),
// PatrolWaypoint 51 (0x33), Detonate 55 (0x37).

namespace {

// Either key of a pair is down (InputManagerClass::IsKeyPressed, 0x54F5C0;
// the second is asked only when the first is not).
bool Either_Key(int first, int second)
{
	return InputManagerClass::IsKeyPressed(first) || InputManagerClass::IsKeyPressed(second);
}

// The middle of a cell, at height 0.
CoordStruct Cell_Middle(CellStruct const * cell)
{
	return CoordStruct{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
}

} // namespace

// gamemd 0x700600 TechnoClass::MouseOverCell(CellStruct const *, bool, bool) const
int TechnoClass::MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const
{
	if (Berzerk) { // +0x298
		return 0;
	}
	if (DirectRockerLinkedUnit != nullptr && !GetTechnoType()->Pushy) { // +0x2A8; slot 33, +0x692
		return 0;
	}
	CellClass * const target = MapClass::Instance.GetCellAt(*cell); // 0x5657A0
	OverlayTypeClass * overlay = nullptr;

	// The modifier keys (GameOptionsClass +0xA0, +0xA8, +0x98), not read
	// when `ignoreForce`.
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	bool forceFire = false;
	bool forceSelect = false;
	bool forceMove = false;
	if (!ignoreForce) {
		forceFire = Either_Key(options.KeyForceFire1, options.KeyForceFire2);
		forceSelect = Either_Key(options.KeyForceSelect1, options.KeyForceSelect2);
		forceMove = Either_Key(options.KeyForceMove1, options.KeyForceMove2);
	}
	if (forceSelect && forceFire) {
		forceSelect = false;
		forceFire = false;
	}

	int overlayIndex = -1;
	bool foggedBuilding = false;
	if (IsBeingWarpedOut()) { // slot 117
		return 0;
	}
	if (IsWarpingIn()) { // slot 118
		return 0;
	}

	// Under fog the cell's fogged objects stand in for what is there: the
	// last fogged overlay's index (+0x24), and whether a fogged building of
	// a house the player is not allied with (or of none) shows a picture
	// that may be targeted (or none).
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 // 0xA8B230
		&& checkFog && target->FoggedObjects != nullptr && target->FoggedObjects->Count > 0) { // +0x28
		for (int i = 0; i < target->FoggedObjects->Count; ++i) {
			FoggedObjectClass const * const fogged = target->FoggedObjects->Items[i];
			if (!fogged->unknown_74) { // +0x74
				continue;
			}
			if (fogged->CoveredType == AbstractType::Overlay) { // +0x30
				overlayIndex = fogged->unknown_24; // +0x24
			} else if (fogged->CoveredType == AbstractType::Building) {
				if (fogged->Owner == nullptr || !HouseClass::CurrentPlayer->IsAlliedWith(fogged->Owner)) { // +0x28; 0xA83D4C; 0x4F9A50
					if (fogged->GetFirstPictureType() == nullptr || fogged->GetFirstPictureType()->LegalTarget) { // 0x4D28C0; +0x231
						foggedBuilding = true;
					}
				}
			}
		}
		if (overlayIndex != -1) {
			overlay = OverlayTypeClass::Array.Items[overlayIndex]; // 0xA83D84
		} else if (target->OverlayTypeIndex != -1) { // +0x44
			overlay = OverlayTypeClass::Array.Items[target->OverlayTypeIndex];
		}
	} else if (target->OverlayTypeIndex != -1) {
		overlay = OverlayTypeClass::Array.Items[target->OverlayTypeIndex];
	}

	bool const engineer = IsEngineer(); // slot 204

	// Force fire with force move (or the planning flag): guard the area,
	// or patrol to a waypoint the player planned there.
	if (Owner->IsControlledByCurrentPlayer() // +0x21C; 0x50B6F0
		&& ((forceFire && forceMove) || unknown_bool_43A) // +0x43A
		&& IsControllable() && (IsActive() || engineer)) { // slots 40, 39
		if (HouseClass::CurrentPlayer->GetPlanningWaypointAt(cell) == nullptr && !unknown_bool_43A) { // 0x5023B0
			return 0x1A;
		}
		return 0x33;
	}

	// Attacking the ground: forced, or at a targetable overlay, a cliff the
	// turret's warhead may destroy (unless it is a fire warhead) or a
	// fogged building.
	if (Owner->IsControlledByCurrentPlayer()) {
		WeaponStruct const * const turret = const_cast<TechnoClass *>(this)->GetTurretWeapon(); // slot 253
		if (turret != nullptr && turret->WeaponType != nullptr) {
			int const weaponIndex = SelectWeapon(MapClass::Instance.GetCellAt(*cell)); // slot 185
			bool cliff = MapClass::Instance.GetCellAt(*cell)->Tile_Is_DestroyableCliff(); // 0x486900
			if (cliff && const_cast<TechnoClass *>(this)->GetTurretWeapon()->WeaponType->Warhead->Fire) { // +0xAC, +0x14C
				cliff = false;
			}
			if (forceFire || (overlay != nullptr && overlay->LegalTarget) || cliff || foggedBuilding) { // +0x231
				WarheadTypeClass const * const warhead = const_cast<TechnoClass *>(this)->GetTurretWeapon()->WeaponType->Warhead;
				bool enemyWall = false;
				if (target->WallOwnerIndex != -1) { // +0x50
					enemyWall = !HouseClass::ArrayItems[target->WallOwnerIndex]->IsAlliedWith(static_cast<HouseClass const *>(Owner)); // 0xA8022C
				}
				VeinholeMonsterClass const * const monster = VeinholeMonsterClass::GetVeinholeMonsterFrom(cell); // 0x74CD60
				bool const liveMonster = monster != nullptr && !monster->IsDead && monster->Health > 0; // +0x100, +0x6C
				if (forceFire || overlay == nullptr || liveMonster
					|| (enemyWall && overlay->Wall // +0x2A8
						&& (warhead->Wall || (warhead->Wood && overlay->Armor == 6)))) { // +0x144, +0x147, +0x9C
					if (IsControllable()) {
						return 5;
					}
					CoordStruct const middle = Cell_Middle(cell);
					if (IsCloseEnough3D(&middle, weaponIndex)) { // slot 89
						return 5;
					}
				}
			}
			if (CanDisguiseAs(target)) { // slot 230
				if (IsControllable()) {
					return 5;
				}
				CoordStruct const middle = Cell_Middle(cell);
				if (IsCloseEnough3D(&middle, weaponIndex)) {
					return 5;
				}
			}
		}
	}

	// Moving there.
	if (!Owner->IsControlledByCurrentPlayer()) {
		return 0;
	}
	if (!IsControllable() && !IsUnitFactory()) { // slot 161
		return 0;
	}
	if (!MapClass::Instance.IsWithinUsableArea(*cell, true)) { // 0x578460
		return 2;
	}
	if (forceSelect) {
		return 1;
	}
	if (IsUnitFactory() && forceMove) {
		return 1;
	}
	if (!IsControllable()) {
		return 2;
	}
	if (checkFog) {
		return 1;
	}
	if (IsCellOccupied(MapClass::Instance.GetCellAt(*cell), FacingType::None, -1, nullptr, true) <= 1) { // slot 107
		return 1;
	}
	// A building that unpacks into a harvester may send its rally point
	// anywhere.
	if (WhatAmI() == AbstractType::Building && GetTechnoType()->UndeploysInto != nullptr // slot 11; +0x408
		&& GetTechnoType()->UndeploysInto->ResourceGatherer) { // +0x5EC
		return 1;
	}
	if (!GetTechnoType()->IsSubterranean) { // +0xD2C
		return 2;
	}
	return IsCellOccupied(MapClass::Instance.GetCellAt(*cell), FacingType::None, -1, nullptr, false) > 1 ? 2 : 1;
}

// gamemd 0x6FFEC0 TechnoClass::MouseOverObject(ObjectClass const *, bool) const
int TechnoClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	if (Berzerk) { // +0x298
		return 0;
	}
	if (DirectRockerLinkedUnit != nullptr && !GetTechnoType()->Pushy) { // +0x2A8; slot 33, +0x692
		return 0;
	}
	if (object == nullptr) {
		return 0;
	}

	// Being warped out: only selecting is left.
	if (IsBeingWarpedOut()) { // slot 117
		if (IsArmed() && Owner->IsControlledByCurrentPlayer() // slot 171; +0x21C, 0x50B6F0
			&& object->GetOwningHouseIndex() != GetOwningHouseIndex()) { // slot 14
			return 0;
		}
		if (Spawned && IsOwnedByCurrentPlayer) { // +0x3D4, +0x41A
			return 0;
		}
		if (!object->CanBeSelected()) { // slot 78
			return 0;
		}
		if (object->IsSelected) { // +0x83
			return 0;
		}
		return 7;
	}

	// The only selected object, itself, carrying a bomb of the player's:
	// detonate it, when the rules allow that kind. IsDeathBomb (0x4389F0)
	// answers the BOOL at +0x30 itself, which is compared with 1 and with
	// 0 here, so the field is read.
	if (object == this && ObjectClass::CurrentObjects.Count == 1 && object->AttachedBomb != nullptr // 0xA8ECC8; +0x38
		&& object->AttachedBomb->OwnerHouse->IsControlledByCurrentPlayer()) { // +0x28
		// LIBRARY Gamma9 IvanBomb.CanDetonateDeathBomb= (Ares 0.D).
		if (object->AttachedBomb->DeathBomb == 1
			&& (Library::Points ? Library::Gamma1::Bomb_Can_Detonate_Death(object->AttachedBomb,
									  RulesClass::Instance->CanDetonateDeathBomb)
								: RulesClass::Instance->CanDetonateDeathBomb)) { // 0x8871E0; +0xFD5
			return 0x37;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 IvanBomb.CanDetonateTimeBomb= (Ares 0.4).
			if (object->AttachedBomb->DeathBomb == 0
				&& Library::Gamma1::Bomb_Can_Detonate(object->AttachedBomb, RulesClass::Instance->CanDetonateTimeBomb)) {
				return 0x37;
			}
		} else {
			if (object->AttachedBomb->DeathBomb == 0 && RulesClass::Instance->CanDetonateTimeBomb) { // +0xFD4
				return 0x37;
			}
		}
	}

	// The modifier keys (GameOptionsClass +0x98, +0xA0, +0xA8), not read
	// when `ignoreForce`. Force select cancels force fire; without force
	// fire it toggles the selection of the player's own objects.
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	bool forceMove = false;
	bool forceFire = false;
	if (!ignoreForce) {
		forceMove = Either_Key(options.KeyForceMove1, options.KeyForceMove2);
		forceFire = Either_Key(options.KeyForceFire1, options.KeyForceFire2);
		if (Either_Key(options.KeyForceSelect1, options.KeyForceSelect2)) {
			if (forceFire) {
				forceFire = false;
			} else if (Owner->IsControlledByCurrentPlayer() && !Spawned) {
				return 8;
			}
		}
	}

	if constexpr (Library::Points) {
		// LIBRARY Delta3 IsPassable= (Phobos 0.3): over a passable terrain
		// object a moving unit is answered as over its cell, unless force
		// firing.
		if (!forceFire && (AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0
			&& Library::Delta3::Passable_Terrain(object)) {
			CellStruct cell;
			object->GetMapCoords(&cell);
			return MouseOverCell(&cell, false, ignoreForce);
		}
	}

	// Itself, alone: deploy. A campaign transport the player controls (a
	// vehicle with passengers, an aircraft carrying someone) deploys too
	// when it is the player's house that is in control.
	if (object == this && ObjectClass::CurrentObjects.Count == 1) {
		if (Owner->IsControlledByCurrentPlayer()) {
			return 4;
		}
		if (ObjectClass::CurrentObjects.Count == 1 && Owner->IsInPlayerControl // +0x1ED
			&& SessionClass::Instance.GameMode == 0) { // 0xA8B238; Campaign
			if (WhatAmI() == AbstractType::Unit && static_cast<UnitClass const *>(this)->Type->Passengers > 0 // +0x6C4, +0x5E0
				&& Passengers.NumPassengers > 0) { // +0x114
				return 4;
			}
			if (WhatAmI() == AbstractType::Aircraft && static_cast<AircraftClass const *>(this)->HasPassengers) { // +0x6C9
				return 4;
			}
		}
	}

	// Force fire on an ally (not from an aircraft): guard it when force
	// move is down as well; force move alone: move onto it.
	bool const fireOnAlly = Owner->IsControlledByCurrentPlayer() && Owner->IsAlliedWith(object) // 0x4F9A90
		&& WhatAmI() != AbstractType::Aircraft && forceFire;
	if (!fireOnAlly || forceMove) {
		if (fireOnAlly && IsControllable()) { // slot 40
			return 0x1A;
		}
		if (forceMove && Owner->IsControlledByCurrentPlayer() && IsControllable()) {
			return 1;
		}
	}

	TechnoTypeClass * const technoType = GetTechnoType();
	int const weaponIndex = SelectWeapon(const_cast<ObjectClass *>(object)); // slot 185
	if (object->IsSurfaced()) { // slot 31
		// The weapon slot is read without a check.
		WeaponStruct const * const slot = const_cast<TechnoClass *>(this)->GetWeapon(weaponIndex); // slot 254
		WeaponTypeClass const * weapon = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX MouseOverNullWeaponSlot: the executable reads the weapon
			// slot unchecked (through null for index -1); this takes a
			// null slot as no weapon.
			weapon = slot != nullptr ? slot->WeaponType : nullptr;
		} else {
			weapon = slot->WeaponType;
		}

		// Whether a disguise could not fool this object's house anyway:
		// [General] AttackCursorOnDisguise, a PermaDisguise type, or a
		// disguise blinking (its timer still running).
		bool unmasked = false;
		if (RulesClass::Instance->AttackCursorOnDisguise) { // +0xD6C
			unmasked = true;
		} else if ((object->AbstractFlags & static_cast<unsigned>(AbstractFlag::Techno)) != 0) { // +0x14
			if (object->GetTechnoType()->PermaDisguise) { // +0xD30
				unmasked = true;
			} else {
				// The executable tests the techno flag a second time here.
				unmasked = static_cast<TechnoClass const *>(object)->DisguiseBlinkTimer.GetTimeLeft() != 0; // +0x1EC; inlined
			}
		}

		// Disguised to this house and not unmasked; with no disguise house
		// besides.
		bool fooled = false;
		bool noDisguiseHouse = false;
		if (object->IsDisguisedAs(Owner) && !unmasked) { // slot 50
			fooled = true;
			noDisguiseHouse = object->GetDisguiseHouse(true) == nullptr; // slot 52
		}
		bool const canDisguise = CanDisguiseAs(const_cast<ObjectClass *>(object)); // slot 230
		bool const notFooled = !fooled || (noDisguiseHouse && canDisguise);

		// An Ivan bomb for a transport (a techno type with Passengers).
		bool const bombTransport = weapon != nullptr && weapon->Warhead->IvanBomb // +0xAC, +0x157
			&& object->GetTechnoType() != nullptr && object->GetTechnoType()->Passengers > 0; // +0x5E0
		// A sonic warhead at a foot with a parasite inside.
		bool const sonicRescue = weapon != nullptr && weapon->Warhead->Sonic // +0x14B
			&& (object->AbstractFlags & static_cast<unsigned>(AbstractFlag::Foot)) != 0
			&& static_cast<FootClass const *>(object)->ParasiteEatingMe != nullptr; // +0x694
		// LIBRARY Delta6 [Weapon] AttackFriendlies=, AttackCursorOnFriendlies=
		// (Phobos 0.5): the weapon's.
		bool const mayAttackFriend = (Library::Points ? Library::Delta6::Weapon_Friendlies(weapon, GetTechnoType()->AttackFriendlies)
													  : GetTechnoType()->AttackFriendlies) // +0x6C0
			|| ((Library::Points ? Library::Delta6::Weapon_Cursor_Friendlies(weapon, GetTechnoType()->AttackCursorOnFriendlies)
								 : GetTechnoType()->AttackCursorOnFriendlies)
				&& !bombTransport) // +0x6C1
			|| sonicRescue;
		bool const hostile = !Owner->IsAlliedWith(object) || mayAttackFriend;
		bool const fooledFriend = fooled && mayAttackFriend;

		if (Owner->IsControlledByCurrentPlayer()
			&& (forceFire
				|| (hostile && (notFooled || fooledFriend)
					&& (object->GetType()->LegalTarget || canDisguise)))) { // slot 34, +0x231
			// A soldier that infiltrates (InfantryTypeClass +0xEBE).
			bool const infiltrator = WhatAmI() == AbstractType::Infantry
				&& static_cast<InfantryTypeClass const *>(technoType)->Infiltrate;
			if ((IsArmed() || infiltrator)
				&& (IsControllable() || IsCloseEnough(const_cast<ObjectClass *>(object), weaponIndex))) { // slot 234
				bool goodBuilding = false;
				if (infiltrator) {
					InfantryTypeClass const * const type = static_cast<InfantryClass const *>(this)->Type; // +0x6C0
					if ((!type->Agent && object->WhatAmI() == AbstractType::Building // +0xEC4
							&& static_cast<BuildingClass const *>(object)->Type->Capturable) // +0x520, +0x1572
						|| (type->Agent && object->WhatAmI() == AbstractType::Building
							&& static_cast<BuildingClass const *>(object)->Type->Spyable) // +0x1576
						|| (type->C4 && object->WhatAmI() == AbstractType::Building // +0xEC2
							&& static_cast<BuildingClass const *>(object)->Type->CanC4)) { // +0x1577
						goodBuilding = true;
					}
				}
				// 5 is FireError ILLEGAL. LIBRARY Delta4 (Phobos 0.4): not
				// hidden by the rearm timer.
				if ((Library::Points
						? Library::Delta4::Mouse_Fire_Error(const_cast<TechnoClass *>(this), const_cast<ObjectClass *>(object),
							weaponIndex)
						: const_cast<TechnoClass *>(this)->GetFireError(const_cast<ObjectClass *>(object), weaponIndex, true))
						!= 5 // slot 240
					|| goodBuilding || forceFire) {
					return 5;
				}
			}
		}
	}

	// Selecting it.
	if (IsArmed() && Owner->IsControlledByCurrentPlayer()
		&& object->GetOwningHouseIndex() != GetOwningHouseIndex()) {
		return 0;
	}
	if (Spawned && IsOwnedByCurrentPlayer) {
		return 0;
	}
	if (object->CanBeSelected() && !object->IsSelected && !object->IsBeingWarpedOut()) {
		return 7;
	}
	return 0;
}
