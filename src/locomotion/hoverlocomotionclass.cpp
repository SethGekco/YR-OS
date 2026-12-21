#include "locomotion/hoverlocomotionclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "runtime/pending.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"

#include <cmath>

namespace {

// The zero coordinate at 0xA8F180 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_a8f180, InitialValues::g_a8f184, InitialValues::g_a8f188};

// This file's copy of the height of a level in leptons (0xA8F1C0, 104 once
// the startup code has run).
int & LevelHeightCopy = InitialValues::g_a8f1c0;

// (?) Four levels (0xA8F1B4: this file's level height times four, 416),
// the height of a bridge deck over its ground. Named by behavior.
int & BridgeHeightCopy = InitialValues::g_a8f1b4;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// pi / 2, the double at 0x7E2820.
constexpr double HalfPi = 0x1.921fb54442d18p+0;

// The facing from `from` toward `to` as Process and Steer work it out:
// atan2(from.Y - to.Y, to.X - from.X) (the integer differences exact) less
// pi / 2, times -65536 / (2 pi) (0x7E2818), truncated (0x7C5F00) and cut
// to 16 bits.
DirStruct FacingToward(CoordStruct const & from, CoordStruct const & to)
{
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X)); // 0x4CAE30
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, HalfPi), -0x1.45f07af68ecefp+13));
	DirStruct facing;
	facing.Raw = static_cast<unsigned short>(raw);
	facing.Padding = 0;
	return facing;
}

// [General] HoverBoost, HoverAcceleration and HoverBrake (YRpp's names),
// read together.
struct HoverRules
{
	double Boost;
	double Acceleration;
	double Brake;
};

HoverRules HoverRulesOf(RulesClass const * rules)
{
	return HoverRules{rules->HoverBoost, rules->HoverAcceleration, rules->HoverBrake}; // +0x5D8, +0x5E0, +0x5E8
}

// The level distance from `here` to `to`, the squares summed X then Y,
// the table root, truncated.
int LevelDistance(CoordStruct const & here, CoordStruct const & to)
{
	double const dx = static_cast<double>(here.X - to.X);
	double const dy = static_cast<double>(here.Y - to.Y);
	return FPU::Ftol(Math::sqrt(dx * dx + dy * dy)); // 0x4CAC40
}

} // namespace

// Power_Off and Shove write this body out; here they call it.
// gamemd 0x517020 HoverLocomotionClass::Kick() (?)
void HoverLocomotionClass::Kick()
{
	unknown_bool_68 = true; // +0x68
	unknown_int_6C = ScenarioClass::Instance->Random.RandomRanged(20, 30); // +0x6C; the scenario +0x218
	if (ScenarioClass::Instance->Random.RandomRanged(0, 99) < 50) {
		unknown_int_6C = -unknown_int_6C;
	}
}

// gamemd 0x515E30 HoverLocomotionClass::HaltAndForget() (?)
void HoverLocomotionClass::HaltAndForget()
{
	static_cast<TechnoClass *>(LinkedTo)->SetDestination(nullptr, true); // slot 288
	CurrentSpeed = 0.0; // +0x50
	MaxSpeed = 0.0;     // +0x48
	static_cast<FootClass *>(LinkedTo)->SetSpeedPercentage(0.0); // slot 337
}

// gamemd 0x515E60 HoverLocomotionClass::HaltHere() (?)
void HoverLocomotionClass::HaltHere()
{
	CurrentSpeed = 0.0; // +0x50
	MaxSpeed = 0.0;     // +0x48
	static_cast<FootClass *>(LinkedTo)->SetSpeedPercentage(0.0); // slot 337
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x24 against 0xA8F180
		LinkedTo->UnmarkAllOccupationBits(HeadToCoord); // slot 61
		HeadToCoord = ZeroCoord;
	}
}

// gamemd 0x513C20 HoverLocomotionClass::HoverLocomotionClass()
HoverLocomotionClass::HoverLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	MovingDestination = CoordStruct{0, 0, 0}; // +0x18  the zero coordinate at 0xA8F180
	HeadToCoord = CoordStruct{0, 0, 0};       // +0x24
	LocomotionFacing = FacingClass(0);        // +0x30  constructed in place
	MaxSpeed = 0.0;                           // +0x48
	CurrentSpeed = 0.0;                       // +0x50
	BoostSpeed = 1.0;                         // +0x58
	CurrentWobbles = 0.0;                     // +0x60
	unknown_bool_68 = false;                  // +0x68
	unknown_int_6C = 0;                       // +0x6C
	unknown_bool_70 = false;                  // +0x70
}

// gamemd 0x513CB0 HoverLocomotionClass::Link_To_Object(void *)
int OPENYR_SYSTEM_CALL HoverLocomotionClass::Link_To_Object(void * object)
{
	int const result = LocomotionClass::Link_To_Object(object); // 0x55A710
	// The linked object's type through its slot 33; no null test. The
	// whole facing (six dwords) is replaced.
	TechnoTypeClass const * const type = LinkedTo->GetTechnoType(); // +0x0C
	LocomotionFacing = FacingClass(type->ROT << 1); // +0x71C; +0x30
	return result;
}

// (0x513D00 is the same body without the delete: both vtables, then the
// base's part, 0x55A6F0.)
// gamemd 0x5172C0 HoverLocomotionClass::~HoverLocomotionClass()
// gamemd 0x513D00 HoverLocomotionClass::~HoverLocomotionClass() (?)
HoverLocomotionClass::~HoverLocomotionClass()
{
}

// gamemd 0x517070 HoverLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL HoverLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582742, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::HoverLocomotion;
	return 0;
}

// gamemd 0x514C30 HoverLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Is_Moving()
{
	return !(Same(MovingDestination, ZeroCoord) && Same(HeadToCoord, ZeroCoord));
}

// gamemd 0x514CB0 HoverLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL HoverLocomotionClass::Destination()
{
	if (Same(MovingDestination, ZeroCoord)) {
		return ZeroCoord;
	}
	return MovingDestination;
}

// gamemd 0x514D10 HoverLocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL HoverLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x5142A0 HoverLocomotionClass::Shadow_Matrix(VoxelIndexKey*)
Matrix3D OPENYR_SYSTEM_CALL HoverLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8); the
	// forward angle is only looked at when the sideways one is small.
	if ((std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005
			|| std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005)
		&& key != nullptr) {
		key->Value = -1;
	}
	return LocomotionClass::Shadow_Matrix(key); // 0x55A7D0, not through the vtable
}

// gamemd 0x516370 HoverLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL HoverLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing);
}

// gamemd 0x516320 HoverLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL HoverLocomotionClass::Stop_Moving()
{
	// HeadToCoord is left as it is either way.
	if (!Same(MovingDestination, HeadToCoord)) {
		MovingDestination = ZeroCoord; // 0xA8F180
		static_cast<FootClass *>(LinkedTo)->PathDirections[0] = -1; // +0x5E0
	}
}

