#include "unit/unitclass.h"

#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma10.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "parasite/parasiteclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

// One of eight directions from a facing's 16 bits (the executable reads
// the DirStruct as 32 bits; only bits 12..15 reach the answer).
int Direction8(unsigned raw)
{
	return static_cast<int>((((raw & 0xFFFF) >> 12) + 1) >> 1) & 7;
}

// atan2(y, x) turned into a facing's 16 bits: less pi / 2 (0x7E2820),
// times -65536 / (2 pi) (0x7E2818), truncated (0x7C5F00). The integer
// differences are exact in double.
unsigned short FacingRaw(double y, double x)
{
	double const angle = Math::atan2(y, x); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

// Whether a tube at a cell runs across `face`: its exit face 3 to 5
// steps away (the executable's absolute difference, not taken modulo 8).
bool TubeCrosses(TubeClass const * tube, int face, int facing)
{
	if (tube == nullptr) {
		return false;
	}
	int difference = face - tube->ExitFace; // +0x2C
	if (difference < 0) {
		difference = -difference;
	}
	return difference > 2 && difference < 6 && facing != -1;
}

} // namespace

// gamemd 0x73F0A0 UnitClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int UnitClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
{
	CellClass * const cell = destination;
	int const face = static_cast<int>(facing);

	// The bridge flag: a bridge head cell with no level, or one more than
	// a level away from the cell's (vt_entry_1B0 may change it).
	bool onBridge = false;
	if ((cell->Flags & 0x100) != 0) { // +0x140 BridgeHead
		if (level == -1) {
			onBridge = true;
		} else {
			int difference = level - cell->Level; // +0x11B
			if (difference < 0) {
				difference = -difference;
			}
			onBridge = difference > 1;
		}
	}
	unsigned char occupation = static_cast<unsigned char>(cell->OccupationFlags); // +0x124
	bool vehicleBit = ((cell->OccupationFlags >> 5) & 1) != 0;
	int infantryOwner = cell->InfantryOwnerIndex; // +0x54
	TubeClass * const tube = cell->GetTunnel(); // 0x484F20

	// A type restricted to one kind of ground: in a tunnel only the
	// middle cell of a 3-by-1 (or 1-by-3) tunnel tile; elsewhere only that
	// ground, or a bridge's ramp overlay (0xED, 0xEE) at another level.
	LandType const restricted = Type->MovementRestrictedTo; // +0x6C4; +0xDFC
	if (static_cast<int>(restricted) != -1) {
		LandType const land = cell->Land; // +0xEC
		if (land == LandType::Tunnel) {
			IsometricTileTypeClass const * const tile = IsometricTileTypeClass::Array.Items[cell->IsoTileTypeIndex]; // 0xA8ED2C; +0x38
			int const across = tile->CellsAcross; // +0x2E4
			int const down = tile->CellsDown;     // +0x2E8
			if ((across == 5 && down == 3) || (across == 4 && down == 3)) {
				if (cell->SubTileIndex != 2) { // +0x11A
					return 7;
				}
			} else if (across == 3 && (down == 4 || down == 5)) {
				if (cell->SubTileIndex != 6) {
					return 7;
				}
			}
		}
		if (land != restricted && land != LandType::Tunnel) {
			int const overlay = cell->OverlayTypeIndex; // +0x44
			bool blocked = overlay < 0xED || overlay > 0xEE || level == cell->Level;
			if constexpr (Library::Points) {
				// LIBRARY Alpha2 TrainBridgeSet (1.05): over a rail bridge as
				// over a wood one.
				blocked = blocked && !(Library::Alpha2::Is_Rail_Overlay(overlay) && level != cell->Level);
			}
			if (blocked) {
				return 7;
			}
		}
	}

	// Into a tube (face 8): free when the cell has a tube with an exit.
	if (face == 8) {
		if (tube == nullptr) {
			return 7;
		}
		CellStruct const exit = tube->ExitCell; // +0x28
		if (exit.X == 0 && exit.Y == 0) {
			return 7;
		}
		return 0;
	}
	// Across a tube's mouth, here or in the cell behind.
	if (TubeCrosses(tube, face, face)) {
		return 7;
	}
	int const back = (face - 4) & 7;
	TubeClass const * const behind = cell->GetNeighbourCell(static_cast<FacingType>(back))->GetTunnel(); // 0x481810; 0x484F20
	if (TubeCrosses(behind, back, face)) {
		return 7;
	}

	int const bridge = vt_entry_1B0(cell, facing, &level, &onBridge, source); // slot 108
	if (bridge == 7) {
		return 7;
	}
	// On top of the bridge: its own occupation bits and infantry house.
	if (level != -1 && (cell->Flags & 0x100) != 0 && level == cell->Level + 4) {
		occupation = static_cast<unsigned char>(cell->AltOccupationFlags); // +0x128
		vehicleBit = ((cell->AltOccupationFlags >> 5) & 1) != 0;
		infantryOwner = cell->AltInfantryOwnerIndex; // +0x58
	}

	// Out of the usable map while in the playfield.
	if (Unsorted::ScenarioInit == 0 && !MapClass::Instance.IsWithinUsableArea(cell, true) // 0xA8E7AC; 0x578540
		&& !vt_entry_320() && IsInPlayfield) { // slot 200; +0x3D5
		return 7;
	}

	int result = FootClass::IsCellOccupied(cell, facing, level, source, alt); // 0x4D9C10
	if (result == 7) {
		return 7;
	}

	// The overlay: a computer's vehicle in a campaign leaves crates alone; a
	// wall is crushed (Crushable wall, Crusher type or ability 0x11; any
	// wall for a CrusherAll movement zone) or shot (armed, weapon 0's
	// warhead Wall, or Wood against an armor 6 wall).
	if (cell->OverlayTypeIndex != -1) {
		OverlayTypeClass const * const overlay = OverlayTypeClass::ArrayItems[cell->OverlayTypeIndex]; // 0xA83D84
		if (overlay->Crate && !Owner->IsControlledByHuman() && SessionClass::Instance.GameMode == 0) { // +0x2AA; 0x50B730; 0xA8B238
			return 7;
		}
		if (overlay->Wall) { // +0x2A8
			bool const crushes = (overlay->Crushable && (Type->Crusher || HasAbility(0x11))) // +0x22D; +0xD28; 0x70D0D0
				|| (overlay->Wall && Type->MovementZone == 0xC); // +0x5B4 CrusherAll
			if (crushes) {
				if (Owner->IsAlliedWith(cell->WallOwnerIndex)) { // +0x50; 0x4F9A10
					if (result < 4) {
						result = 4;
					}
				}
			} else {
				if (!IsArmed()) { // slot 171
					return 7;
				}
				WeaponTypeClass const * const weapon = const_cast<UnitClass *>(this)->GetWeapon(0)->WeaponType; // slot 254
				if constexpr (Fixes::Enabled) {
					// FIX UnitCellWallWeapon: the executable reads the warhead
					// of weapon 0's type unchecked (through null for a missing
					// type or warhead); this lets the wall stop the vehicle.
					if (weapon == nullptr || weapon->Warhead == nullptr) {
						return 7;
					}
				}
				WarheadTypeClass const * const warhead = weapon->Warhead; // +0xAC
				if (!warhead->Wall && !(warhead->Wood && overlay->Armor == 6)) { // +0x144; +0x147; +0x9C
					return 7;
				}
				int const wanted = Owner->IsAlliedWith(cell->WallOwnerIndex) ? 4 : 5;
				if (result < wanted) {
					result = wanted;
				}
			}
		}
	}

	// The objects in the cell (on the bridge with the bridge flag).
	bool enemyCrushable = false;
	ObjectClass * object = onBridge ? cell->AltObject : cell->FirstObject; // +0xE8; +0xE4
	for (; object != nullptr; object = object->NextObject) { // +0x30
		if (object == this) {
			occupation &= 0xDF;
			vehicleBit = false;
			continue;
		}
		// A parasite's victim standing on the object's cell.
		if (ParasiteImUsing != nullptr && ParasiteImUsing->Victim != nullptr) { // +0x69C; +0x28
			CellStruct victimBuffer;
			CellStruct objectBuffer;
			CellStruct const * const victimCell = ParasiteImUsing->Victim->GetMapCoords(&victimBuffer); // slot 110
			CellStruct const * const objectCell = object->GetMapCoords(&objectBuffer);
			if (objectCell->X == victimCell->X && objectCell->Y == victimCell->Y) {
				return 0;
			}
		}
		TechnoClass * const techno = (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 // +0x14
			? static_cast<TechnoClass *>(object) : nullptr;
		if (ContainsLink(techno) && object->WhatAmI() == AbstractType::Building // 0x65AD50; slot 11
			&& !static_cast<BuildingClass *>(object)->BlocksCell(cell)) { // 0x458A00
			continue;
		}
		if (Type->SmallVisceroid && object->WhatAmI() == AbstractType::Unit // +0xE18
			&& static_cast<UnitClass *>(object)->Type->SmallVisceroid) {
			return 0;
		}
		if (object->WhatAmI() == AbstractType::Building) {
			BuildingClass * const building = static_cast<BuildingClass *>(object);
			BuildingTypeClass const * const buildingType = building->Type; // +0x520
			if (GetCurrentMission() == Mission::Enter && Destination == object // slot 97; +0x5A4
				// LIBRARY Gamma10 (Ares 0.E): a tunnel entrance as an absorber.
				&& (Library::Points ? (buildingType->UnitAbsorb || Library::Gamma10::Is_Tunnel(building))
					: buildingType->UnitAbsorb)
				&& !building->IsBeingWarpedOut()) { // +0x16AE; slot 117
				return 0;
			}
			if (GetCurrentMission() == Mission::Eaten && Destination == object
				&& buildingType->Grinding && !building->IsBeingWarpedOut()) { // +0x16AD
				return 0;
			}
			if (buildingType->Grinding) {
				// The grinder on the cell the vehicle stands on.
				CoordStruct buffer;
				CoordStruct const * const here = GetCoords(&buffer); // slot 18
				CellStruct const at{static_cast<short>(here->X / 256), static_cast<short>(here->Y / 256)};
				for (ObjectClass * other = MapClass::Instance.GetCellAt(at)->FirstObject; other != nullptr; other = other->NextObject) { // 0x5657A0
					if (other == object) {
						return 0;
					}
				}
			}
			if constexpr (Library::Points) {
				// LIBRARY Gamma6 IsPassable= (Ares 0.7): driven over.
				if (Library::Gamma6::Is_Passable(building)) {
					continue;
				}
				// LIBRARY Gamma9 blocking enemy refineries and war factories
				// (Ares 0.D): their passable cells are not crossed.
				if (Library::Gamma9::Bars_Enemy(building, cell, Owner)) {
					return 7;
				}
				// LIBRARY Delta4 IsDestroyableObstacle= (Phobos 0.4): a wall
				// to a vehicle whose movement zone does not cross walls.
				if (Library::Delta4::Obstacle_Blocks(this, building, cell)) {
					return 7;
				}
			}
			if (buildingType->Gate) { // +0x16B7
				if (building->IsTraversable()) { // 0x4525F0
					continue;
				}
				if (building->Owner->IsAlliedWith(Owner)) { // 0x4F9A50
					if (result < 3) {
						result = 3;
					}
					continue;
				}
				if (!IsArmed()) { // slot 171
					return 7;
				}
				if (result < 5) {
					result = 5;
				}
				continue;
			}
			if ((buildingType->UnitRepair || buildingType->Bunker) // +0x16A9; +0x16AB
				&& cell->GetBuilding() == object && !building->BlocksCell(cell)) { // 0x47C520; 0x458A00
				continue;
			}
			if (buildingType->InvisibleInGame) { // +0x1701
				continue;
			}
			if (buildingType->LaserFence && (building->LaserFenceFrame == 0xC || building->LaserFenceFrame == 8)) { // +0x16BF; +0x618
				continue;
			}
			if (buildingType->FirestormWall) { // +0x16C0
				if (building->Owner->FirestormActive) { // +0x21C; +0x1FA
					return 7;
				}
				continue;
			}
			if (buildingType->Bib) { // +0x1570
				// Only the building's own bib cell east of here counts.
				CellStruct const east = cell->MapCoords + Unsorted::AdjacentCell[2]; // +0x24; 0x89F690
				if (MapClass::Instance.GetCellAt(east)->GetBuilding() != object) {
					continue;
				}
			}
		}
		if (GetCurrentMission() == Mission::Enter && Destination == object && object->WhatAmI() == AbstractType::Unit) {
			return 0;
		}
		if (GetCurrentMission() == Mission::Area_Guard && ArchiveTarget == object) { // +0x218
			return 7;
		}

		// Whether the object is a moving foot: a destination, a turn, or
		// its locomotor moving.
		FootClass * foot = nullptr;
		bool moving = false;
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
			foot = static_cast<FootClass *>(object);
			if (foot->Destination != nullptr || foot->PrimaryFacing.IsRotating()) { // +0x5A4; +0x388; 0x4C9480
				moving = true;
			} else {
				if constexpr (Fixes::Enabled) {
					// FIX UnitCellNoLocomotor: the executable raises a COM
					// error (0x7DC720, E_POINTER) for a missing locomotor,
					// here and for Will_Jump_Tracks below; this takes the
					// object as not moving and not jumping tracks.
					if (foot->Locomotor == nullptr) {
						moving = false;
						goto asked;
					}
				}
				if (foot->Locomotor == nullptr) { // +0x674
					ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
				}
				moving = foot->Locomotor->Is_Moving(); // ILocomotion slot 4
			asked:;
			}
		}

		if (Owner->IsAlliedWith(object)) { // 0x4F9A90
			if (!moving) {
				if (object->WhatAmI() == AbstractType::Building) {
					return 7;
				}
				if (result < 6) {
					result = 6;
				}
				continue;
			}
			// A friend moving head-on toward this vehicle (its reversed
			// facing this one's), ahead of it within 512 leptons, blocks.
			int const mine = Direction8(PrimaryFacing.Current().Raw); // +0x388; 0x4C93D0
			int const theirsBack = Direction8(static_cast<unsigned short>(foot->PrimaryFacing.Current().Raw + 0x7FFF));
			unsigned short const toward = FacingRaw(
				static_cast<double>(Location.Y) - static_cast<double>(foot->Location.Y), // +0x9C
				static_cast<double>(foot->Location.X) - static_cast<double>(Location.X));
			if (mine == theirsBack) {
				CoordStruct theirBuffer;
				CoordStruct myBuffer;
				CoordStruct const * const theirs = foot->GetCoords(&theirBuffer); // slot 18
				CoordStruct const * const ours = GetCoords(&myBuffer);
				// The squares (X, then Z, then Y) are exact in a double for map
				// coordinates, and so is their sum.
				double const dx = static_cast<double>(ours->X - theirs->X);
				double const dy = static_cast<double>(ours->Y - theirs->Y);
				double const dz = static_cast<double>(ours->Z - theirs->Z);
				int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)); // 0x4CAC40, 0x7C5F00
				if (distance <= 0x1FF && Direction8(toward) == mine) {
					return 7;
				}
			}
			if (!foot->FrozenStill || foot->WhatAmI() == AbstractType::Infantry) { // +0x6B6
				if constexpr (Fixes::Enabled) {
					if (foot->Locomotor == nullptr) { // FIX UnitCellNoLocomotor (as above)
						continue;
					}
				}
				if (foot->Locomotor == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
				}
				if (!foot->Locomotor->Will_Jump_Tracks()) { // ILocomotion slot 41
					continue;
				}
			}
			if (result < 2) {
				result = 2;
			}
			continue;
		}

		if constexpr (Library::Points) {
			// LIBRARY Delta3 IsPassable= (Phobos 0.3): a terrain object to
			// drive through.
			if (Library::Delta3::Passable_Terrain(object)) {
				continue;
			}
		}
		// An enemy: a cloaked one is only a hint; a crushable one is noted.
		TechnoClass const * const asTechno = AbstractClass::AsTechno(object); // 0x40DD20
		if (asTechno != nullptr && asTechno->CloakState == 2) { // +0x220 cloaked
			if (result < 1) {
				result = 1;
			}
			continue;
		}
		if ((Type->Crusher || HasAbility(0x11)) && object->IsCrushable(this)) { // 0x5F6CD0
			// The same question again (the house is not allied here).
			if (!Owner->IsAlliedWith(object)) {
				enemyCrushable = true;
			}
			continue;
		}
		if (const_cast<UnitClass *>(this)->GetWeapon(0)->WeaponType == nullptr && !Type->IsTrain) { // +0xC94
			return 7;
		}
		AbstractType const kind = object->WhatAmI();
		if (kind == AbstractType::Building) {
			if (static_cast<BuildingClass *>(object)->Type->BridgeRepairHut) { // +0x16B6
				return 7;
			}
		} else if (kind == AbstractType::Terrain) {
			// A tree: only a Wood warhead of the weapon chosen against it.
			WeaponTypeClass const * const weapon = const_cast<UnitClass *>(this)->GetWeapon(SelectWeapon(object))->WeaponType; // slot 185
			if (weapon == nullptr || weapon->Warhead == nullptr || !weapon->Warhead->Wood) {
				return 7;
			}
		}
		if (result < 5) {
			result = 5;
		}
	}

	// Ground this vehicle's speed type cannot move on at all.
	if (!onBridge && GroundType::Array[static_cast<int>(cell->Land)].Cost[Type->SpeedType] == 0.0f) { // 0x89EA40; +0x67C
		return 7;
	}
	if (result != 0) {
		return result;
	}
	if (enemyCrushable) {
		if (!vehicleBit) {
			return 0;
		}
		ObjectClass * const unit = cell->GetUnit(false); // 0x47EBA0
		if (unit != nullptr && cell->GetUnit(false)->IsCrushable(this)) {
			return 0;
		}
		return 2;
	}
	if ((occupation & 0x3F) == 0) {
		return 0;
	}
	if (vehicleBit || (infantryOwner != -1 && Owner->IsAlliedWith(infantryOwner))) { // 0x4F9A10
		return 2;
	}
	if (Type->Crusher || HasAbility(0x11)) {
		return 0;
	}
	if (Type->IsTrain) {
		return 5;
	}
	WeaponTypeClass const * const weapon = const_cast<UnitClass *>(this)->GetWeapon(0)->WeaponType;
	// A missing weapon type answers 7; the projectile is read unchecked.
	if (weapon == nullptr) {
		return 7;
	}
	if constexpr (Fixes::Enabled) {
		// FIX UnitCellNullProjectile: the executable reads AG of weapon 0's
		// projectile unchecked (through null for a weapon without one);
		// this answers 7 for it.
		if (weapon->Projectile == nullptr) {
			return 7;
		}
	}
	if (weapon->Projectile->AG) { // +0xA0; +0x2A5
		return 5;
	}
	return 7;
}
