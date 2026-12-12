// The Drive and Ship locomotors: the two classes carry the same code at
// different addresses, so one set of checks runs over both. Expected
// values are worked out by hand from the disassembly.
//
// DriveLocomotionClass:
// VERIFIES 0x4AF540 (constructor)
// VERIFIES 0x4B4D00 (destructor)
// VERIFIES 0x4AF720 (QueryInterface)
// VERIFIES 0x4B4D90 (QueryInterface, entered on ILocomotion)
// VERIFIES 0x4B4DC0 (QueryInterface, entered on IPiggyback)
// VERIFIES 0x4B4CB0 (AddRef)
// VERIFIES 0x4B4DA0 (AddRef, entered on ILocomotion)
// VERIFIES 0x4B4DD0 (AddRef, entered on IPiggyback)
// VERIFIES 0x4B4CC0 (Release)
// VERIFIES 0x4B4DB0 (Release, entered on ILocomotion)
// VERIFIES 0x4B4DE0 (Release, entered on IPiggyback)
// VERIFIES 0x4B4830 (GetClassID)
// VERIFIES 0x4B4CF0 (Size)
// VERIFIES 0x4AF780 (Load)
// VERIFIES 0x4AFB80 (Is_Moving, slot 4)
// VERIFIES 0x4AFC90 (Destination, slot 5)
// VERIFIES 0x4AFCC0 (Head_To_Coord, slot 6)
// VERIFIES 0x4B0410 (Shadow_Matrix, slot 10)
// VERIFIES 0x4B4870 (Z_Adjust, slot 14)
// VERIFIES 0x4B4880 (Z_Gradient, slot 15)
// VERIFIES 0x4AFD40 (Move_To, slot 17)
// VERIFIES 0x4B0EF0 (Do_Turn, slot 19)
// VERIFIES 0x4B04D0 (Unlimbo, slot 20)
// VERIFIES 0x4B4820 (In_Which_Layer, slot 29)
// VERIFIES 0x4AFB40 (Force_New_Slope, slot 31)
// VERIFIES 0x4AFC20 (Is_Moving_Now, slot 32)
// VERIFIES 0x4B4BE0 (Lock, slot 45)
// VERIFIES 0x4B4BF0 (Unlock, slot 46)
// VERIFIES 0x4B4C00 (Get_Track_Number, slot 47)
// VERIFIES 0x4B4C10 (Get_Track_Index, slot 48)
// VERIFIES 0x4B4C20 (Get_Speed_Accum, slot 49)
// VERIFIES 0x4AF8E0 (Begin_Piggyback)
// VERIFIES 0x4AF930 (End_Piggyback)
// VERIFIES 0x4AF970 (Is_Ok_To_End)
// VERIFIES 0x4B4CD0 (Is_Piggybacking)
//
// ShipLocomotionClass:
// VERIFIES 0x69EC50 (constructor)
// VERIFIES 0x6A42B0 (destructor)
// VERIFIES 0x69EE30 (QueryInterface)
// VERIFIES 0x6A4300 (QueryInterface, entered on ILocomotion)
// VERIFIES 0x6A4330 (QueryInterface, entered on IPiggyback)
// VERIFIES 0x6A4260 (AddRef)
// VERIFIES 0x6A4310 (AddRef, entered on ILocomotion)
// VERIFIES 0x6A4340 (AddRef, entered on IPiggyback)
// VERIFIES 0x6A4270 (Release)
// VERIFIES 0x6A4320 (Release, entered on ILocomotion)
// VERIFIES 0x6A4350 (Release, entered on IPiggyback)
// VERIFIES 0x6A3E60 (GetClassID)
// VERIFIES 0x6A42A0 (Size)
// VERIFIES 0x69EE90 (Load)
// VERIFIES 0x69F290 (Is_Moving, slot 4)
// VERIFIES 0x69F3A0 (Destination, slot 5)
// VERIFIES 0x69F3D0 (Head_To_Coord, slot 6)
// VERIFIES 0x69FB20 (Shadow_Matrix, slot 10)
// VERIFIES 0x6A3EA0 (Z_Adjust, slot 14)
// VERIFIES 0x6A3EB0 (Z_Gradient, slot 15)
// VERIFIES 0x69F450 (Move_To, slot 17)
// VERIFIES 0x6A05C0 (Do_Turn, slot 19)
// VERIFIES 0x69FBE0 (Unlimbo, slot 20)
// VERIFIES 0x6A3E50 (In_Which_Layer, slot 29)
// VERIFIES 0x69F250 (Force_New_Slope, slot 31)
// VERIFIES 0x69F330 (Is_Moving_Now, slot 32)
// VERIFIES 0x6A4210 (Lock, slot 45)
// VERIFIES 0x6A4220 (Unlock, slot 46)
// VERIFIES 0x6A4230 (Get_Track_Number, slot 47)
// VERIFIES 0x6A4240 (Get_Track_Index, slot 48)
// VERIFIES 0x6A4250 (Get_Speed_Accum, slot 49)
// VERIFIES 0x69EFF0 (Begin_Piggyback)
// VERIFIES 0x69F040 (End_Piggyback)
// VERIFIES 0x69F080 (Is_Ok_To_End)
// VERIFIES 0x6A4280 (Is_Piggybacking)
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "locomotion/drivelocomotionclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;
std::string prefix;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s%s\n", prefix.c_str(), what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s%s: got %lld, expected %lld\n", prefix.c_str(), what, got, expected);
		++failures;
	}
}

