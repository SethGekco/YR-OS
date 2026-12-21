#include "locomotion/walklocomotionclass.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "saveload/classids.h"
#include "spawn/slavemanagerclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"

#include <cstdint>
#include <initializer_list>

namespace {

// The zero coordinate at 0xB45BE8 (three zeros).
const CoordStruct ZeroCoord{0, 0, 0};

// This file's copy of the level height (initializer-made, 0xB45C28).
int & LevelHeightCopy = InitialValues::g_b45c28;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

} // namespace

// gamemd 0x75AA90 WalkLocomotionClass::WalkLocomotionClass()
WalkLocomotionClass::WalkLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	MovingDestination = ZeroCoord; // +0x1C
	HeadToCoord = ZeroCoord;       // +0x28
	IsMoving = false;              // +0x34
	InProcessing = false;          // +0x35
	IsReallyMoving = false;        // +0x36
	Piggybackee = nullptr;         // +0x38
}

// gamemd 0x75AB00 WalkLocomotionClass::~WalkLocomotionClass()
// gamemd 0x75CBE0 WalkLocomotionClass::~WalkLocomotionClass() (deleting)
WalkLocomotionClass::~WalkLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x75C7F0 WalkLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x75CC30 WalkLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x75CC60 WalkLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long OPENYR_SYSTEM_CALL WalkLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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

// gamemd 0x75CB80 WalkLocomotionClass::AddRef()
// gamemd 0x75CC40 WalkLocomotionClass::AddRef()
// gamemd 0x75CC70 WalkLocomotionClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL WalkLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x75CB90 WalkLocomotionClass::Release()
// gamemd 0x75CC50 WalkLocomotionClass::Release()
// gamemd 0x75CC80 WalkLocomotionClass::Release()
unsigned long OPENYR_SYSTEM_CALL WalkLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x75C640 WalkLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL WalkLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582744, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::WalkLocomotion;
	return 0;
}

// gamemd 0x75ABA0 WalkLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL WalkLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination; // +0x1C
	}
	return ZeroCoord;
}

// gamemd 0x75AC00 WalkLocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL WalkLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) { // +0x28
		return LinkedTo->Location; // +0x9C
	}
	return HeadToCoord;
}

// gamemd 0x75ADA0 WalkLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL WalkLocomotionClass::Stop_Moving()
{
	MovingDestination = ZeroCoord; // +0x1C
	if (Same(HeadToCoord, ZeroCoord)) { // +0x28
		IsMoving = false;       // +0x34
		IsReallyMoving = false; // +0x36
		// The linked object is taken as a FootClass without a test of its
		// kind.
		static_cast<FootClass *>(LinkedTo)->vt_entry_54C(); // slot 339
	}
}

// gamemd 0x75AE00 WalkLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL WalkLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetCurrent(facing); // +0x388; 0x4C9300
}

// gamemd 0x75AB40 WalkLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL WalkLocomotionClass::Is_Moving_Now()
{
	if (!Is_Moving()) { // slot 4
		return false;
	}
	// Above zero; a NaN is not.
	if (!(static_cast<FootClass const *>(LinkedTo)->SpeedPercentage > 0.0)) { // +0x578
		return false;
	}
	return !Same(HeadToCoord, ZeroCoord); // +0x28
}

// gamemd 0x75CA30 WalkLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL WalkLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x75CB30 WalkLocomotionClass::Limbo()
void OPENYR_SYSTEM_CALL WalkLocomotionClass::Limbo()
{
	MovingDestination = ZeroCoord; // +0x1C
	HeadToCoord = ZeroCoord;       // +0x28
}

// gamemd 0x75C850 WalkLocomotionClass::Begin_Piggyback(ILocomotion *)
long OPENYR_SYSTEM_CALL WalkLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) { // +0x38
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	Piggybackee = pointer;
	pointer->AddRef();
	return 0;
}

// gamemd 0x75C8A0 WalkLocomotionClass::End_Piggyback(ILocomotion **)
long OPENYR_SYSTEM_CALL WalkLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) {
		*pointer = Piggybackee;
		Piggybackee = nullptr;
		return 0;
	}
	return 1; // S_FALSE
}

