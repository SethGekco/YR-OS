#include "building/buildingclass.h"

#include "airstrike/airstrikeclass.h"
#include "anim/animclass.h"
#include "bullettype/bullettypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/time.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "shell/radialindicator.h"
#include "tactical/tacticalclass.h"
#include "types/weapontypeclass.h"
#include "ui/inputmanagerclass.h"

// BuildingClass slots converted in wave 14b (lower range).
//
// The cursor's answers (slots 28 and 29) are Action values as ints (YRpp's
// Action names): None 0, Move 1, NoMove 2, Self_Deploy 4, Attack 5,
// Harvest 6, Select 7, ToggleSelect 8. The fire errors (slot 240): OK 0,
// FACING 2, REARM 3, ILLEGAL 5, CANT 6.

namespace {

// The cell of a lepton position: each coordinate divided by 256 toward
// zero (cdq, and 0xFF, add, sar 8).
short CellNumber(int leptons)
{
	return static_cast<short>(leptons / 256);
}

// The middle of a cell, at height 0.
CoordStruct Cell_Middle(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

// Either force-move key is down (InputManagerClass::IsKeyPressed, 0x54F5C0;
// the second is asked only when the first is not; GameOptionsClass +0x98,
// +0x9C).
bool ForceMove()
{
	GameOptionsClass const & options = GameOptionsClass::Instance; // 0xA8EB60
	return InputManagerClass::IsKeyPressed(options.KeyForceMove1) // 0xA8EBF8
		|| InputManagerClass::IsKeyPressed(options.KeyForceMove2); // 0xA8EBFC
}

// The weapon in slot 0 cannot hit the ground (its projectile is not AG) or
// the building is an EMPulseCannon.
bool NoGroundFire(BuildingClass const & building)
{
	WeaponTypeClass const * const weapon = const_cast<BuildingClass &>(building).GetWeapon(0)->WeaponType; // slot 254
	return !weapon->Projectile->AG || building.Type->EMPulseCannon; // +0xA0, +0x2A5; +0x16C3
}

// The white the pulsing range ring fades toward: 0x89C800, made on first
// use (guard bit 1 of 0x89C838; its exit handler 0x456970 does nothing).
// gamemd 0x456970 PulseWhite exit routine (?)
ColorStruct const PulseWhite{255, 255, 255};

} // namespace

// gamemd 0x44D700 BuildingClass::GetPipFillLevel() const
int BuildingClass::GetPipFillLevel() const
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->PipScale != 2) { // +0x3D4
		return TechnoClass::GetPipFillLevel(); // 0x708C30
	}
	if (!type->Weeder) { // +0x16BC
		return 0;
	}
	// The share first, then the pips (slot 29), multiplied as a double.
	double const share = Owner->GetWeedStoragePercentage(); // +0x21C; 0x4F9750
	int const pips = type->GetPipMax();
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(pips), share)); // 0x7C5F00
}

