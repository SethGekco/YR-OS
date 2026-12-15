#include "locomotion/tunnellocomotionclass.h"

#include "anim/animclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "core/basicstructures.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "library/delta4.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"

namespace {

using Dig = TunnelLocomotionClass::DigState;

// The zero coordinate at 0xB0F910 and the zero cell at 0xB0F8F0 (constant
// zeros of this file).
const CoordStruct ZeroCoord{InitialValues::g_b0f910, InitialValues::g_b0f914, InitialValues::g_b0f918};

bool IsZero(CoordStruct const & coord)
{
	return coord.X == ZeroCoord.X && coord.Y == ZeroCoord.Y && coord.Z == ZeroCoord.Z;
}

bool IsZero(CellStruct cell)
{
	return cell.X == InitialValues::g_b0f8f0 && cell.Y == InitialValues::g_b0f8f2;
}

// The depth a burrowed unit travels at.
constexpr int Depth = -256;

// (?) How far, in pixels, the body is drawn lower while in the ground
// (0x844A98 while coming out, 0x844A9C otherwise; both 45 in the
// executable's data and written by nothing). Named by behavior.
int TunnelZAdjustOut = 45;  // 0x844A98
int TunnelZAdjustDown = 45; // 0x844A9C

FootClass * Foot(ObjectClass * object)
{
	return static_cast<FootClass *>(object);
}

TechnoClass * Techno(ObjectClass * object)
{
	return static_cast<TechnoClass *>(object);
}

// The direction from the linked object toward Coords, in 65536ths of a
// turn: atan2 of the (negated) Y and the X difference, less a quarter turn
// (0x7E2820), times -65536 / (2 pi) (0x7E2818), truncated, each step
// chopped.
short DirectionTo(CoordStruct const & to, CoordStruct const & from)
{
	int const dx = to.X - from.X;
	int const dy = -(to.Y - from.Y);
	double const angle = Math::atan2(static_cast<double>(dy), static_cast<double>(dx)); // 0x4CAE30
	double const quarterTurn = 0x1.921fb54442d18p+0;
	double const unitsPerRadian = -0x1.45f07af68ecefp+13;
	return static_cast<short>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, quarterTurn), unitsPerRadian)));
}

// What digging moves a unit by in a frame: its current speed times
// TunnelSpeed, truncated, at least 5.
int DigStep(ObjectClass * object)
{
	int const speed = Foot(object)->GetCurrentSpeed(); // slot 334
	int const step = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(speed), RulesClass::Instance->TunnelSpeed));
	return step > 5 ? step : 5;
}

// The sound and the dirt of digging (Rules DigSound and the Dig
// animation) at the linked object; `out` coming up (the library's own).
void DigEffects(ObjectClass * object, bool out)
{
	// LIBRARY Gamma9 DigIn=, DigOut=, DigInSound=, DigOutSound= (Ares 0.D);
	// none: no animation.
	VocClass::PlayAt(Library::Points ? Library::Gamma9::Dig_Sound(object, out, RulesClass::Instance->DigSound)
		: RulesClass::Instance->DigSound, object->Location, nullptr); // 0x7509E0; +0x9C
	AnimTypeClass * const dirt = Library::Points ? Library::Gamma9::Dig_Anim(object, out, RulesClass::Instance->Dig)
		: RulesClass::Instance->Dig;
	if (!Library::Points || dirt != nullptr) {
		GameNew<AnimClass>(dirt, object->Location, 0, 1, 0x600u, 0, false); // +0x294; 0x1C8 bytes, 0x421EA0
	}
}

// The nearest burrowable cell the object can come up at (NearByLocation
// as a tracked unit (speed type 1), in its zone, then in any zone with
// `secondZone`), zero when there is none.
CellStruct SurfaceCell(ObjectClass * object, MovementZone secondZone)
{
	CellStruct cell;
	object->GetMapCoords(&cell); // slot 110
	CellStruct const nowhere{0, 0};
	int const zone = MapClass::Instance.GetMovementZoneType(cell, MovementZone::Normal, false); // 0x56D230
	CellStruct found;
	MapClass::Instance.NearByLocation(found, cell, 1, zone, MovementZone::Normal, false, 1, 1, false, false, true, true,
		nowhere, false, false); // 0x56DC20
	if (IsZero(found)) {
		CellStruct again;
		object->GetMapCoords(&again);
		MapClass::Instance.NearByLocation(found, again, 1, -1, secondZone, false, 1, 1, false, false, true, true,
			nowhere, false, false);
	}
	return found;
}