// gamemd 0x516BF0 HoverLocomotionClass::Power_Off()
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Power_Off()
{
	if (Is_Powered()) { // slot 24
		Mission const mission = static_cast<FootClass const *>(LinkedTo)->CurrentMission;
		if (mission != Mission::Sleep && mission != Mission::Enter) {
			Kick();
		}
	}
	if (Is_Moving()) { // slot 4
		Stop_Moving(); // slot 18
	}
	return LocomotionClass::Power_Off(); // 0x55A910, not through the vtable
}

// gamemd 0x516C70 HoverLocomotionClass::Is_Powered()
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Is_Powered()
{
	if (!LocomotionClass::Is_Powered()) { // 0x55A930, not through the vtable
		if (LinkedTo->GetHeight() <= 0) { // slot 114
			return false;
		}
	}
	return true;
}

// gamemd 0x516CA0 HoverLocomotionClass::Is_Ion_Sensitive()
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Is_Ion_Sensitive()
{
	TechnoClass * const linked = static_cast<TechnoClass *>(LinkedTo);
	if (linked->HasAnyLink()) {
		TechnoClass * const contact = linked->GetNthLink(0);
		// The link is asked for a second time for its type.
		if (contact->WhatAmI() == AbstractType::Building
			&& static_cast<BuildingClass *>(linked->GetNthLink(0))->Type->WeaponsFactory) { // +0x520, +0x16BD
			return false;
		}
	}
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{linked->Location.X, linked->Location.Y});
	BuildingClass * const building = static_cast<BuildingClass *>(cell->GetBuilding());
	if (building != nullptr && building->Type->WeaponsFactory) {
		// Both positions as cells (leptons divided by 256 toward zero), the
		// differences taken as 16-bit values.
		auto const toCell = [](int leptons) {
			return static_cast<short>((leptons + ((leptons >> 31) & 0xFF)) >> 8);
		};
		short const dx = static_cast<short>(toCell(linked->Location.X) - toCell(building->Location.X));
		short const dy = static_cast<short>(toCell(linked->Location.Y) - toCell(building->Location.Y));
		// Quirk: column 1 is not among them.
		if ((dx == 0 || dx == 2 || dx == 3) && dy == 1) {
			return false;
		}
	}
	return true;
}

// gamemd 0x516E10 HoverLocomotionClass::Push(DirStruct)
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Push(DirStruct direction)
{
	if (!Is_Powered() || unknown_bool_70) { // slot 24
		return false;
	}
	FootClass * const linked = static_cast<FootClass *>(LinkedTo);
	CellStruct here;
	linked->GetMapCoords(&here); // slot 110
	// The direction as one of eight, rounded to the nearest.
	unsigned const facing = (((static_cast<unsigned>(direction.Raw) >> 12) + 1) >> 1) & 7;
	CellStruct const there{
		static_cast<short>(here.X + Unsorted::AdjacentCell[facing].X),
		static_cast<short>(here.Y + Unsorted::AdjacentCell[facing].Y)};
	if (linked->IsCellOccupied(MapClass::Instance.GetCellAt(there), static_cast<FacingType>(-1), -1, nullptr, true) != 0) { // slot 107
		return false;
	}
	unknown_bool_70 = true;
	CoordStruct const center{there.X * 256 + 128, there.Y * 256 + 128, 0};
	if (!Is_Moving()) { // slot 4
		Move_To(center); // slot 17
		return true;
	}
	linked->PathDirections[0] = -1; // +0x5E0
	if (!Same(HeadToCoord, ZeroCoord)) {
		linked->UnmarkAllOccupationBits(HeadToCoord); // slot 61
	}
	HeadToCoord = center;
	int const ground = MapClass::Instance.GetZPos(HeadToCoord);
	HeadToCoord.Z = ground;
	// A craft three levels or more over that ground is taken to be on the
	// bridge there.
	if (linked->Location.Z >= ground + LevelHeightCopy * 3) {
		HeadToCoord.Z = ground + BridgeHeightCopy;
	}
	linked->MarkAllOccupationBits(HeadToCoord); // slot 60
	return true;
}

// gamemd 0x516FC0 HoverLocomotionClass::Shove(DirStruct)
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Shove(DirStruct direction)
{
	if (Push(direction)) { // slot 26
		Kick();
		return true;
	}
	return false;
}

// gamemd 0x514D90 HoverLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL HoverLocomotionClass::Move_To(CoordStruct to)
{
	MovingDestination = to; // +0x18
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	if (foot->IsParalyzed()) { // slot 224
		return;
	}
	if (Is_Powered() && Is_Ion_Sensitive() && foot->Owner->IonSensitivesShouldBeOffline()) { // slots 24, 25; +0x21C; 0x53A130
		Power_Off(); // slot 23
	}
	MovingDestination.Z = MapClass::Instance.GetZPos(MovingDestination); // 0x578080
	if ((MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->Flags & 0x100u) != 0) { // 0x565730; +0x140
		MovingDestination.Z += BridgeHeightCopy; // 0xA8F1B4
	}
	if (Same(to, ZeroCoord)) {
		return;
	}
	if (!Is_Powered()) { // slot 24
		return;
	}
	if (!Is_Moving_Now()) { // slot 32
		foot->SetSpeedPercentage(1.0); // slot 337
		Path_Step(0);                  // 0x5164D0
		Head_To_Next_Cell(true);       // 0x514F70
		return;
	}
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x24
		return;
	}
	// The executable then asks whether HeadToCoord is the zero coordinate
	// again and, when it is not, whether the object stands in its cell
	// (slot 110), to decide on the Head_To_Next_Cell call below: dead
	// code after the test above, so the call is always made.
	MaxSpeed = 1.0;                // +0x48
	foot->SetSpeedPercentage(1.0); // slot 337
	Path_Step(0);                  // 0x5164D0
	Head_To_Next_Cell(true);       // 0x514F70
}

namespace {

// The cell a coordinate is in (division toward zero), as the executable
// compares cells: 16 bits each.
CellStruct HoverCellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The distance between two coordinates, truncated (the game's square root
// of the sum of the squares).
int HoverDistance(CoordStruct const & from, CoordStruct const & to)
{
	double const x = static_cast<double>(from.X - to.X);
	double const y = static_cast<double>(from.Y - to.Y);
	double const z = static_cast<double>(from.Z - to.Z);
	return FPU::Ftol(Math::sqrt(x * x + y * y + z * z)); // 0x4CAC40; 0x7C5F00
}

} // namespace

// gamemd 0x5164D0 HoverLocomotionClass::Path_Step(int) (?)
// (From the disassembly: the pseudocode loses the arguments of slot 288
// and of the path request.)
void HoverLocomotionClass::Path_Step(int mode)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	CutPathShort(); // 0x5163B0
	int const firstStep = foot->PathDirections[0]; // +0x5E0

