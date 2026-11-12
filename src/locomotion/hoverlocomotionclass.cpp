#include "locomotion/hoverlocomotionclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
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
int HoverLocomotionClass::Link_To_Object(void * object)
{
	int const result = LocomotionClass::Link_To_Object(object); // 0x55A710
	// The linked object's type through its slot 33; no null test. The
	// whole facing (six dwords) is replaced.
	TechnoTypeClass const * const type = LinkedTo->GetTechnoType(); // +0x0C
	LocomotionFacing = FacingClass(type->ROT << 1); // +0x71C; +0x30
	return result;
}

// gamemd 0x5172C0 HoverLocomotionClass::~HoverLocomotionClass()
HoverLocomotionClass::~HoverLocomotionClass()
{
}

// gamemd 0x517070 HoverLocomotionClass::GetClassID(CLSID *)
long HoverLocomotionClass::GetClassID(ClassID * id)
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords: 4A582742, 11D19839, A00009B7, D1AFDD24.
	*id = ClassID{0x4A582742u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x514C30 HoverLocomotionClass::Is_Moving()
bool HoverLocomotionClass::Is_Moving()
{
	return !(Same(MovingDestination, ZeroCoord) && Same(HeadToCoord, ZeroCoord));
}

// gamemd 0x514CB0 HoverLocomotionClass::Destination()
CoordStruct HoverLocomotionClass::Destination()
{
	if (Same(MovingDestination, ZeroCoord)) {
		return ZeroCoord;
	}
	return MovingDestination;
}

// gamemd 0x514D10 HoverLocomotionClass::Head_To_Coord()
CoordStruct HoverLocomotionClass::Head_To_Coord()
{
	if (Same(HeadToCoord, ZeroCoord)) {
		return LinkedTo->Location;
	}
	return HeadToCoord;
}

// gamemd 0x5142A0 HoverLocomotionClass::Shadow_Matrix(VoxelIndexKey*)
Matrix3D HoverLocomotionClass::Shadow_Matrix(VoxelIndexKey * key)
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
void HoverLocomotionClass::Do_Turn(DirStruct facing)
{
	static_cast<TechnoClass *>(LinkedTo)->PrimaryFacing.SetDesired(facing);
}

// gamemd 0x516320 HoverLocomotionClass::Stop_Moving()
void HoverLocomotionClass::Stop_Moving()
{
	// HeadToCoord is left as it is either way.
	if (!Same(MovingDestination, HeadToCoord)) {
		MovingDestination = ZeroCoord; // 0xA8F180
		static_cast<FootClass *>(LinkedTo)->PathDirections[0] = -1; // +0x5E0
	}
}

// gamemd 0x516BF0 HoverLocomotionClass::Power_Off()
bool HoverLocomotionClass::Power_Off()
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
bool HoverLocomotionClass::Is_Powered()
{
	if (!LocomotionClass::Is_Powered()) { // 0x55A930, not through the vtable
		if (LinkedTo->GetHeight() <= 0) { // slot 114
			return false;
		}
	}
	return true;
}

// gamemd 0x516CA0 HoverLocomotionClass::Is_Ion_Sensitive()
bool HoverLocomotionClass::Is_Ion_Sensitive()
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
bool HoverLocomotionClass::Push(DirStruct direction)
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
bool HoverLocomotionClass::Shove(DirStruct direction)
{
	if (Push(direction)) { // slot 26
		Kick();
		return true;
	}
	return false;
}

// gamemd 0x514D90 HoverLocomotionClass::Move_To(CoordStruct)
void HoverLocomotionClass::Move_To(CoordStruct to)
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
		Path_Step(false);              // 0x5164D0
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
	Path_Step(false);              // 0x5164D0
	Head_To_Next_Cell(true);       // 0x514F70
}

// pending 0x5164D0 HoverLocomotionClass::Path_Step(bool) (?)
void HoverLocomotionClass::Path_Step(bool unknown)
{
	Pending::Call<void>(0x5164D0, this, unknown);
}

// pending 0x514F70 HoverLocomotionClass::Head_To_Next_Cell(bool) (?)
bool HoverLocomotionClass::Head_To_Next_Cell(bool unknown)
{
	return Pending::Call<bool>(0x514F70, this, unknown);
}

// gamemd 0x514C80 HoverLocomotionClass::Is_Moving_Now()
bool HoverLocomotionClass::Is_Moving_Now()
{
	return Is_Moving() && MaxSpeed != 0.0; // slot 4
}

// gamemd 0x5171C0 HoverLocomotionClass::Mark_All_Occupation_Bits(MarkType)
void HoverLocomotionClass::Mark_All_Occupation_Bits(MarkType mark)
{
	if (mark == MarkType::Up) {
		CoordStruct const head = Head_To_Coord(); // slot 6
		LinkedTo->UnmarkAllOccupationBits(head);  // slot 61
	}
}

// gamemd 0x517210 HoverLocomotionClass::Is_Moving_Here(CoordStruct)
bool HoverLocomotionClass::Is_Moving_Here(CoordStruct to)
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
Matrix3D HoverLocomotionClass::Draw_Matrix(VoxelIndexKey * key)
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
long HoverLocomotionClass::Load(IStream * stream)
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

#include "game/globals.h"
#include "rules/rulesclass.h"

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
	if (frames != 0) {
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
