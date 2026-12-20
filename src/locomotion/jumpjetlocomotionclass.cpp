#include "locomotion/jumpjetlocomotionclass.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "library/beta4.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdint>
#include <cstring>

namespace {

// The zero coordinate at 0xABC5A8 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_abc5a8, InitialValues::g_abc5ac, InitialValues::g_abc5b0};

// This file's copies of the height of a level (0xABC5E8, 104 once the
// startup code has run) and of a bridge (0xABC5DC, four levels).
int & LevelHeightCopy = InitialValues::g_abc5e8;
int & BridgeHeightCopy = InitialValues::g_abc5dc;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

} // namespace

// gamemd 0x54AC40 JumpjetLocomotionClass::JumpjetLocomotionClass()
JumpjetLocomotionClass::JumpjetLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	DestinationCoords = ZeroCoord; // +0x40
	IsMoving = false;              // +0x4C
	State = Grounded;              // +0x50
	// The original reads the rules unchecked; without rules the rate is 0.
	LocomotionFacing = FacingClass(RulesClass::Instance != nullptr ? RulesClass::Instance->TurnRate : 0); // +0x54; rules +0x40C
	CurrentSpeed = 0.0;            // +0x70
	MaxSpeed = 0.0;                // +0x78
	CurrentWobbles = 0.0;          // +0x88
	CurrentHeight = 0;             // +0x80
	DestinationReached = false;    // +0x90
	unknown_bool_91 = false;       // +0x91
	Piggybackee = nullptr;         // +0x94
	// East, first as the target, then as the facing right now. The word
	// behind the 16-bit value is whatever the stack held; zero here.
	LocomotionFacing.SetDesired(DirStruct{0x4000, 0});
	LocomotionFacing.SetCurrent(DirStruct{0x4000, 0});
}

// The deleting destructor of the vtable and the plain one (the same body
// twice; the plain one is not called anywhere in the executable).
// gamemd 0x54DFA0 JumpjetLocomotionClass::~JumpjetLocomotionClass()
// gamemd 0x54AD00 JumpjetLocomotionClass::~JumpjetLocomotionClass()
JumpjetLocomotionClass::~JumpjetLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x54DC60 JumpjetLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x54DFF0 JumpjetLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x54E020 JumpjetLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	long result = LocomotionClass::QueryInterface(interfaceId, out); // 0x55A9B0
	if (static_cast<int>(result) == static_cast<int>(0x80004002u)) { // E_NOINTERFACE
		if (Platform_SameId(interfaceId, IID_IPiggyback)) { // 0x7E9B10
			*out = static_cast<IPiggyback *>(this); // +0x18
		}
		if (*out == nullptr) {
			return static_cast<long>(0x80004002u);
		}
		AddRef(); // slot 1
		result = 0;
	}
	return result;
}

// gamemd 0x54DF50 JumpjetLocomotionClass::AddRef()
// gamemd 0x54E000 JumpjetLocomotionClass::AddRef()
// gamemd 0x54E030 JumpjetLocomotionClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x54DF60 JumpjetLocomotionClass::Release()
// gamemd 0x54E010 JumpjetLocomotionClass::Release()
// gamemd 0x54E040 JumpjetLocomotionClass::Release()
unsigned long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x54B710 JumpjetLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 92612C46, 11D1F71F, 60009FAC, B55B0508.
	*id = ClassIds::JumpjetLocomotion;
	return 0;
}

// gamemd 0x54AD30 JumpjetLocomotionClass::Link_To_Object(void *)
int OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Link_To_Object(void * object)
{
	// The object's type through its slot 33, asked again for every field;
	// no null test.
	ObjectClass * const linked = static_cast<ObjectClass *>(object);
	TurnRate = linked->GetTechnoType()->JumpjetTurnRate; // +0xD70
	Speed = linked->GetTechnoType()->JumpjetSpeed;       // +0xD74
	Climb = linked->GetTechnoType()->JumpjetClimb;       // +0xD78
	Crash = linked->GetTechnoType()->JumpjetCrash;       // +0xD7C
	int height = linked->GetTechnoType()->JumpjetHeight; // +0xD80
	if (height <= LevelHeightCopy * 2) {
		height = LevelHeightCopy * 2;
	}
	Height = height;
	Accel = linked->GetTechnoType()->JumpjetAccel;         // +0xD84
	Wobbles = linked->GetTechnoType()->JumpjetWobbles;     // +0xD88
	Deviation = linked->GetTechnoType()->JumpjetDeviation; // +0xD90
	NoWobbles = linked->GetTechnoType()->JumpjetNoWobbles; // +0xD8C
	// The whole facing (six dwords) is replaced.
	LocomotionFacing = FacingClass(TurnRate);
	LocomotionFacing.SetDesired(DirStruct{0x4000, 0});
	LocomotionFacing.SetCurrent(DirStruct{0x4000, 0});
	return LocomotionClass::Link_To_Object(object); // 0x55A710
}

// gamemd 0x54AE60 JumpjetLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return DestinationCoords;
	}
	return ZeroCoord;
}

// gamemd 0x54D9B0 JumpjetLocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Head_To_Coord()
{
	if (State == Grounded) {
		return LinkedTo->Location; // +0x9C
	}
	return DestinationCoords;
}

// gamemd 0x54DCC0 JumpjetLocomotionClass::Draw_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8); the
	// forward angle is only looked at when the sideways one is small.
	// LIBRARY Delta4 (Phobos 0.4): one on the ground tips whatever its
	// TiltCrashJumpjet=.
	if (!(LinkedTo->GetTechnoType()->TiltCrashJumpjet // +0xD22
			|| (Library::Points && Library::Delta4::Jumpjet_Ground_Tilt(this)))
		|| !(std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005     // +0x328
			|| std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005)) { // +0x32C
		return LocomotionClass::Draw_Matrix(key); // 0x55A730, not through the vtable
	}
	return Tilted_Draw_Matrix(key);
}

// gamemd 0x54B4D0 JumpjetLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Stop_Moving()
{
	if (Unsorted::ScenarioInit != 0 || !IsMoving) { // 0xA8E7AC; +0x4C
		return;
	}
	if (!Same(DestinationCoords, ZeroCoord) && State != Grounded && DestinationReached) { // +0x40, +0x50, +0x90
		LinkedTo->UnmarkAllOccupationBits(DestinationCoords); // slot 61
		DestinationReached = false;
	}
	// The object's cell (each lepton coordinate divided by 256, toward
	// zero), and the nearest free one for its type.
	CoordStruct const location = LinkedTo->Location; // +0x9C
	CellStruct const cell{static_cast<short>(location.X / 256), static_cast<short>(location.Y / 256)};
	// The executable puts the zero cell over the copy it pointed closeTo
	// at, so the search prefers nothing.
	CellStruct const noPreference{0, 0};
	TechnoTypeClass const * const type = LinkedTo->GetTechnoType(); // slot 33, asked twice
	int const movementZone = type->MovementZone;                 // +0x5B4
	int const speedType = LinkedTo->GetTechnoType()->SpeedType;  // +0x67C
	CellStruct found{0, 0};
	MapClass::Instance.NearByLocation(found, cell, speedType, -1, static_cast<MovementZone>(movementZone), false, 1, 1,
		false, false, false, true, noPreference, false, false); // 0x56DC20
	if (found.X != InitialValues::g_abc588 || found.Y != InitialValues::g_abc58a) { // the empty cell
		CoordStruct where{found.X * 256 + 128, found.Y * 256 + 128, 0};
		where.Z = MapClass::Instance.GetZPos(where); // 0x578080
		if ((MapClass::Instance.GetCellAt(found)->Flags & 0x100u) != 0) { // 0x5657A0; +0x140: a bridge head
			where.Z += BridgeHeightCopy; // 0xABC5DC
		}
		Move_To(where); // slot 17
		return;
	}
	if (LinkedTo->Health > 0) { // +0x6C
		LinkedTo->ReceiveDamage(&LinkedTo->Health, 0, RulesClass::Instance->C4Warhead, nullptr, true, true,
			nullptr); // slot 91; +0xFA8
		DestinationCoords = ZeroCoord;
	}
}

#include "aircraft/aircrafttrackerclass.h"