// A unit with nowhere to come up is blown up: its whole health as damage
// from the C4 warhead, defenses ignored, no passengers escaping.
void Crush(ObjectClass * object)
{
	object->ReceiveDamage(&object->Health, 0, RulesClass::Instance->C4Warhead, nullptr, true, true, nullptr); // slot 91; +0x6C, +0xFA8
}


// The fraction of the dig timer used up: (rate - left) / rate, chopped;
// 1.0 with no rate. A timer is done when that is exactly 1.0 (no frames
// left).
double DoneFraction(CDTimerClass const & timer, int rate)
{
	if (rate == 0) {
		return 1.0;
	}
	int const left = LocomotionClass::Timer_Left(timer);
	return FPU::Chop_Divide(static_cast<double>(rate - left), static_cast<double>(rate));
}

bool Done(CDTimerClass const & timer, int rate)
{
	return rate == 0 || DoneFraction(timer, rate) == 1.0;
}

// The timer started now for `duration` frames, and the rate with it. The
// executable copies a word of its own stack frame, unset on this path,
// into the clock word; it is left as it is here (nothing reads it).
void StartDig(CDTimerClass & timer, int & rate, int duration)
{
	timer.StartTime = Unsorted::CurrentFrame;
	timer.TimeLeft = duration;
	rate = duration;
}

} // namespace

// gamemd 0x728A00 TunnelLocomotionClass::TunnelLocomotionClass()
TunnelLocomotionClass::TunnelLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	State = Dig::Idle;                       // +0x18
	Coords = ZeroCoord;                        // +0x1C
	DigTimer.StartTime = Unsorted::CurrentFrame; // +0x28 (the clock word is not written)
	DigTimer.TimeLeft = 0;                     // +0x30
	DigRate = 0;                               // +0x34
	bool38 = false;                            // +0x38
}

// gamemd 0x72A210 TunnelLocomotionClass::~TunnelLocomotionClass()
TunnelLocomotionClass::~TunnelLocomotionClass()
{
}

// gamemd 0x72A110 TunnelLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL TunnelLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582743, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::TunnelLocomotion;
	return 0;
}

// gamemd 0x72A150 TunnelLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL TunnelLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) >= 0) {
		// The loading constructor in line (the base's vtables, then this
		// class's): the timer made anew, the rate cleared.
		DigTimer.TimeLeft = 0;                       // +0x30
		DigTimer.StartTime = Unsorted::CurrentFrame; // +0x28
		DigRate = 0;                                 // +0x34
	}
	return result;
}

// gamemd 0x728A50 TunnelLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL TunnelLocomotionClass::Is_Moving()
{
	return State != Dig::Idle;
}

// gamemd 0x728A60 TunnelLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL TunnelLocomotionClass::Is_Moving_Now()
{
	return Is_Moving() && State != Dig::PreDigIn; // slot 4
}

// gamemd 0x728A90 TunnelLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL TunnelLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return Coords;
	}
	return LinkedTo->Location; // +0x9C
}

// gamemd 0x728AF0 TunnelLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL TunnelLocomotionClass::Move_To(CoordStruct to)
{
	TechnoClass * const techno = Techno(LinkedTo);
	if (techno->IsUnderEMP() || techno->IsParalyzed() || techno->IsBeingWarpedOut() || techno->IsWarpingIn()) { // slots 223, 224, 117, 118
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma9 subterranean units leaving the map (Ares 0.D): a
		// zero destination ignored.
		if (Library::Gamma9::Tunnel_Nowhere(to)) {
			return;
		}
	}
	CoordStruct const asked = to;
	// The type's slot 27 writes its answer over the argument itself (the
	// executable passes the argument's own slot as the buffer); the test
	// below uses the value from before.
	CoordStruct source = to;
	Coords = *LinkedTo->GetType()->vt_entry_6C(&to, &source); // slot 34; ObjectTypeClass slot 27
	if (!IsZero(asked)) {
		if (LinkedTo->GetHeight() < 0 // slot 114
			&& State != Dig::DugIn && State != Dig::PreDigOut && State != Dig::PreDigIn
			&& State != Dig::DiggingOut && State != Dig::DiggingIn) {
			LinkedTo->Mark(MarkType::Up); // slot 73
			State = Dig::Digging;
		}
	}
	if (State == Dig::Idle) {
		State = Dig::PreDigIn;
	}
}

