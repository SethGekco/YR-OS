// BuildingClass's own entries of vtable slots that its bases declare (wave
// 12b), and the deleting destructor's marker.
#include "building/buildingclass.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "radar/radarclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

// gamemd 0x447E90 BuildingClass::GetDestination(CoordStruct *, TechnoClass *) const
CoordStruct * BuildingClass::GetDestination(CoordStruct * result, TechnoClass * docker) const
{
	// A helipad, a repair bay or a bunker sends a docker to its dock
	// (slot 42); anything else to its centre (slot 18). The answer is
	// built in a temporary and copied.
	CoordStruct coords;
	BuildingTypeClass const * const type = Type; // +0x520
	if (type->Helipad || type->UnitRepair || type->Bunker) { // +0x16CB, +0x16A9, +0x16AB
		GetDockCoords(&coords, docker);
	} else {
		GetCoords(&coords);
	}
	*result = coords;
	return result;
}

// gamemd 0x449440 BuildingClass::IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const
int BuildingClass::IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const
{
	(void)facing;
	(void)level;
	(void)source;
	(void)alt;
	// The cell's coordinates (+0x24) stand for the cell.
	CellStruct cell = destination->MapCoords;
	BuildingTypeClass * const type = Type;
	bool fits;
	if (type->UndeploysInto != nullptr && IsOnMap) { // +0x408; +0x74
		// A building that can pack up asks the cell itself, with its own
		// type's SpeedType.
		fits = MapClass::Instance.GetCellAt(cell)->CanThisExistHere(type->SpeedType, type, Owner); // 0x5657A0, 0x47C620; +0x67C, +0x21C
	} else {
		fits = type->CanPlaceHere(&cell, Owner); // BuildingTypeClass slot 42
	}
	// Move::OK (0) or Move::No (7).
	return fits ? 0 : 7;
}

// gamemd 0x4494C0 BuildingClass::CanBeSold() const
bool BuildingClass::CanBeSold() const
{
	if (IsBeingDrained() || Type->Unsellable) { // 0x70FEC0; +0x1579
		return false;
	}
	// A building that has built up and plays a state animation, unless it
	// is being built or sold.
	if (HasBuildUp && BState != 0) { // +0x6E9, +0x534
		Mission const mission = GetCurrentMission(); // slot 97, asked twice
		if (mission != Mission::Selling && GetCurrentMission() != Mission::Construction) {
			return true;
		}
	}
	// A firestorm wall while its owner's firestorm is off.
	return Type->FirestormWall && !Owner->FirestormActive; // +0x16C0; +0x1FA
}

// gamemd 0x44F5C0 BuildingClass::IsControllable() const
bool BuildingClass::IsControllable() const
{
	// The lock is compared as a signed number.
	if (static_cast<int>(EMPLockRemaining) > 0) { // +0x504
		return false;
	}
	if (IsUnitFactory()) { // slot 161
		return true;
	}
	if (Type->ConstructionYard) { // +0x16B9
		// A yard can be told to pack up only by a human, outside the
		// campaign, with MCVRedeploy and not mind controlled.
		if (!Owner->IsControlledByHuman() || SessionClass::Instance.GameMode == 0 // 0x50B730; 0xA8B238
			|| !Unsorted::MCVRedeploy || MindControlledBy != nullptr) { // 0xA8B320; +0x2C0
			return false;
		}
	}
	return Type->UndeploysInto != nullptr; // +0x408
}

// gamemd 0x44D6A0 BuildingClass::EnterIdleMode(bool, bool)
bool BuildingClass::EnterIdleMode(bool initial, bool unused)
{
	(void)unused;
	// Placed for the first time in a running game: the build-up and
	// construction; otherwise the idle state and guarding. False either
	// way (the low byte of the answer is cleared).
	if (initial && Unsorted::ScenarioInit == 0 && !Unsorted::ArmageddonMode) { // 0xA8E7AC, 0xA8ED6B
		BeginMode(0); // 0x447780
		QueueMission(Mission::Construction, false); // slot 122
		return false;
	}
	BeginMode(1);
	QueueMission(Mission::Guard, false);
	return false;
}

// gamemd 0x456640 BuildingClass::RadarTrackingFlash()
void BuildingClass::RadarTrackingFlash()
{
	// Every radar pixel of the foundation is redrawn.
	DynamicVectorClass<Point2D> const * const pixels = RadarClass::Instance.GetFoundationPixels(Type); // 0x656580
	for (int i = 0; i < pixels->Count; ++i) {
		Point2D const point{RadarPosition.X + pixels->Items[i].X, pixels->Items[i].Y + RadarPosition.Y}; // +0x208, +0x20C
		RadarClass::Instance.RefreshCrd(&point); // 0x6562D0
	}
}

// gamemd 0x4576F0 BuildingClass::GotHijacked()
void BuildingClass::GotHijacked()
{
	// Every live unit whose destination point (slot 19, no docker) lies on
	// this building, and that is going nowhere or here, scatters (slot 93,
	// from "no position", ignoring its mission and destination).
	for (int i = 0; i < UnitClass::Array.Count; ++i) {
		UnitClass * const unit = UnitClass::Array.Items[i];
		CoordStruct going;
		unit->GetDestination(&going, nullptr);
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{going.X, going.Y}); // 0x565730
		ObjectClass * const building = cell->GetBuilding(); // 0x47C520
		if (unit->IsAlive && building != nullptr && building == this // +0x90
			&& (unit->Destination == nullptr || unit->Destination == building)) { // +0x5A4
			// The CoordStruct at 0x89C848, which nothing writes: (0, 0, 0).
			unit->Scatter(CoordStruct{0, 0, 0}, true, true);
		}
	}
}