// gamemd 0x54B980 JumpjetLocomotionClass::Process_Grounded() (?)
void JumpjetLocomotionClass::Process_Grounded()
{
	if (!Is_Moving()) { // slot 4, through the ILocomotion entry
		return;
	}
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	foot->SetSpeedPercentage(1.0); // slot 337
	DirStruct facing = foot->PrimaryFacing.Current(); // +0x388; 0x4C93D0
	LocomotionFacing.SetCurrent(facing);              // +0x54; 0x4C9300
	CurrentSpeed = 0.0;                               // +0x70
	MaxSpeed = 0.0;                                   // +0x78
	CurrentHeight = Height;                           // +0x80, +0x2C
	if (foot->Owner->IonSensitivesShouldBeOffline()) { // +0x21C; 0x53A130
		return;
	}
	CellStruct last;
	foot->GetLastFlightMapCoords(&last); // slot 189
	if (last.X == InitialValues::g_abc588 && last.Y == InitialValues::g_abc58a) { // the empty cell
		AircraftTrackerClass::Instance.Add(foot); // 0x887888; 0x4134A0
	}
	State = Ascending; // +0x50
}

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "audio/vocclass.h"
#include "spawn/slavemanagerclass.h"
#include "types/objecttypeclass.h"

namespace {

// The facing from `from` toward `to`, as the states compute it in line:
// atan2(from Y - to Y, to X - from X) (the differences are exact in
// double), less pi / 2 (0x7E2820), times -65536 / (2 pi) (0x7E2818),
// truncated. The word behind the 16-bit value is the high half of to.X
// (the stack slot held it).
DirStruct Facing_Toward(CoordStruct const & from, CoordStruct const & to)
{
	double const angle = Math::atan2(static_cast<double>(from.Y) - static_cast<double>(to.Y),
		static_cast<double>(to.X) - static_cast<double>(from.X)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	int const raw = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian));
	DirStruct facing;
	facing.Raw = static_cast<unsigned short>(raw);
	facing.Padding = static_cast<unsigned short>(static_cast<unsigned>(to.X) >> 16);
	return facing;
}

// The object is taken off the map's cells (its slot 73, MarkType::Up) with
// its IsOnMap flag kept as it was: the states read the byte before the call
// and write it back after.
void Lift_Keeping_Map_Flag(ObjectClass * object)
{
	bool const onMap = object->IsOnMap; // +0x74
	object->Mark(MarkType::Up);
	object->IsOnMap = onMap;
}

// BuildingTypeClass GDIBarracks, NODBarracks and YuriBarracks (+0x16E4,
// +0x16E5, +0x16E6).
bool Is_Any_Barracks(BuildingTypeClass const * type)
{
	return type->GDIBarracks || type->NODBarracks || type->YuriBarracks;
}

} // namespace

// gamemd 0x54D820 JumpjetLocomotionClass::Ground_Height_Ahead() const (?)
int JumpjetLocomotionClass::Ground_Height_Ahead() const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta6 JumpjetClimbPredictHeight=, JumpjetClimbIgnoreBuilding=
		// (Phobos 0.5): 5 cells ahead, a building's height 0.
		int ahead = 0;
		if (Library::Delta6::Climb_Height_Ahead(this, &ahead)) {
			return ahead;
		}
	}
	CoordStruct at = LinkedTo->Location; // +0x0C, +0x9C
	int here = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->GetContentTopHeight(); // 0x485080
	if ((MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & 0x100) != 0) { // +0x140: a bridge head
		here += BridgeHeightCopy;
	}
	// At rest (or a NaN speed): the cell underneath alone.
	if (!(CurrentSpeed > 0.0)) { // +0x70
		return here;
	}
	// The next cell along the jumpjet's facing, one of eight.
	DirStruct const facing = LocomotionFacing.Current(); // +0x54; 0x4C93D0
	int const eighth = (((facing.Raw >> 12) + 1) >> 1) & 7;
	at.X += Unsorted::AdjacentCoord[eighth].X; // 0x89F6D8
	at.Y += Unsorted::AdjacentCoord[eighth].Y;
	int const there = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->GetContentTopHeight();
	// Quirk kept: a bridge head ahead raises the height underneath, not
	// the one ahead.
	if ((MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & 0x100) != 0) {
		here += BridgeHeightCopy;
	}
	if (there > here) {
		return there;
	}
	return (there + here) / 2;
}

// gamemd 0x54BA30 JumpjetLocomotionClass::Process_Ascending() (?)
void JumpjetLocomotionClass::Process_Ascending()
{
	ObjectClass * const object = LinkedTo; // +0x0C
	FootClass * const foot = static_cast<FootClass *>(object);
	// The height over the ground, less a bridge under an object not on it
	// that is at least that high.
	int height = object->GetHeight(); // slot 114
	if (!object->OnBridge) { // +0x8C
		CoordStruct const at = object->Location;
		if ((MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & 0x100) != 0 && BridgeHeightCopy <= height) {
			height -= BridgeHeightCopy;
		}
	}
	// The aircraft tracker follows the object into a new cell.
	CellStruct cell;
	object->GetMapCoords(&cell); // slot 110
	if (cell.X != foot->LastFlightMapCoords.X || cell.Y != foot->LastFlightMapCoords.Y) { // +0x560
		if constexpr (Library::Points) {
			// LIBRARY Delta3: the sensors follow it in the air.
			Library::Delta3::Jumpjet_Sensors(foot, cell);
		}
		AircraftTrackerClass::Instance.Update(foot, foot->LastFlightMapCoords, cell); // 0x887888; 0x4138C0
	}

	if (height >= CurrentHeight) { // +0x80
		// Up: another jumpjet holding the cell sends this one to a random
		// neighbour (its slot 288) cruising; otherwise it takes the cell and
		// hovers.
		if (foot->Jumpjet_LocationClear()) { // 0x4135A0
			int const direction = ScenarioClass::Instance->Random.RandomRanged(0, 7); // +0x218; 0x65C7E0
			CellClass * const neighbour = MapClass::Instance.GetCellAt(cell)->GetNeighbourCell(static_cast<FacingType>(direction));
			foot->SetDestination(neighbour, true); // slot 288
			Lift_Keeping_Map_Flag(object);
			State = Cruising;
			return;
		}
		object->GetCell()->TryAssignJumpjet(foot); // slot 111; 0x487D70
		Lift_Keeping_Map_Flag(object);
		State = Hovering;
		return;
	}

	// Still climbing: past a quarter of the way (half for a BalloonHover
	// vehicle) it starts to move.
	int threshold;
	if (object->WhatAmI() == AbstractType::Unit && object->GetTechnoType()->BalloonHover) { // slot 11; slot 33, +0xD6A
		threshold = CurrentHeight / 2;
	} else {
		threshold = CurrentHeight / 4;
	}
	if (height <= threshold) {
		return;
	}
	// LIBRARY Delta3 (Phobos 0.3): the speed modifiers too, here and below.
	MaxSpeed = static_cast<double>(Library::Points ? Library::Delta3::Modified_Speed(static_cast<FootClass *>(LinkedTo), Speed) : Speed); // +0x78, +0x20
	CoordStruct const at = object->Location;
	DirStruct const toward = Facing_Toward(at, DestinationCoords); // +0x40
	LocomotionFacing.SetDesired(toward); // 0x4C9220
	// Climbing out of a war factory or a barracks: the object is told so.
	TechnoClass * const link = foot->GetNthLink(0); // 0x65AD30
	if (link != nullptr && link->WhatAmI() == AbstractType::Building) {
		BuildingTypeClass const * const type = static_cast<BuildingClass *>(link)->Type; // +0x520
		if (type->WeaponsFactory || Is_Any_Barracks(type)) { // +0x16BD
			object->Receive_Notice(0x117B, 0); // the interface at +0x08, its slot 0
		}
	}
	// Over the destination's cell (each coordinate over 256 toward zero,
	// compared as 16 bits) a vehicle that is not BalloonHover cruises from
	// the height it has reached.
	if (cell.X == static_cast<short>(DestinationCoords.X / 256) && cell.Y == static_cast<short>(DestinationCoords.Y / 256)
		&& !object->GetTechnoType()->BalloonHover) {
		CurrentHeight = object->GetHeight();
		Lift_Keeping_Map_Flag(object);
		State = Cruising;
	}
}

