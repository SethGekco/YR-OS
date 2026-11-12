#include "locomotion/mechlocomotionclass.h"

#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "tactical/tacticalclass.h"
#include "object/objectclass.h"
#include "cell/cellclass.h"
#include "pending/seams_middle.h"
#include "runtime/pending.h"
#include "techno/technoclass.h"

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
MechLocomotionClass::~MechLocomotionClass()
{
}

// gamemd 0x5B1960 MechLocomotionClass::GetClassID(CLSID *)
long MechLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 55D141B8, 11D1DB94, 600098AC, B55B0508.
	*id = ClassID{0x55D141B8u, 0xDB94, 0x11D1, {0xAC, 0x98, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x5AFF80 MechLocomotionClass::Destination()
CoordStruct MechLocomotionClass::Destination()
{
	if (Is_Moving()) { // slot 4
		return MovingDestination;
	}
	return ZeroCoord;
}

// gamemd 0x5AFFE0 MechLocomotionClass::Head_To_Coord()
CoordStruct MechLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x5B0120 MechLocomotionClass::Stop_Moving()
void MechLocomotionClass::Stop_Moving()
{
	MovingDestination = ZeroCoord;
	if (Same(HeadToCoord, ZeroCoord)) {
		IsMoving = false;
	}
}

// gamemd 0x5B0170 MechLocomotionClass::Do_Turn(DirStruct)
void MechLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing);
}

// gamemd 0x5B01A0 MechLocomotionClass::Force_Immediate_Destination(CoordStruct)
void MechLocomotionClass::Force_Immediate_Destination(CoordStruct coord)
{
	HeadToCoord = coord;
}

// gamemd 0x5B19E0 MechLocomotionClass::Is_Moving_Now()
bool MechLocomotionClass::Is_Moving_Now()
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
void MechLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x5B1AA0 MechLocomotionClass::Is_Moving_Here(CoordStruct)
bool MechLocomotionClass::Is_Moving_Here(CoordStruct to)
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
void MechLocomotionClass::Move_To(CoordStruct to)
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
bool MechLocomotionClass::Process()
{
	Movement_AI(true); // 0x5B01C0, on the object (the interface pointer less 4)
	return Is_Moving(); // slot 4
}

// pending 0x5B01C0 MechLocomotionClass::Movement_AI(bool) (?)
void MechLocomotionClass::Movement_AI(bool unknown)
{
	Pending::Call<void>(0x5B01C0, this, unknown);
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
	if (Seam::CellClass_CollectCrate(cell, static_cast<FootClass *>(object)) && !LinkedTo->InLimbo) { // 0x481A00; +0x81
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
long MechLocomotionClass::Load(IStream * stream)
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
