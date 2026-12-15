#include "locomotion/shiplocomotionclass.h"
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

// The zero coordinate at 0xB077F8 (three constant zeros).
const CoordStruct ZeroCoord{InitialValues::g_b077f8, InitialValues::g_b077fc, InitialValues::g_b07800};

// This file's copy of the height of a bridge (0xB0782C, four levels once
// the startup code has run).
int & BridgeHeightCopy = InitialValues::g_b0782c;

// This file's copy of a level in leptons (0xB07838, set by the startup
// code).
int & LevelHeightCopy = InitialValues::g_b07838;

// 0.3 as a float, widened (0x7F1308).
double const SpeedLimit = 0.30000001192092896;

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// This file's copies, for the bodies DriveTrack shares with Drive.
DriveTrack::TrackGlobals const Globals{ZeroCoord, BridgeHeightCopy, LevelHeightCopy};

} // namespace

// gamemd 0x69EC50 ShipLocomotionClass::ShipLocomotionClass()
ShipLocomotionClass::ShipLocomotionClass()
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

// gamemd 0x69ECF0 ShipLocomotionClass::~ShipLocomotionClass()
// gamemd 0x6A42B0 ShipLocomotionClass::~ShipLocomotionClass() (deleting)
ShipLocomotionClass::~ShipLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x69EE30 ShipLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x6A4300 ShipLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x6A4330 ShipLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long OPENYR_SYSTEM_CALL ShipLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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

// gamemd 0x6A4260 ShipLocomotionClass::AddRef()
// gamemd 0x6A4310 ShipLocomotionClass::AddRef()
// gamemd 0x6A4340 ShipLocomotionClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL ShipLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x6A4270 ShipLocomotionClass::Release()
// gamemd 0x6A4320 ShipLocomotionClass::Release()
// gamemd 0x6A4350 ShipLocomotionClass::Release()
unsigned long OPENYR_SYSTEM_CALL ShipLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x6A3E60 ShipLocomotionClass::GetClassID(CLSID *)
long OPENYR_SYSTEM_CALL ShipLocomotionClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 2BEA74E1, 11D37CCA, 100014BE, 6CA1624B.
	*id = ClassIds::ShipLocomotion;
	return 0;
}

// gamemd 0x69EE90 ShipLocomotionClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ShipLocomotionClass::Load(IStream * stream)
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

// gamemd 0x69F290 ShipLocomotionClass::Is_Moving()
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Is_Moving()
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

// gamemd 0x69F3A0 ShipLocomotionClass::Destination()
CoordStruct OPENYR_SYSTEM_CALL ShipLocomotionClass::Destination()
{
	return MovingDestination;
}

// gamemd 0x69F3D0 ShipLocomotionClass::Head_To_Coord()
CoordStruct OPENYR_SYSTEM_CALL ShipLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x69FB20 ShipLocomotionClass::Shadow_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL ShipLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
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

// gamemd 0x6A3EB0 ShipLocomotionClass::Z_Gradient()
int OPENYR_SYSTEM_CALL ShipLocomotionClass::Z_Gradient()
{
	return LocomotionClass::Z_Gradient(); // 0x55ABB0
}

// gamemd 0x69F450 ShipLocomotionClass::Move_To(CoordStruct)
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Move_To(CoordStruct to)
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

// gamemd 0x6A05C0 ShipLocomotionClass::Do_Turn(DirStruct)
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing); // +0x388
}

// gamemd 0x69FBE0 ShipLocomotionClass::Unlimbo()
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Unlimbo()
{
	CellClass const * const cell = LinkedTo->GetCell(); // slot 111
	Force_New_Slope(cell->SlopeIndex);                  // slot 31; +0x11C, a byte widened
}

// gamemd 0x69F250 ShipLocomotionClass::Force_New_Slope(int)
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Force_New_Slope(int ramp)
{
	PreviousRamp = ramp; // +0x20
	CurrentRamp = ramp;  // +0x1C
	// The timer is replaced whole; its clock word (+0x28) gets an
	// uninitialized stack word in the original and is left alone here.
	SlopeTimer.StartTime = Unsorted::CurrentFrame; // +0x24
	SlopeTimer.TimeLeft = 0;                       // +0x2C
	SlopeRate = 0;                                 // +0x30
}