// gamemd 0x54BD30 JumpjetLocomotionClass::Process_Hovering() (?)
void JumpjetLocomotionClass::Process_Hovering()
{
	if (!Is_Moving()) { // slot 4, through the ILocomotion entry
		return;
	}
	ObjectClass * const object = LinkedTo; // +0x0C
	FootClass * const foot = static_cast<FootClass *>(object);
	CoordStruct const destination = DestinationCoords; // +0x40
	CoordStruct const at = object->Location;          // +0x9C
	if (destination.X != at.X || destination.Y != at.Y) {
		// Elsewhere: turn toward it, give up the cells held and cruise.
		LocomotionFacing.SetDesired(Facing_Toward(at, destination)); // +0x54; 0x4C9220
		if (object->GetCell()->Jumpjet == nullptr) { // slot 111; +0xE0
			if (MapClass::Instance.GetCellAt(foot->LastFlightMapCoords)->Jumpjet == foot) { // +0x560; 0x5657A0
				MapClass::Instance.GetCellAt(foot->LastFlightMapCoords)->TryAssignJumpjet(nullptr);
			}
		}
		object->GetCell()->TryAssignJumpjet(nullptr);
		Lift_Keeping_Map_Flag(object);
		State = Cruising;
		return;
	}

	// Over the destination: nothing while there is a target.
	if (foot->Target != nullptr) { // +0x2B4
		return;
	}
	if (object->WhatAmI() == AbstractType::Unit && static_cast<UnitClass *>(object)->Type->IsSimpleDeployer // slot 11; +0x6C4, +0xE13
		&& !foot->IsAttackedByLocomotor) { // +0x6AD
		// A simple deployer that deploys to land and is not in the air
		// hovers on at its full height.
		if (object->GetTechnoType()->DeployToLand && !foot->InAir && !foot->IsAttackedByLocomotor) { // slot 33, +0x6AD; +0x134
			CurrentHeight = Height; // +0x80, +0x2C
			Lift_Keeping_Map_Flag(object);
			State = Hovering;
			foot->TryNextPlanningTokenNode(); // 0x705D60 -> 0x6385C0
			return;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta6 (Phobos 0.5's fix): a BalloonHover= one that
			// does not deploy to land hovers on as any balloon does; gamemd
			// skips the balloon's branch for a simple deployer and brings
			// it down.
			if (Library::Delta6::In_Series() && !object->GetTechnoType()->DeployToLand
				&& object->GetTechnoType()->BalloonHover) {
				Lift_Keeping_Map_Flag(object);
				State = Hovering;
				foot->TryNextPlanningTokenNode();
				return;
			}
		}
	} else if (object->GetTechnoType()->BalloonHover) { // +0xD6A
		Lift_Keeping_Map_Flag(object);
		State = Hovering;
		foot->TryNextPlanningTokenNode();
		return;
	}
	// Otherwise the cell is let go and the jumpjet comes down.
	if (object->GetCell()->Jumpjet == foot) {
		object->GetCell()->TryAssignJumpjet(nullptr);
	}
	State = Descending;
	foot->TryNextPlanningTokenNode();
}

// gamemd 0x54D0F0 JumpjetLocomotionClass::Movement_AI() (?)
void JumpjetLocomotionClass::Movement_AI()
{
	ObjectClass * const object = LinkedTo; // +0x0C
	FootClass * const foot = static_cast<FootClass *>(object);
	// Off the map's cells while it moves; hovering or cruising only the
	// IsOnMap flag is cleared, and put back at the end.
	bool const lift = State != Hovering && State != Cruising; // +0x50
	bool const onMap = object->IsOnMap; // +0x74
	if (lift) {
		object->Mark(MarkType::Up); // slot 73
	} else {
		object->IsOnMap = false;
	}

	// The speed: up by Accel toward MaxSpeed but not past Speed, or down by
	// 1.5 Accel (0x7E48F0) and not below 0 (0x7E2800). The second test is
	// also taken for a NaN.
	if (MaxSpeed > CurrentSpeed) { // +0x78, +0x70
		double const faster = FPU::Chop_Add(static_cast<double>(Accel), CurrentSpeed); // +0x30
		double const top = static_cast<double>(Library::Points ? Library::Delta3::Modified_Speed(static_cast<FootClass *>(LinkedTo), Speed) : Speed); // +0x20
		CurrentSpeed = faster >= top ? top : faster;
	}
	if (!(MaxSpeed >= CurrentSpeed)) {
		double const slower = FPU::Chop_Subtract(CurrentSpeed, FPU::Chop_Multiply(static_cast<double>(Accel), 1.5));
		CurrentSpeed = slower > 0.0 ? slower : 0.0;
	}
	foot->SetSpeedPercentage(FPU::Chop_Divide(CurrentSpeed, static_cast<double>(Library::Points ? Library::Delta3::Modified_Speed(static_cast<FootClass *>(LinkedTo), Speed) : Speed))); // slot 337

	// Over the destination's cell (each coordinate over 256 toward zero,
	// compared as 16 bits)?
	CellStruct cell;
	object->GetMapCoords(&cell); // slot 110
	bool const overDestination = cell.X == static_cast<short>(DestinationCoords.X / 256)
		&& cell.Y == static_cast<short>(DestinationCoords.Y / 256);

	// The wobble: its phase grows by 2 pi (0x7E3CC0) over 15 / Wobbles
	// (0x7ECE60) while hovering or cruising, else it is 0. The height to
	// hold swings around CurrentHeight by Deviation.
	if ((State == Hovering || State == Cruising) && !NoWobbles) { // +0x3C
		double const step = FPU::Chop_Divide(0x1.921fb54442d18p+2, FPU::Chop_Divide(15.0, static_cast<double>(Wobbles))); // +0x34
		// LIBRARY Delta4 (Phobos 0.4): held under EMP.
		CurrentWobbles = FPU::Chop_Add(Library::Points ? Library::Delta4::Emp_Wobble(object, step) : step, CurrentWobbles); // +0x88
	} else {
		CurrentWobbles = 0.0;
	}
	int const desired = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::sin(CurrentWobbles), static_cast<double>(Deviation)), // 0x4CACB0; +0x38
		static_cast<double>(CurrentHeight))); // +0x80

	// The ground under the object, with the bridge's deck (four levels up)
	// over a bridge head when the object is within Crash of it or higher.
	int z = object->GetZ(); // slot 116
	CoordStruct const at = object->Location; // +0x9C
	int ground = MapClass::Instance.GetZPos(at); // 0x578080
	if ((MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & 0x100) != 0) { // +0x140: a bridge head
		double const nearDeck = FPU::Chop_Subtract(static_cast<double>(ground + LevelHeightCopy * 4), static_cast<double>(Crash)); // 0xABC5E8; +0x28
		if (!(nearDeck > static_cast<double>(at.Z))) {
			ground += BridgeHeightCopy; // 0xABC5DC
		}
	}
	// The height over what it must clear: what lies ahead while in the air
	// on its way (or always for a BalloonHover type), else the ground.
	int level;
	if (State != Descending && State != Grounded && (!overDestination || object->GetTechnoType()->BalloonHover)) { // slot 33, +0xD6A
		level = z - Ground_Height_Ahead();
	} else {
		level = z - ground;
	}

	// Toward the height to hold, Climb a step, exactly onto it when closer.
	bool changed = false;
	if (level < desired) {
		// Leaving the ground (height 0, less a bridge under an object not
		// on it that is at least that high) gives up the occupation bits.
		int height = object->GetHeight(); // slot 114
		CoordStruct const now = object->Location;
		if ((MapClass::Instance.GetTargetCell(Point2D{now.X, now.Y})->Flags & 0x100) != 0 && !object->OnBridge) { // +0x8C
			if (now.Z >= MapClass::Instance.GetZPos(now) + BridgeHeightCopy) {
				height -= BridgeHeightCopy;
			}
		}
		// LIBRARY Delta4 (Phobos 0.4): a hover held by a locomotor warhead
		// leaves a bridge's deck from its hovering height (only while off
		// the cells, `lift`, so its lists follow OnBridge).
		if (height == 0 || (Library::Points && lift && Library::Delta4::Lifted_Off_Bridge(foot))) {
			object->UnmarkAllOccupationBits(object->Location); // slot 61
			object->OnBridge = false;
		}
		if (static_cast<double>(desired) >= FPU::Chop_Add(static_cast<double>(level), static_cast<double>(Climb))) { // +0x24
			z = FPU::Ftol(FPU::Chop_Add(static_cast<double>(z), static_cast<double>(Climb)));
		} else {
			z += desired - level;
		}
		changed = true;
	} else if (level > desired) {
		if (static_cast<double>(desired) > FPU::Chop_Subtract(static_cast<double>(level), static_cast<double>(Climb))) {
			z += desired - level;
		} else {
			z = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(z), static_cast<double>(Climb)));
		}
		// Never below the ground (with the bridge counted above).
		if (z <= ground) {
			z = ground;
		}
		if (level <= 0) {
			level = 0;
		}
		changed = true;
	}
	// Away from the destination's cell (asked again) a jumpjet that is
	// low against the height to hold stops: below half of it, and again
	// below a quarter (both halved toward zero).
	CellStruct now;
	object->GetMapCoords(&now); // slot 110
	// LIBRARY Delta6 JumpjetClimbWithoutCutOut= (Phobos 0.5): it keeps moving.
	if ((now.X != static_cast<short>(DestinationCoords.X / 256) || now.Y != static_cast<short>(DestinationCoords.Y / 256))
		&& !(Library::Points && Library::Delta6::Climb_Without_Cut_Out())) {
		if (level < desired / 2) {
			CurrentSpeed = 0.0;
		}
		if (level < desired / 4) {
			CurrentSpeed = 0.0;
		}
	}
	if (changed) {
		object->SetZ(z); // 0x5F6060
		if (lift) {
			object->Mark(MarkType::Up); // slot 73, again
		}
	}

	// The step: CurrentSpeed leptons (truncated) along the jumpjet's facing,
	// the angle ((short)facing - 0x3FFF) times -2 pi / 65534 (0x7E2810).
	CoordStruct const from = object->Location;
	int const speed = FPU::Ftol(CurrentSpeed);
	short const raw = static_cast<short>(LocomotionFacing.Current().Raw); // +0x54; 0x4C93D0
	double const angle = FPU::Chop_Multiply(static_cast<double>(raw - 0x3FFF), -0x1.9222d989f5e57p-14);
	int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(from.Y),
		FPU::Chop_Multiply(Math::sin(angle), static_cast<double>(speed)))); // 0x4CACB0
	int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), static_cast<double>(speed)), // 0x4CAD00
		static_cast<double>(from.X)));
	object->SetLocation(CoordStruct{x, y, from.Z}); // slot 109

	// The body's facing follows the jumpjet's, unless a magnetron holds
	// the object; a hovering JumpJetTurn soldier with a target faces it.
	if (!foot->IsAttackedByLocomotor) { // +0x6AD
		// LIBRARY Delta3 [JumpjetControls] TurnToTarget= (Phobos 0.3):
		// jumpjet vehicles too.
		if (((object->WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(object)->Type->JumpJetTurn) // slot 11; +0x6C0, +0xECB
				|| (Library::Points && Library::Delta3::Jumpjet_Turns(object)))
			&& State == Hovering && foot->Target != nullptr) { // +0x2B4
			DirStruct toward;
			LocomotionFacing.SetCurrent(*object->GetTargetDirection(&toward, foot->Target)); // 0x5F3DB0; 0x4C9300
		} else {
			foot->PrimaryFacing.SetCurrent(LocomotionFacing.Current()); // +0x388
		}
	}
	if (lift) {
		object->Mark(MarkType::Down);
	} else {
		object->IsOnMap = onMap;
	}
}

