// What the cursor offers for a soldier over an object (wave 17a).

#include "infantry/infantryclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/gameoptionsclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma2.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/gamma7.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"

// The answers are Action values as ints (YRpp's names): None 0, Move 1,
// NoMove 2, Enter 3, Self_Deploy 4, Attack 5, Select 7, ToggleSelect 8,
// Capture 9, Repair 11, Sabotage 16, GuardArea 26, Heal 27, Damage 28,
// GRepair 29, NoDeploy 30, NoEnter 31, NoGRepair 32, AreaAttack 52,
// IvanBomb 53, NoIvanBomb 54, DisarmBomb 57, AttackSupport 59,
// Demolish 64, Airstrike 71.

namespace {

// The deploy sequences: Deploy, Deployed, DeployedFire, DeployedIdle.
bool IsDeploySequence(Sequence sequence)
{
	return sequence == Sequence::Deploy || sequence == Sequence::Deployed || sequence == Sequence::DeployedFire
		|| sequence == Sequence::DeployedIdle;
}

} // namespace

// gamemd 0x51E3B0 InfantryClass::MouseOverObject(ObjectClass const *, bool) const
int InfantryClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	InfantryClass * const self = const_cast<InfantryClass *>(this);
	ObjectClass * const other = const_cast<ObjectClass *>(object);

	// The force keys, unless ignored: force fire does not count while force
	// select is held too.
	bool forceSelect = false;
	bool forceFire = false;
	if (!ignoreForce) {
		GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
		forceSelect = InputManagerClass::IsKeyPressed(options.KeyForceSelect1) // 0x54F5C0; +0xA8
			|| InputManagerClass::IsKeyPressed(options.KeyForceSelect2);     // +0xAC
		forceFire = InputManagerClass::IsKeyPressed(options.KeyForceFire1) // +0xA0
			|| InputManagerClass::IsKeyPressed(options.KeyForceFire2);     // +0xA4
	}
	if (forceSelect && forceFire) {
		forceFire = false;
	}

	int action = FootClass::MouseOverObject(object, ignoreForce); // 0x4DDED0
	if (action == 8) {
		return 8;
	}
	if constexpr (Fixes::Enabled) {
		// FIX InfantryMouseNullObject: the executable reads through a null
		// object below (a fault); this returns FootClass's answer for it.
		if (object == nullptr) {
			return action;
		}
	}

	bool const isBuilding = object->WhatAmI() == AbstractType::Building; // slot 11, asked anew each time below
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);

	// An engineer at a bomb it can see: disarm it.
	// LIBRARY Delta4 (Phobos 0.4): only with a BombDisarm= weapon.
	if (Type->Engineer && Owner->IsControlledByCurrentPlayer() // +0x6C0, +0xEC3; +0x21C, 0x50B6F0
		&& object->AttachedBomb != nullptr && object->BombVisible // +0x38, +0x68
		&& !(Library::Points && Library::Delta4::No_Disarm(this))) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 IvanBomb.Detachable= (Ares 0.1): not for a
			// bomb that cannot be taken off.
			if (Library::Gamma1::Bomb_Detachable(object->AttachedBomb)) {
				return 57;
			}
		} else {
			return 57;
		}
	}

	// An engineer at a Repairable building that is not a vehicle.
	if (Type->Engineer && isBuilding && Owner->IsControlledByCurrentPlayer() && !object->IsStrange() // slot 32
		&& building->Type->Repairable) { // +0x520, +0xCCC
		BuildingTypeClass const * const type = building->Type;
		if (type->BridgeRepairHut) { // +0x16B6
			CoordStruct where;
			object->GetCoords(&where); // slot 18
			CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
			return MapClass::Instance.IsLinkedBridgeDestroyed(cell) ? 29 : 32; // 0x87F7E8, 0x587410
		}
		// LIBRARY Beta6 (NPSE 2.0): not a neutral one with a TechLevel.
		if (Owner->IsAlliedWith(object) // 0x4F9A90
			|| (building->Owner->Type->MultiplayPassive && type->CanBeOccupied // +0x21C, +0x34, +0x1A6; +0x157B
				&& !object->IsBeingWarpedOut() // slot 117
				&& !(Library::Points && Library::Beta4::Neutral_Locked(building)))) {
			// Doubles compared as fcompl leaves them (a NaN would count as
			// less and as equal).
			double const yellow = RulesClass::Instance->unknown_double_16F8; // 0x8871E0, +0x16F8
			if (type->Hospital && GetHealthPercentage() < yellow) { // +0x16C1; 0x5F5C60
				return 3;
			}
			bool rubble = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Advanced Rubble (Ares 0.2): always the
				// repair cursor.
				rubble = Library::Gamma1::Rubble_Repairable(building);
			}
			// LIBRARY Gamma11 EngineerRepairable= (Ares 2.0): as at full
			// health.
			if ((Library::Points ? object->GetHealthPercentage() == yellow || !Library::Gamma11::Engineer_Repairable(type)
								 : object->GetHealthPercentage() == yellow)
				&& !rubble) {
				if constexpr (Library::Points) {
					// LIBRARY Delta4 (Phobos 0.4): no repair needed, and
					// the building takes it in: Enter.
					if (!Library::Delta3::Engineer_Grinds(this, building)
						&& Library::Delta4::Engineer_Enters(this, building, false, ignoreForce)) {
						return 3;
					}
				}
				// LIBRARY Delta3 (Phobos 0.3): only its own house's grinder
				// that takes soldiers.
				return (Library::Points ? Library::Delta3::Engineer_Grinds(this, building) : type->Grinding) ? 11 : 32; // +0x16AD
			}
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): Force Move puts it in instead.
				if (Library::Delta4::Engineer_Enters(this, building, true, ignoreForce)) {
					return 3;
				}
			}
			return 29;
		}
		if (type->Capturable) { // +0x1572
			bool always = false;
			if constexpr (Library::Points) {
				// LIBRARY Gamma2 Multi Engineer (Ares 0.2): above the level
				// the engineer enters to damage it (its cursor:
				// DisplayClass::ConvertAction).
				always = Library::Gamma2::In_Series();
			}
			// The level is a float, widened (flds; fcompp).
			if (always || object->GetHealthPercentage() <= static_cast<double>(RulesClass::Instance->EngineerCaptureLevel)) { // +0x17F8
				return 9;
			}
			return 28;
		}
	}

	// A building this soldier may garrison.
	if (isBuilding && Owner->IsControlledByCurrentPlayer() && !object->IsBeingWarpedOut()
		&& building->CanBeOccupiedBy(this) && !forceFire) { // 0x457CE0
		return 9;
	}

	if (Type->Engineer && action == 5) {
		return 2;
	}

	// A healer of the player's.
	if (self->CombatDamage(-1) < 0 && Owner->IsControlledByCurrentPlayer()) { // 0x6F3970
		if (!Owner->IsAlliedWith(object)) {
			return 59;
		}
		// LIBRARY Gamma9 mechanics and ambulances (Ares 0.D): any techno
		// the warhead's Verses reach; Force Move passes the heal over.
		if (Library::Points ? Library::Gamma9::Heal_Kind(this, object, object->WhatAmI() == AbstractType::Infantry)
							: object->WhatAmI() == AbstractType::Infantry) {
			if (object == this) {
				if constexpr (Library::Points) {
					// LIBRARY Gamma7 NoSelfGuardArea= (Ares 0.B): the answer
					// before, a deploy cursor say.
					if (Library::Gamma7::No_Self_Guard_Area(this)) {
						return action;
					}
				}
				return 26;
			}
			if ((Library::Points ? !Library::Gamma9::Force_Move(ignoreForce) : true)
				&& object->GetHealthPercentage() < RulesClass::Instance->unknown_double_16F8) {
				return 27;
			}
		}
		TechnoClass * const techno = AbstractClass::AsTechno(other); // 0x40DD20
		if (techno == nullptr || techno->GetTechnoType()->Passengers == 0) { // slot 33; +0x5E0
			if (action == 26 || action == 1) {
				return action;
			}
			return 7;
		}
	}

	// A vehicle thief at a vehicle.
	bool ownThief = false;    // Gamma 2's test in place of the flag and IsStrange
	bool hijackable = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Hijackers (Ares 0.2): VehicleThief.Allowed= for
		// NonVehicle=; no friendly or held vehicle; CanDrive= soldiers at
		// a neutralised one.
		ownThief = Library::Gamma2::In_Series();
		hijackable = Library::Gamma2::Hijackable(this, object);
	}
	if (Owner->IsControlledByCurrentPlayer() && (ownThief ? hijackable : Type->VehicleThief && object->IsStrange())) { // +0xEC6
		if (object->GetTechnoType()->IsTrain) { // +0xC94
			return 7;
		}
		if (static_cast<TechnoClass const *>(object)->Owner != Owner) { // +0x21C
			if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::HarvesterImmune)) == 0) { // 0xA8B230
				return 9;
			}
			// Quirk kept: the object itself is looked for in the list of
			// harvester types, so it is never found (the count read once).
			DynamicVectorClass<UnitTypeClass *> const & harvesters = RulesClass::Instance->HarvesterUnit; // +0xB3C
			int const count = harvesters.Count;
			for (int i = 0; i < count; ++i) {
				if (static_cast<void const *>(harvesters.Items[i]) == static_cast<void const *>(object)) {
					return 7;
				}
			}
			return 9;
		}
	}

	// A hospital or an armory of an ally: in when the building takes the
	// soldier (Enter), not when it refuses or the soldier is healthy or
	// elite already (NoEnter). A deployed Deployer is not asked.
	auto const askEnter = [&](int current) {
		if (Type->Deployer && IsDeploySequence(SequenceAnim)) { // +0xEC8; +0x6C4
			return current;
		}
		RadioCommand const answer = self->SendCommand(RadioCommand::QueryCanEnter, // slot 158
			static_cast<TechnoClass *>(other));
		if (answer == RadioCommand::AnswerPositive) {
			return 3;
		}
		if (answer == RadioCommand::AnswerNegative) {
			return 31;
		}
		return current;
	};
	if (object->WhatAmI() == AbstractType::Building && Owner->IsAlliedWith(object) && Owner->IsControlledByCurrentPlayer()
		&& !object->IsBeingWarpedOut() && building->Type->Hospital && !forceFire) {
		action = Health < Type->Strength ? askEnter(action) : 31; // +0x6C, +0xA0
	}
	if (object->WhatAmI() == AbstractType::Building && Owner->IsAlliedWith(object) && Owner->IsControlledByCurrentPlayer()
		&& !object->IsBeingWarpedOut() && building->Type->Armory) { // +0x16C2
		action = Veterancy.IsElite() ? 31 : askEnter(action); // +0x150, 0x750010
	}

	// C4 at an Attack on a building.
	if (Owner->IsControlledByCurrentPlayer() && (Type->C4 || HasAbility(14)) && action == 5 // +0xEC2; 0x70D0D0
		&& object->WhatAmI() == AbstractType::Building && !object->IsStrange()) {
		if (object->WhatAmI() == AbstractType::Building && building->Type->CanC4 // +0x1577
			&& !building->Type->InvisibleInGame) { // +0x1701
			return 16;
		}
		return 5;
	}

	// The weapon's own cursors for an Attack.
	WeaponStruct const * const weapon = self->GetWeapon(SelectWeapon(other)); // slots 185, 254
	// The weapon type is read through the answer unchecked.
	WeaponTypeClass const * weaponType = nullptr;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullWeaponSlot, a null slot counts as no weapon type.
		weaponType = weapon != nullptr ? weapon->WeaponType : nullptr;
	} else {
		weaponType = weapon->WeaponType;
	}
	if (action == 5 && weaponType != nullptr) {
		if (weaponType->SabotageCursor) { // +0x139
			// The unit check is asked twice; the second answer picks the
			// object whose BunkerLinkedItem is read (null otherwise, a
			// fault: not reached, both answers being the same).
			if (object->WhatAmI() == AbstractType::Unit && object->WhatAmI() == AbstractType::Unit
				&& static_cast<TechnoClass const *>(object)->BunkerLinkedItem != nullptr) { // +0x2E4
				return 7;
			}
			return 64;
		}
		if (weaponType->MigAttackCursor) { // +0x13A
			if constexpr (Library::Points) {
				// LIBRARY Delta6 AirstrikeTargets=, AllowAirstrike= (Phobos 0.5).
				int const eligible = Library::Delta6::Airstrike_Cursor(weaponType->Warhead, object);
				if (eligible >= 0) {
					return eligible != 0 ? 71 : 5;
				}
			}
			// LIBRARY Delta4 AllowAirstrike= (Phobos 0.4).
			if (object->WhatAmI() == AbstractType::Building
				&& (Library::Points ? Library::Delta4::Allows_Airstrike(building->Type) : building->Type->CanC4)
				&& !building->Type->InvisibleInGame) {
				return 71;
			}
			return 5;
		}
	}

	// An Ivan's bomb.
	if (Owner->IsControlledByCurrentPlayer() && action == 5 && Type->Ivan) { // +0xEAE
		if (object->GetType()->Bombable && object->AttachedBomb == nullptr) { // slot 34, +0x22E; +0x38
			return 53;
		}
		return 54;
	}

	// A deployed Deployer.
	if (Owner->IsControlledByCurrentPlayer() && Type->Deployer && IsDeploySequence(SequenceAnim)) {
		if (action == 1) {
			return 2;
		}
		if (action == 5) {
			if (!Type->DeployFire || !IsCloseEnough(other, SelectWeapon(nullptr))) { // +0x6AC; slots 185, 234
				return 2;
			}
		} else if (action == 4) {
			if (!Planning::AllowsAction(action) || Type->UndeployDelay > -1) { // 0x637DB0; +0x6C4
				return 30;
			}
		}
	}

	// Self: deploy or undeploy; the passenger check after it.
	bool askPassenger = true;
	if (action == 4) {
		if (Owner->IsControlledByCurrentPlayer() && Type->Deployer && Type->UndeployDelay > -1
			&& SequenceAnim == Sequence::Undeploy) {
			return 30;
		}
		if (!Planning::AllowsAction(4)) {
			action = 30;
		} else if (!Owner->IsControlledByCurrentPlayer()) {
			action = 0;
		} else if (GetDeployWeapon()->WeaponType != nullptr && GetDeployWeapon()->WeaponType->AreaFire) { // slot 252, asked twice; +0x150
			action = 52;
		} else if (!Type->Deployer) {
			action = 0;
		}
	} else if (action == 31) {
		askPassenger = false;
	}

	// Into an allied transport that has room for passengers.
	if (askPassenger && Owner->IsAlliedWith(object) && Owner->IsControlledByCurrentPlayer()
		&& AbstractClass::AsTechno(other) != nullptr && !object->IsBeingWarpedOut() && !object->IsWarpingIn() // slot 118
		&& action != 5 && action != 26) {
		TechnoTypeClass const * const technoType = object->GetTechnoType();
		if (technoType != nullptr && technoType->Passengers > 0 && IsControllable()) { // slot 40
			if (Type->BalloonHover) { // +0xD6A
				action = 31;
			} else {
				bool full = false; // NoEnter without asking
				if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
					FootClass const * const foot = static_cast<FootClass const *>(object);
					if (foot->Team != nullptr && !foot->Team->Type->Loadable) { // +0x5D4, +0x24, +0xA4
						full = true;
					} else {
						// The executable raises a COM error (0x7DC720 with
						// E_POINTER) for a missing locomotor (+0x674): FIX
						// InfantryNullLocomotor, not moving.
						full = (!Fixes::Enabled || foot->Locomotor != nullptr) && foot->Locomotor->Is_Moving(); // ILocomotion slot 4
					}
				}
				if (full) {
					action = 31;
				} else {
					RadioCommand const answer = self->SendCommand(RadioCommand::QueryCanEnter, // slot 158
						static_cast<TechnoClass *>(other));
					if (answer == RadioCommand::AnswerPositive) {
						action = 3;
					} else if (answer == RadioCommand::AnswerNegative) {
						action = 31;
					}
				}
			}
		}
	}

	// An infiltrator's Attack: an engineer captures, a spy walks in.
	if (Owner->IsControlledByCurrentPlayer() && Type->Infiltrate) { // +0xEBE
		if constexpr (Library::Points) {
			// LIBRARY Gamma4 spying on allied buildings (Ares 0.4): no
			// order into one.
			if (action == 5 && Library::Gamma4::Spy_Refused(this, object)) {
				action = 0;
			}
		}
		if (action == 5) {
			bool const enemyBuilding = !Owner->IsAlliedWith(object) && object->WhatAmI() == AbstractType::Building;
			// LIBRARY Gamma7 Saboteur= (Ares 0.A): a saboteur's target.
			bool const engineerTarget = Library::Points ? Library::Gamma7::Infiltrator_Target(this, enemyBuilding ? building : nullptr)
				: !Type->Agent && enemyBuilding && building->Type->Capturable; // +0xEC4
			bool const spyTarget = Type->Agent && !Owner->IsAlliedWith(object)
				&& object->WhatAmI() == AbstractType::Building && building->Type->Spyable; // +0x1576
			if (engineerTarget || spyTarget) {
				action = 9;
				if (object->WhatAmI() == AbstractType::Building) {
					// Quirk kept: the cells around the footprint are searched
					// for one in this soldier's movement zone, and the answer
					// is never used: the action is Capture either way.
					CoordStruct where;
					object->GetCoords(&where); // slot 18
					CellStruct const centre{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
					CellStruct mine;
					MovementZone const zone = static_cast<MovementZone>(Type->MovementZone); // +0x5B4
					int const ownZone = MapClass::Instance.GetMovementZoneType(*GetMapCoordsAgain(&mine), zone, // slot 112; 0x56D230
						OnBridge); // +0x8C
					CellStruct const * offsets = building->Type->GetFoundationData(false); // BuildingTypeClass slot 36
					bool found = false;
					while (!(offsets->X == 0x7FFF && offsets->Y == 0x7FFF) && !found) {
						short const x = static_cast<short>(centre.X + offsets->X);
						short const y = static_cast<short>(centre.Y + offsets->Y);
						++offsets;
						for (int i = 0; i < 8; ++i) {
							CellStruct const around{static_cast<short>(Unsorted::AdjacentCell[i & 7].X + x), // 0x89F688
								static_cast<short>(Unsorted::AdjacentCell[i & 7].Y + y)};
							if (MapClass::Instance.GetMovementZoneType(around, zone, false) == ownZone) {
								found = true;
								break;
							}
						}
					}
				}
			} else if (!IsArmed()) { // slot 171
				action = 0;
			} else if (!IsArmed()) { // asked again
				action = 59;
			}
		}
	} else if (action == 5) {
		if (!IsArmed()) {
			action = 59;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma6 (Ares 0.6): an Ivan at a friend's Grinder is
		// answered as any soldier (force fire still plants).
		action = Library::Gamma6::Ivan_Grinder_Action(this, object, action, forceFire);
	}
	// A Grinding building of the player's: in for cash; another's: no.
	if (action == 7 && object->WhatAmI() == AbstractType::Building && Owner->IsControlledByCurrentPlayer()
		&& !object->IsStrange() && building->Type->Grinding) {
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): NoEnter at one that does not take
			// soldiers, or that Grinding.AllowOwner=, .AllowAllies=,
			// .AllowTypes=, .DisallowTypes= keep out.
			int const grind = Library::Delta3::Grinder_Action(building, this);
			if (grind >= 0) {
				return grind;
			}
		}
		return object->GetOwningHouse() == HouseClass::CurrentPlayer ? 11 : 31; // slot 15; 0xA83D4C
	}

	// Nothing for a soldier of the player's: NoMove, if it takes orders.
	if (Owner->IsControlledByCurrentPlayer() && action == 0) {
		if (!IsControllable()) {
			return 0;
		}
		action = 2;
	} else if (action != 2) {
		if (action == 5 && object->GetType()->Immune) { // +0x233
			return 2;
		}
		return action;
	}
	// NoMove over something disguised, with no house to show, as an
	// overlay: Move.
	if (object->IsDisguised() && object->GetDisguiseHouse(true) == nullptr) { // slots 49, 52
		// The disguise is asked through the answer unchecked.
		ObjectTypeClass const * const disguise = object->GetDisguise(true); // slot 51
		bool asked = true;
		if constexpr (Fixes::Enabled) {
			// FIX InfantryMouseNullDisguise: the executable asks a null
			// disguise what it is (a fault); this takes it as no overlay.
			asked = disguise != nullptr;
		}
		if (asked && disguise->WhatAmI() == AbstractType::OverlayType) {
			return 1;
		}
	}
	return action;
}