// gamemd 0x447F10 BuildingClass::GetFireError(AbstractClass *, int, bool)
int BuildingClass::GetFireError(AbstractClass * target, int weaponIndex, bool checkRange)
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->CanBeOccupied && (!type->CanOccupyFire || GetOccupantCount() == 0)) { // +0x157B, +0x157C; slot 258
		return 5;
	}
	if (IsBeingDrained()) { // 0x70FEC0
		return 5;
	}
	if (Type->EMPulseCannon) { // +0x16C3
		return 6;
	}
	// Slot 97 is asked twice.
	if (GetCurrentMission() == Mission::Selling || GetCurrentMission() == Mission::Construction) {
		return 5;
	}
	if (!IsPowerOnline()) { // slot 212
		return 6;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 Operator= (Ares 0.1): no fire without it.
		if (!Library::Gamma1::Operated(this)) {
			return 6;
		}
	}
	bool breaks = false; // Gamma 2: a supporter that fires instead
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 PrismForwarding.BreakSupport= (Ares 0.2).
		breaks = Library::Gamma2::Breaks_Support(this);
	}
	if (DelayBeforeFiring != 0 && !breaks) { // +0x714
		return 3;
	}
	int const error = TechnoClass::GetFireError(target, weaponIndex, checkRange); // 0x6FC0B0
	if (error != 0 || !HasTurret()) { // slot 255
		return error;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): an OmniFire= weapon need not
		// wait for the turret.
		if (Library::Delta6::In_Series()) {
			WeaponStruct const * const weapon = GetWeapon(weaponIndex);
			if (weapon != nullptr && weapon->WeaponType != nullptr && weapon->WeaponType->OmniFire) {
				return error;
			}
		}
	}
	// A turret must point at the target within an eighth of a turn
	// (0x800), exactly for a voxel turret.
	DirStruct buffer;
	unsigned short const wanted = FireAngleTo(&buffer, target)->Raw; // slot 314
	int const tolerance = Type->TurretAnimIsVoxel ? 0 : 0x800; // +0x16C5
	DirStruct const facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	int const apart = static_cast<short>(facing.Raw - wanted);
	int const absoluteApart = apart < 0 ? -apart : apart;
	if (tolerance < absoluteApart) {
		return 2;
	}
	return error;
}

// gamemd 0x456E00 BuildingClass::Flash(int)
void BuildingClass::Flash(int duration)
{
	if (duration != 0) {
		NeedsRedraw = true; // +0x80
	}
	TechnoClass::Flash(duration); // 0x6F9DD0
	// The animations take the light and palette as Mark(Change) works
	// them out.
	LightConvertClass * const palette = GetRemapColour(); // slot 121
	int light = GetFlashingIntensity(static_cast<short>(GetCell()->Intensity_Normal)); // slots 111, 281; +0x10A
	if (IsIronCurtained() // slot 88
		|| (Airstrike != nullptr
			&& Airstrike->Target == (WhatAmI() == AbstractType::Building ? static_cast<ObjectClass *>(this) : nullptr))) { // +0x294; +0x50
		light = GetEffectTintIntensity(light); // 0x70E360
	}
	LightDrawn = static_cast<short>(light); // +0x700
	SetAnimsLight(palette, light & 0xFFFF);
	SetAnimsTranslucency(static_cast<signed char>(Translucency)); // +0x6ED
}

// gamemd 0x457020 BuildingClass::IsRadarVisible(int *) const
bool BuildingClass::IsRadarVisible(int * detection) const
{
	if (Type->Invisible) { // +0x520, +0xC9A
		return false;
	}
	if constexpr (Library::Points) {
		// LIBRARY Beta6 CanBeDetected=no (NPSE 2.0).
		if (Library::Beta4::Undetectable(this)) {
			return false;
		}
	}
	if (InLimbo) { // +0x81
		return false;
	}
	if (Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
		return DiscoveredByCurrentPlayer; // +0x41B
	}
	CoordStruct where;
	GetCoords(&where); // slot 18
	CellStruct const cell{CellNumber(where.X), CellNumber(where.Y)};
	if (!MapClass::Instance.IsWithinUsableArea(cell, true)) { // 0x578460
		return false;
	}
	// Shrouded: both the corner (Location) and the opposite corner of the
	// foundation, and only with a game window.
	int const height = Type->GetFoundationHeight(false) * 256 - 256; // 0x45ECA0
	int const width = Type->GetFoundationWidth() * 256 - 256;        // 0x45EC90
	bool shrouded = false;
	if (MapClass::Instance.IsLocationShrouded(Location)) { // +0x9C; 0x586360
		CoordStruct const far{Location.X + width, Location.Y + height, Location.Z};
		shrouded = MapClass::Instance.IsLocationShrouded(far) && Game::hWnd != nullptr; // 0xB73550
	}
	if (CloakState != 2 && Translucency != 15 && !IsFogged && !shrouded) { // +0x220, +0x6ED, +0x6E7
		return true;
	}
	// LIBRARY Delta4 (Phobos 0.4): not an ally's.
	if (!IsSensorVisibleToPlayer() || (Library::Points && Library::Delta4::Sensors_Skip(this))) { // slot 202
		return false;
	}
	if (!HouseClass::CurrentPlayer->IsAlliedWith(Owner) && !IsFogged && !shrouded) { // 0xA83D4C; 0x4F9A50
		*detection = 1;
	}
	return true;
}