// gamemd 0x54BFF0 JumpjetLocomotionClass::Process_Cruising() (?)
void JumpjetLocomotionClass::Process_Cruising()
{
	ObjectClass * const object = LinkedTo; // +0x0C
	FootClass * const foot = static_cast<FootClass *>(object);
	CoordStruct const at = object->Location; // +0x9C
	// The aircraft tracker follows the object into a new cell.
	CellStruct cell;
	object->GetMapCoords(&cell); // slot 110
	if (cell.X != foot->LastFlightMapCoords.X || cell.Y != foot->LastFlightMapCoords.Y) { // +0x560
		if constexpr (Library::Points) {
			// LIBRARY Delta3: the sensors follow it in the air.
			Library::Delta3::Jumpjet_Sensors(foot, cell);
		}
		AircraftTrackerClass::Instance.Update(foot, foot->LastFlightMapCoords, cell); // 0x887888; 0x4138C0
	}
	// Toward the destination. The padding word is an uninitialised stack
	// word in the original (only the value is compared or read); 0 here.
	DirStruct toward = Facing_Toward(at, DestinationCoords); // +0x40
	toward.Padding = 0;
	LocomotionFacing.SetDesired(toward); // +0x54; 0x4C9220
	// The turn still to make, in 1/256 turns rounded (bits 7 and up of the
	// 16-bit value, plus one, halved).
	DirStruct left;
	unsigned const remaining = LocomotionFacing.Remaining(&left)->Raw; // 0x4C9530
	int const turn = static_cast<int>((((remaining >> 7) + 1) >> 1) & 0xFF);
	bool const balloon = object->GetTechnoType()->BalloonHover; // slot 33, +0xD6A
	// The distance left over the ground (X and Y), truncated.
	double const dx = static_cast<double>(at.X - DestinationCoords.X);
	double const dy = static_cast<double>(at.Y - DestinationCoords.Y);
	int const distance = FPU::Ftol(Math::sqrt(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy)))); // 0x4CAC40
	UnitClass * const unit = object != nullptr && object->WhatAmI() == AbstractType::Unit ? static_cast<UnitClass *>(object) : nullptr; // slot 11
	// Within the turning distance: below Speed * 50 / TurnRate (idiv),
	// worked out only when the nearer cases do not hold.
	auto const Within_Turn = [this](int distance) {
		if constexpr (Fixes::Enabled) {
			// FIX JumpjetNoTurnRate: the executable divides by a TurnRate of 0
			// (an integer divide fault); this takes such a jumpjet as within
			// the turning distance.
			if (TurnRate == 0) {
				return true;
			}
		}
		return distance < Speed * 50 / TurnRate; // +0x20; +0x1C
	};

	if (distance < 20) {
		// Arrived: stopped and put on the spot (X and Y), the IsOnMap flag
		// cleared for the move and put back.
		CurrentSpeed = 0.0; // +0x70
		MaxSpeed = 0.0;     // +0x78
		bool const onMap = object->IsOnMap; // +0x74
		object->IsOnMap = false;
		object->SetLocation(CoordStruct{DestinationCoords.X, DestinationCoords.Y, at.Z}); // slot 109
		object->IsOnMap = onMap;
		if (foot->IsAttackedByLocomotor) { // +0x6AD
			// A magnetron's catch is set down and let go.
			CurrentHeight = 0; // +0x80
			if (foot->LocomotorSource != nullptr) { // +0x2B0
				foot->LocomotorSource->ReleaseLocomotor(true); // 0x70FEE0
			}
			State = Descending;
		} else if (foot->Target != nullptr || balloon) { // +0x2B4
			// With a target, or a balloon: up here, in this cell or, when
			// another jumpjet holds it, a random neighbour (slot 288).
			if (foot->Jumpjet_LocationClear()) { // 0x4135A0
				int const direction = ScenarioClass::Instance->Random.RandomRanged(0, 7); // +0x218; 0x65C7E0
				foot->SetDestination(MapClass::Instance.GetCellAt(cell)->GetNeighbourCell(static_cast<FacingType>(direction)), true);
			} else {
				object->GetCell()->TryAssignJumpjet(foot); // slot 111; 0x487D70
				Lift_Keeping_Map_Flag(object);
				State = Hovering;
			}
		} else if (unit != nullptr && unit->Type->IsSimpleDeployer && unit->GetTechnoType()->DeployToLand // +0x6C4, +0xE13; slot 33, +0x6AD
			&& !foot->IsAttackedByLocomotor) {
			// A simple deployer that deploys to land: the same, hovering
			// at Height, and on to the next planned waypoint.
			if (foot->Jumpjet_LocationClear()) {
				int const direction = ScenarioClass::Instance->Random.RandomRanged(0, 7);
				foot->SetDestination(MapClass::Instance.GetCellAt(cell)->GetNeighbourCell(static_cast<FacingType>(direction)), true);
			} else {
				object->GetCell()->TryAssignJumpjet(foot);
				CurrentHeight = Height; // +0x2C
				Lift_Keeping_Map_Flag(object);
				State = Hovering;
			}
			foot->TryNextPlanningTokenNode(); // 0x705D60 -> 0x6385C0
		} else {
			// Anything else comes down.
			CurrentHeight = 0;
			State = Descending;
			foot->TryNextPlanningTokenNode();
		}
	} else if (distance < (Library::Points ? Library::Delta3::Modified_Speed(static_cast<FootClass *>(LinkedTo), Speed) : Speed)) { // +0x20
		// Within a step: an eighth of the speed, half the height (a
		// jumpjet with a target keeps its height).
		MaxSpeed = static_cast<double>((Library::Points ? Library::Delta3::Modified_Speed(static_cast<FootClass *>(LinkedTo), Speed) : Speed) / 8);
		if (foot->Target == nullptr) {
			CurrentHeight = Height / 2;
		}
	} else if (distance < Speed * 2) {
		// Within two: a quarter, and a tenth (at least 1) while the turn
		// left is more than a frame's (TurnRate, +0x1C).
		MaxSpeed = static_cast<double>(Speed / 4);
		if (foot->Target == nullptr) {
			CurrentHeight = Height / 2;
		}
		if (turn > TurnRate) {
			MaxSpeed = static_cast<double>(Speed / 10);
			if (MaxSpeed < 1.0) { // 0x7E1718
				MaxSpeed = 1.0;
			}
		}
	} else if (Within_Turn(distance)) {
		// Within the turning distance: half the speed and three quarters
		// of the height (0x7E7FC0), a fifth of the speed (at least 1) while
		// the turn left is more than five frames'.
		MaxSpeed = static_cast<double>(Speed / 2);
		if (foot->Target == nullptr) {
			CurrentHeight = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(Height), 0.75));
		}
		if (turn > TurnRate * 5) {
			MaxSpeed = static_cast<double>(Speed / 5);
			if (MaxSpeed < 1.0) {
				MaxSpeed = 1.0;
			}
		}
	} else {
		// Far off: full speed at full height.
		MaxSpeed = static_cast<double>(Speed);
		CurrentHeight = Height;
	}

	// A balloon, a destination on water or a beach, or a vehicle type that
	// deploys to land holds the full height.
	CellClass const * const there = MapClass::Instance.GetTargetCell(Point2D{DestinationCoords.X, DestinationCoords.Y}); // 0x565730
	if (balloon || there->Land == LandType::Water || there->Land == LandType::Beach // +0xEC
		|| (unit != nullptr && unit->GetTechnoType()->DeployToLand)) {
		CurrentHeight = Height;
	}
}

