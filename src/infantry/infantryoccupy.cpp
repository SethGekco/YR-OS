// InfantryClass::IsCellOccupied (slot 107, wave 20b, lower range), read in
// the disassembly of 0x51BF90.
#include "infantry/infantryclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "parasite/parasiteclass.h"
#include "runtime/fixes.h"
#include "spawn/slavemanagerclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdlib>

namespace {

// The answers (YRpp's Move): free, a cloaked enemy, something moving, a
// closed allied gate, a friendly wall, an enemy in the way, something
// standing, no.
constexpr int MoveOK = 0;
constexpr int MoveCloak = 1;
constexpr int MoveMovingBlock = 2;
constexpr int MoveClosedGate = 3;
constexpr int MoveFriendlyDestroyable = 4;
constexpr int MoveDestroyable = 5;
constexpr int MoveTemporary = 6;
constexpr int MoveNo = 7;

// The worst of two answers (the cmp / jge / mov pairs).
int AtLeast(int answer, int floor)
{
	return answer < floor ? floor : answer;
}

// Whether a tube at a cell turns the soldier away: facing more than a
// quarter turn off its exit face (|facing - ExitFace| above 2 and below
// 6), unless no facing (-1) was asked.
bool TubeTurnsAway(TubeClass const * tube, int face, int facing)
{
	if (tube == nullptr) {
		return false;
	}
	int const off = std::abs(face - tube->ExitFace); // +0x2C
	return off > 2 && off < 6 && facing != -1;
}

// Whether a GroundType speed factor stops the soldier: fcomp with 0.0
// (0x7E1748) and C3, so equal or unordered.
bool Unwalkable(float cost)
{
	return !(cost < 0.0f || cost > 0.0f);
}

} // namespace

