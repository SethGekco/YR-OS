#include "locomotion/mechlocomotionclass.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"

namespace {

// The zero coordinate at 0xABEE10 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_abee10, InitialValues::g_abee14, InitialValues::g_abee18};

// This file's copy of the height of a level in leptons (0xABEE50, 104 once
// the startup code has run).
int & LevelHeightCopy = InitialValues::g_abee50;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

} // namespace

// gamemd 0x5AFEF0 MechLocomotionClass::MechLocomotionClass()
MechLocomotionClass::MechLocomotionClass()
	: LocomotionClass(), MovingDestination(ZeroCoord), HeadToCoord(ZeroCoord), IsMoving(false)
{
}

// gamemd 0x5B1B50 MechLocomotionClass::~MechLocomotionClass()
// gamemd 0x5AFF50 MechLocomotionClass::~MechLocomotionClass() (?)
// 0x5AFF50 is the destructor's own body (no caller: the deleting one has
// it in line): the two vtables (0x7EDC38, 0x7EDB6C), then a jump to the
// base's part (0x55A6F0: the base's vtables, LinkedTo cleared).
MechLocomotionClass::~MechLocomotionClass()
{
}

// gamemd 0x5B1960 MechLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL MechLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 55D141B8, 11D1DB94, 600098AC, B55B0508.
	*id = ClassIds::MechLocomotion;
	return 0;
}

// gamemd 0x5AFF80 MechLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL MechLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination;
	}
	return ZeroCoord;
}

// gamemd 0x5AFFE0 MechLocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL MechLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x5B0120 MechLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL MechLocomotionClass::Stop_Moving()
{
	MovingDestination = ZeroCoord;
	if (Same(HeadToCoord, ZeroCoord)) {
		IsMoving = false;
	}
}

// gamemd 0x5B0170 MechLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL MechLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing);
}

// gamemd 0x5B01A0 MechLocomotionClass::Force_Immediate_Destination(CoordStruct)
void OPENYR_SYSTEM_CALL MechLocomotionClass::Force_Immediate_Destination(CoordStruct coord)
{
	HeadToCoord = coord;
}

// gamemd 0x5B19E0 MechLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL MechLocomotionClass::Is_Moving_Now()
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo);
	if (foot->PrimaryFacing.IsRotating()) {
		return true;
	}
	if (Is_Moving() && !Same(HeadToCoord, ZeroCoord)) { // slot 4
		if (foot->GetCurrentSpeed() > 0) { // slot 334
			return true;
		}
	}
	return false;
}

// gamemd 0x5B1A50 MechLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL MechLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x5B1AA0 MechLocomotionClass::Is_Moving_Here(CoordStruct)
bool OPENYR_SYSTEM_CALL MechLocomotionClass::Is_Moving_Here(CoordStruct to)
{
	CoordStruct const head = Head_To_Coord(); // slot 6
	// Leptons to cells, dividing toward zero; the cell numbers are compared
	// as 16-bit values.
	if (static_cast<short>(head.X / 256) != static_cast<short>(to.X / 256)
		|| static_cast<short>(head.Y / 256) != static_cast<short>(to.Y / 256)) {
		return false;
	}
	// The difference wraps as 32-bit arithmetic does.
	int difference = static_cast<int>(static_cast<unsigned>(head.Z) - static_cast<unsigned>(to.Z));
	if (difference < 0) {
		difference = static_cast<int>(0u - static_cast<unsigned>(difference));
	}
	return difference <= LevelHeightCopy;
}

// gamemd 0x5B0080 MechLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL MechLocomotionClass::Move_To(CoordStruct to)
{
	// Slots 223, 224, 117 and 118 of the linked object (a FootClass).
	TechnoClass * const linked = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	if (linked->IsUnderEMP() || linked->IsParalyzed() || linked->IsBeingWarpedOut() || linked->IsWarpingIn()) {
		return;
	}
	MovingDestination = to; // +0x18
	if ((MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->Flags & 0x100u) != 0) { // +0x140: a bridge head
		MovingDestination.Z += TacticalClass::HeightFromPixels(0x3C);
	}
	IsMoving = true; // +0x30
}

// gamemd 0x5B0060 MechLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL MechLocomotionClass::Process()
{
	Movement_AI(true); // 0x5B01C0, on the object (the interface pointer less 4)
	return Is_Moving(); // slot 4
}