// gamemd 0x728C00 TunnelLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL TunnelLocomotionClass::Stop_Moving()
{
	switch (State) {
	case Dig::PreDigIn:
	case Dig::PreDigOut:
	case Dig::DiggingOut:
	case Dig::DugOut:
		break;
	case Dig::DiggingIn:
		State = Dig::DugOut;
		break;
	case Dig::DugIn:
		State = Dig::PreDigOut;
		break;
	case Dig::Digging: {
		CoordStruct const where = LinkedTo->Location; // +0x9C
		int const dx = where.X - Coords.X;
		int const dy = where.Y - Coords.Y;
		double const square = FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(dy), static_cast<double>(dy)),
			FPU::Chop_Multiply(static_cast<double>(dx), static_cast<double>(dx)));
		int const distance = FPU::Ftol(Math::sqrt(square)); // 0x4CAC40
		if (!(static_cast<double>(distance) > InitialValues::g_b0f8f8)) { // sqrt(131072)
			return;
		}
		CellStruct const found = SurfaceCell(LinkedTo, MovementZone::Normal);
		if (IsZero(found)) {
			Crush(LinkedTo);
			Coords = ZeroCoord;
			return;
		}
		// Coords becomes the found cell's centre at height 0; the state
		// stays Digging.
		Coords = CoordStruct{found.X * 256 + 128, found.Y * 256 + 128, 0};
		return;
	}
	default:
		return;
	}
	Coords = ZeroCoord;
}

// gamemd 0x728E30 TunnelLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL TunnelLocomotionClass::Process()
{
	if (!Is_Moving()) { // slot 4
		return false;
	}
	int const height = LinkedTo->GetHeight(); // slot 114
	int const z = LinkedTo->GetZ();           // slot 116
	// The executable has the work of states 2, 3, 6 and 7 in line here,
	// instruction for instruction what the functions called below do
	// (state 3 asks GetZ first; the timer's time left comes from 0x4B4D70).
	switch (State) {
	case Dig::PreDigIn:
		if (height < 0) {
			State = Dig::DugIn;
		} else {
			ProcessPreDigIn();
		}
		break;
	case Dig::DiggingIn:
		if (height < 0) {
			State = Dig::DugIn;
		} else {
			ProcessDiggingIn();
		}
		break;
	case Dig::DugIn:
		// LIBRARY Delta4 SubterraneanHeight= (Phobos 0.4).
		if (z == (Library::Points ? Library::Delta4::Tunnel_Depth(Foot(LinkedTo)) : Depth)) {
			LinkedTo->Mark(MarkType::Up); // slot 73
			State = Dig::Digging;
		} else {
			ProcessDugIn();
		}
		break;
	case Dig::Digging:
		ProcessDigging();
		break;
	case Dig::PreDigOut:
		ProcessPreDigOut();
		break;
	case Dig::DiggingOut:
		ProcessDiggingOut();
		break;
	case Dig::DugOut:
		ProcessDugOut();
		break;
	default:
		break;
	}
	// A selected unit of another player that is under the shroud, or the
	// fog when the scenario has it, is deselected.
	TechnoClass * const techno = Techno(LinkedTo);
	if (techno->IsSelected && !techno->Owner->IsControlledByCurrentPlayer()) { // +0x83, +0x21C; 0x50B6F0
		CoordStruct const where = techno->Location;
		if (MapClass::Instance.IsLocationShrouded(where) // 0x586360
			|| ((ScenarioClass::Instance->SpecialFlags & 0x1000u) != 0 // 0xA8B230; fog of war
				&& MapClass::Instance.IsLocationFogged(where))) { // 0x5865E0
			techno->Deselect(); // slot 84
		}
	}
	techno->StopDamageSmokeWhenHealthy(); // 0x70D7A0
	return true;
}

