#include "locomotion/drivelocomotionclass.h"
#include "graphics/matrix3dmath.h"
#include "graphics/matrix3d.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/drivetrack.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "platform/com.h"
#include "runtime/fpu.h"
#include "saveload/classids.h"
#include "techno/technoclass.h"

#include <cmath>
#include <cstdint>

namespace {

// The zero coordinate at 0x8A0790 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_8a0790, InitialValues::g_8a0794, InitialValues::g_8a0798};

// This file's copy of the height of a bridge (0x8A07C4, four levels once
// the startup code has run).
int & BridgeHeightCopy = InitialValues::g_8a07c4;

// This file's copy of a level in leptons (0x8A07D0, set by the startup
// code).
int & LevelHeightCopy = InitialValues::g_8a07d0;

// 0.3 as a float, widened (0x7E6240).
double const SpeedLimit = 0.30000001192092896;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// This file's copies, for the bodies DriveTrack shares with Ship.
DriveTrack::TrackGlobals const Globals{ZeroCoord, BridgeHeightCopy, LevelHeightCopy};

} // namespace

// gamemd 0x4AF540 DriveLocomotionClass::DriveLocomotionClass()
DriveLocomotionClass::DriveLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	CurrentRamp = 0;                               // +0x1C
	PreviousRamp = 0;                              // +0x20
	SlopeTimer.StartTime = Unsorted::CurrentFrame; // +0x24
	SlopeTimer.TimeLeft = 0;                       // +0x2C
	SlopeRate = 0;                                 // +0x30
	MovingDestination = ZeroCoord;                 // +0x34
	HeadToCoord = ZeroCoord;                       // +0x40
	movementspeed_50 = 0.0;                        // +0x50
	SpeedAccum = 0;                                // +0x4C
	TrackNumber = -1;                              // +0x58
	TrackIndex = -1;                               // +0x5C
	IsOnShortTrack = false;                        // +0x60
	IsTurretLockedDown = false;                    // +0x61
	IsRotating = false;                            // +0x62
	IsDriving = false;                             // +0x63
	IsRocking = false;                             // +0x64
	UnLocked = true;                               // +0x65
	Piggybackee = nullptr;                         // +0x68
}

// gamemd 0x4AF5E0 DriveLocomotionClass::~DriveLocomotionClass()
// gamemd 0x4B4D00 DriveLocomotionClass::~DriveLocomotionClass() (deleting)
DriveLocomotionClass::~DriveLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x4AF720 DriveLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x4B4D90 DriveLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x4B4DC0 DriveLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long OPENYR_SYSTEM_CALL DriveLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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

// gamemd 0x4B4CB0 DriveLocomotionClass::AddRef()
// gamemd 0x4B4DA0 DriveLocomotionClass::AddRef()
// gamemd 0x4B4DD0 DriveLocomotionClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL DriveLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x4B4CC0 DriveLocomotionClass::Release()
// gamemd 0x4B4DB0 DriveLocomotionClass::Release()
// gamemd 0x4B4DE0 DriveLocomotionClass::Release()
unsigned long OPENYR_SYSTEM_CALL DriveLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x4B4830 DriveLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL DriveLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582741, 11D19839, A00009B7, D1AFDD24.
	*id = ClassIds::DriveLocomotion;
	return 0;
}

// gamemd 0x4AF780 DriveLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL DriveLocomotionClass::Load(IStream * stream)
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

// gamemd 0x4AFB80 DriveLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Is_Moving()
{
	if (!Same(MovingDestination, ZeroCoord)) { // +0x34
		return true;
	}
	if (Same(HeadToCoord, ZeroCoord)) { // +0x40
		return false;
	}
	// Only X and Y are compared with where the object stands.
	if (HeadToCoord.X == LinkedTo->Location.X && HeadToCoord.Y == LinkedTo->Location.Y) { // +0x9C, +0xA0
		return false;
	}
	return true;
}

// gamemd 0x4AFC90 DriveLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL DriveLocomotionClass::Destination()
{
	return MovingDestination;
}