	// In the destination's cell already, within two levels (strictly) of
	// where the object is headed: it stops and has no destination.
	if (!Same(MovingDestination, ZeroCoord)) { // +0x18
		CellStruct here;
		foot->GetMapCoords(&here); // slot 110
		CellStruct const there = HoverCellOf(MovingDestination);
		if (here.X == there.X && here.Y == there.Y) {
			CoordStruct headed;
			int const gap = foot->GetDestination(&headed, nullptr)->Z - MovingDestination.Z; // slot 19
			if ((gap < 0 ? -gap : gap) < LevelHeightCopy * 2) { // 0xA8F1C0
				Stop_Moving(); // slot 18
				foot->SetDestination(nullptr, true); // slot 288
				return;
			}
		}
	}
	// Only without a path, with somewhere to go, not already there (within
	// two levels, this time inclusive), and once the path delay is over.
	if (firstStep != -1 || Same(MovingDestination, ZeroCoord)) {
		return;
	}
	{
		CellStruct here;
		foot->GetMapCoords(&here);
		CellStruct const there = HoverCellOf(MovingDestination);
		if (here.X == there.X && here.Y == there.Y) {
			CoordStruct headed;
			int const gap = foot->GetDestination(&headed, nullptr)->Z - MovingDestination.Z;
			if ((gap < 0 ? -gap : gap) <= LevelHeightCopy * 2) {
				return;
			}
		}
	}
	if (foot->PathDelayTimer.GetTimeLeft() != 0) { // +0x640
		return;
	}

	if (foot->UpdatePathfinding(HoverCellOf(MovingDestination), 0, mode)) { // 0x4D3920
		// A path: the next request waits [General] PathDelay minutes. When
		// the first step leads to a usable cell the object would find held
		// for now (6) by a techno of a house allied with its own: unless it
		// is close enough to the destination ([General] CloseEnough, not
		// in radio contact, within two levels, not in a tunnel), in which
		// case it stops and has no destination, that cell's content is
		// scattered (the bridge's when the cell is a bridge head more than
		// two levels from the object's height).
		foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, 900.0))); // +0x1760; 0x7E27F8
		CoordStruct where;
		CellStruct const from = HoverCellOf(*foot->GetCoords(&where)); // slot 18
		CellStruct const & step = Unsorted::AdjacentCell[foot->PathDirections[0] & 7]; // 0x89F688
		CellStruct const next{static_cast<short>(from.X + step.X), static_cast<short>(from.Y + step.Y)};
		if (MapClass::Instance.IsWithinUsableArea(next, true)) { // 0x578460
			int const level = foot->GetCellLevel(); // 0x5F5F00
			CellClass * const cell = MapClass::Instance.GetCellAt(next); // 0x5657A0
			if (foot->IsCellOccupied(cell, static_cast<FacingType>(foot->PathDirections[0]), level, nullptr, true) == 6) { // slot 107
				CellClass * const nextCell = MapClass::Instance.GetCellAt(next);
				CoordStruct const location = foot->Location; // +0x9C
				CoordStruct centre{next.X * 256 + 128, next.Y * 256 + 128, 0};
				bool const high = location.Z > MapClass::Instance.GetZPos(centre) + LevelHeightCopy * 3; // 0x578080
				ObjectClass * const blocker = nextCell->FindTechnoNearestTo(Point2D{0, 0}, high, nullptr); // 0x47C3D0
				if (blocker != nullptr && foot->Owner->IsAlliedWith(blocker)) { // +0x21C; 0x4F9A90
					CoordStruct here;
					foot->GetCoords(&here);
					int const height = MovingDestination.Z - foot->Location.Z;
					if (HoverDistance(here, MovingDestination) < RulesClass::Instance->CloseEnough // +0x1718
						&& !foot->HasAnyLink() // 0x65AE30
						&& (height < 0 ? -height : height) < LevelHeightCopy * 2) {
						CoordStruct const at = foot->Location;
						if (MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Land != LandType::Tunnel) { // 0x565730; +0xEC
							Stop_Moving();
							foot->SetDestination(nullptr, true);
							return;
						}
					}
					bool alt = false;
					if ((nextCell->Flags & 0x100u) != 0) { // +0x140: a bridge head
						int const levels = foot->Location.Z / LevelHeightCopy - nextCell->Level; // +0x11B
						alt = (levels < 0 ? -levels : levels) > 2;
					}
					nextCell->ScatterContent(ZeroCoord, true, true, alt); // 0x481670
				}
			}
		}
		foot->PathWaitTimes = 10; // +0x64C
		return;
	}

	// No path: the next request waits PathDelay minutes too.
	foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, 900.0)));
	if (!foot->IsInSameZoneAsCoords(MovingDestination)) { // slot 179
		// Out of reach: no destination.
		foot->SetDestination(nullptr, true);
		return;
	}
	bool given = false;
	if (!foot->IsEntering()) { // 0x4DA2A0
		CoordStruct here;
		foot->GetCoords(&here);
		Mission const mission = foot->GetCurrentMission(); // slot 97
		if (HoverDistance(here, MovingDestination) < RulesClass::Instance->CloseEnough
			&& (mission == Mission::Move || foot->GetCurrentMission() == Mission::Area_Guard)) {
			// Close enough moving or area-guarding: done.
			foot->SetDestination(nullptr, true);
			if (!foot->IsAlive) { // +0x90
				return;
			}
			given = true;
		}
	}
	if (!given) {
		if (foot->PathWaitTimes > 0) {
			// Waits a little more.
			--foot->PathWaitTimes;
		} else {
			// Out of patience: no destination; a foot flagged at +0x68A
			// scolds ([AudioVisual] ScoldSound) and is no longer flagged.
			foot->SetDestination(nullptr, true);
			if (!foot->IsAlive) {
				return;
			}
			if (foot->ShouldScanForTarget) { // +0x68A
				VocClass::PlayGlobal(RulesClass::Instance->ScoldSound, 0x2000, 1.0f, nullptr); // +0x700; 0x750920
			}
			foot->ShouldScanForTarget = false;
		}
	}
	// Stopped: a target out of reach is dropped (the team scan-limited).
	if (!Is_Moving()) { // slot 4
		if (foot->Target != nullptr && !foot->IsCloseEnoughToAttack(foot->Target)) { // +0x2B4; slot 235
			foot->IsScanLimited = true; // +0x688
			if (foot->Team != nullptr) { // +0x5D4
				foot->Team->ScanLimit(); // 0x6EC3A0
			}
			foot->SetTarget(nullptr); // slot 242
		}
	}
	// The cell it was heading to is let go.
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x24
		foot->UnmarkAllOccupationBits(HeadToCoord); // slot 61
		HeadToCoord = ZeroCoord;
	}
	Stop_Moving();
}

namespace {

// The path moves up one step: PathDirections[1..23] to [0..22] (rep movsd)
// and the last one -1.
void ShiftPath(FootClass * foot)
{
	for (int i = 0; i < 23; ++i) {
		foot->PathDirections[i] = foot->PathDirections[i + 1]; // +0x5E0
	}
	foot->PathDirections[23] = -1; // +0x63C
}

} // namespace