// gamemd 0x51F800 InfantryClass::MouseOverCell(CellStruct const *, bool, bool) const
int InfantryClass::MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const
{
	if (!Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return 0;
	}
	InfantryClass * const self = const_cast<InfantryClass *>(this);
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int action = FootClass::MouseOverCell(cell, checkFog, ignoreForce); // 0x4DDDE0
	// The last step of every answer but the tunnel's: nothing to do for a
	// controllable soldier of the player's (not a jumpjet) is NoMove.
	auto last = [&](int answer) {
		if (Owner->IsControlledByCurrentPlayer() && answer == 0 && !Type->JumpJet && IsControllable()) { // slot 40
			answer = 2;
		}
		return answer;
	};
	// A healer (negative combat damage) of the player's: GuardArea for Attack.
	if (self->CombatDamage(-1) < 0 && Owner->IsControlledByCurrentPlayer() && action == 5) { // 0x6F3970
		action = 0x1A;
	}
	// A jumpjet soldier neither moves nor fails to move at a tunnel mouth
	// or near a tunnel: no action.
	if (Type->JumpJet && (action == 1 || action == 2)) { // +0x6C0; +0xD94
		if (map.GetCellAt(*cell)->IsAtTunnelMouth() || map.GetCellAt(*cell)->IsNearTunnel()) { // 0x5657A0; 0x484AE0, 0x484D60
			action = 0;
		}
	}
	bool deployed = false;
	if (Owner->IsControlledByCurrentPlayer() && Type->Deployer) { // +0xEC8
		Sequence const now = SequenceAnim; // +0x6C4
		deployed = now == Sequence::Deploy || now == Sequence::Deployed || now == Sequence::DeployedFire
			|| now == Sequence::DeployedIdle;
	}
	if (deployed && (action == 1 || action == 5)) {
		// A deployed soldier does not move (NoMove) and fires only as a
		// DeployFire type at a cell its weapon reaches (the middle of the
		// cell on the ground); other answers stay.
		bool fires = false;
		if (action == 5 && Type->DeployFire) { // +0x6AC
			int const weapon = SelectWeapon(nullptr); // slot 185
			CoordStruct const middle{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
			fires = IsCloseEnough3D(&middle, weapon); // slot 89
		}
		if (!fires) {
			action = 2;
		}
	} else if (action == 1 && map.GetCellAt(*cell)->Tile_Is_Tunnel()) { // 0x484AB0
		// Into a tunnel: 0x23 when the soldier may enter it, else 0x24.
		return map.GetCellAt(*cell)->CanEnterTunnel(this) ? 0x23 : 0x24; // 0x484F10
	}

	// Under the fog (the scenario's FogOfWar, with `checkFog`): the first
	// fogged building of the cell (its flag at +0x74 set) and the type of
	// its first picture. When none is found the scan leaves its last
	// entry, which only matters with a type.
	CellClass * const target = map.GetCellAt(*cell);
	FoggedObjectClass * fogged = nullptr;
	BuildingTypeClass * foggedType = nullptr;
	if ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 && checkFog // 0xA8B230 +0x00
		&& target->FoggedObjects != nullptr) { // +0x28
		DynamicVectorClass<FoggedObjectClass *> const & list = *target->FoggedObjects;
		for (int i = 0; i < list.Count; ++i) {
			FoggedObjectClass * const entry = list.Items[i];
			if (entry->unknown_74 && entry->CoveredType == AbstractType::Building) { // +0x74, +0x30
				fogged = entry;
				// The first picture (DrawRecords.Items, +0x60) is read
				// without a look at the count.
				bool pictured = true;
				if constexpr (Fixes::Enabled) {
					// FIX InfantryFoggedNoRecord: the executable reads the
					// first picture of a fogged building that has none (an
					// empty vector's items: null or stale); this counts it as
					// having no type.
					pictured = entry->DrawRecords.Count > 0;
				}
				if (pictured) {
					foggedType = static_cast<BuildingTypeClass *>(entry->DrawRecords.Items[0].Type);
				}
				break;
			}
		}
	}
	if (Type->Engineer && foggedType != nullptr && Owner->IsControlledByCurrentPlayer()) { // +0xEC3
		if (foggedType->BridgeRepairHut) { // +0x16B6
			// GRepair (0x1D) when the hut's bridge is down, else NoGRepair
			// (0x20). Quirk kept: FoggedObjectClass does not override
			// slot 18 (its entry is AbstractClass's 0x4104C0), so the
			// position is (0, 0, 0) and the bridge looked for is the one
			// near cell (0, 0), not the hut's.
			CoordStruct buffer;
			CoordStruct const & where = *fogged->GetCoords(&buffer); // slot 18
			CellStruct const hut{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
			action = map.IsLinkedBridgeDestroyed(hut) ? 0x1D : 0x20; // 0x587410
			return last(action);
		}
		if (foggedType->Repairable) { // +0xCCC
			action = 9;
			return last(action);
		}
	}
	if (action == 5 && !IsArmed()) { // slot 171
		action = 0x3B;
	}
	return last(action);
}