// gamemd 0x7291D0 TunnelLocomotionClass::Visual_Character(bool)
int OPENYR_SYSTEM_CALL TunnelLocomotionClass::Visual_Character(bool raw)
{
	if (State == Dig::Digging) {
		return 4 + (raw ? 1 : 0);
	}
	return 0;
}

// gamemd 0x7291F0 TunnelLocomotionClass::ProcessPreDigIn()
void TunnelLocomotionClass::ProcessPreDigIn()
{
	TechnoClass * const techno = Techno(LinkedTo);
	if (techno->PrimaryFacing.IsRotating()) { // +0x388; 0x4C9480
		return;
	}
	short const direction = DirectionTo(Coords, techno->Location);
	if (direction != static_cast<short>(techno->PrimaryFacing.Current().Raw)) { // 0x4C93D0
		// The direction goes as a DirStruct whose padding word is a stack
		// word the executable never set; 0 here.
		DirStruct facing;
		facing.Raw = static_cast<unsigned short>(direction);
		facing.Padding = 0;
		Do_Turn(facing); // slot 19
		return;
	}
	// Facing the destination: the time to go down is 64 / ROT / TunnelSpeed
	// frames.
	TechnoTypeClass const * const type = techno->GetTechnoType(); // slot 33
	int const duration = FPU::Ftol(FPU::Chop_Divide(
		FPU::Chop_Divide(64.0, static_cast<double>(type->ROT)), RulesClass::Instance->TunnelSpeed)); // 0x7F5B18; +0x71C
	State = Dig::DiggingIn;
	StartDig(DigTimer, DigRate, duration);
	DigEffects(LinkedTo, false);
	bool38 = false;
}

// gamemd 0x729370 TunnelLocomotionClass::ProcessDiggingIn()
void TunnelLocomotionClass::ProcessDiggingIn()
{
	if (!Done(DigTimer, DigRate)) {
		return;
	}
	Foot(LinkedTo)->SetSpeedPercentage(1.0); // slot 337
	State = Dig::DugIn;
	DigEffects(LinkedTo, false);
	LinkedTo->Disappear(false); // slot 55
}

// gamemd 0x729480 TunnelLocomotionClass::ProcessDugOut()
void TunnelLocomotionClass::ProcessDugOut()
{
	if (!Done(DigTimer, DigRate)) {
		return;
	}
	State = Dig::Idle;
	Foot(LinkedTo)->AbortMotion(); // 0x4DF0D0
}

// gamemd 0x7294E0 TunnelLocomotionClass::ProcessDugIn()
void TunnelLocomotionClass::ProcessDugIn()
{
	CoordStruct where = LinkedTo->Location; // +0x9C
	// LIBRARY Delta4 SubterraneanHeight= (Phobos 0.4).
	if (where.Z > (Library::Points ? Library::Delta4::Tunnel_Depth(Foot(LinkedTo)) : Depth)) {
		where.Z -= DigStep(LinkedTo);
		if (where.Z < (Library::Points ? Library::Delta4::Tunnel_Depth(Foot(LinkedTo)) : Depth)) {
			where.Z = Library::Points ? Library::Delta4::Tunnel_Depth(Foot(LinkedTo)) : Depth;
		}
		LinkedTo->SetLocation(where); // slot 109
		return;
	}
	LinkedTo->Mark(MarkType::Up); // slot 73
	State = Dig::Digging;
}