bool Is(long result, unsigned expected)
{
	return static_cast<unsigned>(result) == expected;
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (++Calls == FailAt) {
			return static_cast<long>(0x80004005u);
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t offset) const
	{
		return static_cast<unsigned>(Bytes[offset]) | static_cast<unsigned>(Bytes[offset + 1]) << 8
			| static_cast<unsigned>(Bytes[offset + 2]) << 16 | static_cast<unsigned>(Bytes[offset + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Calls = 0;
	int FailAt = 0;
};

// The slots the two classes leave pure.
template <class Base>
struct Concrete : Base
{
	long OPENYR_SYSTEM_CALL Save(IStream *, int) override { return 0; }
	Matrix3D OPENYR_SYSTEM_CALL Draw_Matrix(VoxelIndexKey * key) override { return LocomotionClass::Draw_Matrix(key); }
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
	void OPENYR_SYSTEM_CALL Stop_Moving() override {}
	void OPENYR_SYSTEM_CALL Force_Track(int, CoordStruct) override {}
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType) override {}
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct) override { return false; }
	bool OPENYR_SYSTEM_CALL Will_Jump_Tracks() override { return false; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
};

struct SizedLoco : LocomotionClass
{
	int Size() const override { return 0x18; }
};

struct TestMech : MechLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
};

long MakeMech(ClassID const & interfaceId, void ** out)
{
	TestMech * const mech = new TestMech;
	long const result = mech->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete mech;
	}
	return result;
}

// A unit whose speed is the test's.
class SpeedUnit : public FakeUnit
{
public:
	int GetCurrentSpeed() const override { return Speed; }
	int Speed = 0;
};

struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		MapClass::InvalidCell = CellClass{};
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::InvalidCell = CellClass{};
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

struct Facts
{
	char const * Name;
	ClassID Id;
	unsigned Vtables[3];
	int BridgeHeight;
};