// gamemd 0x514F70 HoverLocomotionClass::Head_To_Next_Cell(bool) (?)
// (From the disassembly: the pseudocode loses the stack arguments of the
// cell questions and of the switch's cases.)
int HoverLocomotionClass::Head_To_Next_Cell(bool retry)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	ObjectClass * const object = LinkedTo;
	// The craft stops: no speed, the object's speed percentage 0.0.
	auto halt = [&]() {
		CurrentSpeed = 0.0; // +0x50
		MaxSpeed = 0.0;     // +0x48
		foot->SetSpeedPercentage(0.0); // slot 337
	};
	// The cell it headed to is let go.
	auto letGo = [&]() {
		if (!Same(HeadToCoord, ZeroCoord)) { // +0x24
			object->UnmarkAllOccupationBits(HeadToCoord); // slot 61
			HeadToCoord = ZeroCoord;
		}
	};
	// Its path forgotten and asked for again at once (no delay), then
	// this step once more without retrying.
	auto again = [&]() {
		foot->PathDelayTimer.Start(0); // +0x640 (the clock word from the stack)
		foot->PathDirections[0] = -1;  // +0x5E0
		Path_Step(0);                  // 0x5164D0
		return Head_To_Next_Cell(false);
	};

	letGo();
	if (foot->IsParalyzed()) { // slot 224
		return 7;
	}
	if (!Is_Moving() || Same(MovingDestination, ZeroCoord)) { // slot 4; +0x18
		return 0;
	}
	int const direction = foot->PathDirections[0];

	if (direction == 8) {
		// Into the tunnel under it: through to its exit cell.
		CoordStruct const where = object->Location; // +0x9C
		int const tube = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->TubeIndex; // 0x565730; +0x116
		if (tube < 0 || tube >= TubeClass::ArrayCount) { // 0x8B4148
			// No tunnel: no path, no destination (told twice), stopped.
			foot->PathDirections[0] = -1;
			HeadToCoord = ZeroCoord;
			foot->SetDestination(nullptr, true); // slot 288
			halt();
			foot->SetDestination(nullptr, true);
			return 7;
		}
		object->Mark(MarkType::Up); // slot 73
		CoordStruct const at = object->Location;
		object->UnmarkAllOccupationBits(at);
		TubeClass * const tunnel = TubeClass::ArrayItems[tube]; // 0x8B413C
		CellStruct const exit = tunnel->ExitCell; // +0x28
		HeadToCoord = CoordStruct{exit.X * 256 + 128, exit.Y * 256 + 128, 0};
		ShiftPath(foot);
		foot->CurrentMapCoords = HoverCellOf(HeadToCoord); // +0x558
		foot->TubeIndex = static_cast<signed char>(tube);   // +0x684
		foot->TubeFaceIndex = 0;                             // +0x685
		// Where it goes in the tunnel: its first step's cell (from the
		// entrance, the first face) as an offset from the entrance's
		// centre, from where the object is; the height (below) climbs
		// evenly to the exit's ground over the tunnel's steps.
		CellStruct const enter = tunnel->EnterCell; // +0x24
		CellStruct const & step = Unsorted::AdjacentCell[tunnel->Faces[0] & 7]; // +0x30; 0x89F688
		CellStruct const first{static_cast<short>(enter.X + step.X), static_cast<short>(enter.Y + step.Y)};
		CoordStruct firstCoords;
		MapClass::Instance.GetCellAt(first)->GetCellCoords(&firstCoords); // 0x5657A0; 0x480A30
		CoordStruct const location = object->Location;
		foot->CurrentTunnelCoords = CoordStruct{firstCoords.X - (enter.X * 256 + 128) + location.X, // +0x568
			location.Y + (firstCoords.Y - (enter.Y * 256 + 128)), firstCoords.Z + location.Z};
		int const z = object->GetZ(); // slot 116
		int const here = MapClass::Instance.GetZPos(object->Location); // 0x578080
		CoordStruct const exitCentre{exit.X * 256 + 128, exit.Y * 256 + 128, 0};
		int const there = MapClass::Instance.GetZPos(exitCentre);
		int const steps = tunnel->FaceCount; // +0x1C0
		if constexpr (Fixes::Enabled) {
			// FIX LocomotorTunnelNoSteps: the executable divides by a tunnel's
			// step count of 0 (an integer divide fault); this climbs nothing
			// for it.
			if (steps == 0) {
				foot->CurrentTunnelCoords.Z = z;
				return 7;
			}
		}
		foot->CurrentTunnelCoords.Z = (there - here) / steps + z;
		return 7;
	}
	if (direction == -1) {
		// No path: asked for.
		Path_Step(0);
		return 0;
	}

	// The next cell along the path, its ground's height (a bridge's deck
	// when the object is three levels or more above that ground: the
	// cell's bridge is not asked about).
	CellStruct mine;
	foot->GetMapCoords(&mine); // slot 110
	unsigned const facing = static_cast<unsigned>(direction) & 7;
	CellStruct const & step = Unsorted::AdjacentCell[facing]; // 0x89F688
	CellStruct const next{static_cast<short>(mine.X + step.X), static_cast<short>(mine.Y + step.Y)};
	HeadToCoord = CoordStruct{next.X * 256 + 128, next.Y * 256 + 128, 0};
	HeadToCoord.Z = MapClass::Instance.GetZPos(HeadToCoord); // 0x578080
	if (object->Location.Z >= HeadToCoord.Z + LevelHeightCopy * 3) { // 0xA8F1C0
		HeadToCoord.Z += BridgeHeightCopy; // 0xA8F1B4
	}
	// The crate there; refused (on the map): no path, no destination,
	// stopped, unless it died or is falling.
	CellClass * const target = MapClass::Instance.GetTargetCell(Point2D{HeadToCoord.X, HeadToCoord.Y}); // 0x565730
	if (!target->CollectCrate(foot) && !object->InLimbo) { // 0x481A00; +0x81
		if (object->IsAlive && !object->IsFallingDown) { // +0x90, +0x8D
			foot->PathDirections[0] = -1;
			HeadToCoord = ZeroCoord;
			foot->SetDestination(nullptr, true); // slot 288
			halt();
		}
		return 7;
	}
	if (!object->IsAlive || object->InLimbo || object->IsFallingDown) {
		return 7;
	}
	// A move onto or off a bridge is noted (+0x68B).
	CoordStruct const location = object->Location;
	CoordStruct const ahead{location.X + Unsorted::AdjacentCoord[facing].X, location.Y + Unsorted::AdjacentCoord[facing].Y, // 0x89F6D8
		location.Z};
	bool const bridgeAhead = (MapClass::Instance.GetTargetCell(Point2D{ahead.X, ahead.Y})->Flags & 0x100u) != 0; // +0x140
	if (bridgeAhead != object->OnBridge) { // +0x8C
		foot->unknown_bool_68B = true;
	}

	// May it go there?
	CellStruct const cell = HoverCellOf(HeadToCoord);
	int const level = object->GetCellLevel(); // 0x5F5F00
	int result = object->IsCellOccupied(MapClass::Instance.GetCellAt(cell), static_cast<FacingType>(direction), level, nullptr,
		true); // slot 107
	switch (result) {
	case 0: {
		// Free: off it goes. Its position told (slot 99, 2); a live object
		// on the map claims the cell (on the playfield), the path moves
		// up a step and the cell is its current one.
		object->UpdatePosition(2); // slot 99
		if (!object->IsAlive || object->InLimbo || object->IsFallingDown) {
			return 7;
		}
		if (foot->IsInPlayfield) { // +0x3D5
			object->MarkAllOccupationBits(HeadToCoord); // slot 60
		}
		ShiftPath(foot);
		foot->CurrentMapCoords = HoverCellOf(HeadToCoord); // +0x558
		return result;
	}
	case 1:
	case 7: {
		// Never there (cloaked, or no way): what stands there is revealed;
		// retrying, the path is asked for again at once.
		MapClass::Instance.GetTargetCell(Point2D{HeadToCoord.X, HeadToCoord.Y})->RevealCellObjects(); // 0x483480
		if (retry) {
			halt();
			letGo();
			result = again();
		}
		if (result != 0) {
			// Stopped, heading nowhere (the cell, cleared, is not let go).
			HeadToCoord = ZeroCoord;
			halt();
		}
		return result;
	}
	case 2: {
		// Blocked by something moving: stopped; the blockage wait starts
		// ([General] BlockagePathDelay) unless running; a path delay that
		// is over drops the path; the path step is told 1, or 2 once the
		// blockage wait is over.
		HeadToCoord = ZeroCoord;
		halt();
		if (!foot->IsWaitingBlockagePath) { // +0x6B7
			foot->IsWaitingBlockagePath = true;
			foot->BlockagePathTimer.Start(RulesClass::Instance->BlockagePathDelay); // +0x668; +0x1768
		}
		if (foot->PathDelayTimer.GetTimeLeft() == 0) {
			foot->PathDirections[0] = -1;
		}
		bool const waited = foot->IsWaitingBlockagePath && foot->BlockagePathTimer.GetTimeLeft() == 0;
		Path_Step(waited ? 2 : 1);
		return result;
	}
	case 3: {
		// A gate: opened for it (MapClass::MakeTraversable); stopped.
		HeadToCoord = ZeroCoord;
		MapClass::Instance.MakeTraversable(object, cell); // 0x578AD0
		halt();
		return result;
	}
	case 4:
	case 5: {
		// Something to destroy in the way: retrying, the path is asked for
		// again; else an enemy there (or a wall without anyone) is
		// attacked (slot 125, Attack).
		HeadToCoord = ZeroCoord;
		if (retry) {
			halt();
			return again();
		}
		CoordStruct const corner{0, 0, 0};
		if (MapClass::Instance.GetCellAt(cell)->GetSomeObject(corner, false) == nullptr) { // 0x47C5A0
			if (MapClass::Instance.GetCellAt(cell)->OverlayTypeIndex != -1 // +0x44
				&& OverlayTypeClass::ArrayItems[MapClass::Instance.GetCellAt(cell)->OverlayTypeIndex]->Wall) { // 0xA83D84; +0x2A8
				foot->Override_Mission(Mission::Attack, MapClass::Instance.GetCellAt(cell), nullptr); // slot 125
			}
			return result;
		}
		if (!foot->Owner->IsAlliedWith(MapClass::Instance.GetCellAt(cell)->GetSomeObject(corner, false))) { // +0x21C; 0x4F9A90
			foot->Override_Mission(Mission::Attack, MapClass::Instance.GetCellAt(cell)->GetSomeObject(corner, false), nullptr);
		}
		return result;
	}
	case 6: {
		// Held for now by a friend: retrying, the path is asked for again.
		// Else close enough to the destination ([General] CloseEnough,
		// within two levels, not in a tunnel) it stops there for good;
		// otherwise what stands there is scattered (the bridge's content
		// when the cell is a bridge head more than two levels from the
		// object) and the craft stops.
		if (retry) {
			HeadToCoord = ZeroCoord;
			halt();
			return again();
		}
		CoordStruct here;
		object->GetCoords(&here); // slot 18
		Vector3D<int> const offset{here.X - MovingDestination.X, here.Y - MovingDestination.Y, here.Z - MovingDestination.Z};
		if (Math::Length(offset) < RulesClass::Instance->CloseEnough) { // 0x41C380; +0x1718
			int const height = MovingDestination.Z - object->Location.Z;
			CoordStruct const at = object->Location;
			if ((height < 0 ? -height : height) < LevelHeightCopy * 2
				&& MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Land != LandType::Tunnel) { // +0xEC
				Stop_Moving(); // slot 18
				foot->SetDestination(nullptr, true);
				return 7;
			}
		}
		bool alt = false;
		if ((MapClass::Instance.GetTargetCell(Point2D{HeadToCoord.X, HeadToCoord.Y})->Flags & 0x100u) != 0) {
			int const z = object->Location.Z;
			int const levels = z / LevelHeightCopy
				- MapClass::Instance.GetTargetCell(Point2D{HeadToCoord.X, HeadToCoord.Y})->Level; // +0x11B
			alt = (levels < 0 ? -levels : levels) > 2;
		}
		MapClass::Instance.GetTargetCell(Point2D{HeadToCoord.X, HeadToCoord.Y})->ScatterContent(ZeroCoord, true, true, alt); // 0x481670
		HeadToCoord = ZeroCoord;
		halt();
		return result;
	}
	default:
		return result;
	}
}

