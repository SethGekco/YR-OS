#include "unit/unitclass.h"

#include "library/beta4.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma3.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

// The cursor's answers are Action values as ints (YRpp's names): None 0,
// Move 1, NoMove 2, Enter 3, Self_Deploy 4, Attack 5, Harvest 6,
// Select 7, ToggleSelect 8, Repair 11, GuardArea 26, GRepair 29,
// NoDeploy 30, NoEnter 31, EnterTunnel 35, NoEnterTunnel 36,
// AttackSupport 59.

// gamemd 0x7404B0 UnitClass::MouseOverCell(CellStruct const *, bool, bool) const
int UnitClass::MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const
{
	if (!Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return 0;
	}
	CellClass * const target = MapClass::Instance.GetCellAt(*cell); // 0x5657A0
	int action = FootClass::MouseOverCell(cell, checkFog, ignoreForce); // 0x4DDDE0
	if (const_cast<UnitClass *>(this)->CombatDamage(-1) < 0 && Owner->IsControlledByCurrentPlayer() && action == 5) { // 0x6F3970
		action = 0x3B;
	}

	// Under fog the last fogged overlay's index (the count and the list
	// read once).
	int overlayIndex = -1;
	if (checkFog && (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 // 0xA8B230
		&& target->FoggedObjects != nullptr && target->FoggedObjects->Count > 0) { // +0x28
		int const count = target->FoggedObjects->Count;
		FoggedObjectClass * const * const items = target->FoggedObjects->Items;
		for (int i = 0; i < count; ++i) {
			if (items[i]->unknown_74 && items[i]->CoveredType == AbstractType::Overlay) { // +0x74, +0x30
				overlayIndex = items[i]->unknown_24; // +0x24
			}
		}
	}

	// The cell's middle on the floor, raised over a bridge head by the
	// unit code's copy of the bridge height (0xB1D0AC, one variable here).
	CoordStruct there{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
	there.Z = MapClass::Instance.GetZPos(there); // 0x578080
	if ((MapClass::Instance.GetTargetCell(Point2D{there.X, there.Y})->Flags // 0x565730; +0x140
			& static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		there.Z += Unsorted::BridgeHeight;
	}
	bool const shrouded = MapClass::Instance.IsLocationShrouded(there); // 0x586360

	if (action == 1) {
		if (!shrouded) {
			// Harvesting.
			OverlayTypeClass ** const overlays = OverlayTypeClass::Array.Items; // 0xA83D84
			LandType const land = target->Land; // +0xEC
			bool const fogOre = overlayIndex != -1 && overlays[overlayIndex]->Tiberium && checkFog; // +0x2A9
			if ((land == LandType::Tiberium || fogOre) && Type->Harvester) { // +0x6C4, +0xE0E
				return 6;
			}
			if ((land == LandType::Weeds
					|| (overlayIndex == 0x7E && target->OverlayData >= 0x30 && checkFog)) // +0x11E
				&& Type->Weeder) { // +0xE0F
				return 6;
			}
			if ((land == LandType::Tiberium || fogOre) && Type->ResourceDestination && Type->ResourceGatherer) { // +0x5ED, +0x5EC
				return 6;
			}
		}
		if (MapClass::Instance.GetCellAt(*cell)->Tile_Is_Tunnel()) { // 0x484AB0
			return MapClass::Instance.GetCellAt(*cell)->CanEnterTunnel(this) ? 0x23 : 0x24; // 0x484F10
		}
		if (Deployed || Deploying || Undeploying) { // +0x6E0, +0x6E1, +0x6E2
			action = 0;
		}
	}

	// LIBRARY Delta2 stationary vehicles (Phobos 0.2.1): as a deployed
	// simple deployer.
	if (Owner->IsControlledByCurrentPlayer()
		&& ((Type->IsSimpleDeployer && Deployed) || (Library::Points && Library::Delta2::Stationary(this)))) { // +0xE13
		// Quirk kept: Deployed has already turned Move into None above,
		// so this NoMove answer is never given.
		if (action == 1) {
			return 2;
		}
		if (action != 5) {
			return action;
		}
		if (!Type->DeployFire) { // +0x6AC
			return 2;
		}
		int const weaponIndex = SelectWeapon(nullptr); // slot 185
		CoordStruct const middle{cell->X * 256 + 128, cell->Y * 256 + 128, 0};
		if (!IsCloseEnough3D(&middle, weaponIndex)) { // slot 89
			return 2;
		}
	} else if (action != 5) {
		return action;
	}
	if (!vt_entry_310()) { // slot 196
		action = 0;
	}
	return action;
}

// gamemd 0x73FD50 UnitClass::MouseOverObject(ObjectClass const *, bool) const
int UnitClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	int action = FootClass::MouseOverObject(object, ignoreForce); // 0x4DDED0
	if (action == 8) {
		return 8;
	}
	UnitClass * const self = const_cast<UnitClass *>(this);
	ObjectClass * const other = const_cast<ObjectClass *>(object);

	bool decided = false;
	// A healer of the player's.
	if (self->CombatDamage(-1) < 0 && Owner->IsControlledByCurrentPlayer() && action != 4) { // 0x6F3970
		if (!Owner->IsAlliedWith(object)) { // 0x4F9A90
			action = 0;
			decided = true;
		} else if ((Library::Points ? Library::Gamma9::Heal_Kind(this, object, object->IsStrange()) : object->IsStrange())
			&& object != this && object->IsSurfaced() // slots 32, 31
			// LIBRARY Beta4 fix 37 (NPatch Extended): no Organic=yes vehicle.
			&& !(Library::Points && Library::Beta4::Organic_Unrepaired(object))) {
			// LIBRARY Gamma9 mechanics and ambulances (Ares 0.D): any techno
			// the warhead's Verses reach; Force Move passes the repair over;
			// Guard Area stays one.
			CoordStruct where;
			// LIBRARY Beta4 fix 36 (NPatch Extended): one on a pad too.
			if (object->WhatAmI() != AbstractType::Aircraft || (Library::Points && Library::Beta4::Repairs_On_Pads())
				|| MapClass::Instance.GetTargetCell(Point2D{object->GetCoords(&where)->X, where.Y})->GetBuilding() == nullptr) { // slot 18; 0x565730; 0x47C520
				if ((Library::Points ? !Library::Gamma9::Force_Move(ignoreForce) : true)
					&& object->GetHealthPercentage() < RulesClass::Instance->unknown_double_16F8) { // 0x5F5C60; +0x16F8
					action = 0x1D;
					decided = true;
				}
			}
		} else if (object->WhatAmI() != AbstractType::Building
			&& (Library::Points ? !Library::Gamma9::Guards(action) : true)) {
			action = 7;
			decided = true;
		}
	}

	if (!decided) {
		if (action == 5) {
			// Not active: crush it if it can be crushed, or select it.
			if (!IsActive()) { // slot 39
				if ((Type->Crusher || HasAbility(0x11)) && object->IsCrushable(this)) { // +0xD28; 0x70D0D0 (Crusher); 0x5F6CD0
					action = 1;
				} else {
					action = 7;
				}
			}
		} else if (action == 4) {
			bool askDeploy = true; // on to CanDeploySlashUnload while still Self_Deploy
			if (!Planning::AllowsAction(4)) { // 0x637DB0
				action = 0x1E;
				askDeploy = false;
			} else if (Type->DeploysInto != nullptr) { // +0x404
				// The building's corner: the vehicle's cell, moved one cell
				// up and left for a foundation wider or deeper than two.
				CoordStruct here;
				GetCoords(&here); // slot 18
				CellStruct corner{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
				if (Type->DeploysInto->GetFoundationWidth() > 2 || Type->DeploysInto->GetFoundationHeight(false) > 2) { // 0x45EC90, 0x45ECA0
					corner = corner + Unsorted::AdjacentCell[7]; // 0x89F6A4, word by word
				}
				// Lifted off the map for the question; without a locomotor
				// the executable raises E_POINTER (0x7DC720).
				// FIX UnitMouseNoLocomotor: the executable raises a COM error
				// (E_POINTER) for a missing locomotor, here and when asking
				// whether a transport is moving; this skips the locomotor's
				// marks and counts the transport as not moving.
				// LIBRARY Delta4 (Phobos 0.4): the cell's order kept, and the
				// occupation bits.
				if constexpr (Library::Points) {
					Library::Delta4::Cursor_Lift(self, true);
					Library::Delta4::Cursor_Marks(self, true);
				}
				self->Mark(MarkType::Up); // slot 73
				bool marks = true;
				if constexpr (Fixes::Enabled) {
					marks = Locomotor != nullptr;
				} else if (Locomotor == nullptr) { // +0x674
					ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
				}
				if (marks) {
					Locomotor->Mark_All_Occupation_Bits(MarkType::Up); // ILocomotion slot 39
				}
				if (!Type->DeploysInto->CanPlaceHere(&corner, nullptr)) { // slot 42
					action = 0x1E;
				}
				if (marks) {
					Locomotor->Mark_All_Occupation_Bits(MarkType::Down);
				}
				self->Mark(MarkType::Down);
				if constexpr (Library::Points) {
					Library::Delta4::Cursor_Marks(self, false);
					Library::Delta4::Cursor_Lift(self, false);
				}
			} else if (Type->IsSimpleDeployer) { // +0xE13
				// Straight on to CanDeploySlashUnload.
			} else if (Type->Passengers > 0 && BunkerLinkedItem == nullptr // +0x5E0; +0x2E4
				// LIBRARY Delta6 Deploy.SkipPassengerUnload=, Deploy.NoPassenger=
				// (Phobos 0.5): its other deploy's cursor.
				&& !(Library::Points && Library::Delta6::Skips_Passengers(this))) {
				if (Passengers.NumPassengers == 0) { // +0x114
					action = 0x1E;
					askDeploy = false;
				} else if (!OnBridge) { // +0x8C
					CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y}); // +0x9C; 0x565730
					FootClass const * const first = Passengers.GetFirstPassenger(); // 0x473450
					if (first != nullptr) {
						LandType const land = cell->Land; // +0xEC
						float const speed = GroundType::Array[static_cast<int>(land)].Cost[first->GetTechnoType()->SpeedType]; // 0x89EA40; +0x67C
						if (speed < 0.01 && cell->Land != LandType::Water) { // 0x7E3808
							action = 0x1E;
						}
					}
					if (Type->SpeedType != 3 && GetHeight() != 0) { // Amphibious; slot 114
						action = 0x1E;
						askDeploy = false;
					}
				}
			} else if (Type->DeployFire) { // +0x6AC
				action = 4;
			} else if (BunkerLinkedItem == nullptr) {
				action = 0;
				askDeploy = false;
			}
			if (askDeploy && action == 4 && !CanDeploySlashUnload()) { // slot 197
				action = 0x1E;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma3 (0.3): no deploy while phasing in after a
				// teleport, as the keyboard's.
				if (action == 4 && Library::Gamma3::Deploy_Refused(this)) {
					action = 0x1E;
				}
			}
		}
	}

	// Entering an allied building that takes the vehicle in.
	TechnoClass * const techno = object != nullptr && (object->AbstractFlags & static_cast<unsigned>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(other)
		: nullptr;
	if (action == 7 && Owner->IsControlledByCurrentPlayer() && techno != nullptr
		&& techno->Owner->IsAlliedWith(static_cast<ObjectClass const *>(this)) // +0x21C; 0x4F9A90
		&& !techno->IsBeingWarpedOut() && object->WhatAmI() == AbstractType::Building // slot 117
		&& self->SendCommand(RadioCommand::QueryCanEnter, techno) == RadioCommand::AnswerPositive) { // slot 158
		if (Type->MovementZone == 9) { // +0x5B4; Fly
			action = 0x1F;
			if constexpr (Library::Points) {
				// LIBRARY Delta4 (Phobos 0.4): a Fly harvester may go into a
				// refinery.
				if (Library::Delta4::Fly_Docks(this, object)) {
					action = 3;
				}
			}
		} else if (object != nullptr && static_cast<BuildingClass const *>(object)->Type->Grinding) { // +0x520, +0x16AD
			action = 0xB;
		} else {
			action = 3;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 (Phobos 0.3): NoEnter at a grinder that will not
		// take it.
		if (action == 7 && Owner->IsControlledByCurrentPlayer() && Library::Delta3::Grinder_Refuses(this, object)) {
			action = 31;
		}
	}
	// Moving onto an empty repair depot.
	if (Owner->IsControlledByCurrentPlayer() && action == 7 && object->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(object)->Type->UnitRepair // +0x16A9
		&& self->SendCommand(RadioCommand::QueryCanEnter, static_cast<TechnoClass *>(other)) == RadioCommand::AnswerPositive
		&& !static_cast<BuildingClass const *>(object)->HasAnyLink() // 0x65AE30
		&& static_cast<BuildingClass const *>(object)->Passengers.FirstPassenger == nullptr) { // +0x118
		action = 1;
	}

	bool transportCheck = true;
	if (Owner->IsControlledByCurrentPlayer() && action == 7) {
		// Moving into an empty bunker.
		if (object->WhatAmI() == AbstractType::Building && static_cast<BuildingClass const *>(object)->Type->Bunker // +0x16AB
			&& self->SendCommand(RadioCommand::QueryCanEnter, static_cast<TechnoClass *>(other)) == RadioCommand::AnswerPositive
			&& !static_cast<BuildingClass const *>(object)->HasAnyLink()
			&& static_cast<BuildingClass const *>(object)->Passengers.FirstPassenger == nullptr) {
			action = 1;
		}
	} else if (action == 5) {
		if (!IsArmed()) { // slot 171
			action = 0x3B;
		}
	} else if (action == 0x1F) {
		transportCheck = false;
	}

	// Boarding an allied transport.
	if (transportCheck && Owner->IsAlliedWith(object) && Owner->IsControlledByCurrentPlayer()
		&& !object->IsBeingWarpedOut() && !object->IsWarpingIn() // slots 117, 118
		&& AbstractClass::AsTechno(other) != nullptr // 0x40DD20
		&& action != 5 && action != 0x1D && action != 0x1A) {
		TechnoTypeClass const * const type = object->GetTechnoType(); // slot 33
		if (object != this && type != nullptr && type->Passengers > 0) {
			bool moving = false;
			if (object != nullptr && (object->AbstractFlags & static_cast<unsigned>(AbstractFlag::Foot)) != 0) {
				ILocomotion * const locomotor = static_cast<FootClass const *>(object)->Locomotor; // +0x674
				if constexpr (Fixes::Enabled) {
					moving = locomotor != nullptr && locomotor->Is_Moving(); // FIX UnitMouseNoLocomotor (as above)
				} else {
					if (locomotor == nullptr) {
						ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
					}
					moving = locomotor->Is_Moving(); // ILocomotion slot 4
				}
			}
			if (moving) {
				action = 0x1F;
			} else {
				RadioCommand const answer = self->SendCommand(RadioCommand::QueryCanEnter, static_cast<TechnoClass *>(other));
				if (answer == RadioCommand::AnswerPositive) {
					action = 3;
				} else if (answer == RadioCommand::AnswerNegative) {
					action = 0x1F;
				}
			}
		}
	}

	bool checkDisguise = false;
	bool checkSupport = false;
	// LIBRARY Delta2 stationary vehicles (Phobos 0.2.1): as a deployed
	// simple deployer.
	if (Owner->IsControlledByCurrentPlayer()
		&& ((Type->IsSimpleDeployer && Deployed) || (Library::Points && Library::Delta2::Stationary(this)))) { // +0xE13, +0x6E0
		if (action == 1) {
			action = 2;
			checkDisguise = true;
		} else if (action == 5) {
			if (!Type->DeployFire) { // +0x6AC
				return 2;
			}
			if (!IsCloseEnough(other, SelectWeapon(nullptr))) { // slots 185, 234
				return 2;
			}
			checkSupport = true;
		}
	}
	if (!checkDisguise && !checkSupport) {
		if (action == 0) {
			if (!Owner->IsControlledByCurrentPlayer() || !IsControllable()) { // slot 40
				return 0;
			}
			action = 2;
			checkDisguise = true;
		} else if (action == 5) {
			checkSupport = true;
		} else if (action == 2) {
			checkDisguise = true;
		} else {
			return action;
		}
	}
	if (checkSupport) {
		if (!vt_entry_310()) { // slot 196
			return 0;
		}
		if (object->GetType()->Immune) { // slot 34; +0x233
			action = 2;
		}
		return action;
	}
	// A disguise with no house that shows an overlay type: Move. The
	// executable asks the disguise unchecked; no disguise is no overlay
	// type here.
	if (object->IsDisguised() && object->GetDisguiseHouse(true) == nullptr) { // slots 49, 52
		ObjectTypeClass const * const disguise = object->GetDisguise(true); // slot 51
		if (disguise != nullptr && disguise->WhatAmI() == AbstractType::OverlayType) {
			return 1;
		}
	}
	return action;
}
