#include "unit/unitclass.h"

#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

namespace {

bool IsZeroCell(CellStruct const & cell)
{
	// The file-static empty cell at 0xB1CFB8 (zero, never written).
	return cell.X == InitialValues::g_b1cfb8 && cell.Y == InitialValues::g_b1cfba;
}

// A position's cell: each coordinate divided by 256, rounded toward zero
// (cdq / and 0xFF / add / sar).
CellStruct CellOfCoords(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

CellStruct Offset(CellStruct const & cell, CellStruct const & by)
{
	return CellStruct{static_cast<short>(cell.X + by.X), static_cast<short>(cell.Y + by.Y)};
}

// The spiral GotoClearSpot walks: north (Y-), then south (Y+), then west
// and east along the row; a function-local table the executable fills on
// first use (0xB1D010 .. 0xB1D09C, flag bit 1 of 0xB1CF9D).
// gamemd 0x7393B0 UnitClass::GotoClearSpot ClearSpotOffsets exit routine (?)
constexpr short ClearSpotOffsets[36][2] = {
	{0, -1}, {0, -2}, {1, -2}, {-1, -2}, {0, -3}, {1, -3}, {-1, -3}, {2, -3}, {-2, -3},
	{0, -4}, {1, -4}, {-1, -4}, {2, -4}, {-2, -4},
	{0, 1}, {0, 2}, {1, 2}, {-1, 2}, {0, 3}, {1, 3}, {-1, 3}, {2, 3}, {-2, 3},
	{0, 4}, {1, 4}, {-1, 4}, {2, 4}, {-2, 4},
	{-1, 0}, {-2, 0}, {-3, 0}, {-4, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0},
};

// The animation the unit shows while (un)deploying: made on first need,
// following the unit and drawn with its house's palette; the unit's body
// animation runs over its frames.
void StartDeployAnimation(UnitClass * unit, bool reverse)
{
	if (unit->DeployAnim == nullptr) { // +0x130
		// 0x1C8 bytes, 0x421EA0. The original hands a failed allocation
		// on to SetOwnerObject (a fault); GameNew does not fail here.
		AnimClass * const anim = GameNew<AnimClass>(unit->Type->DeployingAnim, unit->Location, 0, 1, 0x600u, 0, reverse); // +0x6BC
		unit->DeployAnim = anim;
		anim->SetOwnerObject(unit); // 0x424B50
		// LIBRARY Delta3 DeployingAnim.UseUnitDrawer=no (Phobos 0.3): the
		// animation's own palette.
		if (!(Library::Points && !Library::Delta3::Deploy_Anim_Remapped(unit))) {
			anim->LightConvert = unit->GetRemapColour(); // slot 121; +0xD4
		}
	}
	AnimTypeClass * const type = unit->DeployAnim->Type; // +0xC8
	unit->Animation.Value = type->Start; // +0xF8; type +0x2B4
	int const rate = type->Rate;         // +0x2B0
	unit->Animation.Rate = rate;         // +0x10C
	unit->Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0x100
	// (+0x104, the clock word, takes an uninitialized stack word in the
	// original; left alone here.)
	unit->Animation.Timer.TimeLeft = rate; // +0x108
}

} // namespace

// gamemd 0x739AC0 UnitClass::Deploy()
void UnitClass::Deploy()
{
	if (!Type->IsSimpleDeployer) { // +0xE13
		return;
	}
	if (GetHeight() > 0 && !GetTechnoType()->DeployToLand) { // slot 114; slot 33, +0x6AD
		return;
	}
	if (Deployed) { // +0x6E0
		return;
	}
	if (!InAir && GetHeight() > 0) { // +0x134
		InAir = true;
	}
	if (Deploying && DeployAnim != nullptr) { // +0x6E1, +0x130
		AnimTypeClass * const type = DeployAnim->Type;
		if (Animation.Value >= type->End + type->Start - 1) { // +0x2C0, +0x2B4
			Deployed = true;
			Deploying = false;
			if constexpr (Library::Points) {
				// LIBRARY Delta4 Ammo.AddOnDeploy= (Phobos 0.4).
				Library::Delta4::Deploy_Ammo(this);
				// LIBRARY Gamma11 Convert.Deploy= (Ares 2.0).
				Library::Gamma11::Deploy_Converted(this);
				// LIBRARY Beta4 TrueConversion= (NPatch Extended).
				Library::Beta4::Deploy_Converted(this);
			}
		}
	} else if (!InAir) {
		// LIBRARY Delta6 DeployDir= (Phobos 0.5): turned to it first, with
		// or without a DeployingAnim= (-1: any way); -1 before Delta 6.
		// LIBRARY Beta4 DeployFacing= (NPatch Extended), when given.
		int const turn = Library::Points ? (Library::Beta4::Deploy_Facing(this) >= 0 ? Library::Beta4::Deploy_Turn(this)
																					   : Library::Delta6::Deploy_Turn(this))
										 : -1;
		if (turn == 1) {
			// Still turning: the deploy waits.
		} else if (Type->DeployingAnim == nullptr) { // +0x6BC
			Deployed = true;
			if constexpr (Library::Points) {
				// LIBRARY Delta4 Ammo.AddOnDeploy= (Phobos 0.4).
				Library::Delta4::Deploy_Ammo(this);
				// LIBRARY Gamma11 Convert.Deploy= (Ares 2.0).
				Library::Gamma11::Deploy_Converted(this);
				// LIBRARY Beta4 TrueConversion= (NPatch Extended).
				Library::Beta4::Deploy_Converted(this);
			}
		// LIBRARY Gamma11 DeployDir= (Ares 2.0): turned to it first; Delta3
		// DeployingAnim.AllowAnyDirection= (Phobos 0.3): not.
		} else if (turn == 0
				   || (Library::Points ? (Library::Delta3::Deploys_Any_Way(this)
											 || !Library::Gamma11::Turning_To_Deploy(this, RulesClass::Instance->DeployDir))
									   : true)) {
			StartDeployAnimation(this, false);
			Deploying = true;
		}
	}
	// Quirk kept: the sound plays on every call that gets this far (each
	// frame of the deploy). LIBRARY Delta3 (Phobos 0.3): once, deployed.
	// LIBRARY Beta4 (NPatch Extended): a TrueConversion= one's at the end.
	if (GetTechnoType()->DeploySound != -1
		&& (!Library::Points || (Library::Delta3::Deploy_Sound(Deployed) && Library::Beta4::Deploy_Sound(this)))) { // +0x56C
		CoordStruct const where = Location; // +0x9C
		VocClass::PlayAt(GetTechnoType()->DeploySound, where, nullptr); // 0x7509E0
	}
}

// gamemd 0x739CD0 UnitClass::Undeploy()
void UnitClass::Undeploy()
{
	if (!Deployed) { // +0x6E0
		return;
	}
	if (Undeploying && DeployAnim != nullptr) { // +0x6E2, +0x130
		AnimTypeClass * const type = DeployAnim->Type;
		if (Animation.Value >= type->End + type->Start - 2) { // +0x2C0, +0x2B4
			Deployed = false;
			Undeploying = false;
			if (GetTechnoType()->DeployToLand) { // slot 33, +0x6AD
				CellStruct cell;
				NearbyLocation(&cell, this); // 0x703590
				SetDestination(MapClass::Instance.GetCellAt(cell), true); // 0x5657A0; slot 288
			}
		}
	} else if (Type->DeployingAnim == nullptr) {
		Deployed = false;
	} else {
		// Played backwards; LIBRARY Delta3 DeployingAnim.ReverseForUndeploy=
		// (Phobos 0.3).
		StartDeployAnimation(this, Library::Points ? Library::Delta3::Undeploy_Reversed(this) : true);
		Undeploying = true;
	}
	if (IsDisguised()) { // slot 49
		ClearDisguise(); // slot 284
	}
	// LIBRARY Delta3 (Phobos 0.3): once, undeployed.
	if (GetTechnoType()->UndeploySound != -1 && (!Library::Points || Library::Delta3::Deploy_Sound(!Deployed))) { // +0x570
		CoordStruct const where = Location;
		VocClass::PlayAt(GetTechnoType()->UndeploySound, where, nullptr); // 0x7509E0
	}
}

// gamemd 0x738D30 UnitClass::GotoClearSpot()
bool UnitClass::GotoClearSpot()
{
	BuildingTypeClass * const deploysInto = Type->DeploysInto; // +0x404
	if (deploysInto == nullptr) {
		return true;
	}
	Mark(MarkType::Up); // slot 73, 0
	RulesClass * const rules = RulesClass::Instance;
	bool shipyard = false;
	for (int i = 0; i < rules->BuildConst.Count; ++i) { // +0x8AC (Items +0x8B0, Count +0x8BC)
		if (rules->BuildConst.Items[i] == deploysInto) {
			shipyard = GetOwningHouse()->ShipYardConst_1F1; // slot 15; house +0x1F1
			break;
		}
	}
	if (shipyard) {
		// A construction yard of a house flagged so: two searches, first
		// for a place a Shipyard fits (Float speed, near the unit), then
		// for one a Track unit could reach the size of a BuildConst; the
		// unit heads there and the flag clears.
		if (Destination == nullptr) { // +0x5A4
			CellStruct const anyCell{0, 0};
			BuildingTypeClass * shipyardType = Owner->FirstBuildableFromArray(rules->Shipyard); // +0x21C; rules +0x880; 0x5051E0
			int const shipyardWidth = shipyardType->GetFoundationWidth() + 1; // 0x45EC90
			shipyardType = Owner->FirstBuildableFromArray(rules->Shipyard);
			int const shipyardHeight = shipyardType->GetFoundationHeight(false) + 1; // 0x45ECA0
			CellStruct mapCoords;
			GetMapCoords(&mapCoords); // slot 110
			CellStruct first;
			MapClass::Instance.NearByLocation(first, mapCoords, 5, -1, static_cast<MovementZone>(0), false, shipyardWidth,
				shipyardHeight, false, false, false, true, anyCell, false, false); // 0x56DC20
			BuildingTypeClass * yardType = Owner->FirstBuildableFromArray(rules->BuildConst);
			int const yardWidth = yardType->GetFoundationWidth() + 1;
			yardType = Owner->FirstBuildableFromArray(rules->BuildConst);
			int const yardHeight = yardType->GetFoundationHeight(false) + 1;
			CellStruct second;
			MapClass::Instance.NearByLocation(second, first, 1, -1, static_cast<MovementZone>(0), false, yardWidth, yardHeight,
				false, false, false, true, anyCell, false, false);
			if (!IsZeroCell(second)) {
				SetDestination(MapClass::Instance.GetCellAt(second), true); // slot 288
			}
			GetOwningHouse()->ShipYardConst_1F1 = false; // slot 15; +0x1F1
		}
	} else if (Destination == nullptr) {
		CoordStruct coords;
		GetCoords(&coords); // slot 18
		CellStruct here = Offset(CellOfCoords(coords), Unsorted::AdjacentCell[7]); // 0x42D510 with the cell at 0x89F6A4 (-1, -1)
		if (deploysInto->CanPlaceHere(&here, nullptr)) { // slot 42
			Mark(MarkType::Down); // slot 73, 1
			return true;
		}
		if (Destination == nullptr) {
			for (auto const & offset : ClearSpotOffsets) {
				CellStruct mapCoords;
				GetMapCoords(&mapCoords); // slot 110, asked anew each step
				CellStruct const spot{static_cast<short>(offset[0] + mapCoords.X), static_cast<short>(offset[1] + mapCoords.Y)};
				CellStruct corner = Offset(spot, Unsorted::AdjacentCell[7]);
				if (deploysInto->CanPlaceHere(&corner, nullptr)) {
					// The building is tried with its corner one cell up and
					// left; the unit heads for the spot itself.
					SetDestination(MapClass::Instance.GetCellAt(spot), true);
					break;
				}
			}
		}
	}
	Mark(MarkType::Down);
	if (Destination == nullptr && !Owner->IsControlledByHuman()) { // 0x50B730
		// The zero position at 0xB1CFE8: scatter anywhere.
		CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0};
		Scatter(nowhere, false, false); // slot 93
	}
	return false;
}