// gamemd 0x4AFCC0 DriveLocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL DriveLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x4B0410 DriveLocomotionClass::Shadow_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL DriveLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
{
	// How far the body has tipped onto the new slope: 1 with no rate;
	// else (rate - frames left) / rate, the frames left as CDTimerClass
	// counts them (inlined).
	double tipped = 1.0; // 0x7E1718
	if (SlopeRate != 0) { // +0x30
		int left = SlopeTimer.TimeLeft; // +0x2C
		if (SlopeTimer.StartTime != -1) { // +0x24
			int const elapsed = Unsorted::CurrentFrame - SlopeTimer.StartTime;
			left = elapsed < left ? left - elapsed : 0;
		}
		tipped = FPU::Chop_Divide(static_cast<double>(SlopeRate - left), static_cast<double>(SlopeRate));
	}
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo);
	// Each angle as a float against the double 0.005 (0x7E44E8).
	if ((tipped != 1.0 || std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005 // +0x328
			|| std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005)         // +0x32C
		&& key != nullptr) {
		key->Value = -1;
	}
	return LocomotionClass::Shadow_Matrix(key); // 0x55A7D0, not through the vtable
}

// gamemd 0x4B4880 DriveLocomotionClass::Z_Gradient()
int OPENYR_SYSTEM_CALL DriveLocomotionClass::Z_Gradient()
{
	return LocomotionClass::Z_Gradient(); // 0x55ABB0
}

// gamemd 0x4AFD40 DriveLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Move_To(CoordStruct to)
{
	// Slots 223, 224, 117 and 118 of the linked object (a FootClass).
	TechnoClass * const linked = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	if (linked->IsUnderEMP() || linked->IsParalyzed() || linked->IsBeingWarpedOut() || linked->IsWarpingIn()) {
		return;
	}
	MovingDestination = to; // +0x34
	if (!Same(to, ZeroCoord)) {
		if ((MapClass::Instance.GetTargetCell(Point2D{to.X, to.Y})->Flags & 0x100u) != 0) { // +0x140: a bridge head
			MovingDestination.Z += BridgeHeightCopy;
		}
	}
}

// gamemd 0x4B0EF0 DriveLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing); // +0x388
}

// gamemd 0x4B04D0 DriveLocomotionClass::Unlimbo()
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Unlimbo()
{
	CellClass const * const cell = LinkedTo->GetCell(); // slot 111
	Force_New_Slope(cell->SlopeIndex);                  // slot 31; +0x11C, a byte widened
}

// gamemd 0x4AFB40 DriveLocomotionClass::Force_New_Slope(int)
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Force_New_Slope(int ramp)
{
	PreviousRamp = ramp; // +0x20
	CurrentRamp = ramp;  // +0x1C
	// The timer is replaced whole; its clock word (+0x28) gets an
	// uninitialized stack word in the original and is left alone here.
	SlopeTimer.StartTime = Unsorted::CurrentFrame; // +0x24
	SlopeTimer.TimeLeft = 0;                       // +0x2C
	SlopeRate = 0;                                 // +0x30
}

// gamemd 0x4AFC20 DriveLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Is_Moving_Now()
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo);
	if (foot->PrimaryFacing.IsRotating()) { // +0x388
		return true;
	}
	if (Is_Moving() && !Same(HeadToCoord, ZeroCoord)) { // slot 4
		if (foot->GetCurrentSpeed() > 0) { // slot 334
			return true;
		}
	}
	return false;
}

// gamemd 0x4B4BE0 DriveLocomotionClass::Lock()
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Lock()
{
	UnLocked = false; // +0x65
}

// gamemd 0x4B4BF0 DriveLocomotionClass::Unlock()
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Unlock()
{
	UnLocked = true; // +0x65
}

// gamemd 0x4B4C00 DriveLocomotionClass::Get_Track_Number()
int OPENYR_SYSTEM_CALL DriveLocomotionClass::Get_Track_Number()
{
	return TrackNumber; // +0x58
}

