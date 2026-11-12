#include "locomotion/walklocomotionclass.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/pending.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"

#include <cstdint>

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
long WalkLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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
unsigned long WalkLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x75CB90 WalkLocomotionClass::Release()
// gamemd 0x75CC50 WalkLocomotionClass::Release()
// gamemd 0x75CC80 WalkLocomotionClass::Release()
unsigned long WalkLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x75C640 WalkLocomotionClass::GetClassID(CLSID *)
long WalkLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582744, 11D19839, A00009B7, D1AFDD24.
	*id = ClassID{0x4A582744u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x75ABA0 WalkLocomotionClass::Destination()
CoordStruct WalkLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination; // +0x1C
	}
	return ZeroCoord;
}

// gamemd 0x75AC00 WalkLocomotionClass::Head_To_Coord()
CoordStruct WalkLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) { // +0x28
		return LinkedTo->Location; // +0x9C
	}
	return HeadToCoord;
}

// gamemd 0x75ADA0 WalkLocomotionClass::Stop_Moving()
void WalkLocomotionClass::Stop_Moving()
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
void WalkLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetCurrent(facing); // +0x388; 0x4C9300
}

// gamemd 0x75AB40 WalkLocomotionClass::Is_Moving_Now()
bool WalkLocomotionClass::Is_Moving_Now()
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
void WalkLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x75CB30 WalkLocomotionClass::Limbo()
void WalkLocomotionClass::Limbo()
{
	MovingDestination = ZeroCoord; // +0x1C
	HeadToCoord = ZeroCoord;       // +0x28
}

// gamemd 0x75C850 WalkLocomotionClass::Begin_Piggyback(ILocomotion *)
long WalkLocomotionClass::Begin_Piggyback(LocomotionClass * pointer)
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
long WalkLocomotionClass::End_Piggyback(LocomotionClass ** pointer)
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
bool WalkLocomotionClass::Is_Ok_To_End()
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
bool WalkLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x75C680 WalkLocomotionClass::Load(IStream *)
long WalkLocomotionClass::Load(IStream * stream)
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
		Piggybackee = static_cast<LocomotionClass *>(loaded);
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
	Piggybackee = reinterpret_cast<LocomotionClass *>(static_cast<std::uintptr_t>(Get32(image, 0x38)));
}

// gamemd 0x75C700 WalkLocomotionClass::Save(IStream *, BOOL)
long WalkLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x38
}

// gamemd 0x75C920 WalkLocomotionClass::Piggyback_CLSID(CLSID *)
long WalkLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x38
}

// gamemd 0x75AC80 WalkLocomotionClass::Process()
bool WalkLocomotionClass::Process()
{
	InProcessing = true; // +0x35
	Movement_AI(true);   // 0x75AEC0
	InProcessing = false;
	return Is_Moving();  // slot 4
}

// gamemd 0x75ACB0 WalkLocomotionClass::Move_To(CoordStruct)
void WalkLocomotionClass::Move_To(CoordStruct to)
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
void WalkLocomotionClass::Force_Immediate_Destination(CoordStruct coord)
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
bool WalkLocomotionClass::Is_Moving_Here(CoordStruct to)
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

// pending 0x75AEC0 WalkLocomotionClass::Movement_AI(bool) (?)
void WalkLocomotionClass::Movement_AI(bool unknown)
{
	Pending::Call<void>(0x75AEC0, this, unknown);
}

// pending 0x75C240 WalkLocomotionClass::Set_Head_To_Coord(CoordStruct const &) (?)
bool WalkLocomotionClass::Set_Head_To_Coord(CoordStruct const & coord)
{
	return Pending::Call<bool>(0x75C240, this, &coord);
}