// gamemd 0x729580 TunnelLocomotionClass::ProcessDigging()
void TunnelLocomotionClass::ProcessDigging()
{
	CoordStruct const where = LinkedTo->Location; // +0x9C
	Point2D const offset{Coords.X - where.X, Coords.Y - where.Y};
	CoordStruct target;
	// LIBRARY Delta4 SubterraneanSpeed= (Phobos 0.4): one step may be more
	// than 20.
	if (Magnitude(offset) < (Library::Points ? Library::Delta4::Tunnel_Arrival(Foot(LinkedTo)) : 20)) { // 0x4C1B50
		// Arrived under the destination: below it at the travel depth.
		target = CoordStruct{Coords.X, Coords.Y, Library::Points ? Library::Delta4::Tunnel_Depth(Foot(LinkedTo)) : Depth};
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
		if (LinkedTo->IsCellOccupied(cell, static_cast<FacingType>(-1), -1, nullptr, true) != 0 // slot 107
			&& MapClass::Instance.IsWithinUsableArea(LinkedTo->Location)) { // 0x5785F0
			// The way up is blocked: on to the nearest burrowable cell (a
			// subterranean zone the second time).
			CellStruct const found = SurfaceCell(LinkedTo, static_cast<MovementZone>(6));
			if (IsZero(found)) {
				Crush(LinkedTo);
				return;
			}
			Move_To(CoordStruct{found.X * 256 + 128, found.Y * 256 + 128, 0}); // slot 17
		} else {
			if (LinkedTo->GetHeight() > -50) { // slot 114
				VocClass::PlayAt(RulesClass::Instance->DigSound, LinkedTo->Location, nullptr); // 0x7509E0
			}
			State = Dig::PreDigOut;
			LinkedTo->Mark(MarkType::Down); // slot 73
			bool38 = false;
		}
	} else {
		// A step of 19 leptons toward the destination: the direction as in
		// PreDigIn, turned to radians from east (less 0x3FFF, times
		// -pi / 32767 at 0x7E2810, not -2 pi / 65536); Y less 19 sin, X
		// plus 19 cos (19.0 at 0x7F5B20, YRpp TunnelMovementSpeed), each
		// step chopped and truncated. Z is kept.
		int const raw = DirectionTo(Coords, where) - 0x3FFF;
		double const angle = FPU::Chop_Multiply(static_cast<double>(raw), -0x1.9222d989f5e57p-14);
		// LIBRARY Delta4 SubterraneanSpeed= and the speed multipliers
		// (Phobos 0.4).
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(where.Y),
			FPU::Chop_Multiply(Math::sin(angle), Library::Points ? Library::Delta4::Tunnel_Speed(Foot(LinkedTo)) : 19.0))); // 0x4CACB0
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle),
			Library::Points ? Library::Delta4::Tunnel_Speed(Foot(LinkedTo)) : 19.0), static_cast<double>(where.X))); // 0x4CAD00
		target = CoordStruct{x, y, where.Z};
	}
	LinkedTo->SetLocation(target); // slot 109
}

// gamemd 0x7298F0 TunnelLocomotionClass::ProcessPreDigOut()
void TunnelLocomotionClass::ProcessPreDigOut()
{
	CoordStruct where = LinkedTo->Location; // +0x9C
	int const ground = MapClass::Instance.GetZPos(where); // 0x578080
	if (where.Z < ground) {
		int const before = LinkedTo->GetHeight(); // slot 114
		where.Z += DigStep(LinkedTo);
		if (where.Z > ground) {
			where.Z = ground;
		}
		LinkedTo->SetLocation(where); // slot 109
		// Breaking the surface (from 50 or more below to less) makes the
		// sound and the dirt.
		if (before < -49 && LinkedTo->GetHeight() > -50) {
			DigEffects(LinkedTo, true);
		}
		return;
	}
	LinkedTo->See(0, 0); // slot 72
	// At the surface: the time to come out is 64 / ROT frames (no
	// TunnelSpeed here, unlike going down).
	TechnoTypeClass const * const type = LinkedTo->GetTechnoType(); // slot 33
	int const duration = FPU::Ftol(FPU::Chop_Divide(64.0, static_cast<double>(type->ROT))); // +0x71C
	StartDig(DigTimer, DigRate, duration);
	Foot(LinkedTo)->SetSpeedPercentage(0.0); // slot 337
	State = Dig::DiggingOut;
}

// gamemd 0x729AA0 TunnelLocomotionClass::ProcessDiggingOut()
void TunnelLocomotionClass::ProcessDiggingOut()
{
	if (!Done(DigTimer, DigRate)) {
		return;
	}
	LinkedTo->UpdatePosition(2); // slot 99
	if (LinkedTo->IsAlive && !LinkedTo->InLimbo && !LinkedTo->IsFallingDown) { // +0x90, +0x81, +0x8D
		Stop_Moving(); // slot 18
		State = Dig::Idle;
		Foot(LinkedTo)->AbortMotion(); // 0x4DF0D0
	}
}