// gamemd 0x4B4C10 DriveLocomotionClass::Get_Track_Index()
int OPENYR_SYSTEM_CALL DriveLocomotionClass::Get_Track_Index()
{
	return TrackIndex; // +0x5C
}

// gamemd 0x4B4C20 DriveLocomotionClass::Get_Speed_Accum()
int OPENYR_SYSTEM_CALL DriveLocomotionClass::Get_Speed_Accum()
{
	return SpeedAccum; // +0x4C
}

// gamemd 0x4AF8E0 DriveLocomotionClass::Begin_Piggyback(ILocomotion *)
long OPENYR_SYSTEM_CALL DriveLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) { // +0x68
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	Piggybackee = pointer;
	pointer->AddRef();
	return 0;
}

// gamemd 0x4AF930 DriveLocomotionClass::End_Piggyback(ILocomotion **)
long OPENYR_SYSTEM_CALL DriveLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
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

// gamemd 0x4AF970 DriveLocomotionClass::Is_Ok_To_End()
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Is_Ok_To_End()
{
	if (Is_Moving() || Piggybackee == nullptr) { // slot 4
		return false;
	}
	if (!UnLocked) { // +0x65
		return false;
	}
	return !static_cast<FootClass const *>(LinkedTo)->IsAttackedByLocomotor; // +0x6AD
}

// gamemd 0x4B4CD0 DriveLocomotionClass::Is_Piggybacking()
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

void DriveLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7E7F7Cu, 0x7E7EB0u);
	Put32(image, 0x18, 0x7E7E8Cu);
	Put32(image, 0x1C, static_cast<unsigned>(CurrentRamp));
	Put32(image, 0x20, static_cast<unsigned>(PreviousRamp));
	Put32(image, 0x24, static_cast<unsigned>(SlopeTimer.StartTime));
	Put32(image, 0x28, static_cast<unsigned>(SlopeTimer.Clock));
	Put32(image, 0x2C, static_cast<unsigned>(SlopeTimer.TimeLeft));
	Put32(image, 0x30, static_cast<unsigned>(SlopeRate));
	PutCoord(image, 0x34, MovingDestination);
	PutCoord(image, 0x40, HeadToCoord);
	Put32(image, 0x4C, static_cast<unsigned>(SpeedAccum));
	PutDouble(image, 0x50, movementspeed_50);
	Put32(image, 0x58, static_cast<unsigned>(TrackNumber));
	Put32(image, 0x5C, static_cast<unsigned>(TrackIndex));
	image[0x60] = IsOnShortTrack ? 1 : 0;
	image[0x61] = IsTurretLockedDown ? 1 : 0;
	image[0x62] = IsRotating ? 1 : 0;
	image[0x63] = IsDriving ? 1 : 0;
	image[0x64] = IsRocking ? 1 : 0;
	image[0x65] = UnLocked ? 1 : 0;
	Put32(image, 0x68, IdOf(Piggybackee));
}

void DriveLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	CurrentRamp = static_cast<int>(Get32(image, 0x1C));
	PreviousRamp = static_cast<int>(Get32(image, 0x20));
	SlopeTimer.StartTime = static_cast<int>(Get32(image, 0x24));
	SlopeTimer.Clock = static_cast<int>(Get32(image, 0x28));
	SlopeTimer.TimeLeft = static_cast<int>(Get32(image, 0x2C));
	SlopeRate = static_cast<int>(Get32(image, 0x30));
	MovingDestination = GetCoord(image, 0x34);
	HeadToCoord = GetCoord(image, 0x40);
	SpeedAccum = static_cast<int>(Get32(image, 0x4C));
	movementspeed_50 = GetDouble(image, 0x50);
	TrackNumber = static_cast<int>(Get32(image, 0x58));
	TrackIndex = static_cast<int>(Get32(image, 0x5C));
	IsOnShortTrack = image[0x60] != 0;
	IsTurretLockedDown = image[0x61] != 0;
	IsRotating = image[0x62] != 0;
	IsDriving = image[0x63] != 0;
	IsRocking = image[0x64] != 0;
	UnLocked = image[0x65] != 0;
	Piggybackee = reinterpret_cast<ILocomotion *>(static_cast<std::uintptr_t>(Get32(image, 0x68)));
}