namespace {

// RulesClass::DeployDir (+0x48): the [AudioVisual] DeployDir times 32
// (0x6691E0).
int Deploy_Dir(RulesClass const * rules)
{
	return rules->DeployDir;
}

} // namespace

// gamemd 0x54C550 JumpjetLocomotionClass::Process_Descending() (?)
void JumpjetLocomotionClass::Process_Descending()
{
	ObjectClass * const object = LinkedTo; // +0x0C
	FootClass * const foot = static_cast<FootClass *>(object);
	CellClass * const target = MapClass::Instance.GetTargetCell(Point2D{DestinationCoords.X, DestinationCoords.Y}); // 0x565730
	if (!foot->IsAttackedByLocomotor) { // +0x6AD
		// Not on water or a beach (unless entering something): up again,
		// to a random neighbour of its cell cruising when another jumpjet
		// holds the cell, else taking it and hovering at Height.
		if ((target->Land == LandType::Water || target->Land == LandType::Beach) // +0xEC
			&& foot->QueuedMission != Mission::Enter && foot->GetCurrentMission() != Mission::Enter) { // +0xB4; slot 97
			if (foot->Jumpjet_LocationClear()) { // 0x4135A0
				int const direction = ScenarioClass::Instance->Random.RandomRanged(0, 7); // +0x218; 0x65C7E0
				CellClass * const neighbour = object->GetCell()->GetNeighbourCell(static_cast<FacingType>(direction)); // slot 111
				foot->SetDestination(neighbour, true); // slot 288
				Lift_Keeping_Map_Flag(object);
				State = Cruising;
				return;
			}
			object->GetCell()->TryAssignJumpjet(foot); // 0x487D70
			Lift_Keeping_Map_Flag(object);
			State = Hovering;
			CurrentHeight = Height; // +0x80, +0x2C
			return;
		}
		// Whether it may come down on the destination's spot: free (in the
		// bridge's bits over a bridge head), or already claimed by it; any
		// spot 0 for a vehicle.
		int const blocked = object->IsCellOccupied(target, FacingType::None, -1, nullptr, true); // slot 107
		int const spot = CellClass::OccupationBitOfPosition(DestinationCoords); // 0x4810A0
		bool landable = target->IsSpotFree(spot, (target->Flags & 0x100) != 0) || DestinationReached; // 0x481130; +0x90
		if (object->WhatAmI() == AbstractType::Unit && spot == 0) { // slot 11
			landable = true;
		}
		if (foot->QueuedMission != Mission::Enter && foot->GetCurrentMission() != Mission::Enter) {
			// It cannot: it stops where it is (slot 18).
			if (!landable) {
				Stop_Moving();
				return;
			}
			// Off a bridge head the cell must let it in (YRpp Move below 2,
			// or 2 once the spot is claimed).
			if ((MapClass::Instance.GetTargetCell(Point2D{DestinationCoords.X, DestinationCoords.Y})->Flags & 0x100) == 0) {
				if (blocked > 2 || (blocked == 2 && !DestinationReached)) {
					Stop_Moving();
					return;
				}
			}
			// The spot is claimed (the occupation bit set) once.
			if (!DestinationReached) {
				DestinationReached = true;
				object->MarkAllOccupationBits(DestinationCoords); // slot 60
			}
		}
	}

	// A simple-deployer vehicle not held by a magnetron turns to
	// [AudioVisual] DeployDir (the low byte of the rules' value, in the
	// high byte of the facing; the padding word is the facing's own).
	UnitClass * const unit = object != nullptr && object->WhatAmI() == AbstractType::Unit ? static_cast<UnitClass *>(object) : nullptr;
	// LIBRARY Gamma11 DeployDir= (Ares 2.0): only with a DeployingAnim=,
	// to the type's own direction.
	// LIBRARY Beta4 DeployFacing= (NPatch Extended): to it, or (-2) not.
	if (unit != nullptr && unit->Type->IsSimpleDeployer && !foot->IsAttackedByLocomotor // +0x6C4, +0xE13
		&& (Library::Points ? Library::Gamma11::Turns_To_Deploy(unit) && Library::Beta4::Jumpjet_Turns(unit) : true)) {
		int const dir = Library::Points ? Library::Beta4::Jumpjet_Deploy_Dir(unit,
											  Library::Gamma11::Deploy_Dir(unit, Deploy_Dir(RulesClass::Instance)))
										: Deploy_Dir(RulesClass::Instance);
		unsigned short const deploy = static_cast<unsigned short>((dir & 0xFF) << 8); // 0x8871E0 +0x48
		DirStruct facing = LocomotionFacing.Current(); // +0x54; 0x4C93D0
		if (facing.Raw != deploy) {
			facing.Raw = deploy;
			LocomotionFacing.SetDesired(facing); // 0x4C9220
		}
	}

	// Down to the ground: the height over it (less a bridge under an object
	// not on it that is at least that high) must be 0.
	CurrentHeight = 0;
	int height = object->GetHeight(); // slot 114
	if (!object->OnBridge) { // +0x8C
		CoordStruct const at = object->Location;
		if ((MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & 0x100) != 0 && height >= BridgeHeightCopy) {
			height -= BridgeHeightCopy;
		}
	}
	if (height != 0) {
		return;
	}

	// Landed: stopped and put down on the destination (unless a magnetron
	// holds it), on the bridge when above the ground of a bridge head.
	foot->SetSpeedPercentage(0.0); // slot 337
	object->Mark(MarkType::Up); // slot 73
	if (!foot->IsAttackedByLocomotor) {
		object->SetLocation(DestinationCoords); // slot 109
	}
	{
		CoordStruct const at = object->Location;
		if (at.Z > MapClass::Instance.GetZPos(at) // 0x578080
			&& (MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Flags & 0x100) != 0) {
			object->OnBridge = true;
		}
	}
	object->Mark(MarkType::Down);
	DestinationCoords = ZeroCoord; // 0xABC5A8
	IsMoving = false; // +0x4C
	object->UpdatePosition(2); // slot 99
	foot->SetDestination(nullptr, true); // slot 288
	if (!object->IsAlive || object->InLimbo || object->IsFallingDown) { // +0x90, +0x81, +0x8D
		return;
	}
	// The sight moves down with it.
	foot->vt_entry_48C(false, false, false, nullptr); // slot 291
	if (object->IsAlive) {
		foot->UpdateSight(false, false, false, nullptr, 0); // slot 290
	}
	if (object->IsAlive) {
		CoordStruct const at = object->Location;
		int const range = foot->LastSightRange; // +0x260
		MapClass::Instance.RevealArea3(&at, range - 3, range + 3, false); // 0x567DA0
	}
	// The cell and the aircraft tracker let it go; on the ground it picks
	// up what lies there (CellClass 0x481A00).
	if (object->GetCell()->Jumpjet == foot) { // slot 111; +0xE0
		object->GetCell()->TryAssignJumpjet(nullptr);
	}
	AircraftTrackerClass::Instance.Remove(foot); // 0x887888; 0x4135D0
	State = Grounded;
	object->GetCell()->CollectCrate(foot); // 0x481A00
	foot->IsLetGoByLocomotor = true;  // +0x6AE
	foot->IsBeingManipulated = false; // +0x427
	foot->IsCrashing = false;         // +0x425
	DestinationReached = false;
	if (unit != nullptr && unit->GetTechnoType()->DeployToLand) { // slot 33, +0x6AD
		foot->InAir = false; // +0x134
	}
}