// gamemd 0x729B40 TunnelLocomotionClass::Draw_Matrix(VoxelIndexKey*)
Matrix3D OPENYR_SYSTEM_CALL TunnelLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	if (State == Dig::Idle) {
		// LIBRARY Delta4 (Phobos 0.4): turned over.
		if constexpr (Library::Points) {
			Matrix3D still;
			if (Library::Delta4::Still_Matrix(this, key, &still, false)) {
				return still;
			}
		}
		CoordStruct const where = LinkedTo->Location; // +0x9C
		CellClass const * const cell = MapClass::Instance.GetTargetCell(Point2D{where.X, where.Y}); // 0x565730
		unsigned const slope = cell->SlopeIndex; // +0x11C
		if (key != nullptr && key->Value != -1) {
			key->Value = static_cast<int>(static_cast<unsigned>(key->Value) * 0x40u + slope);
		}
		// (The executable makes an identity matrix first; it is overwritten.)
		Matrix3D const base = LocomotionClass::Draw_Matrix(key); // 0x55A730
		if (slope == 0) {
			return base;
		}
		Matrix3D ramp;
		CopyVoxelRampMatrix(&ramp, static_cast<int>(slope)); // 0x7559B0
		Matrix3D result;
		Matrix3D_MatrixMultiply(&result, &ramp, &base); // 0x5AF980
		return result;
	}

	double const quarterTurn = 0x1.921fb54442d18p+0; // 0x7E2820
	double pitch;
	switch (State) {
	case Dig::DiggingIn:
		if (key != nullptr) {
			key->Value = -1;
		}
		pitch = FPU::Chop_Multiply(DoneFraction(DigTimer, DigRate), quarterTurn);
		break;
	case Dig::DugIn:
		pitch = quarterTurn;
		break;
	case Dig::PreDigOut:
		pitch = -quarterTurn; // 0x7F0C10 in the image's constants
		break;
	case Dig::DiggingOut:
		if (key != nullptr) {
			key->Value = -1;
		}
		pitch = FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, DoneFraction(DigTimer, DigRate)), -quarterTurn); // 0x7F0C10
		break;
	case Dig::DugOut:
		if (key != nullptr) {
			key->Value = -1;
		}
		pitch = FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, DoneFraction(DigTimer, DigRate)), quarterTurn);
		break;
	default:
		pitch = 0.0;
		break;
	}
	Matrix3D matrix = LocomotionClass::Draw_Matrix(key); // 0x55A730
	if (key != nullptr && key->Value != -1) {
		unsigned const previous = static_cast<unsigned>(key->Value);
		unsigned const bits = static_cast<unsigned>(FPU::Ftol(FPU::Chop_Multiply(pitch, 32.0))) & 0x3Fu; // 0x7F5B28
		key->Value = static_cast<int>(bits | (previous << 8));
	}
	Matrix3D_RotateY(&matrix, FPU::Chop_To_Float(pitch)); // 0x5AF080
	return matrix;
}

// gamemd 0x729E50 TunnelLocomotionClass::Z_Adjust()
int OPENYR_SYSTEM_CALL TunnelLocomotionClass::Z_Adjust()
{
	// How much lower on the screen the object is than the ground under it
	// (CoordsToClient of its position, then of the same point raised to the
	// ground's height).
	CoordStruct where = LinkedTo->Location; // +0x9C
	Point2D atObject;
	TacticalClass::Instance->CoordsToClient(&where, &atObject); // 0x887324, 0x6D2140
	where.Z = MapClass::Instance.GetZPos(where); // 0x578080
	Point2D atGround;
	TacticalClass::Instance->CoordsToClient(&where, &atGround);
	int const below = atObject.Y - atGround.Y;
	double const done = DoneFraction(DigTimer, DigRate);
	// The body's direction as one of 256 (rounded).
	unsigned const facing = Techno(LinkedTo)->PrimaryFacing.Current().Raw; // +0x388
	unsigned const direction = (((facing >> 7) + 1) >> 1) & 0xFFu;
	switch (State) {
	case Dig::DiggingIn:
		if (done > 0.4 && !bool38) { // 0x7E3550
			bool38 = true;
		}
		// Seen side on (between 70 and 140 of 256) the full amount at once;
		// otherwise the amount grows with the timer.
		if (direction > 0x46 && direction < 0x8C) {
			return below + TunnelZAdjustDown;
		}
		return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(TunnelZAdjustDown), done),
			static_cast<double>(below)));
	case Dig::DugIn:
	case Dig::Digging:
		return TunnelZAdjustDown + below;
	case Dig::PreDigOut:
		return TunnelZAdjustOut + below;
	case Dig::DiggingOut:
		return FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, done),
			static_cast<double>(TunnelZAdjustOut)), static_cast<double>(below)));
	default:
		return LocomotionClass::Z_Adjust(); // 0x55ABA0
	}
}