// gamemd 0x4AF800 DriveLocomotionClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL DriveLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x68
}

// gamemd 0x4AF610 DriveLocomotionClass::Piggyback_CLSID(CLSID *)
long OPENYR_SYSTEM_CALL DriveLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x68
}

// gamemd 0x4AFE00 DriveLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Stop_Moving()
{
	DriveTrack::Stop_Moving(*this, ZeroCoord, SpeedLimit);
}

// gamemd 0x4B0C40 DriveLocomotionClass::Force_Track(int, CoordStruct)
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Force_Track(int track, CoordStruct coord)
{
	DriveTrack::Force_Track(*this, track, coord, ZeroCoord);
}

// gamemd 0x4B48D0 DriveLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL DriveLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	DriveTrack::Mark_All_Occupation_Bits(*this, mark, ZeroCoord);
}

// gamemd 0x4B4920 DriveLocomotionClass::Is_Moving_Here(CoordStruct)
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Is_Moving_Here(CoordStruct to)
{
	return DriveTrack::Is_Moving_Here(*this, to, ZeroCoord, LevelHeightCopy);
}

// gamemd 0x4B4B00 DriveLocomotionClass::Will_Jump_Tracks()
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Will_Jump_Tracks()
{
	return DriveTrack::Will_Jump_Tracks(*this);
}

// gamemd 0x4B4800 DriveLocomotionClass::Make_Traversable(CellStruct) const (?)
bool DriveLocomotionClass::Make_Traversable(CellStruct cell) const
{
	return MapClass::Instance.MakeTraversable(LinkedTo, cell); // 0x87F7E8, 0x578AD0; +0x0C
}

// gamemd 0x4B4780 DriveLocomotionClass::Track_Point_Coord(Point2D const &, int &) (?)
Point2D DriveLocomotionClass::Track_Point_Coord(Point2D const & offset, int & face) const
{
	return DriveTrack::Track_Point_Coord(*this, offset, face);
}

// gamemd 0x4B0AD0 DriveLocomotionClass::Mark_Track_Occupation(CoordStruct const &, MarkType) (?)
void DriveLocomotionClass::Mark_Track_Occupation(CoordStruct const & coord, MarkType mark)
{
	DriveTrack::Mark_Track_Occupation(*this, coord, mark, ZeroCoord);
}

// gamemd 0x4B0500 DriveLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL DriveLocomotionClass::Process()
{
	return DriveTrack::Process<DriveTrack::Hull::Drive>(*this, Globals);
}

// gamemd 0x4B0F20 DriveLocomotionClass::Drive_Along_Track(bool) (?)
bool DriveLocomotionClass::Drive_Along_Track(bool again)
{
	return DriveTrack::Drive_Along_Track<DriveTrack::Hull::Drive>(*this, again, Globals);
}

// gamemd 0x4B2630 DriveLocomotionClass::Start_Next_Track(bool &, bool, bool) (?)
bool DriveLocomotionClass::Start_Next_Track(bool & stop, bool retry, bool straight)
{
	return DriveTrack::Start_Next_Track<DriveTrack::Hull::Drive>(*this, stop, retry, straight, Globals);
}

// gamemd 0x4B4890 DriveLocomotionClass::Give_Up_Move() (?)
bool DriveLocomotionClass::Give_Up_Move()
{
	return DriveTrack::Give_Up_Move(*this);
}

// gamemd 0x4AFF60 DriveLocomotionClass::Draw_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL DriveLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	return Sloped_Draw_Matrix(key, CurrentRamp, PreviousRamp, SlopeTimer, SlopeRate); // +0x1C, +0x20, +0x24, +0x30
}