// gamemd 0x743A50 UnitClass::Scatter(CoordStruct const &, bool, bool)
void UnitClass::Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination)
{
	if (!CanScatter()) { // slot 163
		return;
	}
	// The locomotor is asked for IPersist (0x45AEA0; E_NOINTERFACE is let
	// pass, another failure raises a COM error) and then for its class id.
	if constexpr (Fixes::Enabled) {
		// FIX UnitScatterNoLocomotor: the executable raises a COM error
		// (0x7DC720, E_POINTER) for a missing locomotor; this lets such a
		// unit not scatter.
		if (Locomotor == nullptr) { // +0x674
			return;
		}
	}
	if (Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	COM::IPersist * persist = nullptr;
	long const asked = LocomotionClass::AssignPersist(&persist, &Locomotor); // 0x45AEA0
	if (static_cast<int>(asked) < 0 && asked != static_cast<long>(0x80004002u)) { // E_NOINTERFACE
		ComSupport::Issue_Error(asked); // 0x7DC720
	}
	if (persist == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	ClassID id;
	persist->GetClassID(&id); // IPersist slot 3
	LocomotionClass::ReleaseHolder(&persist); // 0x4B4D50
	if (Platform_SameId(id, ClassIds::TeleportLocomotion)) {
		return;
	}
	if (!GetMissionControl()->Scatter && !ignoreMission) { // 0x5B3A00; +0x09
		return;
	}
	if (PrimaryFacing.IsRotating()) { // +0x388
		return;
	}
	if (Destination != nullptr && !ignoreDestination) { // +0x5A4
		return;
	}
	if (Deployed || Deploying || Undeploying) { // +0x6E0 .. +0x6E2
		return;
	}
	if (!Locomotor->Is_Powered()) { // ILocomotion slot 24
		return;
	}
	CoordStruct const nowhere{InitialValues::g_b1cfe8, InitialValues::g_b1cfec, InitialValues::g_b1cff0}; // 0xB1CFE8
	if (coords.X == nowhere.X && coords.Y == nowhere.Y && coords.Z == nowhere.Z) {
		// Scatter anywhere: the nearest free cell around where the unit
		// is going, for its speed type, on its bridge level.
		CellStruct const anyCell{0, 0};
		CoordStruct going;
		GetDestination(&going, nullptr); // slot 19
		CellStruct const from = CellOfCoords(going);
		CellStruct place;
		MapClass::Instance.NearByLocation(place, from, Type->SpeedType, -1, static_cast<MovementZone>(0), OnBridge, 1, 1,
			false, true, false, true, anyCell, false, false); // +0x67C, +0x8C; 0x56DC20
		if (IsZeroCell(place)) {
			return;
		}
		SetDestination(MapClass::Instance.GetCellAt(place), true); // slot 288
		return;
	}
	if (GetMissionControl()->Paralyzed) { // +0x07
		return;
	}
	if (WhatAmI() == AbstractType::Unit && Unloading) { // slot 11; +0x6D1
		return;
	}
	if (Destination != nullptr && (!ignoreDestination || unknown_bool_6AF)) { // +0x6AF
		return;
	}
	Randomizer & random = ScenarioClass::Instance->Random; // 0xA8B230 +0x218
	if (Target != nullptr && !ignoreMission && random.RandomRanged(1, 4) != 1) { // +0x2B4
		return;
	}
	// The first direction to try: away from `coords`, or the body's, give
	// or take an eighth (RandomRanged(0, 2) - 1).
	int start;
	if (coords.X == nowhere.X && coords.Y == nowhere.Y && coords.Z == nowhere.Z) {
		unsigned const facing = PrimaryFacing.Current().Raw;
		start = random.RandomRanged(0, 2) + static_cast<int>((((facing >> 12) + 1) >> 1) & 7) - 1;
	} else {
		double const angle = Math::atan2(static_cast<double>(coords.Y) - static_cast<double>(Location.Y),
			static_cast<double>(Location.X) - static_cast<double>(coords.X)); // 0x4CAE30
		// pi / 2 (0x7E2820) and -65536 / (2 pi) (0x7E2818).
		double const quarterTurn = 0x1.921fb54442d18p+0;
		double const unitsPerRadian = -0x1.45f07af68ecefp+13;
		unsigned const raw = static_cast<unsigned short>(
			FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
		// The original shifts the word with the high half of coords.X
		// above it; the mask below drops what that adds.
		start = random.RandomRanged(0, 2) + static_cast<int>(((raw >> 12) + 1) >> 1) - 1;
	}
	start &= 7;
	CellStruct fallback{0, 0};
	CellStruct found{0, 0};
	CoordStruct going;
	GetDestination(&going, nullptr); // slot 19
	CellStruct const here = CellOfCoords(going);
	CellClass * const hereCell = MapClass::Instance.GetCellAt(here);
	// The height the covering-cell test looks from: four levels up on a
	// bridge or a raised cell. (The third slot-19 call's position is only
	// a buffer for this height.)
	int const raised = (static_cast<unsigned char>(IsOnBridge(nullptr)) + static_cast<int>(hereCell->Level)) != 0 ? 4 : 0; // slot 47; +0x11B
	CoordStruct buffer;
	GetDestination(&buffer, nullptr);
	int const height = InitialValues::g_b1d0b8 * raised; // 0xB1D0B8, one level's height in leptons
	for (int i = 0; i < 8; ++i) {
		int const direction = (i + start) & 7;
		CellStruct const next = Offset(here, Unsorted::AdjacentCell[direction]); // 0x89F688
		CellClass * const nextCell = MapClass::Instance.GetCellAt(next);
		if (!MapClass::Instance.IsWithinUsableArea(next, true)) { // 0x578460
			continue;
		}
		if (IsCellOccupied(nextCell, static_cast<FacingType>(direction), GetCellLevel(), nullptr, true) != 0) { // slot 107
			continue;
		}
		if (IsZeroCell(fallback)) {
			fallback = next;
		}
		// (The original tests the empty cell's words for zero here; they
		// always are.)
		CoordStruct const center{next.X * 0x100 + 0x80, next.Y * 0x100 + 0x80, height};
		CellStruct covering;
		TacticalClass::Instance->GetCoveringCell(&covering, &center); // 0x887324, 0x6D6410
		if (covering.X != next.X || covering.Y != next.Y) {
			continue;
		}
		if ((MapClass::Instance.GetCellAt(next)->Flags & 0x100u) != 0) { // +0x140, a bridge head
			continue;
		}
		found = next;
		break;
	}
	CellStruct target = found;
	if (IsZeroCell(target)) {
		target = fallback;
		if (IsZeroCell(target)) {
			return;
		}
	}
	QueueMission(Mission::Move, false); // slot 122
	SetDestination(MapClass::Instance.GetCellAt(target), true); // slot 288
}