namespace {

// The cell a coordinate is in (division toward zero), as 16-bit numbers.
CellStruct MechCellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The facing from `from` to `to`: atan2(from.Y - to.Y, to.X - from.X) less
// pi / 2 (0x7E2820), times -65536 / (2 pi) (0x7E2818), truncated
// (0x7C5F00). The integer differences are exact in double.
DirStruct MechFacing(CoordStruct const & from, CoordStruct const & to)
{
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian));
	return DirStruct{static_cast<unsigned short>(raw), 0};
}

// Whether the object can get from where it is going (its slot 19, asked
// with `docker`) to `to`: MapClass::AreCellsInSameZone by the type's
// MovementZone, with the object's bridge flag (slot 47, `docker`), `to`'s
// bridge head and the object's leave flag (slot 200). The executable writes
// this out twice (TechnoClass::IsInSameZoneAsCoords without its shortcuts).
bool MechZoneReaches(FootClass * foot, CellStruct const & to, TechnoClass * docker)
{
	CoordStruct buffer;
	CellStruct const from = MechCellOf(*foot->GetDestination(&buffer, docker)); // slot 19
	bool const mayLeave = foot->vt_entry_320(); // slot 200
	bool const toBridge = (MapClass::Instance.GetCellAt(to)->Flags & 0x100u) != 0; // 0x5657A0; +0x140
	bool const fromBridge = foot->IsOnBridge(docker); // slot 47
	int const zone = foot->GetTechnoType()->MovementZone; // slot 33; +0x5B4
	return MapClass::Instance.AreCellsInSameZone(&from, &to, zone, fromBridge, toBridge, mayLeave); // 0x56D100
}

// The crusher's note on the cell of the path's first step from where the
// object stands: a Crusher type (or one with the veteran Crusher ability,
// 17) facing the overlay type of index 0 there is crushing something
// (+0x6B5), and a type that tilts when it crushes rocks forward at -0.01
// a frame (+0x334). Only the index is asked of the overlay, not whether it
// can be crushed.
void MechNoteCrushing(FootClass * foot)
{
	int const step = foot->PathDirections[0]; // +0x5E0
	if (step == -1 || step == 8) {
		return;
	}
	CellStruct here;
	foot->GetMapCoords(&here); // slot 110
	CellStruct const & offset = Unsorted::AdjacentCell[static_cast<unsigned>(step) & 7]; // 0x89F688
	CellStruct const next{static_cast<short>(here.X + offset.X), static_cast<short>(here.Y + offset.Y)};
	int const overlay = MapClass::Instance.GetCellAt(next)->OverlayTypeIndex; // +0x44
	if (overlay == -1) {
		return;
	}
	OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[overlay]; // 0xA83D84
	if (!foot->GetTechnoType()->Crusher && !foot->HasAbility(17)) { // slot 33; +0xD28; 0x70D0D0
		return;
	}
	if (type->ArrayIndex != 0) { // +0x294
		return;
	}
	foot->IsCrushingSomething = true; // +0x6B5
	// LIBRARY Delta4 TiltsWhenCrushes.Overlays=, CrushForwardTiltPerFrame=
	// (Phobos 0.4).
	if (Library::Points ? Library::Delta4::Tilts_When_Crushing(foot, false, foot->GetTechnoType()->TiltsWhenCrushes)
						: foot->GetTechnoType()->TiltsWhenCrushes) { // +0xD2B
		foot->RockingForwardsPerFrame = Library::Points ? Library::Delta4::Crush_Tilt(foot, -0.01f) : -0.01f; // +0x334 (0xBC23D70A)
	}
}

} // namespace

