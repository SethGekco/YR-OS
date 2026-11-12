#include "locomotion/teleportlocomotionclass.h"

#include "foot/footclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "pending/seams_flight.h"
#include "platform/com.h"
#include "runtime/pending.h"
#include "techno/technoclass.h"

#include <cstdint>

namespace {

// The zero coordinate at 0xB0EBF8 (three constant zeros; the generated
// header names the first word).
const CoordStruct ZeroCoord{InitialValues::g_b0ebf8, 0, 0};

} // namespace

// gamemd 0x718000 TeleportLocomotionClass::TeleportLocomotionClass()
TeleportLocomotionClass::TeleportLocomotionClass()
	: LocomotionClass() // 0x55A6C0
{
	MovingDestination = ZeroCoord; // +0x1C
	LastCoords = ZeroCoord;        // +0x28
	Moving = false;                // +0x34
	unknown_bool_35 = false;       // +0x35
	unknown_bool_36 = false;       // +0x36
	State = 0;                     // +0x38
	// The timer's constructor in line: stamped now, no time. (Its clock
	// word at +0x40 is not written.)
	Timer.StartTime = Unsorted::CurrentFrame; // +0x3C
	Timer.TimeLeft = 0;                       // +0x44
	Piggybackee = nullptr;         // +0x48
}

// gamemd 0x71A130 TeleportLocomotionClass::~TeleportLocomotionClass() (deleting)
TeleportLocomotionClass::~TeleportLocomotionClass()
{
	if (Piggybackee != nullptr) {
		Piggybackee->Release();
	}
}

// gamemd 0x719E30 TeleportLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x71A160 TeleportLocomotionClass::QueryInterface(REFIID, void **)
// gamemd 0x71A190 TeleportLocomotionClass::QueryInterface(REFIID, void **)
// The second and third addresses are the entries on the ILocomotion and
// IPiggyback interfaces (`this` moved back 4 or 0x18 bytes, then a jump to
// the first).
long TeleportLocomotionClass::QueryInterface(ClassID const & interfaceId, void ** out)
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

// gamemd 0x71A0E0 TeleportLocomotionClass::AddRef()
// gamemd 0x71A170 TeleportLocomotionClass::AddRef()
// gamemd 0x71A1A0 TeleportLocomotionClass::AddRef()
unsigned long TeleportLocomotionClass::AddRef()
{
	return LocomotionClass::AddRef(); // 0x55A950
}

// gamemd 0x71A0F0 TeleportLocomotionClass::Release()
// gamemd 0x71A180 TeleportLocomotionClass::Release()
// gamemd 0x71A1B0 TeleportLocomotionClass::Release()
unsigned long TeleportLocomotionClass::Release()
{
	return LocomotionClass::Release(); // 0x55A970
}

// gamemd 0x719C60 TeleportLocomotionClass::GetClassID(CLSID *)
long TeleportLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582747, 11D19839, A00009B7, D1AFDD24.
	*id = ClassID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x718090 TeleportLocomotionClass::IsStill()
bool TeleportLocomotionClass::IsStill()
{
	return !Is_Moving(); // ILocomotion slot 4
}

// gamemd 0x718080 TeleportLocomotionClass::Is_Moving()
bool TeleportLocomotionClass::Is_Moving()
{
	// The byte is compared with 1 (a flag that only ever holds 0 or 1).
	return Moving; // +0x34
}

// gamemd 0x7180A0 TeleportLocomotionClass::Destination()
CoordStruct TeleportLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination; // +0x1C
	}
	return LinkedTo->Location; // +0x9C
}

// gamemd 0x718230 TeleportLocomotionClass::Stop_Moving()
void TeleportLocomotionClass::Stop_Moving()
{
	MovingDestination = ZeroCoord; // +0x1C
	Moving = false;                // +0x34
	unknown_bool_36 = false;       // +0x36
}

// gamemd 0x718100 TeleportLocomotionClass::Move_To(CoordStruct)
void TeleportLocomotionClass::Move_To(CoordStruct to)
{
	FootClass * const foot = static_cast<FootClass *>(LinkedTo); // +0x0C
	// Slots 223, 224, 117 and 118.
	if (foot->IsUnderEMP() || foot->IsParalyzed() || foot->IsBeingWarpedOut() || foot->IsWarpingIn()) {
		foot->Destination = nullptr; // +0x5A4, written directly
		return;
	}
	CoordStruct const spot = to;
	if (foot->UnlimboingInfantry && foot->WhatAmI() == AbstractType::Infantry) { // +0x1F8; slot 11, 0xF
		CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{spot.X, spot.Y}); // 0x565730
		cell->ScatterContent(ZeroCoord, true, true, false); // 0x481670, toward 0xB0EBF8
	}
	Find_Destination(spot); // 0x718B70
	if (LastCoords.X == ZeroCoord.X && LastCoords.Y == ZeroCoord.Y && LastCoords.Z == ZeroCoord.Z) { // +0x28
		foot->SetDestination(nullptr, true); // slot 288
		return;
	}
	Moving = true;                  // +0x34
	MovingDestination = LastCoords; // +0x1C
}

// pending 0x718B70 TeleportLocomotionClass::Find_Destination(CoordStruct const &) (?)
bool TeleportLocomotionClass::Find_Destination(CoordStruct const & to)
{
	return Pending::Call<bool>(0x718B70, this, &to);
}