// gamemd 0x515ED0 HoverLocomotionClass::Steer() (?)
// (From the disassembly; the pseudocode loses the facing arguments.)
void HoverLocomotionClass::Steer()
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	if (!Is_Moving() || Same(HeadToCoord, ZeroCoord)) { // slot 4; +0x24
		if (Is_Moving() && Same(HeadToCoord, ZeroCoord)) {
			foot->SetSpeedPercentage(1.0); // slot 337
			Path_Step(0);                  // 0x5164D0
			Head_To_Next_Cell(true);       // 0x514F70
		}
		return;
	}
	CoordStruct here;
	foot->GetCoords(&here); // slot 18
	SameXY(here, HeadToCoord); // 0x517310, its answer unused
	DirStruct const toward = FacingToward(here, HeadToCoord);
	if (!unknown_bool_70) { // +0x70
		LocomotionFacing.SetDesired(toward); // +0x30; 0x4C9220
	} else {
		LocomotionFacing.SetCurrent(toward); // 0x4C9300
	}
	bool lined = false;
	if (Is_Powered()) { // slot 24
		int difference = static_cast<short>(LocomotionFacing.Current().Raw - toward.Raw); // 0x4C93D0
		if (difference < 0) {
			difference = -difference;
		}
		lined = difference <= 0x2000;
	}
	if (!lined && !unknown_bool_70) {
		MaxSpeed = 0.0; // +0x48
	} else {
		bool near = false;
		if (Same(MovingDestination, ZeroCoord)) { // +0x18
			CoordStruct at;
			foot->GetCoords(&at);
			Vector3D<int> const offset{at.X - HeadToCoord.X, at.Y - HeadToCoord.Y, at.Z - HeadToCoord.Z};
			near = Math::Length(offset) < 256; // 0x41C380
		} else {
			CoordStruct at;
			foot->GetCoords(&at);
			double const dx = static_cast<double>(at.X - MovingDestination.X);
			double const dy = static_cast<double>(at.Y - MovingDestination.Y);
			double const dz = static_cast<double>(at.Z - MovingDestination.Z);
			near = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy)) < 256;
		}
		if (near) {
			MaxSpeed = 0.5;
		} else {
			MaxSpeed = 1.0;
			if (unknown_bool_70) {
				CurrentSpeed = 1.0; // +0x50
			}
		}
	}
	HoverRules const rules = HoverRulesOf(RulesClass::Instance); // 0x8871E0
	if (MaxSpeed > 0.0) {
		BoostSpeed = 1.0; // +0x58
		// The first two path steps the same (+0x5E0, +0x5E4): boosted.
		int const step = foot->PathDirections[0];
		if (step != -1 && step == foot->PathDirections[1]) {
			BoostSpeed = rules.Boost;
		}
	}
	double target = FPU::Chop_Multiply(BoostSpeed, MaxSpeed);
	if (!(1.0 >= target)) { // a NaN too
		target = 1.0;
	}
	if (target > CurrentSpeed) {
		double const faster = FPU::Chop_Add(FPU::Chop_Divide(1.0, FPU::Chop_Multiply(rules.Acceleration, 900.0)), CurrentSpeed);
		CurrentSpeed = !(faster >= target) ? faster : target;
	}
	if (!(target >= CurrentSpeed)) {
		double const slower = FPU::Chop_Subtract(CurrentSpeed, FPU::Chop_Divide(1.0, FPU::Chop_Multiply(rules.Brake, 900.0)));
		CurrentSpeed = slower > 0.0 ? slower : 0.0;
	}
	if (MaxSpeed > 0.0 && !unknown_bool_70) {
		// The body turns toward the cell after HeadToCoord along the
		// path's first step (none for no step or a tunnel, 8).
		CoordStruct ahead = HeadToCoord;
		int const step = foot->PathDirections[0];
		if (step != -1 && step != 8) {
			ahead.X += Unsorted::AdjacentCoord[step & 7].X; // 0x89F6D8
			ahead.Y += Unsorted::AdjacentCoord[step & 7].Y;
		}
		CoordStruct at;
		foot->GetCoords(&at);
		foot->PrimaryFacing.SetDesired(FacingToward(at, ahead)); // +0x388
	}
}