// gamemd 0x54CA90 JumpjetLocomotionClass::Process_Crashing() (?)
// (From the disassembly; the pseudocode loses the four byte flags kept on
// the stack.)
void JumpjetLocomotionClass::Process_Crashing()
{
	ObjectClass * const object = LinkedTo; // +0x0C
	FootClass * const foot = static_cast<FootClass *>(object);
	CoordStruct where = object->Location; // +0x9C
	int const before = where.Z;
	// Down by Crash. Held by a magnetron: no speed, and the fall speeds up
	// (Crash grows by 1 after the step); else the body spins (0x2D00 more
	// than it faces now).
	if (foot->IsAttackedByLocomotor) { // +0x6AD
		CurrentSpeed = 0.0; // +0x70
		MaxSpeed = 0.0;     // +0x78
		where.Z = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(where.Z), static_cast<double>(Crash))); // +0x28; 0x7C5F00
		Crash = FPU::Chop_To_Float(FPU::Chop_Add(static_cast<double>(Crash), 1.0)); // 0x7E2AC8
	} else {
		where.Z = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(where.Z), static_cast<double>(Crash)));
		// LIBRARY Delta4 JumpjetRotateOnCrash=no (Phobos 0.4): no spin.
		if (Library::Points ? Library::Delta4::Jumpjet_Spins(object) : true) {
			DirStruct facing = LocomotionFacing.Current(); // +0x54; 0x4C93D0
			facing.Raw = static_cast<unsigned short>(facing.Raw + 0x2D00);
			LocomotionFacing.SetDesired(facing); // 0x4C9220
		}
	}
	// Whether it falls through a bridge's deck this step (from at or above
	// it to below it): it then comes down on the deck.
	int const deck = MapClass::Instance.GetZPos(where) + BridgeHeightCopy; // 0x578080; 0xABC5DC
	bool const ontoDeck = (MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y})->Flags & 0x100u) != 0 // 0x565730; +0x140
		&& before >= deck && where.Z < deck;
	CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	bool const legal = MapClass::Instance.CoordinatesLegal(cell); // 0x568300
	if (legal) {
		DisplayClass::Instance.Remove(object); // 0x4A9770
		object->Mark(MarkType::Up); // slot 73
		object->SetLocation(where); // slot 109
		object->Mark(MarkType::Down);
		DisplayClass::Instance.Submit(object); // 0x4A9720
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.5's fix): dead over a cell that is not
		// legal (off the map), where it is never lowered and so never lands:
		// gone now, the cell and the tracker let go (no explosion off the
		// map, modelled); gamemd leaves it in the air for good, still its
		// house's (factories, limits).
		if (!legal && foot->Health == 0 && Library::Delta6::In_Series()) {
			if (object->GetCell()->Jumpjet == foot) { // slot 111; +0xE0
				object->GetCell()->TryAssignJumpjet(nullptr); // 0x487D70
			}
			AircraftTrackerClass::Instance.Remove(foot); // 0x4135D0
			MaxSpeed = 0.0;
			State = Crashed;
			object->UnInit(); // slot 62
			return;
		}
	}

	bool handled = false; // the impact needs no more (its own flag at +0x11)
	bool down = false;    // it reached the ground (+0x12)
	if ((object->GetHeight() <= 0 || ontoDeck) && foot->IsBeingManipulated) { // slot 114; +0x427
		// What it lands on: the first object in its cell other than itself.
		CoordStruct here;
		object->GetCoords(&here); // slot 18
		CellStruct const under{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
		ObjectClass * victim = MapClass::Instance.GetCellAt(under)->FirstObject; // 0x5657A0; +0xE4
		if (victim == object) {
			victim = victim->NextObject; // +0x30
		}
		bool solid = false;
		if (victim != nullptr) {
			AbstractType const kind = victim->WhatAmI(); // slot 11, asked again for each test
			if (kind == AbstractType::Unit || kind == AbstractType::Building) {
				// A vehicle or a building breaks the fall.
				solid = true;
			} else if (kind == AbstractType::Infantry) {
				// Infantry is crushed: each object from it on along the
				// cell's list (whatever its kind) makes its type's
				// CrushSound where the jumpjet is, counts as destroyed by the
				// magnetron's owner (or the house that warped the jumpjet, or
				// the jumpjet), and goes.
				while (victim != nullptr) {
					ObjectClass * const next = victim->NextObject;
					CoordStruct const at = object->Location;
					VocClass::PlayAt(victim->GetType()->CrushSound, at, nullptr); // slot 34, +0x1F0; 0x7509E0
					if (foot->BeingManipulatedBy != nullptr) { // +0x428
						victim->RegisterDestruction(foot->BeingManipulatedBy); // slot 56
					} else if (foot->ChronoWarpedByHouse != nullptr) { // +0x42C
						victim->RegisterKill(foot->ChronoWarpedByHouse); // slot 57
					} else {
						victim->RegisterDestruction(foot);
					}
					victim->Mark(MarkType::Up); // slot 73
					victim->Limbo();            // slot 53
					victim->UnInit();           // slot 62
					victim = next;
				}
			} else {
				// Anything else takes its whole health as [CombatDamage]
				// CrushWarhead damage, defenses ignored, from the magnetron's
				// owner (no house), or from the jumpjet and the house that
				// warped it.
				if (foot->BeingManipulatedBy != nullptr) {
					victim->ReceiveDamage(&victim->Health, 0, RulesClass::Instance->CrushWarhead, foot->BeingManipulatedBy,
						true, false, nullptr); // slot 91; +0x6C; +0xFAC
				} else {
					victim->ReceiveDamage(&victim->Health, 0, RulesClass::Instance->CrushWarhead, foot, true, false,
						foot->ChronoWarpedByHouse);
				}
			}
		}
		if (solid) {
			handled = true;
		} else {
			down = true;
			// The ground where it stands: water (or a beach) unless it came
			// down on a deck.
			CoordStruct const at = object->Location;
			CellClass * const ground = MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y}); // 0x565730
			bool const water = ground->Land == LandType::Water && !ontoDeck; // +0xEC
			bool const beach = ground->Land == LandType::Beach && !ontoDeck;
			int refusal = object->IsCellOccupied(ground, FacingType::None, -1, nullptr, true); // slot 107
			if (object != nullptr && object->WhatAmI() == AbstractType::Aircraft) { // slot 11
				// The kind's number (2) doubles as the speed (Wheel) asked.
				if (!ground->IsClearToMove(2, true, true, -1, static_cast<MovementZone>(0), -1, true)) { // 0x4834A0
					refusal = 7;
				}
			}
			bool const blocked = (foot->GetTechnoType()->JumpJet // slot 33; +0xD94
				&& !ground->IsClearToMove(2, true, true, -1, static_cast<MovementZone>(0), -1, true)) || refusal != 0;
			if (blocked) {
				if (!water || beach) {
					handled = true;
				} else {
					// In the water: it sinks; a slave manager it has goes
					// (its slaves told, killed by the magnetron's owner); the
					// kill is booked.
					foot->IsSinking = true; // +0x3CD
					foot->Stun(); // slot 232
					if (foot->SlaveManager != nullptr) { // +0x2D8
						foot->SlaveManager->Killed(foot->BeingManipulatedBy, nullptr); // 0x6B0AE0
						// Tested again, as in the original.
						if (foot->SlaveManager != nullptr) {
							delete foot->SlaveManager; // slot 8 (deleting)
						}
						foot->SlaveManager = nullptr;
					}
					if (foot->BeingManipulatedBy != nullptr) {
						foot->RegisterDestruction(foot->BeingManipulatedBy); // slot 56
					} else if (foot->ChronoWarpedByHouse != nullptr) {
						foot->RegisterKill(foot->ChronoWarpedByHouse); // slot 57
					}
				}
			} else if ((foot->SpeedPercentage == 5.0 || foot->SpeedPercentage == 7.0) && (!water || beach)) { // +0x578
				// Quirk kept: the speed is compared, as two 32-bit halves,
				// with 5.0 and 7.0.
				handled = true;
			} else {
				// Free ground: it lets the cell go and comes down normally,
				// with no destination.
				if (object->GetCell()->Jumpjet == foot) { // slot 111; +0xE0
					object->GetCell()->TryAssignJumpjet(nullptr); // 0x487D70
				}
				State = Descending; // +0x50
				foot->SetDestination(nullptr, true); // slot 288
			}
		}
		if (object != nullptr && object->GetHeight() > 0) {
			if (!ontoDeck) {
				if (!foot->IsAttackedByLocomotor || handled) {
					foot->BeingManipulatedBy = nullptr;  // +0x428
					foot->ChronoWarpedByHouse = nullptr; // +0x42C
				}
			} else if (down) {
				object->OnBridge = true; // +0x8C
			}
		} else if (ontoDeck && down) {
			object->OnBridge = true;
		}
	}

	// Landed for good (on the ground, or on a deck) unless a magnetron
	// still holds it without the impact handled: it lets the cell and the
	// aircraft tracker go, has no speed, and is told 0x117C (state 6).
	if ((object->GetHeight() <= 0 || ontoDeck) && (!foot->IsAttackedByLocomotor || handled)) {
		if (object->GetCell()->Jumpjet == foot) {
			object->GetCell()->TryAssignJumpjet(nullptr);
		}
		AircraftTrackerClass::Instance.Remove(foot); // 0x887888; 0x4135D0
		MaxSpeed = 0.0;
		State = Crashed; // 6
		object->Receive_Notice(0x117C, 0); // the interface at +0x08, slot 0
		if (object != nullptr) {
			foot->BeingManipulatedBy = nullptr;
			foot->ChronoWarpedByHouse = nullptr;
		}
	}
}