// gamemd 0x5B01C0 MechLocomotionClass::Movement_AI(bool) (?)
// (From the disassembly: the pseudocode loses most stack arguments and the
// x87 arithmetic.)
void MechLocomotionClass::Movement_AI(bool retry)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	if (foot->PrimaryFacing.IsRotating()) { // +0x388; 0x4C9480
		return;
	}
	// The path asked for again at once (no delay) and this step taken once
	// more without retrying.
	auto again = [&]() {
		foot->PathDirections[0] = -1; // +0x5E0
		HeadToCoord = ZeroCoord;
		foot->PathDelayTimer.Start(0); // +0x640 (the clock word from the stack)
		Movement_AI(false);
	};

	if (!Same(HeadToCoord, ZeroCoord)) {
		// Walking to the cell it heads to.
		CoordStruct here;
		foot->GetCoords(&here); // slot 18
		double const dx = static_cast<double>(here.X - HeadToCoord.X);
		double const dy = static_cast<double>(here.Y - HeadToCoord.Y);
		int const distance = FPU::Ftol(Math::sqrt(dy * dy + dx * dx)); // 0x4CAC40 (the sums are exact)
		if (distance < 16) {
			// Arrived: lifted, the path up a step (a path of none stays
			// none), placed at the cell's centre on the ground, heading
			// nowhere (Set_Head_To_Coord with the zero coordinate).
			foot->Mark(MarkType::Up); // slot 73
			if (foot->PathDirections[0] == -1) {
				foot->PathDirections[1] = -1;
			}
			for (int i = 0; i < 23; ++i) {
				foot->PathDirections[i] = foot->PathDirections[i + 1];
			}
			foot->PathDirections[23] = -1; // +0x63C
			foot->SetLocation(HeadToCoord); // slot 109
			foot->CurrentMapCoords = MechCellOf(HeadToCoord); // +0x558
			foot->SetHeight(0); // slot 115
			Set_Head_To_Coord(ZeroCoord); // 0x5B17B0
			if (foot->PathDirections[0] == -1) {
				foot->SetSpeedPercentage(0.0); // slot 337
			}
			foot->FrozenStill = true;           // +0x6B6
			foot->IsWaitingBlockagePath = false; // +0x6B7
			// Where it was told to go (none, or this cell within two levels
			// of where the object is going, slot 19): stopped for good.
			bool done = Same(MovingDestination, ZeroCoord);
			if (!done) {
				CellStruct const target = MechCellOf(MovingDestination);
				CellStruct mine;
				foot->GetMapCoords(&mine); // slot 110
				if (mine.X == target.X && mine.Y == target.Y) {
					CoordStruct buffer;
					int const height = foot->GetDestination(&buffer, nullptr)->Z - MovingDestination.Z; // slot 19
					done = (height < 0 ? -height : height) < LevelHeightCopy * 2;
				}
			}
			if (done) {
				foot->SetDestination(nullptr, true); // slot 288
				foot->SetSpeedPercentage(0.0);
				Stop_Moving(); // slot 18
				IsMoving = false; // +0x30
			}
			foot->UpdatePosition(2); // slot 99
			if (!foot->IsAlive || foot->InLimbo || foot->IsFallingDown) { // +0x90, +0x81, +0x8D
				return;
			}
			MechNoteCrushing(foot);
			if (!foot->IsAlive || foot->InLimbo) {
				return;
			}
			foot->Mark(MarkType::Down);
			foot->ShouldScanForTarget = false; // +0x68A
			return;
		}

		// On its way: full speed, turned toward the cell; once facing it a
		// step of its current speed (slot 334) along its facing.
		foot->SetSpeedPercentage(1.0);
		int const speed = foot->GetCurrentSpeed(); // slot 334
		foot->GetCoords(&here);
		DirStruct const facing = MechFacing(here, HeadToCoord);
		Do_Turn(facing); // slot 19
		if (foot->PrimaryFacing.IsRotating()) {
			return;
		}
		if (foot->IsStandingStill()) { // slot 48
			// Frozen in place until now: its own cell let go, no longer
			// frozen nor waiting on a blockage.
			CoordStruct const at = foot->Location; // +0x9C
			foot->UnmarkAllOccupationBits(at); // slot 61
			foot->FrozenStill = false;
			foot->IsWaitingBlockagePath = false;
		}
		CellStruct mine;
		foot->GetMapCoords(&mine);
		CoordStruct const location = foot->Location;
		// -2 pi / 65536 (0x7E2810), a quarter turn off.
		double const angle
			= FPU::Chop_Multiply(static_cast<double>(static_cast<short>(facing.Raw) - 0x3FFF), -9.587672516830327e-05);
		// LIBRARY Delta4 (Phobos 0.4): not past the place it heads for.
		double const step = static_cast<double>(Library::Points ? Library::Delta4::Step_Within(speed, distance) : speed);
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(location.Y),
			FPU::Chop_Multiply(Math::sin(angle), step))); // 0x4CACB0
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), step),
			static_cast<double>(location.X))); // 0x4CAD00
		CoordStruct const to{x, y, location.Z};
		CellStruct const toCell = MechCellOf(to);
		if (toCell.X == mine.X && toCell.Y == mine.Y) {
			// Within its cell: moved and grounded with IsOnMap (+0x74) clear
			// meanwhile (no marks), then as it was.
			bool const onMap = foot->IsOnMap;
			foot->IsOnMap = false;
			foot->SetLocation(to);
			foot->SetHeight(0);
			foot->IsOnMap = onMap;
			foot->ShouldScanForTarget = false;
			return;
		}
		// Into the next cell: lifted, moved; onto a bridge four levels below
		// the cell left when the new cell is a bridge head, off one when the
		// cell left is one and the new one is not; grounded, put down, the
		// veins there woken.
		foot->Mark(MarkType::Up);
		foot->SetLocation(to);
		CellClass const * const left = MapClass::Instance.GetCellAt(mine);
		CellClass const * const entered = MapClass::Instance.GetCellAt(toCell);
		bool const enteredBridge = (entered->Flags & 0x100u) != 0;
		bool const leftBridge = (left->Flags & 0x100u) != 0;
		if (entered->Level == left->Level - 4 && enteredBridge) { // +0x11B
			foot->OnBridge = true; // +0x8C
		} else if (!enteredBridge && leftBridge) {
			foot->OnBridge = false;
		}
		foot->SetHeight(0);
		foot->Mark(MarkType::Down);
		CoordStruct const now = foot->Location;
		MapClass::Instance.GetTargetCell(Point2D{now.X, now.Y})->ActivateVeins(); // 0x565730; 0x486920
		foot->ShouldScanForTarget = false;
		return;
	}

	if (Same(MovingDestination, ZeroCoord)) {
		// Nowhere to go: stopped (a speed above 0 set to 0).
		if (foot->SpeedPercentage > 0.0) { // +0x578
			foot->SetSpeedPercentage(0.0);
		}
		foot->ShouldScanForTarget = false;
		return;
	}

	if (foot->PathDirections[0] == -1) {
		// No path: none asked for while the path delay runs (slot 338, a
		// bare return, told so).
		if (foot->PathDelayTimer.GetTimeLeft() != 0) { // +0x640
			foot->vt_entry_548(); // slot 338
			return;
		}
		foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, 900.0))); // +0x1760; 0x7E27F8
		if (!foot->UpdatePathfinding(MechCellOf(MovingDestination), 0, 0)) { // 0x4D3920
			if (!foot->IsInSameZoneAsCoords(MovingDestination)) { // slot 179
				foot->SetDestination(nullptr, true);
				return;
			}
			CoordStruct here;
			foot->GetCoords(&here);
			Vector3D<int> const offset{here.X - MovingDestination.X, here.Y - MovingDestination.Y, here.Z - MovingDestination.Z};
			if (Math::Length(offset) < RulesClass::Instance->CloseEnough && !foot->IsTether) { // 0x41C380; +0x1718; +0x418
				foot->SetDestination(nullptr, true);
			} else if (foot->PathWaitTimes != 0) { // +0x64C
				--foot->PathWaitTimes;
			} else {
				// Out of waits: a foot flagged at +0x68A scolds; then the
				// destination is dropped when the object (on the playfield)
				// cannot get there, and the target when it cannot get to
				// where the target is going.
				if (foot->ShouldScanForTarget) {
					VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr); // +0x700; 0x750920
				}
				foot->ShouldScanForTarget = false;
				CellStruct const destination = MechCellOf(MovingDestination);
				if (foot->IsInPlayfield && !MechZoneReaches(foot, destination, nullptr)) { // +0x3D5
					foot->SetDestination(nullptr, true);
				}
				if (foot->Target != nullptr) { // +0x2B4
					CoordStruct buffer;
					CellStruct const theirs = MechCellOf(*foot->Target->GetDestination(&buffer, foot)); // slot 19
					if (foot->IsInPlayfield && !MechZoneReaches(foot, theirs, foot)) {
						foot->SetTarget(nullptr); // slot 242
					}
				}
			}
			foot->SetSpeedPercentage(0.0);
			Stop_Moving();
			IsMoving = false;
			return;
		}
		foot->PathWaitTimes = 10;
	}

	int const direction = foot->PathDirections[0];
	if (direction == 8) {
		// Into the tunnel under it: through to its exit cell.
		CoordStruct const where = foot->Location;
		int const tube = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->TubeIndex; // 0x565730; +0x116
		if (tube < 0 || tube >= TubeClass::ArrayCount) { // 0x8B4148
			// No tunnel: no path, nowhere to head, stopped, no destination.
			foot->PathDirections[0] = -1;
			HeadToCoord = ZeroCoord;
			Stop_Moving();
			foot->SetDestination(nullptr, true);
			return;
		}
		foot->Mark(MarkType::Up);
		CoordStruct const at = foot->Location;
		foot->UnmarkAllOccupationBits(at);
		TubeClass * const tunnel = TubeClass::ArrayItems[tube]; // 0x8B413C
		CellStruct const exit = tunnel->ExitCell; // +0x28
		HeadToCoord = CoordStruct{exit.X * 256 + 128, exit.Y * 256 + 128, 0};
		for (int i = 0; i < 23; ++i) {
			foot->PathDirections[i] = foot->PathDirections[i + 1];
		}
		foot->PathDirections[23] = -1;
		foot->TubeIndex = static_cast<signed char>(tube); // +0x684
		foot->TubeFaceIndex = 0;                           // +0x685
		// Where it goes in the tunnel: its first step's cell (from the
		// entrance, the first face) as an offset from the entrance's centre,
		// from where the object is; the height climbs evenly from the ground
		// under the object to the exit's ground over the tunnel's steps.
		CellStruct const enter = tunnel->EnterCell; // +0x24
		CellStruct const & step = Unsorted::AdjacentCell[tunnel->Faces[0] & 7]; // +0x30
		CellStruct const first{static_cast<short>(enter.X + step.X), static_cast<short>(enter.Y + step.Y)};
		CoordStruct firstCoords;
		MapClass::Instance.GetCellAt(first)->GetCellCoords(&firstCoords); // 0x480A30
		CoordStruct const location = foot->Location;
		foot->CurrentTunnelCoords = CoordStruct{firstCoords.X - (enter.X * 256 + 128) + location.X, // +0x568
			location.Y + (firstCoords.Y - (enter.Y * 256 + 128)), firstCoords.Z + location.Z};
		int const here = MapClass::Instance.GetZPos(foot->Location); // 0x578080
		CoordStruct const exitCentre{exit.X * 256 + 128, exit.Y * 256 + 128, 0};
		int const there = MapClass::Instance.GetZPos(exitCentre);
		int const steps = tunnel->FaceCount; // +0x1C0
		if constexpr (Fixes::Enabled) {
			// FIX LocomotorTunnelNoSteps, the executable divides by a tunnel's
			// step count of 0 (an integer divide fault); this climbs nothing
			// for it.
			if (steps == 0) {
				foot->CurrentTunnelCoords.Z = here;
				return;
			}
		}
		foot->CurrentTunnelCoords.Z = (there - here) / steps + here;
		return;
	}

	// The next cell along the path, at its ground's height; a bridge change
	// there is noted (+0x68B).
	CoordStruct const location = foot->Location;
	unsigned const facing = static_cast<unsigned>(direction) & 7;
	CellStruct const & offset = Unsorted::AdjacentCell[facing]; // 0x89F688
	CellStruct const next{static_cast<short>(location.X / 256 + offset.X), static_cast<short>(location.Y / 256 + offset.Y)};
	CoordStruct nextCoords{next.X * 256 + 128, next.Y * 256 + 128, 0};
	nextCoords.Z = MapClass::Instance.GetZPos(nextCoords);
	CellClass * const nextCell = MapClass::Instance.GetCellAt(next);
	if (((nextCell->Flags >> 8) & 1u) != static_cast<unsigned>(foot->OnBridge)) {
		foot->unknown_bool_68B = true;
	}
	int const level = foot->GetCellLevel(); // 0x5F5F00
	int const result = foot->IsCellOccupied(MapClass::Instance.GetCellAt(next), static_cast<FacingType>(direction), level,
		nullptr, true); // slot 107
	// A crusher walks into something destroyable standing on the overlay of
	// index 0 (only the index is asked).
	bool const crushes = (result == 5 || result == 4) && foot->GetTechnoType()->Crusher && nextCell->OverlayTypeIndex == 0;
	if (crushes || result == 0) {
		// Free: the next cell is headed for (refused: stopped).
		if (!Set_Head_To_Coord(nextCoords)) { // 0x5B17B0
			foot->SetSpeedPercentage(0.0);
			foot->ShouldScanForTarget = false;
			return;
		}
		MechNoteCrushing(foot);
		if (!foot->IsAlive) {
			return;
		}
		// Turned toward it; facing it, at full speed.
		CoordStruct here;
		foot->GetCoords(&here);
		Do_Turn(MechFacing(here, HeadToCoord));
		if (foot->PrimaryFacing.IsRotating()) {
			return;
		}
		foot->SetSpeedPercentage(1.0);
		foot->ShouldScanForTarget = false;
		return;
	}

	foot->vt_entry_548(); // slot 338, a bare return
	switch (result) {
	case 6: {
		// Held for now by a friend: retrying, the path is asked for again.
		// Else close enough to the destination ([General] CloseEnough, not
		// in radio contact, within two levels, not in a tunnel) it stops
		// there for good; otherwise what stands there is scattered (the
		// bridge's content for a bridge head more than two levels from the
		// object).
		CellClass * const cell = MapClass::Instance.GetCellAt(next);
		if (retry) {
			again();
			return;
		}
		CoordStruct here;
		foot->GetCoords(&here);
		double const x = static_cast<double>(here.X - MovingDestination.X);
		double const y = static_cast<double>(here.Y - MovingDestination.Y);
		double const z = static_cast<double>(here.Z - MovingDestination.Z);
		int const distance = FPU::Ftol(Math::sqrt(z * z + y * y + x * x)); // 0x4CAC40 (the sums are exact)
		if (distance < RulesClass::Instance->CloseEnough && !foot->HasAnyLink()) { // +0x1718; 0x65AE30
			int const height = MovingDestination.Z - foot->Location.Z;
			CoordStruct const at = foot->Location;
			if ((height < 0 ? -height : height) < LevelHeightCopy * 2
				&& MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Land != LandType::Tunnel) { // +0xEC
				foot->SetSpeedPercentage(0.0);
				foot->SetDestination(nullptr, true);
				foot->PathDirections[0] = -1;
				Stop_Moving();
				IsMoving = false;
				return;
			}
		}
		bool alt = false;
		if ((cell->Flags & 0x100u) != 0) {
			int const levels = foot->Location.Z / LevelHeightCopy - cell->Level; // +0x11B
			alt = (levels < 0 ? -levels : levels) > 2;
		}
		cell->ScatterContent(ZeroCoord, true, true, alt); // 0x481670
		return;
	}
	case 2: {
		// Blocked by something moving: the blockage wait starts ([General]
		// BlockagePathDelay) unless running. While the path delay runs the
		// walker turns toward the cell; after it a path is asked for (mode
		// 1, or 2 once the blockage wait is over) and the delay restarted:
		// found, slot 318 (a bare false) is told; else within reach, slot
		// 317 (a hunt ends); else no destination.
		if (!foot->IsWaitingBlockagePath) {
			foot->IsWaitingBlockagePath = true;
			foot->BlockagePathTimer.Start(RulesClass::Instance->BlockagePathDelay); // +0x668; +0x1768
		}
		if (foot->PathDelayTimer.GetTimeLeft() != 0) {
			CoordStruct here;
			foot->GetCoords(&here);
			Do_Turn(MechFacing(here, nextCoords));
			return;
		}
		bool const waited = foot->IsWaitingBlockagePath && foot->BlockagePathTimer.GetTimeLeft() == 0;
		bool const found = foot->UpdatePathfinding(MechCellOf(MovingDestination), 0, waited ? 2 : 1);
		foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, 900.0)));
		if (found) {
			foot->vt_entry_4F8(); // slot 318
			return;
		}
		if (foot->IsInSameZoneAsCoords(MovingDestination)) {
			foot->vt_entry_4F4(); // slot 317
			return;
		}
		foot->SetDestination(nullptr, true);
		return;
	}
	case 3:
		// A gate: opened for it (MapClass::MakeTraversable); ten waits again.
		MapClass::Instance.MakeTraversable(foot, next); // 0x578AD0
		foot->PathWaitTimes = 10;
		return;
	case 1:
		// Cloaked: what stands there is revealed; then as 7.
		MapClass::Instance.GetCellAt(next)->RevealCellObjects(); // 0x483480
		[[fallthrough]];
	case 7:
		// No way: retrying, the path is asked for again.
		if (retry) {
			again();
		}
		return;
	case 4:
	case 5: {
		// Something to destroy in the way: retrying, the path is asked for
		// again; else an enemy there (or a wall without anyone) is attacked
		// (slot 125, Attack); then as below.
		CoordStruct const corner{0, 0, 0};
		ObjectClass * const object = MapClass::Instance.GetCellAt(next)->GetSomeObject(corner, false); // 0x47C5A0
		if (retry) {
			again();
			return;
		}
		if (object != nullptr) {
			if (!foot->Owner->IsAlliedWith(object)) { // +0x21C; 0x4F9A90
				foot->Override_Mission(Mission::Attack, object, nullptr); // slot 125
			}
		} else if (MapClass::Instance.GetCellAt(next)->OverlayTypeIndex != -1
			&& OverlayTypeClass::ArrayItems[MapClass::Instance.GetCellAt(next)->OverlayTypeIndex]->Wall) { // +0x2A8
			foot->Override_Mission(Mission::Attack, MapClass::Instance.GetCellAt(next), nullptr);
		}
		break;
	}
	default:
		break;
	}
	// No path, stopped, unflagged (written twice).
	foot->PathDirections[0] = -1;
	foot->SetSpeedPercentage(0.0);
	Stop_Moving();
	foot->ShouldScanForTarget = false;
}