// gamemd 0x75C8E0 WalkLocomotionClass::Is_Ok_To_End()
bool OPENYR_SYSTEM_CALL WalkLocomotionClass::Is_Ok_To_End()
{
	if (Is_Moving() || Piggybackee == nullptr) { // slot 4
		return false;
	}
	if (InProcessing) { // +0x35
		return false;
	}
	return !static_cast<FootClass const *>(LinkedTo)->IsAttackedByLocomotor; // +0x6AD
}

// gamemd 0x75CBA0 WalkLocomotionClass::Is_Piggybacking()
bool OPENYR_SYSTEM_CALL WalkLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x75C680 WalkLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL WalkLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The image brought the saved pointer along; it is dropped without a
	// release (the vtables stored again here are the language's part).
	Piggybackee = nullptr;
	// One byte: whether a locomotor was underneath. A read that fails
	// leaves the byte as it was in the original (the low byte of the
	// stream pointer's stack slot); no locomotor here.
	unsigned char present = 0;
	stream->Read(&present, 1, nullptr);
	if (present != 0) {
		void * loaded = nullptr;
		long const loadResult = Platform_OleLoadFromStream(stream, IID_ILocomotion, &loaded); // 0x7ED358
		Piggybackee = static_cast<ILocomotion *>(loaded);
		return loadResult;
	}
	return result;
}

void WalkLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7F6AC4u, 0x7F69F8u);
	Put32(image, 0x18, 0x7F69D4u);
	PutCoord(image, 0x1C, MovingDestination);
	PutCoord(image, 0x28, HeadToCoord);
	image[0x34] = IsMoving ? 1 : 0;
	image[0x35] = InProcessing ? 1 : 0;
	image[0x36] = IsReallyMoving ? 1 : 0;
	Put32(image, 0x38, IdOf(Piggybackee));
}

void WalkLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	MovingDestination = GetCoord(image, 0x1C);
	HeadToCoord = GetCoord(image, 0x28);
	IsMoving = image[0x34] != 0;
	InProcessing = image[0x35] != 0;
	IsReallyMoving = image[0x36] != 0;
	Piggybackee = reinterpret_cast<ILocomotion *>(static_cast<std::uintptr_t>(Get32(image, 0x38)));
}

// gamemd 0x75C700 WalkLocomotionClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL WalkLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x38
}

// gamemd 0x75C920 WalkLocomotionClass::Piggyback_CLSID(CLSID *)
long OPENYR_SYSTEM_CALL WalkLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x38
}

// gamemd 0x75AC80 WalkLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL WalkLocomotionClass::Process()
{
	InProcessing = true; // +0x35
	Movement_AI(true);   // 0x75AEC0
	InProcessing = false;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 WalkLocomotorMakesWake= and MakesWake= (Phobos 0.5).
		Library::Delta6::Walk_Wake(static_cast<FootClass *>(LinkedTo), Is_Moving_Now());
	}
	return Is_Moving();  // slot 4
}

// gamemd 0x75ACB0 WalkLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL WalkLocomotionClass::Move_To(CoordStruct to)
{
	// Slots 223, 117 and 118 of the linked object (a FootClass; not slot
	// 224, unlike the other locomotors).
	TechnoClass * const linked = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	if (linked->IsUnderEMP() || linked->IsBeingWarpedOut() || linked->IsWarpingIn()) {
		return;
	}
	MovingDestination = to; // +0x1C
	if (!Same(to, ZeroCoord)) {
		if ((MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->Flags & 0x100u) != 0) { // 0x565730; +0x140
			MovingDestination.Z += TacticalClass::HeightFromPixels(60); // 0x6D2120
		}
		IsMoving = true; // +0x34
		return;
	}
	if (Same(HeadToCoord, ZeroCoord)) { // +0x28
		bool const wasMoving = IsMoving;
		IsMoving = false;
		if (wasMoving) {
			static_cast<FootClass *>(LinkedTo)->vt_entry_54C(); // slot 339
		}
	}
}