// gamemd 0x51BF90 InfantryClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int InfantryClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source,
	bool alt) const
{
	(void)alt; // not read
	InfantryClass * const self = const_cast<InfantryClass *>(this); // for the slots and calls that are not const
	unsigned const bridgeHead = static_cast<unsigned>(CellFlag::BridgeHead); // +0x140, 0x100

	// The bridge's chain: a bridge head asked about any level (-1), or one
	// more than a level away from the cell's own (cdq / xor / sub).
	bool onBridge = (destination->Flags & bridgeHead) != 0
		&& (level == -1 || std::abs(level - static_cast<int>(destination->Level)) > 1); // +0x11B
	// The ground's sub-cell bits (the low byte), its infantry owner and its
	// vehicle bit (0x20).
	unsigned char occupation = static_cast<unsigned char>(destination->OccupationFlags); // +0x124
	int ownerIndex = destination->InfantryOwnerIndex;                                     // +0x54
	bool vehicle = ((destination->OccupationFlags >> 5) & 1) != 0;

	int const face = static_cast<int>(facing);
	TubeClass const * const tube = destination->GetTunnel(); // 0x484F20
	if (face == 8) {
		// The way into a tunnel: only through a tube that leads somewhere.
		if (tube == nullptr) {
			return MoveNo;
		}
		if (tube->ExitCell.X == tube->EnterCell.X && tube->ExitCell.Y == tube->EnterCell.Y) { // +0x28, +0x24
			return MoveNo;
		}
		return MoveOK;
	}
	if (TubeTurnsAway(tube, face, face)) {
		return MoveNo;
	}
	// The cell it comes from (looked up even for facing -1).
	int const back = (face - 4) & 7;
	TubeClass const * const behind = destination->GetNeighbourCell(static_cast<FacingType>(back))->GetTunnel(); // 0x481810
	if (TubeTurnsAway(behind, back, face)) {
		return MoveNo;
	}
	if (level - static_cast<int>(destination->Level) > 4) {
		return MoveOK;
	}
	// The level step (slot 108); it may fill in `level` and the bridge
	// flag. Only its "no" is read.
	if (vt_entry_1B0(destination, facing, &level, &onBridge, source) == MoveNo) {
		return MoveNo;
	}
	// On the bridge (the bridge head's level plus 4): the bridge's bits,
	// owner and vehicle bit.
	if (level != -1 && (destination->Flags & bridgeHead) != 0 && level == static_cast<int>(destination->Level) + 4) {
		occupation = static_cast<unsigned char>(destination->AltOccupationFlags); // +0x128
		ownerIndex = destination->AltInfantryOwnerIndex;                         // +0x58
		vehicle = ((destination->AltOccupationFlags >> 5) & 1) != 0;
	}
	// In the playfield, the usable area unless it may leave.
	if (IsInPlayfield && Unsorted::ScenarioInit == 0 // +0x3D5; 0xA8E7AC
		&& !MapClass::Instance.IsWithinUsableArea(destination, true) && !vt_entry_320()) { // 0x578540; slot 200
		return MoveNo;
	}

	int worst = MoveOK;
	if (destination->OverlayTypeIndex != -1) { // +0x44
		OverlayTypeClass const * const overlay = OverlayTypeClass::ArrayItems[destination->OverlayTypeIndex]; // 0xA83D84
		if (overlay->Crate && !Owner->IsControlledByHuman()) { // +0x2AA; +0x21C; 0x50B730
			return MoveNo;
		}
		// A wall still standing (its damage stage is not the last).
		if (overlay->Wall && (destination->OverlayData >> 4) != overlay->DamageLevels) { // +0x2A8; +0x11E; +0x2A0
			if (!IsArmed()) { // slot 171
				return MoveNo;
			}
			// IsWallDestroyer reads the warhead through the weapon type,
			// which may be missing.
			WeaponTypeClass const * const weapon = self->GetWeapon(0)->WeaponType; // slot 254
			if constexpr (Fixes::Enabled) {
				// FIX InfantryWallNoWeapon: the executable asks a missing
				// primary weapon type (null) whether it destroys walls
				// (0x772AC0 reads its warhead through null); this counts
				// none as no wall destroyer.
				if (weapon == nullptr) {
					return MoveNo;
				}
			}
			if (!weapon->IsWallDestroyer()) { // 0x772AC0
				return MoveNo;
			}
			worst = Owner->IsAlliedWith(destination->WallOwnerIndex) ? MoveFriendlyDestroyable : MoveDestroyable; // +0x50; 0x4F9A10
		}
	}

	// The allied soldiers standing still in the cell.
	int standing = 0;
	for (ObjectClass * object = onBridge ? destination->AltObject : destination->FirstObject; object != nullptr; // +0xE8, +0xE4
		object = object->NextObject) { // +0x30
		if (object == this) {
			continue;
		}
		// The cell of the victim its parasite holds is free to it.
		if (ParasiteImUsing != nullptr && ParasiteImUsing->Victim != nullptr) { // +0x69C; +0x28
			CellStruct a;
			CellStruct b;
			CellStruct const * const victim = ParasiteImUsing->Victim->GetMapCoords(&a); // slot 110
			CellStruct const * const there = object->GetMapCoords(&b);
			if (there->X == victim->X && there->Y == victim->Y) {
				return MoveOK;
			}
		}
		// A slave at its miner's home cell: the miner does not count as a
		// vehicle there.
		if (SlaveOwner != nullptr && SlaveOwner->SlaveManager != nullptr && object == SlaveOwner // +0x2DC; +0x2D8
			&& SlaveOwner->SlaveManager->IsHomeCell(self, destination)) { // 0x6B0880
			vehicle = false;
			continue;
		}

		// A soldier on its way into something (Enter, Capture, Eaten,
		// Sabotage as a C4 type) or a guarding or patrolling Engineer may
		// stand where its destination or target is. The mission is asked
		// again for each compare.
		if (!object->IsBeingWarpedOut()) { // slot 117
			bool const entering = GetCurrentMission() == Mission::Enter || GetCurrentMission() == Mission::Capture // slot 97
				|| GetCurrentMission() == Mission::Eaten
				|| (GetCurrentMission() == Mission::Sabotage && Type->C4); // +0x6C0, +0xEC2
			bool const engineer = !entering
				&& (GetCurrentMission() == Mission::Area_Guard || GetCurrentMission() == Mission::Patrol
					|| GetCurrentMission() == Mission::Guard)
				&& Type->Engineer; // +0xEC3
			if (entering || engineer) {
				bool arrived = object == Destination; // +0x5A4
				if (!arrived) {
					CoordStruct const there = object->Location; // +0x9C
					arrived = MapClass::Instance.GetTargetCell(Point2D{there.X, there.Y}) == Destination // 0x565730
						|| object == Target; // +0x2B4
				}
				if (arrived) {
					if (object->IsIronCurtained()) { // slot 88
						return MoveNo;
					}
					if (IsTether || onBridge) { // +0x418
						return MoveOK;
					}
					float const cost = GroundType::Array[static_cast<int>(destination->Land)].Cost[Type->SpeedType]; // 0x89EA40; +0xEC; +0x67C
					return Unwalkable(cost) ? MoveNo : MoveOK;
				}
				// The building of the cell when it is what the soldier
				// heads for: this object is passed over.
				ObjectClass * const building = destination->GetBuilding(); // 0x47C520
				if (building != nullptr && object != building) {
					if (building == Destination) {
						continue;
					}
					CoordStruct at;
					CoordStruct const * const where = building->GetCoords(&at); // slot 18
					if (MapClass::Instance.GetTargetCell(Point2D{where->X, where->Y}) == Destination) {
						continue;
					}
					if (building == Target) {
						continue;
					}
				}
			}
		}

		// An Area_Guard soldier does not walk into the unit it guards.
		if (GetCurrentMission() == Mission::Area_Guard && ArchiveTarget == object // +0x218
			&& ArchiveTarget->WhatAmI() == AbstractType::Unit) { // slot 11
			return MoveNo;
		}
		// A vehicle thief may enter the strange object it is sent to,
		// unless that is a train.
		if (Type->VehicleThief && object->IsStrange() && Destination == object // +0xEC6; slot 32
			&& !object->GetTechnoType()->IsTrain) { // slot 33; +0xC94
			return MoveOK;
		}

		if (object->WhatAmI() == AbstractType::Building) {
			BuildingClass const * const building = static_cast<BuildingClass const *>(object);
			BuildingTypeClass const * const type = building->Type; // +0x520
			if (type->InvisibleInGame) { // +0x1701
				continue;
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 IsPassable= (Ares 0.7): walked over.
				if (Library::Gamma6::Is_Passable(building)) {
					continue;
				}
				// LIBRARY Delta4 IsDestroyableObstacle= (Phobos 0.4): a wall
				// to a soldier whose movement zone does not cross walls.
				if (Library::Delta4::Obstacle_Blocks(this, building, destination)) {
					return MoveNo;
				}
			}
			// A laser fence post standing open (frames 8 and 12).
			if (type->LaserFence && (building->LaserFenceFrame == 12 || building->LaserFenceFrame == 8)) { // +0x16BF; +0x618
				continue;
			}
			if (type->FirestormWall) { // +0x16C0
				if (building->Owner->FirestormActive) { // +0x21C; +0x1FA
					return MoveNo;
				}
				continue;
			}
			if (type->Gate) { // +0x16B7
				if (building->IsTraversable()) { // 0x4525F0
					continue;
				}
				if (building->Owner->IsAlliedWith(Owner)) { // 0x4F9A50
					worst = AtLeast(worst, MoveClosedGate);
					continue;
				}
				if (!IsArmed()) {
					return MoveNo;
				}
				worst = AtLeast(worst, MoveDestroyable);
				continue;
			}
			// Any other building: as anything else below.
		}

		if (GetCurrentMission() == Mission::Enter && object == Destination && IsTether) {
			return MoveOK;
		}
		if (!Owner->IsAlliedWith(object) && Unsorted::ScenarioInit == 0) { // 0x4F9A90
			// An enemy.
			TechnoClass const * const techno = AbstractClass::AsTechno(object); // 0x40DD70
			if (techno != nullptr && techno->CloakState == 2) { // +0x220: cloaked
				worst = AtLeast(worst, MoveCloak);
				continue;
			}
			AbstractType const kind = object->WhatAmI();
			if (self->CombatDamage(-1) <= 0 && kind != AbstractType::Terrain) { // 0x6F3970
				return MoveNo;
			}
			if (kind == AbstractType::Building) {
				if (static_cast<BuildingClass const *>(object)->Type->BridgeRepairHut) { // +0x16B6
					return MoveNo;
				}
				worst = AtLeast(worst, MoveDestroyable);
			} else if (kind == AbstractType::Infantry) {
				// A disguised soldier sets 6 outright (a plain store where
				// the others keep the worse answer; nothing worse than 6
				// can stand here, so the two agree).
				if (object->IsDisguisedAs(Owner)) { // slot 50
					worst = MoveTemporary;
				}
			} else if (kind != AbstractType::Terrain) {
				worst = AtLeast(worst, MoveDestroyable);
			}
			continue;
		}
		// A friend (or anything while the scenario is being set up).
		switch (object->WhatAmI()) {
		case AbstractType::Unit: {
			// The executable raises E_POINTER (0x7DC720) for a missing
			// locomotor (+0x674).
			// FIX InfantryNullLocomotor, such a unit counts as standing and
			// as not jumping tracks.
			FootClass const * const unit = static_cast<FootClass const *>(object);
			ILocomotion * const locomotor = unit->Locomotor;
			bool const held = !Fixes::Enabled || locomotor != nullptr;
			bool const moving = held && locomotor->Is_Moving(); // ILocomotion slot 4
			if (!moving && unit->Destination == nullptr) { // +0x5A4
				worst = AtLeast(worst, MoveTemporary);
				break;
			}
			if (!unit->FrozenStill // +0x6B6
				&& !(held && locomotor->Will_Jump_Tracks())) { // ILocomotion slot 41
				break;
			}
			worst = AtLeast(worst, MoveMovingBlock);
			break;
		}
		case AbstractType::Aircraft:
		case AbstractType::Building:
			return MoveNo;
		case AbstractType::Infantry: {
			// As for a unit (FIX InfantryNullLocomotor: no locomotor is
			// standing).
			ILocomotion * const locomotor = static_cast<FootClass const *>(object)->Locomotor;
			if ((Fixes::Enabled && locomotor == nullptr) || !locomotor->Is_Moving()) {
				++standing;
			}
			break;
		}
		default:
			break;
		}
	}

	if (!IsTether && !onBridge
		&& Unwalkable(GroundType::Array[static_cast<int>(destination->Land)].Cost[Type->SpeedType])) {
		return MoveNo;
	}
	if (worst == MoveOK && vehicle) {
		return MoveMovingBlock;
	}
	if (ownerIndex != -1) {
		if (Owner->IsAlliedWith(ownerIndex)) { // 0x4F9A10
			// All three outer positions (bits 2..4) taken by friends.
			if ((occupation & 0x1C) == 0x1C && worst < MoveMovingBlock) {
				return standing == 3 ? MoveTemporary : MoveMovingBlock;
			}
		} else {
			if (self->CombatDamage(-1) <= 0) {
				return MoveNo;
			}
			if (worst < MoveDestroyable) {
				return MoveDestroyable;
			}
		}
	}
	if (worst != MoveOK) {
		return worst;
	}
	return (occupation & 0x1C) == 0x1C ? MoveNo : MoveOK;
}