// gamemd 0x4AF9B0 DriveLocomotionClass::Slope_Matrix() const (?)
Matrix3D DriveLocomotionClass::Slope_Matrix() const
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix); // 0x5AE860
	// The progress in line twice; fcomp against 1.0 (0x7E1718), C0 for
	// below or unordered.
	if (SlopeRate != 0 && !(Slope_Progress() >= 1.0)) { // +0x30
		Matrix3D blend;
		BlendVoxelRampMatrix(&blend, PreviousRamp, CurrentRamp, Slope_Progress()); // 0x755A40; +0x20, +0x1C
		matrix = blend;
	} else if (CurrentRamp != 0) { // +0x1C
		Matrix3D ramp;
		CopyVoxelRampMatrix(&ramp, CurrentRamp); // 0x7559B0
		matrix = ramp;
	}
	return matrix;
}

// gamemd 0x4AFAA0 DriveLocomotionClass::Slope_Progress() const (?)
double DriveLocomotionClass::Slope_Progress() const
{
	if (SlopeRate == 0) { // +0x30
		return 1.0; // 0x7E1718
	}
	// The frames left as CDTimerClass counts them (inlined).
	int left = SlopeTimer.TimeLeft; // +0x2C
	if (SlopeTimer.StartTime != -1) { // +0x24
		int const elapsed = Unsorted::CurrentFrame - SlopeTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	return FPU::Chop_Divide(static_cast<double>(SlopeRate - left), static_cast<double>(SlopeRate)); // fild / fidiv
}

// gamemd 0x4AFB00 DriveLocomotionClass::Start_Slope(int) (?)
void DriveLocomotionClass::Start_Slope(int ramp)
{
	if (ramp == CurrentRamp) { // +0x1C
		return;
	}
	PreviousRamp = CurrentRamp; // +0x20
	CurrentRamp = ramp;
	SlopeTimer.StartTime = Unsorted::CurrentFrame; // +0x24
	SlopeTimer.TimeLeft = 3;                       // +0x2C
	SlopeRate = 3;                                 // +0x30
}

// gamemd 0x4AFED0 DriveLocomotionClass::Is_Upright() const (?)
bool DriveLocomotionClass::Is_Upright() const
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo); // +0x0C
	// Each angle as a float against the double 0.005 (0x7E44E8): fcomp's
	// C0, set for below or unordered.
	return Slope_Progress() == 1.0
		&& !(std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005) // +0x328
		&& !(std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005); // +0x32C
}

// gamemd 0x4B0DA0 DriveLocomotionClass::Clear_Head_To() (?)
bool DriveLocomotionClass::Clear_Head_To()
{
	if (Same(HeadToCoord, ZeroCoord)) { // +0x40; 0x8A0790
		return false;
	}
	HeadToCoord = ZeroCoord;
	IsDriving = false; // +0x63
	return true;
}

// gamemd 0x4B0DF0 DriveLocomotionClass::Set_Head_To(CoordStruct const &) (?)
// gamemd 0x4B0E80 DriveLocomotionClass::Set_Head_To(CoordStruct const &) (?) (no function starts there: part of 0x4B0DF0)
bool DriveLocomotionClass::Set_Head_To(CoordStruct const & coord)
{
	if (!Same(HeadToCoord, ZeroCoord)) { // +0x40
		HeadToCoord = ZeroCoord;
		IsDriving = false; // +0x63
	}
	if (Same(coord, ZeroCoord)) {
		return false;
	}
	HeadToCoord = coord;
	IsDriving = true;
	ObjectClass * const object = LinkedTo; // +0x0C
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coord.X, coord.Y}); // 0x565730
	if (cell->CollectCrate(static_cast<FootClass *>(object)) && !object->InLimbo) { // 0x481A00; +0x81
		Mark_Track_Occupation(coord, MarkType::Down); // 0x4B0AD0
		return true;
	}
	if (object->IsAlive) { // +0x90
		HeadToCoord = ZeroCoord;
		IsDriving = false;
	}
	return false;
}