// gamemd 0x69F330 ShipLocomotionClass::Is_Moving_Now()
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Is_Moving_Now()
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

// gamemd 0x6A4210 ShipLocomotionClass::Lock()
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Lock()
{
	UnLocked = false; // +0x65
}

// gamemd 0x6A4220 ShipLocomotionClass::Unlock()
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Unlock()
{
	UnLocked = true; // +0x65
}

// gamemd 0x6A4230 ShipLocomotionClass::Get_Track_Number()
int OPENYR_SYSTEM_CALL ShipLocomotionClass::Get_Track_Number()
{
	return TrackNumber; // +0x58
}

// gamemd 0x6A4240 ShipLocomotionClass::Get_Track_Index()
int OPENYR_SYSTEM_CALL ShipLocomotionClass::Get_Track_Index()
{
	return TrackIndex; // +0x5C
}

// gamemd 0x6A4250 ShipLocomotionClass::Get_Speed_Accum()
int OPENYR_SYSTEM_CALL ShipLocomotionClass::Get_Speed_Accum()
{
	return SpeedAccum; // +0x4C
}

// gamemd 0x69EFF0 ShipLocomotionClass::Begin_Piggyback(ILocomotion *)
long OPENYR_SYSTEM_CALL ShipLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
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

// gamemd 0x69F040 ShipLocomotionClass::End_Piggyback(ILocomotion **)
long OPENYR_SYSTEM_CALL ShipLocomotionClass::End_Piggyback(ILocomotion ** pointer)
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

// gamemd 0x69F080 ShipLocomotionClass::Is_Ok_To_End()
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Is_Ok_To_End()
{
	if (Is_Moving() || Piggybackee == nullptr) { // slot 4
		return false;
	}
	if (!UnLocked) { // +0x65
		return false;
	}
	return !static_cast<FootClass const *>(LinkedTo)->IsAttackedByLocomotor; // +0x6AD
}

// gamemd 0x6A4280 ShipLocomotionClass::Is_Piggybacking()
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

void ShipLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7F2E58u, 0x7F2D8Cu);
	Put32(image, 0x18, 0x7F2D68u);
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

void ShipLocomotionClass::Unpack_Image(unsigned char const * image)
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

// gamemd 0x69EF10 ShipLocomotionClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL ShipLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x68
}

// gamemd 0x69ED20 ShipLocomotionClass::Piggyback_CLSID(CLSID *)
long OPENYR_SYSTEM_CALL ShipLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x68
}

// gamemd 0x69F510 ShipLocomotionClass::Stop_Moving()
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Stop_Moving()
{
	DriveTrack::Stop_Moving(*this, ZeroCoord, SpeedLimit);
}

// gamemd 0x6A0310 ShipLocomotionClass::Force_Track(int, CoordStruct)
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Force_Track(int track, CoordStruct coord)
{
	DriveTrack::Force_Track(*this, track, coord, ZeroCoord);
}

// gamemd 0x6A3F00 ShipLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void OPENYR_SYSTEM_CALL ShipLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	DriveTrack::Mark_All_Occupation_Bits(*this, mark, ZeroCoord);
}

// gamemd 0x6A3F50 ShipLocomotionClass::Is_Moving_Here(CoordStruct)
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Is_Moving_Here(CoordStruct to)
{
	return DriveTrack::Is_Moving_Here(*this, to, ZeroCoord, LevelHeightCopy);
}

// gamemd 0x6A4130 ShipLocomotionClass::Will_Jump_Tracks()
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Will_Jump_Tracks()
{
	return DriveTrack::Will_Jump_Tracks(*this);
}

// gamemd 0x6A3DB0 ShipLocomotionClass::Track_Point_Coord(Point2D const &, int &) (?)
Point2D ShipLocomotionClass::Track_Point_Coord(Point2D const & offset, int & face) const
{
	return DriveTrack::Track_Point_Coord(*this, offset, face);
}