// gamemd 0x514310 HoverLocomotionClass::Process()
// (From the disassembly; the pseudocode loses the stack slots.)
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Process()
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// Is_Moving is asked twice (through both interface pointers).
	if (Is_Moving() && Is_Moving()) {
		Steer(); // 0x515ED0
		if (!foot->IsAlive) { // +0x90
			return false;
		}
		int const z = foot->GetZ(); // slot 116
		auto speedNow = [&]() {
			return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(foot->GetCurrentSpeed()), CurrentSpeed)); // slot 334; +0x50
		};
		int speed = speedNow();
		CoordStruct here;
		foot->GetCoords(&here); // slot 18
		SameXY(here, HeadToCoord); // 0x517310, its answer unused
		DirStruct const toward = FacingToward(here, HeadToCoord);
		if (speed == 0 && static_cast<short>(LocomotionFacing.Current().Raw - toward.Raw) == 0) {
			// Standing, facing exactly that way: under way.
			bool next = true;
			if (!Same(HeadToCoord, ZeroCoord)) {
				CellStruct const headCell = Coord2Cell(HeadToCoord); // 0x413A30
				CellStruct mine;
				next = *foot->GetMapCoords(&mine) == headCell; // slot 110; 0x50E470
			}
			MaxSpeed = 1.0;
			foot->SetSpeedPercentage(1.0); // slot 337
			Path_Step(0);
			if (next) {
				Head_To_Next_Cell(true);
			}
			speed = speedNow();
		}
		bool move = true;
		if (speed >= LevelDistance(foot->Location, HeadToCoord)) { // +0x9C
			// Arrived at the head-to spot.
			foot->FrozenStill = true;            // +0x6B6
			foot->IsWaitingBlockagePath = false; // +0x6B7
			unknown_bool_70 = false;
			Path_Step(0);
			if (foot->PathDirections[0] == -1 && Same(MovingDestination, ZeroCoord)) { // +0x5E0
				HeadToCoord = ZeroCoord;
			}
			// The cell its first radio contact is going to (slot 19, asked
			// with this object), else the zero cell (0xA8F160).
			CellStruct contact{InitialValues::g_a8f160, InitialValues::g_a8f162};
			if (TechnoClass * const link = foot->GetNthLink(0)) { // 0x65AD30
				CoordStruct going;
				link->GetDestination(&going, foot);
				contact = CellStruct{static_cast<short>(going.X / 256), static_cast<short>(going.Y / 256)};
			}
			CellStruct mine;
			foot->GetMapCoords(&mine);
			bool const atContact = mine.X == contact.X && mine.Y == contact.Y;
			if (!Same(MovingDestination, ZeroCoord) || atContact) {
				int const result = Head_To_Next_Cell(true);
				if (!foot->IsAlive || foot->InLimbo || foot->IsFallingDown) { // +0x90, +0x81, +0x8D
					// The executable answers the byte 7.
					return true;
				}
				if (result == 0 && Same(HeadToCoord, ZeroCoord)) {
					CoordStruct const location = foot->Location;
					foot->MarkAllOccupationBits(location); // slot 60
					foot->UpdatePosition(2);               // slot 99
					if (!foot->IsAlive || foot->InLimbo || foot->IsFallingDown) {
						return false;
					}
				}
				if (result == 7) {
					if (foot->TubeIndex >= 0) { // +0x684
						return false;
					}
					foot->SetDestination(nullptr, true); // slot 288
					CurrentSpeed = 0.0;
					MaxSpeed = 0.0;
					foot->SetSpeedPercentage(0.0);
				} else if (result != 0) {
					CurrentSpeed = 0.0;
					MaxSpeed = 0.0;
					foot->SetSpeedPercentage(0.0);
					if (!Same(HeadToCoord, ZeroCoord)) {
						foot->UnmarkAllOccupationBits(HeadToCoord); // slot 61
						HeadToCoord = ZeroCoord;
					}
					move = false;
				}
			}
		}
		if (move && speed > 0) {
			CoordStruct const location = foot->Location;
			if (foot->IsStandingStill() && !Same(HeadToCoord, ZeroCoord)) { // slot 48
				CoordStruct const at = foot->Location;
				foot->UnmarkAllOccupationBits(at);
				foot->FrozenStill = false;
				foot->IsWaitingBlockagePath = false;
			}
			// This frame's speed along LocomotionFacing: radians from east,
			// the facing less 0x3FFF times -pi / 32767 (0x7E2810).
			double const angle = FPU::Chop_Multiply(static_cast<double>(static_cast<short>(LocomotionFacing.Current().Raw) - 0x3FFF),
				-0x1.9222d989f5e57p-14);
			double const length = static_cast<double>(speed);
			int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(location.Y), FPU::Chop_Multiply(Math::sin(angle), length))); // 0x4CACB0
			int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), length), static_cast<double>(location.X))); // 0x4CAD00
			CoordStruct const next{x, y, location.Z};
			CoordStruct const now = foot->Location;
			bool const sameCell = static_cast<short>(now.X / 256) == static_cast<short>(x / 256)
				&& static_cast<short>(now.Y / 256) == static_cast<short>(y / 256);
			if (sameCell) {
				// Moved within its cell, IsOnMap (+0x74) cleared meanwhile.
				bool const placed = foot->IsOnMap;
				foot->IsOnMap = false;
				foot->SetLocation(next); // slot 109
				foot->SetZ(z);           // 0x5F6060
				foot->IsOnMap = placed;
			} else {
				foot->Mark(MarkType::Up); // slot 73
				foot->SetLocation(next);
				foot->SetZ(z);
				CellClass * const cell = map.GetTargetCell(Point2D{next.X, next.Y}); // 0x565730
				bool const head = (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140
				if (!foot->OnBridge && head && foot->GetHeight() >= BridgeHeightCopy) { // +0x8C; slot 114
					foot->OnBridge = true;
				}
				if (foot->OnBridge && !head) {
					foot->OnBridge = false;
				}
				foot->Mark(MarkType::Down);
			}
		}
	}
	// The wake, every tenth frame, on water, not on a bridge.
	if (Is_Moving_Now() && Unsorted::CurrentFrame % 10 == 0 && !foot->OnBridge // slot 32
		&& foot->GetCell()->Land == LandType::Water // slot 111; +0xEC
		// LIBRARY Delta6 HoverLocomotorMakesWake= and MakesWake= (Phobos 0.5),
		// with Delta4 Wake= (Phobos 0.4).
		&& (Library::Points ? Library::Delta6::Moving_Wake(foot, Library::Delta6::WakeHover)
							: RulesClass::Instance->Wake) != nullptr) { // +0x94
		GameNew<AnimClass>(Library::Points ? Library::Delta6::Moving_Wake(foot, Library::Delta6::WakeHover)
										   : RulesClass::Instance->Wake,
			foot->Location, 0, 1, 0x600u, 0, false); // 0x421EA0
	}
	UpdateHeight(); // 0x513D20
	if (unknown_bool_68) { // +0x68
		// The kick: the body turned by its size times 256, eased by one.
		if (Is_Powered()) {
			DirStruct turned = foot->PrimaryFacing.Current();
			turned.Raw = static_cast<unsigned short>(turned.Raw + (unknown_int_6C << 8)); // +0x6C
			foot->PrimaryFacing.SetCurrent(turned);
			int size = unknown_int_6C < 0 ? -unknown_int_6C : unknown_int_6C;
			if (size >= 1) {
				size = 1;
			}
			unknown_int_6C = unknown_int_6C < 0 ? unknown_int_6C + size : unknown_int_6C - size;
			if (unknown_int_6C == 0) {
				unknown_bool_68 = false;
			}
		} else {
			unknown_bool_68 = false;
		}
		if (!unknown_bool_68) {
			// The frame the kick ends.
			map.GetTargetCell(Point2D{foot->Location.X, foot->Location.Y})->ActivateVeins(); // 0x486920
			if (map.GetTargetCell(Point2D{foot->Location.X, foot->Location.Y})->Land == LandType::Water) {
				CoordStruct const at = foot->Location;
				if (at.Z < map.GetZPos(at) + LevelHeightCopy // 0x578080
					// LIBRARY Delta6 HoverDrownable=no (Phobos 0.5).
					&& !(Library::Points && !Library::Delta6::Hover_Drowns(foot))) {
					foot->DropAsBomb(); // slot 59
				}
			}
		}
	}
	return Is_Moving();
}