// gamemd 0x456750 BuildingClass::DrawRadialIndicator(DWORD)
void BuildingClass::DrawRadialIndicator(unsigned unknown)
{
	int const range = GetRadialIndicatorRange(); // 0x4566B0
	// LIBRARY Delta3 (Phobos 0.3): RadialIndicatorVisibility=, observers.
	if (range <= 0 || !HasPower || !(Library::Points ? Library::Delta3::Radial_Visible(this) : Owner->IsControlledByCurrentPlayer())) { // +0x660; +0x21C, 0x50B6F0
		return;
	}
	CoordStruct buffer;
	if (!Type->ConcentricRadialIndicator) { // +0x1708
		// One ring of `range` cells in the owner's colour, darkened, with
		// the sweeping lines when the low byte of the argument is set.
		bool const drawLine = static_cast<unsigned char>(unknown) != 0;
		Game::DrawRadialIndicator(drawLine, true, *GetCoords(&buffer), Owner->Color, static_cast<float>(range), false,
			true); // slot 18; +0x56F9; 0x456980
		return;
	}

	// A pulsing ring: the clock (timeGetTime / 2) in 1,024 steps. In the
	// first half the outer ring shows, fading from white to the owner's
	// colour over the first quarter; an inner ring (in pixels, whole
	// cells) grows from the middle to the outer one's size over the whole
	// cycle once it is more than 32 pixels across.
	ColorStruct color = Owner->Color; // +0x56F9
	unsigned const phase = (Platform_TimeGetTime() >> 1) & 0x3FF; // 0x7E1530
	if ((phase & 0x200) == 0) {
		if ((phase & 0x100) == 0) {
			AdjustColor(color, static_cast<int>(~phase & 0xFF), PulseWhite); // 0x6612C0
		}
		Game::DrawRadialIndicator(false, false, *GetCoords(&buffer), color, static_cast<float>(range), false, true);
	}
	// The outer ring's half-width in pixels, (range + 0.5) / sqrt(2) * 60
	// (0x7E1738, Math::sqrt 0x4CAC40, 0x7E1728), as the ring works it out.
	double const half = FPU::Chop_Add(static_cast<double>(range), 0.5);
	int const pixels = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(half, Math::sqrt(2.0)), 60.0));
	// imul, then a logical shift.
	unsigned const inner = static_cast<unsigned>(pixels * static_cast<int>(phase)) >> 10;
	if (inner > 0x20) {
		Game::DrawRadialIndicator(false, false, *GetCoords(&buffer), Owner->Color, static_cast<float>(inner), true,
			true);
	}
}