// gamemd 0x5B17B0 MechLocomotionClass::Set_Head_To_Coord(CoordStruct const &) (?)
bool MechLocomotionClass::Set_Head_To_Coord(CoordStruct const & to)
{
	CoordStruct head = to;
	if (!Same(to, ZeroCoord)) {
		head.Z = MapClass::Instance.GetZPos(head); // 0x578080
		if ((MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->Flags & 0x100u) != 0) { // 0x565730; +0x140: a bridge
			// Above a bridge (more than three levels over the ground): on
			// it. The sum wraps as 32-bit arithmetic does.
			int const limit = static_cast<int>(static_cast<unsigned>(head.Z) + 3u * static_cast<unsigned>(LevelHeightCopy));
			if (LinkedTo->Location.Z > limit) { // +0x9C
				head.Z += InitialValues::g_abee44; // this file's copy of the bridge's height (0xABEE44)
			}
		}
	}
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x24
		LinkedTo->UnmarkAllOccupationBits(HeadToCoord); // slot 61
	}
	ObjectClass * const object = LinkedTo; // +0x0C
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{head.X, head.Y}); // 0x565730
	if (cell->CollectCrate(static_cast<FootClass *>(object)) && !LinkedTo->InLimbo) { // 0x481A00; +0x81
		HeadToCoord = head;
	} else {
		HeadToCoord = ZeroCoord;
		if (!LinkedTo->IsAlive) { // +0x90
			return false;
		}
	}
	if (!Same(HeadToCoord, ZeroCoord)) {
		LinkedTo->MarkAllOccupationBits(HeadToCoord); // slot 60
		return true;
	}
	CoordStruct const where = LinkedTo->Location;
	LinkedTo->MarkAllOccupationBits(where); // slot 60
	return false;
}

// gamemd 0x5B19A0 MechLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL MechLocomotionClass::Load(IStream * stream)
{
	// The vtables (0x7EDC38, 0x7EDB6C) stored again after a successful
	// load are the language's part here: the image never replaces them.
	return Load_Image(stream);
}

void MechLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7EDC38u, 0x7EDB6Cu);
	PutCoord(image, 0x18, MovingDestination);
	PutCoord(image, 0x24, HeadToCoord);
	image[0x30] = IsMoving ? 1 : 0;
}

void MechLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	MovingDestination = GetCoord(image, 0x18);
	HeadToCoord = GetCoord(image, 0x24);
	IsMoving = image[0x30] != 0;
}