// gamemd 0x6A01A0 ShipLocomotionClass::Mark_Track_Occupation(CoordStruct const &, MarkType) (?)
void ShipLocomotionClass::Mark_Track_Occupation(CoordStruct const & coord, MarkType mark)
{
	DriveTrack::Mark_Track_Occupation(*this, coord, mark, ZeroCoord);
}

// gamemd 0x69FC10 ShipLocomotionClass::Process()
bool OPENYR_SYSTEM_CALL ShipLocomotionClass::Process()
{
	return DriveTrack::Process<DriveTrack::Hull::Ship>(*this, Globals);
}

// gamemd 0x6A05F0 ShipLocomotionClass::Drive_Along_Track(bool) (?)
bool ShipLocomotionClass::Drive_Along_Track(bool again)
{
	return DriveTrack::Drive_Along_Track<DriveTrack::Hull::Ship>(*this, again, Globals);
}

// gamemd 0x6A1C80 ShipLocomotionClass::Start_Next_Track(bool &, bool, bool) (?)
bool ShipLocomotionClass::Start_Next_Track(bool & stop, bool retry, bool straight)
{
	return DriveTrack::Start_Next_Track<DriveTrack::Hull::Ship>(*this, stop, retry, straight, Globals);
}

// gamemd 0x6A3EC0 ShipLocomotionClass::Give_Up_Move() (?)
bool ShipLocomotionClass::Give_Up_Move()
{
	return DriveTrack::Give_Up_Move(*this);
}

// gamemd 0x69F670 ShipLocomotionClass::Draw_Matrix(VoxelIndexKey *)
Matrix3D OPENYR_SYSTEM_CALL ShipLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
{
	return Sloped_Draw_Matrix(key, CurrentRamp, PreviousRamp, SlopeTimer, SlopeRate); // +0x1C, +0x20, +0x24, +0x30
}

// gamemd 0x69F0C0 ShipLocomotionClass::Slope_Matrix() const (?)
Matrix3D ShipLocomotionClass::Slope_Matrix() const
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

// gamemd 0x69F1B0 ShipLocomotionClass::Slope_Progress() const (?)
double ShipLocomotionClass::Slope_Progress() const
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

// gamemd 0x69F210 ShipLocomotionClass::Start_Slope(int) (?)
void ShipLocomotionClass::Start_Slope(int ramp)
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

// gamemd 0x69F5E0 ShipLocomotionClass::Is_Upright() const (?)
bool ShipLocomotionClass::Is_Upright() const
{
	TechnoClass const * const techno = static_cast<TechnoClass const *>(LinkedTo); // +0x0C
	// Each angle as a float against the double 0.005 (0x7E44E8): fcomp's
	// C0, set for below or unordered.
	return Slope_Progress() == 1.0
		&& !(std::fabs(static_cast<double>(techno->AngleRotatedSideways)) >= 0.005) // +0x328
		&& !(std::fabs(static_cast<double>(techno->AngleRotatedForwards)) >= 0.005); // +0x32C
}

// gamemd 0x6A0470 ShipLocomotionClass::Clear_Head_To() (?)
bool ShipLocomotionClass::Clear_Head_To()
{
	if (Same(HeadToCoord, ZeroCoord)) { // +0x40; 0xB077F8
		return false;
	}
	HeadToCoord = ZeroCoord;
	IsDriving = false; // +0x63
	return true;
}

// gamemd 0x6A04C0 ShipLocomotionClass::Set_Head_To(CoordStruct const &) (?)
bool ShipLocomotionClass::Set_Head_To(CoordStruct const & coord)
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
		Mark_Track_Occupation(coord, MarkType::Down); // 0x6A01A0
		return true;
	}
	if (object->IsAlive) { // +0x90
		HeadToCoord = ZeroCoord;
		IsDriving = false;
	}
	return false;
}

// gamemd 0x6A3E30 ShipLocomotionClass::Make_Traversable(CellStruct) const (?)
bool ShipLocomotionClass::Make_Traversable(CellStruct cell) const
{
	return MapClass::Instance.MakeTraversable(LinkedTo, cell); // 0x87F7E8, 0x578AD0; +0x0C
}
