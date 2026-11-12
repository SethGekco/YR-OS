#include "locomotion/jumpjetlocomotionclass.h"

#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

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
long JumpjetLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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
unsigned long JumpjetLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x54DF60 JumpjetLocomotionClass::Release()
// gamemd 0x54E010 JumpjetLocomotionClass::Release()
// gamemd 0x54E040 JumpjetLocomotionClass::Release()
unsigned long JumpjetLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x54B710 JumpjetLocomotionClass::GetClassID(CLSID *)
long JumpjetLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 92612C46, 11D1F71F, 60009FAC, B55B0508.
	*id = ClassID{0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x54AD30 JumpjetLocomotionClass::Link_To_Object(void *)
int JumpjetLocomotionClass::Link_To_Object(void * object)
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
CoordStruct JumpjetLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return DestinationCoords;
	}
	return ZeroCoord;
}

// gamemd 0x54D9B0 JumpjetLocomotionClass::Head_To_Coord()
CoordStruct JumpjetLocomotionClass::Head_To_Coord()
{
	if (State == Grounded) {
		return LinkedTo->Location; // +0x9C
	}
	return DestinationCoords;
}

// gamemd 0x54DCC0 JumpjetLocomotionClass::Draw_Matrix(VoxelIndexKey *)
Matrix3D JumpjetLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8); the
	// forward angle is only looked at when the sideways one is small.
	if (!LinkedTo->GetTechnoType()->TiltCrashJumpjet // +0xD22
		|| !(std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005     // +0x328
			|| std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005)) { // +0x32C
		return LocomotionClass::Draw_Matrix(key); // 0x55A730, not through the vtable
	}
	return Tilted_Draw_Matrix(key);
}

// gamemd 0x54B4D0 JumpjetLocomotionClass::Stop_Moving()
void JumpjetLocomotionClass::Stop_Moving()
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

// gamemd 0x54B6E0 JumpjetLocomotionClass::Do_Turn(DirStruct)
void JumpjetLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetCurrent(facing); // +0x388
}

// gamemd 0x54B8D0 JumpjetLocomotionClass::In_Which_Layer()
Layer JumpjetLocomotionClass::In_Which_Layer()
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
	return height >= Height ? Layer::Top : Layer::Air; // +0x2C
}

// gamemd 0x54D0D0 JumpjetLocomotionClass::Is_Moving_Now()
bool JumpjetLocomotionClass::Is_Moving_Now()
{
	return State != Grounded && State != Hovering;
}

// gamemd 0x54D930 JumpjetLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void JumpjetLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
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
long JumpjetLocomotionClass::Begin_Piggyback(LocomotionClass * pointer)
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
long JumpjetLocomotionClass::End_Piggyback(LocomotionClass ** pointer)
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
		return 0;
	}
	return 1; // S_FALSE
}

// gamemd 0x54DB00 JumpjetLocomotionClass::Is_Ok_To_End()
bool JumpjetLocomotionClass::Is_Ok_To_End()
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
bool JumpjetLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x54B750 JumpjetLocomotionClass::Load(IStream *)
long JumpjetLocomotionClass::Load(IStream * stream)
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
		Piggybackee = static_cast<LocomotionClass *>(loaded);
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
	Piggybackee = reinterpret_cast<LocomotionClass *>(static_cast<std::uintptr_t>(Get32(image, 0x94)));
}

// gamemd 0x54B7E0 JumpjetLocomotionClass::Save(IStream *, BOOL)
long JumpjetLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x94
}

// gamemd 0x54DB50 JumpjetLocomotionClass::Piggyback_CLSID(CLSID *)
long JumpjetLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x94
}