// gamemd 0x453840 BuildingClass::GetFLH(CoordStruct *, int, CoordStruct) const
CoordStruct * BuildingClass::GetFLH(CoordStruct * result, int weaponIndex, CoordStruct base) const
{
	(void)base; // not read
	BuildingTypeClass const * const type = Type; // +0x520
	CoordStruct buffer;
	Point2D pixel;
	// A garrison fires from the firing occupant's muzzle flash, in pixels
	// from the building's corner (slot 43).
	if (type->CanBeOccupied && GetOccupantCount() > 0) { // +0x157B; slot 258
		// LIBRARY Delta3 (Phobos 0.3): past the tenth too.
		TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, Library::Points
				? Library::Delta3::Muzzle_Flash(type, FiringOccupantIndex)
				: &type->MuzzleFlash[FiringOccupantIndex]); // 0x887324; +0x1588, +0x69C; 0x6D2070
		CoordStruct const * const corner = GetRenderCoords(&buffer); // slot 43
		*result = CoordStruct{corner->X + pixel.X, corner->Y + pixel.Y, corner->Z};
		return result;
	}
	// PrimaryFirePixelOffset: from the corner, or from the turret's FLH
	// with PrimaryFireDualOffset. The pixel offset goes onto the leptons
	// as it is.
	if (type->PrimaryFirePixelOffset.X != 0xFFFF || type->PrimaryFirePixelOffset.Y != 0xFFFF) { // +0xE44
		TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &type->PrimaryFirePixelOffset);
		CoordStruct const * const from = type->PrimaryFireDualOffset // +0x1764
			? TechnoClass::GetFLH(&buffer, weaponIndex, CoordStruct{0, 0, 0}) // 0x6F3AD0
			: GetRenderCoords(&buffer); // slot 43
		*result = CoordStruct{from->X + pixel.X, from->Y + pixel.Y, from->Z};
		return result;
	}
	if (type->BarrelAnimIsVoxel) { // +0x16C6
		*result = *GetBarrelEndCoords(&buffer, weaponIndex, true); // 0x453BF0
		return result;
	}
	CoordStruct flh;
	TechnoClass::GetFLH(&flh, weaponIndex, CoordStruct{0, 0, 0}); // 0x6F3AD0
	if (Type->TurretAnimIsVoxel) { // +0x16C5
		Point2D const position = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position; // +0x11E0
		Point2D shift;
		TacticalClass::Instance->ApplyMatrix_Pixel(&shift, &position);
		flh.X += shift.X;
		flh.Y += shift.Y;
	}
	*result = flh;
	return result;
}

// gamemd 0x447540 BuildingClass::MouseOverCell(CellStruct const *, bool, bool) const
int BuildingClass::MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->InvisibleInGame) { // +0x1701
		return 0;
	}
	int action;
	bool checkFactory = false;
	if (type->UndeploysInto != nullptr && checkFog) { // +0x408
		// A building that unpacks asks without the fog; a Move onto
		// visible ore for a gatherer that is its own destination is
		// Harvest.
		action = TechnoClass::MouseOverCell(cell, false, ignoreForce); // 0x700600
		CoordStruct where;
		bool const shrouded = MapClass::Instance.IsLocationShrouded(
			*MapClass::Instance.GetCellAt(*cell)->GetCoords(&where)); // 0x5657A0; slot 18; 0x586360
		if (!shrouded && action == 1) {
			CellClass const * const target = MapClass::Instance.GetCellAt(*cell);
			if (target->Land == LandType::Tiberium && type->ResourceDestination && type->ResourceGatherer) { // +0xEC; +0x5ED, +0x5EC
				return 6;
			}
			checkFactory = true;
		} else {
			checkFactory = action == 1 || action == 2;
		}
	} else {
		action = TechnoClass::MouseOverCell(cell, checkFog, ignoreForce);
		checkFactory = action == 1 || action == 2;
	}

	bool final = false;
	if (checkFactory) {
		if (!IsControllable() && action == 1) { // slot 40
			action = 0;
			final = true;
		} else if (IsUnitFactory()) { // slot 161
			// A factory's rally point: with force move only, on a cell its
			// products can reach (not for an aircraft factory).
			if (!ForceMove()) {
				action = 0;
				final = true;
			} else if (type->Factory != AbstractType::AircraftType) { // +0xEB8
				CoordStruct const middle = Cell_Middle(*cell);
				if (!const_cast<BuildingClass *>(this)->IsInSameZoneAsCoords(middle)) { // slot 179
					action = 2;
				}
				CellClass const * const target = MapClass::Instance.GetCellAt(*cell);
				if ((target->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0 // +0x140
					&& MapClass::Instance.GetCellAt(*cell)->Passability != 0) { // +0x4C
					action = 2;
					final = true;
				}
			}
		}
	}

	if (!final && action == 5) {
		if (const_cast<BuildingClass *>(this)->GetWeapon(0)->WeaponType == nullptr) { // slot 254
			return 5;
		}
		if (NoGroundFire(*this)) {
			action = 0;
		}
		if (CurrentMission == Mission::Selling) { // +0xAC
			action = 0;
		} else if (action == 5) {
			return 5;
		}
	}
	// A unit factory of the player's always offers Move (its rally point).
	if (IsUnitFactory() && Owner->IsControlledByCurrentPlayer()) { // slot 161; +0x21C
		action = 1;
	}
	return action;
}