template <class Loco>
void TestClass(Facts const & facts)
{
	prefix = std::string(facts.Name) + ": ";
	TechnoArrayGuard guard;
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 900;
	CheckIs("this file's bridge height is four levels", facts.BridgeHeight, 416);

	// The constructor.
	Concrete<Loco> * const loco = new Concrete<Loco>;
	Check("ctor: the base's part", loco->Owner == nullptr && loco->LinkedTo == nullptr && loco->Powered && loco->Dirty
		&& loco->RefCount == 0);
	Check("ctor: flat, the slope timer stamped", loco->CurrentRamp == 0 && loco->PreviousRamp == 0
		&& loco->SlopeTimer.StartTime == 900 && loco->SlopeTimer.TimeLeft == 0 && loco->SlopeRate == 0);
	Check("ctor: nowhere to go", loco->MovingDestination.X == 0 && loco->MovingDestination.Y == 0
		&& loco->MovingDestination.Z == 0 && loco->HeadToCoord.X == 0 && loco->HeadToCoord.Y == 0 && loco->HeadToCoord.Z == 0);
	Check("ctor: no speed, no track", loco->SpeedAccum == 0 && loco->movementspeed_50 == 0.0 && loco->TrackNumber == -1
		&& loco->TrackIndex == -1);
	Check("ctor: the flags", !loco->IsOnShortTrack && !loco->IsTurretLockedDown && !loco->IsRotating && !loco->IsDriving
		&& !loco->IsRocking && loco->UnLocked && loco->Piggybackee == nullptr);
	CheckIs("size", loco->Size(), 0x70);

	// GetClassID.
	ClassID id{};
	Check("class id", Is(loco->GetClassID(&id), 0) && Platform_SameId(id, facts.Id));
	Check("class id: no pointer", Is(loco->GetClassID(nullptr), 0x80004003u));

	// QueryInterface, AddRef, Release.
	void * out = nullptr;
	Check("query: ILocomotion is the base's answer", Is(loco->QueryInterface(LocomotionClass::IID_ILocomotion, &out), 0)
		&& out == static_cast<ILocomotion *>(loco) && loco->RefCount == 1);
	out = nullptr;
	Check("query: IPiggyback", Is(loco->QueryInterface(LocomotionClass::IID_IPiggyback, &out), 0)
		&& out == static_cast<IPiggyback *>(loco) && loco->RefCount == 2);
	IPiggyback * const piggy = static_cast<IPiggyback *>(out);
	out = &id;
	ClassID const unknown{0x12345678u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
	Check("query: an unknown id", Is(loco->QueryInterface(unknown, &out), 0x80004002u) && out == nullptr && loco->RefCount == 2);
	Check("query: no out pointer", Is(loco->QueryInterface(LocomotionClass::IID_IPiggyback, nullptr), 0x80004003u));
	out = nullptr;
	Check("query: through the piggyback interface", Is(piggy->QueryInterface(LocomotionClass::IID_IUnknown, &out), 0)
		&& out == static_cast<ILocomotion *>(loco) && loco->RefCount == 3);
	CheckIs("addref", static_cast<long long>(loco->AddRef()), 4);
	CheckIs("addref: through the piggyback interface", static_cast<long long>(piggy->AddRef()), 5);
	CheckIs("release", static_cast<long long>(piggy->Release()), 4);
	CheckIs("release: again", static_cast<long long>(loco->Release()), 3);
	loco->Release();
	loco->Release();
	CheckIs("release: one left", loco->RefCount, 1);

	// The linked object.
	static UnitTypeClass type;
	SpeedUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{5000, 6000, 70};
	loco->Owner = &unit;
	loco->LinkedTo = &unit;

	// Is_Moving, Destination, Head_To_Coord.
	Check("moving: nothing set", !loco->Is_Moving());
	CoordStruct where = loco->Head_To_Coord();
	Check("head: unset, where the object is", where.X == 5000 && where.Y == 6000 && where.Z == 70);
	loco->HeadToCoord = CoordStruct{5000, 6000, 999};
	Check("moving: heading to where it stands (the height does not count)", !loco->Is_Moving());
	loco->HeadToCoord = CoordStruct{5000, 6001, 70};
	Check("moving: heading elsewhere", loco->Is_Moving());
	where = loco->Head_To_Coord();
	Check("head: the coordinate", where.X == 5000 && where.Y == 6001 && where.Z == 70);
	loco->HeadToCoord = CoordStruct{0, 0, 0};
	loco->MovingDestination = CoordStruct{0, 0, 5};
	Check("moving: any destination", loco->Is_Moving());
	where = loco->Destination();
	Check("destination", where.X == 0 && where.Y == 0 && where.Z == 5);
	loco->MovingDestination = CoordStruct{0, 0, 0};
	where = loco->Destination();
	Check("destination: unset", where.X == 0 && where.Y == 0 && where.Z == 0);

	// The small answers.
	CheckIs("z adjust", loco->Z_Adjust(), 0);
	CheckIs("z gradient", loco->Z_Gradient(), 2);
	Check("layer", loco->In_Which_Layer() == Layer::Ground);
	loco->Lock();
	Check("lock", !loco->UnLocked);
	loco->Unlock();
	Check("unlock", loco->UnLocked);
	loco->TrackNumber = 11;
	loco->TrackIndex = 22;
	loco->SpeedAccum = 33;
	Check("track number, track index, speed accum", loco->Get_Track_Number() == 11 && loco->Get_Track_Index() == 22
		&& loco->Get_Speed_Accum() == 33);

	// Force_New_Slope and Unlimbo.
	Unsorted::CurrentFrame = 950;
	loco->SlopeTimer.TimeLeft = 9;
	loco->SlopeRate = 12;
	loco->Force_New_Slope(6);
	Check("new slope: both ramps, the timer emptied", loco->CurrentRamp == 6 && loco->PreviousRamp == 6
		&& loco->SlopeTimer.StartTime == 950 && loco->SlopeTimer.TimeLeft == 0 && loco->SlopeRate == 0);
	{
		Board board;
		CellClass & cell = board.Put(19, 23);
		cell.SlopeIndex = 200; // a byte, widened without a sign
		unit.Location = CoordStruct{19 * 256 + 128, 23 * 256 + 128, 0};
		Unsorted::CurrentFrame = 960;
		loco->Unlimbo();
		Check("unlimbo: the slope of the cell under the object", loco->CurrentRamp == 200 && loco->PreviousRamp == 200
			&& loco->SlopeTimer.StartTime == 960);

		// Shadow_Matrix: the base's matrix; the key is voided while tipping
		// or tilted.
		cell.SlopeIndex = 2;
		unit.PrimaryFacing = FacingClass(0);
		LocomotionClass & base = *loco;
		Matrix3D const expected = base.LocomotionClass::Shadow_Matrix(nullptr);
		VoxelIndexKey key{1};
		Matrix3D got = loco->Shadow_Matrix(&key);
		Check("shadow: the base's matrix", std::memcmp(&got, &expected, sizeof got) == 0);
		CheckIs("shadow: at rest the key takes the slope and the direction", key.Value, ((1 << 6) + 2) << 5);
		loco->SlopeRate = 10;
		loco->SlopeTimer.StartTime = 955; // five frames ago
		loco->SlopeTimer.TimeLeft = 8;    // three left
		key.Value = 1;
		got = loco->Shadow_Matrix(&key);
		Check("shadow: tipping voids the key", key.Value == -1 && std::memcmp(&got, &expected, sizeof got) == 0);
		loco->SlopeTimer.TimeLeft = 5; // just run out
		key.Value = 1;
		loco->Shadow_Matrix(&key);
		CheckIs("shadow: tipped all the way", key.Value, ((1 << 6) + 2) << 5);
		loco->SlopeTimer.StartTime = -1; // a stopped timer counts as it is
		key.Value = 1;
		loco->Shadow_Matrix(&key);
		CheckIs("shadow: a stopped timer with frames on it", key.Value, -1);
		loco->SlopeRate = 0; // no rate: tipped, whatever the timer says
		key.Value = 1;
		loco->Shadow_Matrix(&key);
		CheckIs("shadow: no rate", key.Value, ((1 << 6) + 2) << 5);
		unit.AngleRotatedSideways = -0.01f;
		key.Value = 1;
		loco->Shadow_Matrix(&key);
		CheckIs("shadow: tilted sideways", key.Value, -1);
		unit.AngleRotatedSideways = 0.0f;
		unit.AngleRotatedForwards = 0.2f;
		key.Value = 1;
		loco->Shadow_Matrix(&key);
		CheckIs("shadow: tilted forwards", key.Value, -1);
		unit.AngleRotatedForwards = 0.004f;
		key.Value = 1;
		loco->Shadow_Matrix(&key);
		CheckIs("shadow: under the threshold", key.Value, ((1 << 6) + 2) << 5);
		unit.AngleRotatedForwards = 0.0f;
		loco->Shadow_Matrix(nullptr); // no key: nothing to void

		// Move_To.
		CellClass & bridge = board.Put(30, 31);
		bridge.Flags = 0x100;
		CoordStruct const plainSpot{19 * 256 + 5, 23 * 256 + 9, 40};
		CoordStruct const bridgeSpot{30 * 256 + 5, 31 * 256 + 9, 40};
		loco->Move_To(plainSpot);
		Check("move: the destination", loco->MovingDestination.X == plainSpot.X && loco->MovingDestination.Y == plainSpot.Y
			&& loco->MovingDestination.Z == 40);
		loco->Move_To(bridgeSpot);
		Check("move: onto a bridge head, four levels up", loco->MovingDestination.X == bridgeSpot.X
			&& loco->MovingDestination.Z == 40 + 416);
		// The zero coordinate is taken as it is; its cell is not looked at.
		board.Put(0, 0).Flags = 0x100;
		loco->Move_To(CoordStruct{0, 0, 0});
		Check("move: the zero coordinate is not raised", loco->MovingDestination.X == 0 && loco->MovingDestination.Z == 0);
		loco->Move_To(CoordStruct{0, 0, 1});
		Check("move: any other coordinate of that cell is", loco->MovingDestination.Z == 1 + 416);
		auto refused = [&](char const * what) {
			loco->MovingDestination = CoordStruct{1, 2, 3};
			loco->Move_To(plainSpot);
			Check(what, loco->MovingDestination.X == 1 && loco->MovingDestination.Y == 2 && loco->MovingDestination.Z == 3);
		};
		unit.EMPLockRemaining = 5;
		refused("move: under EMP");
		unit.EMPLockRemaining = 0;
		unit.ParalysisTimer.StartTime = 950;
		unit.ParalysisTimer.TimeLeft = 100;
		refused("move: paralyzed");
		unit.ParalysisTimer.TimeLeft = 0;
		unit.BeingWarpedOut = true;
		refused("move: being warped out");
		unit.BeingWarpedOut = false;
		unit.WarpingOut = true;
		refused("move: warping in");
		unit.WarpingOut = false;
		loco->MovingDestination = CoordStruct{0, 0, 0};
	}
	unit.Location = CoordStruct{5000, 6000, 70};

	// Do_Turn.
	unit.PrimaryFacing = FacingClass(0);
	loco->Do_Turn(DirStruct{0xC000, 0});
	CheckIs("turn: the body's target", unit.PrimaryFacing.DesiredFacing.Raw, 0xC000);

	// Is_Moving_Now.
	unit.Speed = 0;
	Check("moving now: at rest", !loco->Is_Moving_Now());
	unit.PrimaryFacing.ROT.Raw = 5;
	unit.PrimaryFacing.RotationTimer.StartTime = Unsorted::CurrentFrame;
	unit.PrimaryFacing.RotationTimer.TimeLeft = 3;
	Check("moving now: a turning body", loco->Is_Moving_Now());
	unit.PrimaryFacing.RotationTimer.TimeLeft = 0;
	Check("moving now: turned", !loco->Is_Moving_Now());
	loco->HeadToCoord = CoordStruct{5100, 6000, 70};
	Check("moving now: heading somewhere at speed 0", !loco->Is_Moving_Now());
	unit.Speed = 4;
	Check("moving now: at a speed", loco->Is_Moving_Now());
	loco->HeadToCoord = CoordStruct{0, 0, 0};
	loco->MovingDestination = CoordStruct{5100, 6000, 70};
	Check("moving now: a destination but no coordinate headed to", loco->Is_Moving() && !loco->Is_Moving_Now());
	loco->MovingDestination = CoordStruct{0, 0, 0};
	unit.Speed = 0;

	// Piggybacking.
	SizedLoco * const under = new SizedLoco;
	under->AddRef();
	ILocomotion * given = &*under;
	Check("piggy: not riding", !loco->Is_Piggybacking());
	Check("piggy: end with nothing underneath", Is(loco->End_Piggyback(&given), 1) && given == under);
	Check("piggy: begin without a locomotor", Is(loco->Begin_Piggyback(nullptr), 0x80004003u));
	Check("piggy: begin", Is(loco->Begin_Piggyback(under), 0) && loco->Piggybackee == under && under->RefCount == 2
		&& loco->Is_Piggybacking());
	SizedLoco second;
	Check("piggy: a second one is refused", Is(loco->Begin_Piggyback(&second), 0x80004005u) && loco->Piggybackee == under
		&& second.RefCount == 0);
	Check("ok to end: riding, at rest, unlocked, not held", loco->Is_Ok_To_End());
	unit.IsAttackedByLocomotor = true;
	Check("ok to end: held", !loco->Is_Ok_To_End());
	unit.IsLetGoByLocomotor = true;
	Check("ok to end: held, let go or not", !loco->Is_Ok_To_End());
	unit.IsAttackedByLocomotor = false;
	unit.IsLetGoByLocomotor = false;
	loco->UnLocked = false;
	Check("ok to end: locked", !loco->Is_Ok_To_End());
	loco->UnLocked = true;
	loco->MovingDestination = CoordStruct{1, 1, 1};
	Check("ok to end: moving", !loco->Is_Ok_To_End());
	loco->MovingDestination = CoordStruct{0, 0, 0};
	Check("piggy: end without a pointer", Is(loco->End_Piggyback(nullptr), 0x80004003u) && loco->Piggybackee == under);
	given = nullptr;
	Check("piggy: end hands the locomotor over", Is(loco->End_Piggyback(&given), 0) && given == under
		&& loco->Piggybackee == nullptr && under->RefCount == 2);
	Check("ok to end: nothing underneath", !loco->Is_Ok_To_End());

	// The destructor releases what is underneath.
	loco->Begin_Piggyback(under);
	CheckIs("dtor: three references before", under->RefCount, 3);

	// Load: the image (through the base's Save, which this class's own
	// Save starts with), one byte, and the locomotor underneath.
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	loco->CurrentRamp = 3;
	loco->PreviousRamp = 4;
	loco->SlopeTimer.StartTime = 77;
	loco->SlopeTimer.TimeLeft = 6;
	loco->SlopeRate = 9;
	loco->MovingDestination = CoordStruct{10, 20, 30};
	loco->HeadToCoord = CoordStruct{40, 50, 60};
	loco->movementspeed_50 = 0.25;
	loco->IsOnShortTrack = true;
	loco->IsTurretLockedDown = true;
	loco->IsRotating = true;
	loco->IsDriving = true;
	loco->IsRocking = true;
	loco->UnLocked = false;
	MemStream stream;
	Check("load: the base's save writes this class's image", Is(loco->LocomotionClass::Save(&stream, 0), 0)
		&& stream.Bytes.size() == 4 + 0x70);
	Check("load: the three vtables in the image", stream.Word(4) == facts.Vtables[0] && stream.Word(8) == facts.Vtables[1]
		&& stream.Word(4 + 0x18) == facts.Vtables[2]);
	Check("load: the fields in the image", stream.Word(4 + 0x1C) == 3 && stream.Word(4 + 0x20) == 4 && stream.Word(4 + 0x24) == 77
		&& stream.Word(4 + 0x2C) == 6 && stream.Word(4 + 0x30) == 9 && stream.Word(4 + 0x34) == 10 && stream.Word(4 + 0x48) == 60
		&& stream.Word(4 + 0x4C) == 33 && stream.Word(4 + 0x54) == 0x3FD00000u && stream.Word(4 + 0x58) == 11
		&& stream.Word(4 + 0x5C) == 22 && stream.Bytes[4 + 0x60] == 1 && stream.Bytes[4 + 0x64] == 1 && stream.Bytes[4 + 0x65] == 0
		&& stream.Word(4 + 0x68) == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(static_cast<ILocomotion *>(under))));
	stream.Bytes.push_back(0);
	Concrete<Loco> loaded;
	loaded.RefCount = 2;
	Check("load: ok", Is(loaded.Load(&stream), 0));
	Check("load: the fields", loaded.CurrentRamp == 3 && loaded.PreviousRamp == 4 && loaded.SlopeTimer.StartTime == 77
		&& loaded.SlopeTimer.TimeLeft == 6 && loaded.SlopeRate == 9 && loaded.MovingDestination.X == 10
		&& loaded.MovingDestination.Z == 30 && loaded.HeadToCoord.X == 40 && loaded.HeadToCoord.Z == 60
		&& loaded.SpeedAccum == 33 && loaded.movementspeed_50 == 0.25 && loaded.TrackNumber == 11 && loaded.TrackIndex == 22
		&& loaded.IsOnShortTrack && loaded.IsTurretLockedDown && loaded.IsRotating && loaded.IsDriving && loaded.IsRocking
		&& !loaded.UnLocked);
	Check("load: the saved pointer is dropped, the count kept", loaded.Piggybackee == nullptr && loaded.RefCount == 2);
	CheckIs("load: one byte after the image", static_cast<long long>(stream.Position), 4 + 0x70 + 1);
	loaded.LinkedTo = nullptr;

	TestMech mech;
	mech.HeadToCoord = CoordStruct{3, 2, 1};
	ClassID mechId{};
	mech.GetClassID(&mechId);
	Platform_RegisterComClass(mechId, MakeMech);
	MemStream riding;
	loco->LocomotionClass::Save(&riding, 0);
	riding.Bytes.push_back(1);
	unsigned char rawId[16];
	rawId[0] = static_cast<unsigned char>(mechId.Data1);
	rawId[1] = static_cast<unsigned char>(mechId.Data1 >> 8);
	rawId[2] = static_cast<unsigned char>(mechId.Data1 >> 16);
	rawId[3] = static_cast<unsigned char>(mechId.Data1 >> 24);
	rawId[4] = static_cast<unsigned char>(mechId.Data2);
	rawId[5] = static_cast<unsigned char>(mechId.Data2 >> 8);
	rawId[6] = static_cast<unsigned char>(mechId.Data3);
	rawId[7] = static_cast<unsigned char>(mechId.Data3 >> 8);
	std::memcpy(rawId + 8, mechId.Data4, 8);
	riding.Bytes.insert(riding.Bytes.end(), rawId, rawId + 16);
	mech.Save(&riding, 0);
	Concrete<Loco> rider;
	Check("load: with a locomotor underneath", Is(rider.Load(&riding), 0) && rider.Piggybackee != nullptr);
	if (rider.Piggybackee != nullptr) {
		TestMech * const made = static_cast<TestMech *>(rider.Piggybackee);
		Check("load: that locomotor loaded itself", made->HeadToCoord.X == 3 && made->HeadToCoord.Z == 1 && made->RefCount == 1);
	}
	rider.LinkedTo = nullptr;
	Platform_ClearComClasses();
	riding.Position = 0;
	riding.Calls = 0;
	riding.FailAt = 1;
	Concrete<Loco> failed;
	Check("load: a failed image", Is(failed.Load(&riding), 0x80004005u) && riding.Calls == 1);
	Check("load: no stream", Is(failed.Load(nullptr), 0x80004003u));
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();

	loco->LinkedTo = nullptr;
	delete loco;
	CheckIs("dtor: the locomotor underneath is released", under->RefCount, 2);
	under->Release();
	under->Release();
	Unsorted::CurrentFrame = savedFrame;
	prefix.clear();
}

} // namespace

int main()
{
	static World world;
	TestClass<DriveLocomotionClass>(Facts{"drive",
		ClassID{0x4A582741u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}},
		{0x7E7F7Cu, 0x7E7EB0u, 0x7E7E8Cu}, InitialValues::g_8a07c4});
	TestClass<ShipLocomotionClass>(Facts{"ship",
		ClassID{0x2BEA74E1u, 0x7CCA, 0x11D3, {0xBE, 0x14, 0x00, 0x10, 0x4B, 0x62, 0xA1, 0x6C}},
		{0x7F2E58u, 0x7F2D8Cu, 0x7F2D68u}, InitialValues::g_b0782c});
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