// gamemd 0x75AE30 WalkLocomotionClass::Force_Immediate_Destination(CoordStruct)
void OPENYR_SYSTEM_CALL WalkLocomotionClass::Force_Immediate_Destination(CoordStruct coord)
{
	bool const wasMoving = IsMoving; // +0x34
	Set_Head_To_Coord(coord);        // 0x75C240, its answer not read
	if (Same(HeadToCoord, ZeroCoord) && Same(MovingDestination, ZeroCoord)) { // +0x28, +0x1C
		IsMoving = false;
		if (wasMoving) {
			static_cast<FootClass *>(LinkedTo)->vt_entry_54C(); // slot 339
		}
	}
}

// gamemd 0x75CA80 WalkLocomotionClass::Is_Moving_Here(CoordStruct)
bool OPENYR_SYSTEM_CALL WalkLocomotionClass::Is_Moving_Here(CoordStruct to)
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

namespace {

// The cell a coordinate is in (division toward zero), as 16-bit numbers.
CellStruct WalkCellOf(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// The facing from `from` to `to`: atan2(from.Y - to.Y, to.X - from.X) less
// pi / 2 (0x7E2820), times -65536 / (2 pi) (0x7E2818), truncated
// (0x7C5F00). The integer differences are exact in double.
DirStruct WalkFacing(CoordStruct const & from, CoordStruct const & to)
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
// bridge head and the object's leave flag (slot 200). Written out twice in
// the executable.
bool WalkZoneReaches(FootClass * foot, CellStruct const & to, TechnoClass * docker)
{
	CoordStruct buffer;
	CellStruct const from = WalkCellOf(*foot->GetDestination(&buffer, docker)); // slot 19
	bool const mayLeave = foot->vt_entry_320(); // slot 200
	bool const toBridge = (MapClass::Instance.GetCellAt(to)->Flags & 0x100u) != 0; // 0x5657A0; +0x140
	bool const fromBridge = foot->IsOnBridge(docker); // slot 47
	int const zone = foot->GetTechnoType()->MovementZone; // slot 33; +0x5B4
	return MapClass::Instance.AreCellsInSameZone(&from, &to, zone, fromBridge, toBridge, mayLeave); // 0x56D100
}

} // namespace

// gamemd 0x75AEC0 WalkLocomotionClass::Movement_AI(bool) (?)
// (From the disassembly: the pseudocode loses most stack arguments and the
// x87 arithmetic.)
void WalkLocomotionClass::Movement_AI(bool retry)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	// The path asked for again at once (no delay) and this step taken once
	// more without retrying.
	auto again = [&]() {
		foot->PathDirections[0] = -1; // +0x5E0
		HeadToCoord = ZeroCoord;
		foot->PathDelayTimer.Start(0); // +0x640 (the clock word from the stack)
		Movement_AI(false);
	};