// gamemd 0x447210 BuildingClass::MouseOverObject(ObjectClass const *, bool) const
int BuildingClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->InvisibleInGame) { // +0x1701
		return 0;
	}
	// The object is read unchecked (slot 11).
	if (object->WhatAmI() == AbstractType::Building
		&& static_cast<BuildingClass const *>(object)->Type->InvisibleInGame) {
		return 0;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 IsTrench= (Ares 0.1): into the neighbouring
		// segment.
		if (Library::Gamma1::Trench_Neighbour(this, object)) {
			return 3; // enter
		}
	}
	int action = TechnoClass::MouseOverObject(object, ignoreForce); // 0x6FFEC0
	if (action == 8) {
		return 8;
	}

	if (action == 4) {
		// Self_Deploy on itself: a gap generator of the player's that is
		// not supercharged needs more spare power than its ExtraPowerDrain;
		// a bio reactor or garrison with someone inside lets them out; a
		// factory that is primary does nothing.
		if (type->GapGenerator && Owner == HouseClass::CurrentPlayer) { // +0xCD1; +0x21C, 0xA83D4C
			if (!GapSuperCharged) { // +0x268
				// IHouse slots 9 and 8 on the interface at +0x24.
				long const drain = Owner->Power_Drain();
				long const output = Owner->Power_Output();
				if (static_cast<int>(output) - static_cast<int>(drain) <= type->ExtraPowerDrain) { // +0xEEC
					return 0;
				}
			}
		} else if (!((type->UnitAbsorb || type->InfantryAbsorb) && Passengers.NumPassengers > 0) // +0x16AE, +0x16AF; +0x114
			&& GetOccupantCount() <= 0 && type->Factory == AbstractType::None) { // slot 258; +0xEB8
			return 0;
		}
		if (type->Factory != AbstractType::None && IsPrimaryFactory) { // +0x3D3
			return 0;
		}
		return 4;
	}

	if (action == 5) {
		if (const_cast<BuildingClass *>(this)->GetWeapon(0)->WeaponType == nullptr) { // slot 254
			return object->GetType()->Immune ? 2 : 5; // slot 34; +0x233
		}
		// LIBRARY Delta4 (Phobos 0.4): an AA first weapon over the air.
		if (NoGroundFire(*this) && !(Library::Points && Library::Delta4::Fires_At_Air(this, object))) {
			action = 0;
		}
		if (CurrentMission == Mission::Selling) { // +0xAC
			return 0;
		}
	}

	if (action == 1 || action == 2) {
		if (!IsControllable()) { // slot 40
			return 7;
		}
		AbstractType const factory = type->Factory; // +0xEB8
		if (factory == AbstractType::InfantryType || factory == AbstractType::UnitType
			|| factory == AbstractType::AircraftType) {
			// A factory's rally point on the object's cell, with force
			// move only.
			if (!ForceMove()) {
				return 7;
			}
			CoordStruct where;
			object->GetCoords(&where); // slot 18
			CellStruct const cell{CellNumber(where.X), CellNumber(where.Y)};
			if (Type->Factory != AbstractType::AircraftType) {
				if (!const_cast<BuildingClass *>(this)->IsInSameZoneAsCoords(Cell_Middle(cell))) { // slot 179
					action = 2;
				}
				if ((MapClass::Instance.GetCellAt(cell)->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0 // +0x140
					&& MapClass::Instance.GetCellAt(cell)->Passability != 0) { // +0x4C
					return 2;
				}
			}
		}
	}

	// An attack on an Immune object shows NoMove.
	if (action == 5 && object->GetType()->Immune) { // slot 34; +0x233
		return 2;
	}
	return action;
}