// gamemd 0x54AEC0 JumpjetLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Process()
{
	Layer const before = In_Which_Layer(); // slot 29
	if (Is_Moving() || Is_Moving_Now()) { // slots 4 and 32
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): a grounded jumpjet keeps its
			// facing as it starts.
			if (State == Grounded && Library::Delta4::Grounded_Facing()) {
				DirStruct const facing = static_cast<FootClass *>(LinkedTo)->PrimaryFacing.Current();
				LocomotionFacing.SetCurrent(facing);
			}
		}
		Movement_AI(); // 0x54D0F0
		FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
		if (!foot->IsAlive) { // +0x90
			return false;
		}
		// The owner's ion-sensitive units offline: down from the air.
		if (foot->Owner->IonSensitivesShouldBeOffline() && State != Grounded && State != Crashing) { // +0x21C; 0x53A130
			foot->Crash(nullptr); // slot 247
		}
		// Crashing above the ground, and not yet falling (state 6 is
		// excluded too, though no step handles it): a magnetron's catch is
		// pulled to its cell's centre; anything else falls.
		if (foot->IsCrashing && State != Crashing && State != Crashed && foot->GetHeight() > 0) { // +0x425; slot 114
			CoordStruct here;
			foot->GetCoords(&here); // slot 18
			CoordStruct where;
			foot->GetCoords(&where);
			CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
			CoordStruct centre;
			MapClass::Instance.GetCellAt(cell)->GetCoords(&centre); // 0x5657A0; slot 18
			if (foot->IsAttackedByLocomotor && (here.X != centre.X || here.Y != centre.Y)) { // +0x6AD
				DestinationCoords = centre; // +0x40
			} else {
				CurrentHeight = -5; // +0x80
				State = Crashing;
				if (foot->WhatAmI() == AbstractType::Infantry) { // slot 11
					static_cast<InfantryClass *>(foot)->PlayAnim(Sequence::AirDeathStart, false, false); // slot 342
				}
			}
		}
		switch (State) {
		case Grounded:
			Process_Grounded(); // 0x54B980
			break;
		case Ascending:
			Process_Ascending(); // 0x54BA30
			break;
		case Hovering:
			Process_Hovering(); // 0x54BD30
			break;
		case Cruising:
			Process_Cruising(); // 0x54BFF0
			break;
		case Descending:
			Process_Descending(); // 0x54C550
			break;
		case Crashing:
			Process_Crashing(); // 0x54CA90
			break;
		default:
			break;
		}
		// Another house's selected object out of the player's sight is
		// deselected.
		if (foot->IsSelected && foot->Owner != HouseClass::CurrentPlayer) { // +0x83, +0x21C; 0xA83D4C
			CoordStruct const where = foot->Location;
			if (MapClass::Instance.IsLocationShrouded(where) // 0x586360
				|| ((ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0 // 0xA8B230
					&& MapClass::Instance.IsLocationFogged(where))) { // 0x5865E0
				foot->Deselect(); // slot 84
			}
		}
		// One the player has not discovered, out from under the shroud, is.
		if (!foot->DiscoveredByCurrentPlayer && foot->Owner != HouseClass::CurrentPlayer // +0x41B
			&& !MapClass::Instance.IsLocationShrouded(foot->Location)) {
			foot->DiscoveredBy(HouseClass::CurrentPlayer); // slot 102
		}
	}
	// A live object that changed layers goes to the display again.
	if (LinkedTo->IsAlive && In_Which_Layer() != before) {
		DisplayClass::Instance.Submit(LinkedTo); // 0x4A9720 on 0x87F7E8
	}
	return false;
}

// gamemd 0x54B6E0 JumpjetLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetCurrent(facing); // +0x388
}

// gamemd 0x54B8D0 JumpjetLocomotionClass::In_Which_Layer()
Layer OPENYR_SYSTEM_CALL JumpjetLocomotionClass::In_Which_Layer()
{
	int height = LinkedTo->GetHeight(); // slot 114
	if (!LinkedTo->OnBridge) { // +0x8C
		CoordStruct const location = LinkedTo->Location; // +0x9C
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{location.X, location.Y});
		if ((cell->Flags & 0x100u) != 0 // +0x140: a bridge head
			&& height >= BridgeHeightCopy && !LinkedTo->IsFallingDown) { // +0x8D
			height -= BridgeHeightCopy;
		}
	}
	if (!LinkedTo->IsInAir()) { // slot 21
		return Layer::Ground;
	}
	if (height == 0) {
		return Layer::Ground;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta3 JumpjetAllowLayerDeviation= (Phobos 0.3): the
		// air layer only.
		if (!Library::Delta3::Layer_Deviates(static_cast<TechnoClass const *>(LinkedTo))) {
			return Layer::Air;
		}
	}
	return height >= Height ? Layer::Top : Layer::Air; // +0x2C
}

// gamemd 0x54D0C0 JumpjetLocomotionClass::Empty() (?)
void JumpjetLocomotionClass::Empty()
{
}

// gamemd 0x54D0D0 JumpjetLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Is_Moving_Now()
{
	return State != Grounded && State != Hovering;
}

// gamemd 0x54D930 JumpjetLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		if (!Same(head, ZeroCoord) && (State == Grounded || DestinationReached)) {
			LinkedTo->UnmarkAllOccupationBits(head); // slot 61
			DestinationReached = false;              // +0x90
		}
	}
}

// gamemd 0x54DA00 JumpjetLocomotionClass::Begin_Piggyback(ILocomotion *)
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) { // +0x94
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	Piggybackee = pointer;
	pointer->AddRef();
	return 0;
}

// gamemd 0x54DA50 JumpjetLocomotionClass::End_Piggyback(ILocomotion **)
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The linked object is taken as a FootClass without a test of its
	// kind.
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	if (foot != nullptr) {
		if (foot->IsAttackedByLocomotor || foot->IsLetGoByLocomotor) { // +0x6AD, +0x6AE
			foot->IsAttackedByLocomotor = false;
			foot->IsLetGoByLocomotor = false;
			if (!foot->Owner->IsHumanPlayer // +0x21C; house +0x1EC
				&& foot->GetTechnoType()->ResourceGatherer) { // +0x5EC
				foot->QueueMission(Mission::Harvest, false); // slot 122
			}
		}
		foot->BeingManipulatedBy = nullptr;   // +0x428
		foot->ChronoWarpedByHouse = nullptr;  // +0x42C
	}
	if (Piggybackee != nullptr) {
		*pointer = Piggybackee;
		Piggybackee = nullptr;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 (Phobos 0.4): the one handed back powered.
			Library::Delta4::Unpiggybacked(LinkedTo, *pointer);
		}
		return 0;
	}
	return 1; // S_FALSE
}

