#include "unit/unitclass.h"

#include "unittype/unittypeclass.h"

// UnitClass::GetType() const at 0x741490: no pseudocode (vtable-only);
// mov eax, [ecx+0x6C4]; ret.
ObjectTypeClass * UnitClass::GetType() const
{
	return Type;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"

// gamemd 0x744210 UnitClass::UnmarkAllOccupationBits(const CoordStruct&)
void UnitClass::UnmarkAllOccupationBits(CoordStruct const & coords)
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// The unit code's own copy of the bridge height (0xB1D0AC), one
	// variable here.
	if (ground + Unsorted::BridgeHeight <= coords.Z) {
		cell->AltOccupationFlags &= ~0x20u;
		return;
	}
	cell->OccupationFlags &= ~0x20u;
}

// gamemd 0x7441B0 UnitClass::MarkAllOccupationBits(const CoordStruct&)
void UnitClass::MarkAllOccupationBits(CoordStruct const & coords)
{
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y});
	int const ground = MapClass::Instance.GetZPos(coords);
	// Unlike the clearing twin above, setting the bridge's bit also asks
	// for the cell to be a bridge head (0x100): the asymmetry is the
	// original's.
	if (ground + Unsorted::BridgeHeight <= coords.Z && (cell->Flags & 0x100u) != 0) {
		cell->AltOccupationFlags |= 0x20u;
		return;
	}
	cell->OccupationFlags |= 0x20u;
}

// gamemd 0x740DF0 UnitClass::FlagAttach(int)
bool UnitClass::FlagAttach(int index)
{
	if (index != -1 && FlagHouseIndex == -1) {
		FlagHouseIndex = index;
		Mark(MarkType::Change);
		return true;
	}
	return false;
}

// gamemd 0x740E20 UnitClass::FlagRemove()
bool UnitClass::FlagRemove()
{
	if (FlagHouseIndex != -1) {
		FlagHouseIndex = -1;
		Mark(MarkType::Change);
		return true;
	}
	return false;
}

// gamemd 0x740E60 UnitClass::APCCloseDoor()
void UnitClass::APCCloseDoor()
{
	UnloadTimer.StartTimer10(Type->DeployTime);
}

#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

// gamemd 0x7438F0 UnitClass::ShouldCrashIt(TechnoClass*)
bool UnitClass::ShouldCrashIt(TechnoClass * target)
{
	if (!Type->Crusher && !HasAbility(0x11)) {
		return false;
	}
	if (target == nullptr || !target->IsCrushable(this)) {
		return false;
	}

	// The straight-line distance in leptons, height included, cut to an
	// integer.
	CoordStruct theirs;
	target->GetCoords(&theirs);
	CoordStruct mine;
	GetCoords(&mine);
	double const dx = static_cast<double>(mine.X - theirs.X);
	double const dy = static_cast<double>(mine.Y - theirs.Y);
	double const dz = static_cast<double>(mine.Z - theirs.Z);
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));

	RulesClass const & rules = *RulesClass::Instance;
	if (distance > rules.Crush) {
		return false;
	}
	// A human's units crush on their own only when [General]
	// PlayerAutoCrush or the type's AutoCrush says so.
	if (Owner->IsControlledByHuman() && !rules.PlayerAutoCrush && !Type->AutoCrush) {
		return false;
	}
	// Never for a house at AIDifficulty 2 (easy).
	if (Owner->AIDifficulty == 2) {
		return false;
	}
	// A computer needs the [IQ] AutoCrush level.
	if (!Owner->IsControlledByHuman() && Owner->IQLevel2 < rules.AutoCrush) {
		return false;
	}
	// Not what looks like one of its own (a disguised spy or mirage).
	return !target->IsDisguisedAs(Owner);
}

#include "game/initialvalues.h"

DynamicVectorClass<UnitClass *> & UnitClass::Array = InitialValues::UnitClass_Array;

#include "locomotion/locomotionclass.h"
#include "team/teamclass.h"

// gamemd 0x740E80 UnitClass::APCOpenDoor()
void UnitClass::APCOpenDoor()
{
	// Deliberate change: the original raises a COM error (E_POINTER) for a
	// missing locomotor; here the door stays as it is.
	if (Locomotor == nullptr) {
		return;
	}
	if (!Locomotor->Is_Moving() && !unknown_bool_6AF) { // ILocomotion slot 4
		UnloadTimer.StartTimer11(Type->DeployTime);
	}
}

// gamemd 0x736C10 UnitClass::UpdateEdgeOfWorld()
bool UnitClass::UpdateEdgeOfWorld()
{
	if (GetCurrentMission() == Mission::Guard) { // slot 97
		CoordStruct const coords = Location;
		if (!MapClass::Instance.CoordinatesLegal(coords) && IsInPlayfield) {
			if (Team != nullptr) {
				Team->IsLeavingMap = true;
			}
			Stun();   // slot 232
			UnInit(); // slot 62
			return true;
		}
	}
	return false;
}