// gamemd 0x72A020 TunnelLocomotionClass::Z_Gradient()
int OPENYR_SYSTEM_CALL TunnelLocomotionClass::Z_Gradient()
{
	if (State == Dig::DugIn || State == Dig::DiggingIn || State == Dig::DugOut
		|| State == Dig::DiggingOut || State == Dig::PreDigOut) {
		return 2;
	}
	return LocomotionClass::Z_Gradient(); // 0x55ABB0
}

// gamemd 0x72A060 TunnelLocomotionClass::Is_To_Have_Shadow()
bool OPENYR_SYSTEM_CALL TunnelLocomotionClass::Is_To_Have_Shadow()
{
	return State == Dig::Idle || State == Dig::PreDigIn || State == Dig::DugOut
		|| State == Dig::DiggingIn || State == Dig::DiggingOut;
}

// gamemd 0x72A090 TunnelLocomotionClass::Can_Enter_Cell(CellStruct)
int OPENYR_SYSTEM_CALL TunnelLocomotionClass::Can_Enter_Cell(CellStruct cell)
{
	if (!Unsorted::ArmageddonMode) { // 0xA8ED6B
		if (!MapClass::Instance.GetCellAt(cell)->CanBurrowHere()) { // 0x5657A0, 0x486FF0
			return 7;
		}
	}
	return 0;
}

// gamemd 0x72A0E0 TunnelLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL TunnelLocomotionClass::Do_Turn(DirStruct facing)
{
	Techno(LinkedTo)->PrimaryFacing.SetDesired(facing); // +0x388; 0x4C9220
}

// gamemd 0x72A1A0 TunnelLocomotionClass::In_Which_Layer()
Layer OPENYR_SYSTEM_CALL TunnelLocomotionClass::In_Which_Layer()
{
	return State != Dig::Digging ? Layer::Ground : Layer::Underground;
}

// gamemd 0x72A1C0 TunnelLocomotionClass::Can_Fire()
int OPENYR_SYSTEM_CALL TunnelLocomotionClass::Can_Fire()
{
	int const result = LocomotionClass::Can_Fire(); // 0x55AD00
	if (result == 0 && State != Dig::Idle) {
		return 7;
	}
	return result;
}

// gamemd 0x72A1E0 TunnelLocomotionClass::Is_Surfacing()
bool OPENYR_SYSTEM_CALL TunnelLocomotionClass::Is_Surfacing()
{
	return State == Dig::PreDigOut || State == Dig::DiggingOut;
}

void TunnelLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7F5AF0u, 0x7F5A24u);
	Put32(image, 0x18, static_cast<unsigned>(State));
	PutCoord(image, 0x1C, Coords);
	Put32(image, 0x28, static_cast<unsigned>(DigTimer.StartTime));
	Put32(image, 0x2C, static_cast<unsigned>(DigTimer.Clock));
	Put32(image, 0x30, static_cast<unsigned>(DigTimer.TimeLeft));
	Put32(image, 0x34, static_cast<unsigned>(DigRate));
	image[0x38] = bool38 ? 1 : 0;
}

void TunnelLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	State = static_cast<DigState>(static_cast<int>(Get32(image, 0x18)));
	Coords = GetCoord(image, 0x1C);
	DigTimer.StartTime = static_cast<int>(Get32(image, 0x28));
	DigTimer.Clock = static_cast<int>(Get32(image, 0x2C));
	DigTimer.TimeLeft = static_cast<int>(Get32(image, 0x30));
	DigRate = static_cast<int>(Get32(image, 0x34));
	bool38 = image[0x38] != 0;
}