// gamemd 0x514C80 HoverLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Is_Moving_Now()
{
	return Is_Moving() && MaxSpeed != 0.0; // slot 4
}

// gamemd 0x5171C0 HoverLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL HoverLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x517210 HoverLocomotionClass::Is_Moving_Here(CoordStruct)
bool OPENYR_SYSTEM_CALL HoverLocomotionClass::Is_Moving_Here(CoordStruct to)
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

// gamemd 0x513F40 HoverLocomotionClass::Draw_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL HoverLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8); the
	// forward angle is only looked at when the sideways one is small.
	if (std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005     // +0x328
		|| std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005) { // +0x32C
		return Tilted_Draw_Matrix(key);
	}
	if (Is_Powered()) { // slot 24
		return LocomotionClass::Draw_Matrix(key); // 0x55A730, not through the vtable
	}
	// The executable carries the instructions of LocomotionClass::
	// Shadow_Matrix (0x55A7D0) here: the ramp matrix of the cell under the
	// craft (0x7559B0), turned about Z to the facing, the key shifted up
	// six bits for the slope and five for the direction.
	return LocomotionClass::Shadow_Matrix(key);
}

// gamemd 0x5170B0 HoverLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL HoverLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) >= 0) {
		// The base's vtables, the member's constructor, the class's own
		// vtables again: only the constructor is visible here.
		LocomotionFacing = FacingClass(); // +0x30, 0x4C91C0
	}
	return result;
}

void HoverLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7EADC8u, 0x7EACFCu);
	PutCoord(image, 0x18, MovingDestination);
	PutCoord(image, 0x24, HeadToCoord);
	PutFacing(image, 0x30, LocomotionFacing);
	PutDouble(image, 0x48, MaxSpeed);
	PutDouble(image, 0x50, CurrentSpeed);
	PutDouble(image, 0x58, BoostSpeed);
	PutDouble(image, 0x60, CurrentWobbles);
	image[0x68] = unknown_bool_68 ? 1 : 0;
	Put32(image, 0x6C, static_cast<unsigned>(unknown_int_6C));
	image[0x70] = unknown_bool_70 ? 1 : 0;
}

void HoverLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	MovingDestination = GetCoord(image, 0x18);
	HeadToCoord = GetCoord(image, 0x24);
	LocomotionFacing = GetFacing(image, 0x30);
	MaxSpeed = GetDouble(image, 0x48);
	CurrentSpeed = GetDouble(image, 0x50);
	BoostSpeed = GetDouble(image, 0x58);
	CurrentWobbles = GetDouble(image, 0x60);
	unknown_bool_68 = image[0x68] != 0;
	unknown_int_6C = static_cast<int>(Get32(image, 0x6C));
	unknown_bool_70 = image[0x70] != 0;
}

// gamemd 0x5163A0 HoverLocomotionClass::Is_Moving_Asked() (?)
bool HoverLocomotionClass::Is_Moving_Asked()
{
	return Is_Moving() != false; // ILocomotion slot 4 (+0x10 of the +0x04 vtable); setne
}

// gamemd 0x517110 HoverLocomotionClass::Get_Under_Way() (?)
void HoverLocomotionClass::Get_Under_Way()
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	bool next = true;
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x24; 0xA8F180
		// Each coordinate divided by 256 toward zero, compared as shorts.
		CellStruct const headCell = Coord2Cell(HeadToCoord);
		CellStruct mine;
		next = *foot->GetMapCoords(&mine) == headCell; // slot 110
	}
	MaxSpeed = 1.0;                // +0x48
	foot->SetSpeedPercentage(1.0); // slot 337
	Path_Step(0);                  // 0x5164D0
	if (next) {
		Head_To_Next_Cell(true);   // 0x514F70
	}
}

// gamemd 0x5163B0 HoverLocomotionClass::CutPathShort() (?)
bool HoverLocomotionClass::CutPathShort()
{
	if (!Is_Moving()) { // slot 4
		return false;
	}
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	if (foot->PathDirections[0] == -1) { // +0x5E0
		return false;
	}
	AbstractClass * const destination = foot->Destination; // +0x5A4
	if (destination != nullptr
		&& (destination->WhatAmI() == AbstractType::Unit || destination->WhatAmI() == AbstractType::Infantry)) {
		CoordStruct coords;
		LinkedTo->GetCoords(&coords); // slot 18
		double const dz = static_cast<double>(coords.Z - MovingDestination.Z); // +0x20
		double const dy = static_cast<double>(coords.Y - MovingDestination.Y); // +0x1C
		double const dx = static_cast<double>(coords.X - MovingDestination.X); // +0x18
		int const distance = FPU::Ftol(Math::sqrt(
			FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dz, dz), FPU::Chop_Multiply(dy, dy)), FPU::Chop_Multiply(dx, dx))));
		// Leptons to cells, toward zero.
		int const cells = (distance + ((distance >> 31) & 0xFF)) >> 8;
		if (cells < 0x18) {
			// A negative count cannot come from a square root; the
			// original would write in front of the path.
			if (cells >= 0) {
				foot->PathDirections[cells] = -1;
			}
			return true;
		}
	}
	if (foot->Target != nullptr && foot->IsCloseEnoughToAttack(foot->Target)) { // +0x2B4; slot 235
		foot->PathDirections[0] = -1;
		return true;
	}
	return false;
}

// gamemd 0x513D20 HoverLocomotionClass::UpdateHeight() (?)
void HoverLocomotionClass::UpdateHeight()
{
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	// The linked object (+0x0C) is a foot in the game.
	FootClass * const foot = static_cast<FootClass *>(LinkedTo);
	int const height = LinkedTo->GetHeight(); // slot 114
	int probe = height;
	if (foot->PathDirections[0] != -1) { // +0x5E0
		CoordStruct const here = LinkedTo->Location; // +0x9C
		int const ground = MapClass::Instance.GetZPos(here); // 0x578080
		unsigned const direction = static_cast<unsigned>(foot->PathDirections[0]) & 7;
		CoordStruct const ahead{LinkedTo->Location.X + Unsorted::AdjacentCoord[direction].X, // 0x89F6D8
			LinkedTo->Location.Y + Unsorted::AdjacentCoord[direction].Y, LinkedTo->Location.Z};
		if (MapClass::Instance.GetZPos(ahead) > ground) {
			probe = height - rules->HoverHeight; // +0x5CC
		}
	}
	// fild / fadd / _ftol.
	int const base = FPU::Ftol(FPU::Chop_Add(static_cast<double>(height), CurrentWobbles)); // +0x60
	int const id = LinkedTo->Fetch_ID(); // the interface at +0x04, slot 4
	// 1.0 (0x7E1718) for an odd id, 1.1 (0x7E9258) for an even one; times
	// HoverBob (+0x5D0), times 900.0 (0x7E27F8).
	double const period = FPU::Chop_Multiply(FPU::Chop_Multiply((id & 1) != 0 ? 1.0 : 1.1, rules->HoverBob), 900.0);
	int const frames = FPU::Ftol(period);
	double bob = 0.0;
	bool bobs = true;
	if constexpr (Fixes::Enabled) {
		// FIX HoverBobNoPeriod: the executable takes the frame modulo a
		// period of no frames (HoverBob 0: an integer divide fault); this
		// gives no bobbing for it.
		bobs = frames != 0;
	}
	if (bobs) {
		int const phase = (Unsorted::CurrentFrame + id * 2) % frames; // 0xA8ED84; cdq / idiv
		// The remainder times 2 pi (0x7E3CC0), over the period.
		bob = Math::sin(FPU::Chop_Divide(FPU::Chop_Multiply(static_cast<double>(phase), 6.283185307179586), period)); // 0x4CACB0
	}
	// Twice the sine (fadd st(0), st), plus the height (fiadd), _ftol.
	int newHeight = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Add(bob, bob), static_cast<double>(base)));
	if (newHeight < 0) {
		CurrentWobbles = 0.0;
		newHeight = 0;
	}
	bool const onMap = LinkedTo->IsOnMap; // +0x74
	LinkedTo->IsOnMap = false;
	LinkedTo->SetHeight(newHeight); // slot 115
	LinkedTo->IsOnMap = onMap;

	if (probe < rules->HoverHeight) {
		// The base's body, called directly (not HoverLocomotionClass's own
		// slot 24).
		if (LocomotionClass::Is_Powered()) { // 0x55A930
			double const hover = static_cast<double>(rules->HoverHeight);
			double const share = FPU::Chop_Divide(FPU::Chop_Subtract(FPU::Chop_Add(hover, hover), static_cast<double>(probe)), hover);
			CurrentWobbles = FPU::Chop_Add(FPU::Chop_Multiply(share, static_cast<double>(rules->Gravity)), CurrentWobbles); // +0x16B8
		}
		if (probe < rules->HoverHeight / 4) { // toward zero
			CurrentWobbles = FPU::Chop_Add(static_cast<double>(rules->Gravity / 3), CurrentWobbles); // toward zero
		}
	}
	CurrentWobbles = FPU::Chop_Subtract(CurrentWobbles, static_cast<double>(rules->Gravity));
	CurrentWobbles = FPU::Chop_Multiply(CurrentWobbles, rules->HoverDampen); // +0x5F0
}