// gamemd 0x54DB00 JumpjetLocomotionClass::Is_Ok_To_End()
bool OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Is_Ok_To_End()
{
	if (Is_Moving() || Piggybackee == nullptr) { // slot 4
		return false;
	}
	if (unknown_bool_91) { // +0x91
		return false;
	}
	FootClass const * const foot = static_cast<FootClass const *>(LinkedTo);
	return !foot->IsAttackedByLocomotor || foot->IsLetGoByLocomotor;
}

// gamemd 0x54DF70 JumpjetLocomotionClass::Is_Piggybacking()
bool OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x54B750 JumpjetLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The image brought the saved pointer along; it means nothing here and
	// is dropped without a release (the vtables stored again at this point
	// are the language's part).
	Piggybackee = nullptr;
	// One byte: whether a locomotor was underneath. A read that fails
	// leaves the byte as it was in the original (the low byte of the
	// stream pointer's stack slot); no locomotor here.
	unsigned char present = 0;
	stream->Read(&present, 1, nullptr);
	if (present != 0) {
		// The holder is released and cleared first (it is null already).
		void * loaded = nullptr;
		long const loadResult = Platform_OleLoadFromStream(stream, IID_ILocomotion, &loaded); // 0x7ED358
		Piggybackee = static_cast<ILocomotion *>(loaded);
		return loadResult;
	}
	return result;
}

void JumpjetLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7ECE34u, 0x7ECD68u);
	Put32(image, 0x18, 0x7ECD44u);
	Put32(image, 0x1C, static_cast<unsigned>(TurnRate));
	Put32(image, 0x20, static_cast<unsigned>(Speed));
	std::memcpy(image + 0x24, &Climb, 4);
	std::memcpy(image + 0x28, &Crash, 4);
	Put32(image, 0x2C, static_cast<unsigned>(Height));
	std::memcpy(image + 0x30, &Accel, 4);
	std::memcpy(image + 0x34, &Wobbles, 4);
	Put32(image, 0x38, static_cast<unsigned>(Deviation));
	image[0x3C] = NoWobbles ? 1 : 0;
	PutCoord(image, 0x40, DestinationCoords);
	image[0x4C] = IsMoving ? 1 : 0;
	Put32(image, 0x50, static_cast<unsigned>(State));
	PutFacing(image, 0x54, LocomotionFacing);
	PutDouble(image, 0x70, CurrentSpeed);
	PutDouble(image, 0x78, MaxSpeed);
	Put32(image, 0x80, static_cast<unsigned>(CurrentHeight));
	PutDouble(image, 0x88, CurrentWobbles);
	image[0x90] = DestinationReached ? 1 : 0;
	image[0x91] = unknown_bool_91 ? 1 : 0;
	Put32(image, 0x94, IdOf(Piggybackee));
}

void JumpjetLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	TurnRate = static_cast<int>(Get32(image, 0x1C));
	Speed = static_cast<int>(Get32(image, 0x20));
	std::memcpy(&Climb, image + 0x24, 4);
	std::memcpy(&Crash, image + 0x28, 4);
	Height = static_cast<int>(Get32(image, 0x2C));
	std::memcpy(&Accel, image + 0x30, 4);
	std::memcpy(&Wobbles, image + 0x34, 4);
	Deviation = static_cast<int>(Get32(image, 0x38));
	NoWobbles = image[0x3C] != 0;
	DestinationCoords = GetCoord(image, 0x40);
	IsMoving = image[0x4C] != 0;
	State = static_cast<int>(Get32(image, 0x50));
	LocomotionFacing = GetFacing(image, 0x54);
	CurrentSpeed = GetDouble(image, 0x70);
	MaxSpeed = GetDouble(image, 0x78);
	CurrentHeight = static_cast<int>(Get32(image, 0x80));
	CurrentWobbles = GetDouble(image, 0x88);
	DestinationReached = image[0x90] != 0;
	unknown_bool_91 = image[0x91] != 0;
	Piggybackee = reinterpret_cast<ILocomotion *>(static_cast<std::uintptr_t>(Get32(image, 0x94)));
}

// gamemd 0x54B7E0 JumpjetLocomotionClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x94
}

// gamemd 0x54DB50 JumpjetLocomotionClass::Piggyback_CLSID(CLSID *)
long OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x94
}

// gamemd 0x54B1C0 JumpjetLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL JumpjetLocomotionClass::Move_To(CoordStruct to)
{
	ObjectClass * const object = LinkedTo; // +0x0C
	if (!Same(DestinationCoords, ZeroCoord) && State != Grounded && DestinationReached) { // +0x40, +0x50, +0x90
		object->UnmarkAllOccupationBits(DestinationCoords); // slot 61
		DestinationReached = false;
	}
	DestinationCoords = to;
	if (Same(to, ZeroCoord)) {
		IsMoving = false; // +0x4C
		return;
	}

	// The cell of `to` (toward zero), and the free one nearest it.
	CellStruct const cell{static_cast<short>(to.X / 256), static_cast<short>(to.Y / 256)};
	CellStruct const nowhere{0, 0};
	CellStruct found{0, 0};
	TechnoClass * const techno = static_cast<TechnoClass *>(object);
	if (object->WhatAmI() == AbstractType::Unit && !static_cast<UnitClass *>(object)->Type->BalloonHover) { // slot 11; +0x6C4, +0xD6A
		MapClass::Instance.NearByLocation(found, cell, 3, -1, MovementZone::Fly, false, 1, 1, false, false, false, false,
			nowhere, false, false); // 0x56DC20
	} else {
		CellClass const * const target = MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y}); // 0x565730
		bool const bridge = (target->Flags & 0x100) != 0; // +0x140
		MapClass::Instance.NearByLocation(found, cell, 3, -1, MovementZone::Fly, bridge, 1, 1, false, false, false, true,
			nowhere, false, false);
	}
	CoordStruct const middle{found.X * 256 + 128, found.Y * 256 + 128, 0};
	CoordStruct const landing = Landing_Coord(middle); // 0x54D6D0
	if (Same(landing, ZeroCoord)) {
		return;
	}

	bool const entering = techno->QueuedMission == Mission::Enter || object->GetCurrentMission() == Mission::Enter; // +0xB4; slot 97
	if (object->WhatAmI() != AbstractType::Unit
		|| (!techno->GetTechnoType()->BalloonHover && !entering)) { // slot 33
		DestinationCoords = landing;
	}
	if (!entering) {
		static_cast<FootClass *>(object)->Destination = MapClass::Instance.GetTargetCell(Point2D{DestinationCoords.X, DestinationCoords.Y}); // +0x5A4
	}
	IsMoving = true;
	if (State == Descending) {
		State = Ascending;
		CurrentHeight = Height; // +0x80, +0x2C
		techno->InAir = false;  // +0x134
		if (object->GetCurrentMission() == Mission::Unload) {
			techno->QueueMission(Mission::Guard, true); // slot 122
			techno->unknown_bool_B8 = true;            // +0xB8
			if (techno->ReadyToNextMission()) {        // slot 128
				techno->NextMission();                  // slot 123
			}
		}
	}
}

// gamemd 0x54D6D0 JumpjetLocomotionClass::Landing_Coord(CoordStruct const &) const (?)
CoordStruct JumpjetLocomotionClass::Landing_Coord(CoordStruct const & coord) const
{
	CoordStruct result{0, 0, 0};
	ObjectClass const * const object = LinkedTo; // +0x0C
	if (object != nullptr && object->WhatAmI() == AbstractType::Unit) { // slot 11
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y});
		cell->GetCoords(&result); // slot 18
	} else {
		MapClass::PickInfantrySublocation(&result, coord, false); // 0x4ACA10
	}
	if (!Same(result, ZeroCoord)) {
		result.Z = MapClass::Instance.GetZPos(result); // 0x578080
		if ((MapClass::Instance.GetTargetCell(Point2D{result.X, result.Y})->Flags & 0x100) != 0) {
			result.Z += BridgeHeightCopy; // 0xABC5DC
		}
	}
	return result;
}