// gamemd 0x447E00 BuildingClass::DistanceToDockingCoord(ObjectClass *) const
int BuildingClass::DistanceToDockingCoord(ObjectClass * object) const
{
	CoordStruct theirs;
	object->GetCoords(&theirs); // slot 18
	CoordStruct dock;
	// The object is handed over as the docker.
	GetDockCoords(&dock, static_cast<TechnoClass *>(object)); // slot 42
	// The squares (Y, then Z, then X) are exact in a double for map
	// coordinates, and so is their sum.
	double const dy = static_cast<double>(dock.Y - theirs.Y);
	double const dz = static_cast<double>(dock.Z - theirs.Z);
	double const dx = static_cast<double>(dock.X - theirs.X);
	return FPU::Ftol(Math::sqrt(dy * dy + dz * dz + dx * dx)); // 0x4CAC40, 0x7C5F00
}

#include "tactical/tacticalclass.h"

namespace {

// atan2(fromY - toY, toX - fromX) turned into a facing's 16 bits: less pi / 2
// (0x7E2820), times -65536 / (2 pi) (0x7E2818), truncated (0x7C5F00). The
// integer differences are exact in double.
unsigned short FacingRaw(int fromX, int fromY, int toX, int toY)
{
	double const angle = Math::atan2(static_cast<double>(fromY) - static_cast<double>(toY),
		static_cast<double>(toX) - static_cast<double>(fromX)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<unsigned short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

} // namespace

// gamemd 0x445E50 BuildingClass::TurretFacing(DirStruct *) const
DirStruct * BuildingClass::TurretFacing(DirStruct * buffer) const
{
	if (!HasTurret() && Target != nullptr) { // slot 255; +0x2B4
		CoordStruct theirs;
		Target->GetCoords(&theirs); // slot 18
		CoordStruct ours;
		GetCoords(&ours);
		buffer->Raw = FacingRaw(ours.X, ours.Y, theirs.X, theirs.Y);
		// The high word is the stack word under it: the high half of the
		// building's X.
		buffer->Padding = static_cast<unsigned short>(static_cast<unsigned>(ours.X) >> 16);
		return buffer;
	}
	*buffer = PrimaryFacing.Current(); // +0x388; 0x4C93D0
	return buffer;
}

// gamemd 0x44D7D0 BuildingClass::GetRealFacing(DirStruct *) const
DirStruct * BuildingClass::GetRealFacing(DirStruct * buffer) const
{
	// The rounded answers come from the facing's whole dword (the padding
	// above the value cannot reach the bits kept) and are stored as a
	// word: the buffer's padding is left as it was.
	if (Target == nullptr) { // +0x2B4
		unsigned const raw = PrimaryFacing.Current().Raw; // +0x388; 0x4C93D0
		buffer->Raw = static_cast<unsigned short>(((((raw >> 7) + 1) >> 1) & 0xFFu) << 8);
		return buffer;
	}
	if (HasTurret() && !Type->TurretAnimIsVoxel) { // slot 255; +0x16C5
		unsigned const raw = PrimaryFacing.Current().Raw;
		buffer->Raw = static_cast<unsigned short>(((((raw >> 10) + 1) >> 1) & 0x1Fu) << 11);
		return buffer;
	}
	DirStruct angle;
	*buffer = *FireAngleTo(&angle, Target); // slot 314
	return buffer;
}

// gamemd 0x43ED40 BuildingClass::FireAngleTo(DirStruct *, AbstractClass *) const
DirStruct * BuildingClass::FireAngleTo(DirStruct * buffer, AbstractClass * target) const
{
	// Without an offset the zero coordinate (0x89C848, which nothing
	// writes) is added. Its height, stored with the offset, is not read.
	Point2D offset{0, 0};
	Point2D const & fire = Type->PrimaryFirePixelOffset; // +0xE44
	if (fire.X != 0xFFFF || fire.Y != 0xFFFF) {
		TacticalClass::Instance->ApplyMatrix_Pixel(&offset, &fire); // 0x887324; 0x6D2070
	} else {
		Point2D const turret = Type->BuildingAnim[static_cast<int>(BuildingAnimSlot::Turret)].Position; // +0x11E0
		if (turret.X != 0 || turret.Y != 0) {
			TacticalClass::Instance->ApplyMatrix_Pixel(&offset, &turret);
		}
	}
	CoordStruct ours;
	GetCoords(&ours); // slot 18
	int const x = ours.X + offset.X;
	int const y = ours.Y + offset.Y;
	CoordStruct theirs;
	target->GetCoords(&theirs);
	buffer->Raw = FacingRaw(x, y, theirs.X, theirs.Y);
	// The high word is the high half of the target's X (the stack word
	// the result is assembled in).
	buffer->Padding = static_cast<unsigned short>(static_cast<unsigned>(theirs.X) >> 16);
	return buffer;
}