	if (!Same(HeadToCoord, ZeroCoord)) { // +0x28
		IsReallyMoving = true; // +0x36
		CoordStruct here;
		foot->GetCoords(&here); // slot 18
		double const dx = static_cast<double>(here.X - HeadToCoord.X);
		double const dy = static_cast<double>(here.Y - HeadToCoord.Y);
		int const distance = FPU::Ftol(Math::sqrt(dx * dx + dy * dy)); // 0x4CAC40 (the sums are exact)
		if (distance < 17) {
			// Arrived (16 leptons or nearer; the mech's is 15): lifted, the
			// path up a step (a path of none stays none), placed where it
			// headed on the ground, no longer waiting on a blockage, heading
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
			foot->CurrentMapCoords = WalkCellOf(HeadToCoord); // +0x558
			foot->SetHeight(0); // slot 115
			foot->IsWaitingBlockagePath = false; // +0x6B7
			Set_Head_To_Coord(ZeroCoord); // 0x75C240
			if (foot->PathDirections[0] == -1) {
				foot->SetSpeedPercentage(0.0); // slot 337
			}
			foot->UpdatePosition(2); // slot 99
			if (!foot->IsAlive || foot->InLimbo || foot->IsFallingDown) { // +0x90, +0x81, +0x8D
				return;
			}
			// Where it was told to go (none, or the cell of where the object
			// is going, slot 19, within two levels of it): stopped for good.
			bool done = Same(MovingDestination, ZeroCoord); // +0x1C
			if (!done) {
				CellStruct const target = WalkCellOf(MovingDestination);
				CoordStruct buffer;
				CellStruct const going = WalkCellOf(*foot->GetDestination(&buffer, nullptr)); // slot 19
				if (going.X == target.X && going.Y == target.Y) {
					int const height = foot->GetDestination(&buffer, nullptr)->Z - MovingDestination.Z;
					done = (height < 0 ? -height : height) < LevelHeightCopy * 2;
				}
			}
			if (done) {
				foot->SetDestination(nullptr, true); // slot 288
				foot->SetSpeedPercentage(0.0);
				HeadToCoord = ZeroCoord;
				Stop_Moving(); // slot 18
				IsReallyMoving = false;
			}
			foot->Mark(MarkType::Down);
			foot->ShouldScanForTarget = false; // +0x68A
			return;
		}

		// On its way. Under EMP (slot 223): not walking.
		if (foot->IsUnderEMP()) {
			IsReallyMoving = false;
			foot->ShouldScanForTarget = false;
			return;
		}
		// Full speed, no longer waiting on a blockage, turned toward the cell
		// at once (Do_Turn sets the facing), a step of its current speed
		// (slot 334) along that facing.
		foot->SetSpeedPercentage(1.0);
		int const speed = foot->GetCurrentSpeed(); // slot 334
		foot->IsWaitingBlockagePath = false;
		foot->GetCoords(&here);
		DirStruct const facing = WalkFacing(here, HeadToCoord);
		Do_Turn(facing); // slot 19
		CellStruct mine;
		foot->GetMapCoords(&mine); // slot 110
		CoordStruct const location = foot->Location; // +0x9C
		// -2 pi / 65536 (0x7E2810), a quarter turn off; the facing just
		// computed (not the body's).
		double const angle
			= FPU::Chop_Multiply(static_cast<double>(static_cast<short>(facing.Raw) - 0x3FFF), -9.587672516830327e-05);
		// LIBRARY Delta4 (Phobos 0.4): not past the place it heads for.
		double const step = static_cast<double>(Library::Points ? Library::Delta4::Step_Within(speed, distance) : speed);
		int const y = FPU::Ftol(FPU::Chop_Subtract(static_cast<double>(location.Y),
			FPU::Chop_Multiply(Math::sin(angle), step))); // 0x4CACB0
		int const x = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(Math::cos(angle), step),
			static_cast<double>(location.X))); // 0x4CAD00
		CoordStruct const to{x, y, location.Z};
		CellStruct const toCell = WalkCellOf(to);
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
		CellClass const * const left = MapClass::Instance.GetCellAt(mine); // 0x5657A0
		CellClass const * const entered = MapClass::Instance.GetCellAt(toCell);
		bool const enteredBridge = (entered->Flags & 0x100u) != 0; // +0x140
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
		// No path: none asked for while the path delay runs (slot 338 told).
		if (foot->PathDelayTimer.GetTimeLeft() != 0) { // +0x640
			foot->vt_entry_548(); // slot 338
			return;
		}
		foot->PathDelayTimer.Start(FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->PathDelay, 900.0))); // +0x1760; 0x7E27F8
		if (!foot->UpdatePathfinding(WalkCellOf(MovingDestination), 0, 0)) { // 0x4D3920
			IsReallyMoving = false;
			if (!foot->IsInSameZoneAsCoords(MovingDestination)) { // slot 179
				// Out of reach: no destination, not stopped.
				foot->SetDestination(nullptr, true);
				return;
			}
			foot->vt_entry_4F4(); // slot 317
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
				CellStruct const destination = WalkCellOf(MovingDestination);
				if (foot->IsInPlayfield && !WalkZoneReaches(foot, destination, nullptr)) { // +0x3D5
					foot->SetDestination(nullptr, true);
				}
				if (foot->Target != nullptr) { // +0x2B4
					CoordStruct buffer;
					CellStruct const theirs = WalkCellOf(*foot->Target->GetDestination(&buffer, foot)); // slot 19
					if (foot->IsInPlayfield && foot->Target != nullptr && !WalkZoneReaches(foot, theirs, foot)) {
						foot->SetTarget(nullptr); // slot 242
					}
				}
			}
			// Stopped (the moving flag left to Stop_Moving).
			foot->SetSpeedPercentage(0.0);
			Stop_Moving();
			return;
		}
		foot->PathWaitTimes = 10;
		if (foot->vt_entry_4F8()) { // slot 318
			return;
		}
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
		foot->UnmarkAllOccupationBits(at); // slot 61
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
		CellStruct const & offset = Unsorted::AdjacentCell[tunnel->Faces[0] & 7]; // +0x30
		CellStruct const first{static_cast<short>(enter.X + offset.X), static_cast<short>(enter.Y + offset.Y)};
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
			// FIX LocomotorTunnelNoSteps (a tunnel of no steps climbs
			// nothing; the executable divides by 0, 0x75B53D)
			if (steps == 0) {
				foot->CurrentTunnelCoords.Z = here;
				return;
			}
		}
		foot->CurrentTunnelCoords.Z = (there - here) / steps + here;
		return;
	}

	// The spot a cell ahead along the path (the object's own height and
	// place in its cell); a bridge change there is noted (+0x68B).
	CoordStruct const location = foot->Location;
	unsigned const facing = static_cast<unsigned>(direction) & 7;
	CoordStruct const ahead{location.X + Unsorted::AdjacentCoord[facing].X, location.Y + Unsorted::AdjacentCoord[facing].Y, // 0x89F6D8
		location.Z};
	CellStruct const next = WalkCellOf(ahead);
	bool const bridgeAhead = (MapClass::Instance.GetTargetCell(Point2D{ahead.X, ahead.Y})->Flags & 0x100u) != 0; // +0x140
	if (bridgeAhead != foot->OnBridge) { // +0x8C
		foot->unknown_bool_68B = true;
	}
	int const level = foot->GetCellLevel(); // 0x5F5F00
	int const result = foot->IsCellOccupied(MapClass::Instance.GetCellAt(next), static_cast<FacingType>(direction), level,
		nullptr, true); // slot 107
	if (result == 0) {
		// Free: the spot is headed for (refused: stopped); really moving;
		// turned toward it at once, full speed.
		if (!Set_Head_To_Coord(ahead)) { // 0x75C240
			foot->SetSpeedPercentage(0.0);
			foot->ShouldScanForTarget = false;
			return;
		}
		IsReallyMoving = true;
		if (!foot->IsAlive) {
			return;
		}
		CoordStruct here;
		foot->GetCoords(&here);
		Do_Turn(WalkFacing(here, HeadToCoord));
		foot->SetSpeedPercentage(1.0);
		foot->ShouldScanForTarget = false;
		return;
	}

	IsReallyMoving = false;
	foot->vt_entry_548(); // slot 338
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
		Vector3D<int> const offset{here.X - MovingDestination.X, here.Y - MovingDestination.Y, here.Z - MovingDestination.Z};
		if (Math::Length(offset) < RulesClass::Instance->CloseEnough && !foot->HasAnyLink()) { // 0x41C380; 0x65AE30
			int const height = MovingDestination.Z - foot->Location.Z;
			CoordStruct const at = foot->Location;
			if ((height < 0 ? -height : height) < LevelHeightCopy * 2
				&& MapClass::Instance.GetTargetCell(Point2D{at.X, at.Y})->Land != LandType::Tunnel) { // +0xEC
				HeadToCoord = ZeroCoord;
				Stop_Moving();
				foot->SetSpeedPercentage(0.0);
				foot->SetDestination(nullptr, true);
				foot->PathDirections[0] = -1;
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
		// BlockagePathDelay) unless running. Nothing more while the path
		// delay runs; after it a path is asked for (mode 1, or 2 once the
		// blockage wait is over) and the delay restarted: found, slot 318 is
		// told; else within reach, slot 317 (a hunt ends); else no
		// destination.
		if (!foot->IsWaitingBlockagePath) {
			foot->IsWaitingBlockagePath = true;
			foot->BlockagePathTimer.Start(RulesClass::Instance->BlockagePathDelay); // +0x668; +0x1768
		}
		if (foot->PathDelayTimer.GetTimeLeft() != 0) {
			return;
		}
		bool const waited = foot->IsWaitingBlockagePath && foot->BlockagePathTimer.GetTimeLeft() == 0;
		bool const found = foot->UpdatePathfinding(WalkCellOf(MovingDestination), 0, waited ? 2 : 1);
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
		} else if (MapClass::Instance.GetCellAt(next)->OverlayTypeIndex != -1 // +0x44
			&& OverlayTypeClass::ArrayItems[MapClass::Instance.GetCellAt(next)->OverlayTypeIndex]->Wall) { // 0xA83D84; +0x2A8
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

// gamemd 0x75C240 WalkLocomotionClass::Set_Head_To_Coord(CoordStruct const &) (?)
// (From the disassembly; the argument's stack slot holds the "entering"
// flag once the pointer is in a register.)
bool WalkLocomotionClass::Set_Head_To_Coord(CoordStruct const & coord)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	// The occupation lifted where the walker was headed, or where it
	// stands when it was headed nowhere.
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x28
		foot->UnmarkAllOccupationBits(HeadToCoord); // slot 61
	} else {
		CoordStruct const here = foot->Location; // +0x9C
		foot->UnmarkAllOccupationBits(here);
	}
	if (Same(coord, ZeroCoord)) {
		HeadToCoord = coord;
	} else {
		CoordStruct const spot = coord;
		// Whether the cell is what the infantry goes into: on the Capture,
		// Eaten, Enter, Area_Guard or Patrol mission (slot 97, asked again
		// for each comparison), the unit or aircraft standing on that cell
		// or the building there as its destination; or, for a slave, the
		// cell where its master stands (with the master alone in it) when
		// the master's slave manager says it is home.
		bool entering = false;
		Mission const mission = foot->GetCurrentMission();
		if (mission == Mission::Capture || mission == Mission::Eaten || mission == Mission::Enter
			|| mission == Mission::Area_Guard || mission == Mission::Patrol) {
			CellStruct const target{static_cast<short>(coord.X / 256), static_cast<short>(coord.Y / 256)};
			for (AbstractType const kind : {AbstractType::Unit, AbstractType::Aircraft}) {
				AbstractClass * const destination = foot->Destination; // +0x5A4, read for each test
				if (destination != nullptr && destination->WhatAmI() == kind) { // slot 11
					CellStruct cell;
					static_cast<ObjectClass *>(destination)->GetMapCoords(&cell); // slot 110
					if (cell.X == target.X && cell.Y == target.Y) {
						entering = true;
					}
				}
			}
			AbstractClass * const destination = foot->Destination;
			if (destination != nullptr && destination->WhatAmI() == AbstractType::Building
				&& MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y})->GetBuilding() == destination) { // 0x565730; 0x47C520
				entering = true;
			}
		}
		TechnoClass * const master = foot->SlaveOwner; // +0x2DC
		if (master != nullptr && master->SlaveManager != nullptr // +0x2D8
			&& MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y})->FindTechnoNearestTo(Point2D{0, 0}, false,
				nullptr) == master) { // 0x47C3D0
			InfantryClass * const slave = foot->WhatAmI() == AbstractType::Infantry
				? static_cast<InfantryClass *>(foot) : nullptr;
			if (master->SlaveManager->IsHomeCell(slave,
				MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y}))) { // 0x6B0880
				entering = true;
			}
		}
		// Over a bridge head: whether the object is more than three levels
		// over the ground there.
		bool bridge = false;
		if ((MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})->Flags & 0x100u) != 0) { // +0x140
			int const height = foot->Location.Z;
			bridge = height > MapClass::Instance.GetZPos(spot) + LevelHeightCopy * 3; // 0x578080
		}
		CoordStruct found;
		HeadToCoord = *MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y})
			->FindInfantrySubposition(&found, spot, entering, bridge, false); // 0x481180
		// A crate (or what else the cell gives) is collected on the way in;
		// refused, the walker heads nowhere unless it is in limbo, and a
		// dead one stops here.
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{HeadToCoord.X, HeadToCoord.Y});
		if (!cell->CollectCrate(foot) && !foot->InLimbo) { // 0x481A00; +0x81
			HeadToCoord = ZeroCoord;
			if (!foot->IsAlive) { // +0x90
				return false;
			}
		}
	}
	if (!Same(HeadToCoord, ZeroCoord)) {
		foot->MarkAllOccupationBits(HeadToCoord); // slot 60
		return true;
	}
	CoordStruct const here = foot->Location;
	foot->MarkAllOccupationBits(here);
	return false;
}