// gamemd 0x719BF0 TeleportLocomotionClass::Warp_Timer_AI() (?)
void TeleportLocomotionClass::Warp_Timer_AI()
{
	if (Timer.GetTimeLeft() != 0) { // +0x3C, inlined
		return;
	}
	TechnoClass * const techno = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	techno->WarpingOut = false; // +0x271
	if (techno->Target == nullptr) { // +0x2B4
		techno->HurryTargetingTimer(); // 0x70F770
		if (!Seam::TechnoClass_Look_For_Target(techno)) { // 0x709480
			techno->EnterIdleMode(false, true); // slot 289
		}
	}
	if (State > 0) { // +0x38
		++State;
	}
}

// gamemd 0x7192C0 TeleportLocomotionClass::Do_Turn(DirStruct)
void TeleportLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing); // +0x388; 0x4C9220
}

// gamemd 0x71A090 TeleportLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void TeleportLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x719E90 TeleportLocomotionClass::Begin_Piggyback(ILocomotion *)
long TeleportLocomotionClass::Begin_Piggyback(LocomotionClass * pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	if (Piggybackee != nullptr) { // +0x48
		return static_cast<long>(0x80004005u); // E_FAIL
	}
	Piggybackee = pointer;
	pointer->AddRef();
	return 0;
}

// gamemd 0x719EE0 TeleportLocomotionClass::End_Piggyback(ILocomotion **)
long TeleportLocomotionClass::End_Piggyback(LocomotionClass ** pointer)
{
	if (pointer == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The linked object is taken as a techno without a test of its kind.
	TechnoClass * const techno = static_cast<TechnoClass *>(LinkedTo); // +0x0C
	if (techno != nullptr) {
		techno->BeingManipulatedBy = nullptr;  // +0x428
		techno->ChronoWarpedByHouse = nullptr; // +0x42C
	}
	if (Piggybackee != nullptr) {
		*pointer = Piggybackee;
		Piggybackee = nullptr;
		return 0;
	}
	return 1; // S_FALSE
}

// gamemd 0x719F30 TeleportLocomotionClass::Is_Ok_To_End()
bool TeleportLocomotionClass::Is_Ok_To_End()
{
	if (Is_Moving() || Piggybackee == nullptr) { // slot 4
		return false;
	}
	if (unknown_bool_35) { // +0x35
		return false;
	}
	FootClass const * const foot = static_cast<FootClass const *>(LinkedTo);
	return !foot->IsImmobilized // +0x27C
		&& State == 0 // +0x38
		&& !foot->IsAttackedByLocomotor; // +0x6AD
}

// gamemd 0x71A100 TeleportLocomotionClass::Is_Piggybacking()
bool TeleportLocomotionClass::Is_Piggybacking()
{
	return Piggybackee != nullptr;
}

// gamemd 0x719CA0 TeleportLocomotionClass::Load(IStream *)
long TeleportLocomotionClass::Load(IStream * stream)
{
	long const result = Load_Image(stream); // 0x55AAC0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The object's loading constructor in line. Quirk kept: it builds the
	// timer afresh, so the saved countdown is lost; the saved pointer the
	// image brought along is dropped without a release.
	Timer.StartTime = Unsorted::CurrentFrame; // +0x3C
	Timer.TimeLeft = 0;                       // +0x44
	Piggybackee = nullptr;                    // +0x48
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

void TeleportLocomotionClass::Pack_Image(unsigned char * image) const
{
	Pack_Base(image, 0x7F50CCu, 0x7F5000u);
	Put32(image, 0x18, 0x7F4FDCu);
	PutCoord(image, 0x1C, MovingDestination);
	PutCoord(image, 0x28, LastCoords);
	image[0x34] = Moving ? 1 : 0;
	image[0x35] = unknown_bool_35 ? 1 : 0;
	image[0x36] = unknown_bool_36 ? 1 : 0;
	Put32(image, 0x38, static_cast<unsigned>(State));
	Put32(image, 0x3C, static_cast<unsigned>(Timer.StartTime));
	Put32(image, 0x40, static_cast<unsigned>(Timer.Clock));
	Put32(image, 0x44, static_cast<unsigned>(Timer.TimeLeft));
	Put32(image, 0x48, IdOf(Piggybackee));
}

void TeleportLocomotionClass::Unpack_Image(unsigned char const * image)
{
	LocomotionClass::Unpack_Image(image);
	MovingDestination = GetCoord(image, 0x1C);
	LastCoords = GetCoord(image, 0x28);
	Moving = image[0x34] != 0;
	unknown_bool_35 = image[0x35] != 0;
	unknown_bool_36 = image[0x36] != 0;
	State = static_cast<int>(Get32(image, 0x38));
	Timer.StartTime = static_cast<int>(Get32(image, 0x3C));
	Timer.Clock = static_cast<int>(Get32(image, 0x40));
	Timer.TimeLeft = static_cast<int>(Get32(image, 0x44));
	Piggybackee = reinterpret_cast<LocomotionClass *>(static_cast<std::uintptr_t>(Get32(image, 0x48)));
}

// gamemd 0x719D40 TeleportLocomotionClass::Save(IStream *, BOOL)
long TeleportLocomotionClass::Save(IStream * stream, int clearDirty)
{
	return Save_With_Piggybackee(stream, clearDirty, Piggybackee); // +0x48
}

// gamemd 0x719F80 TeleportLocomotionClass::Piggyback_CLSID(CLSID *)
long TeleportLocomotionClass::Piggyback_CLSID(ClassID * classId)
{
	return Piggyback_CLSID_Of(classId, &Piggybackee); // +0x48
}
