// VERIFIES 0x514C30 (HoverLocomotionClass::Is_Moving)
// VERIFIES 0x514CB0 (HoverLocomotionClass::Destination)
// VERIFIES 0x514D10 (HoverLocomotionClass::Head_To_Coord)
// VERIFIES 0x5142A0 (HoverLocomotionClass::Shadow_Matrix)
// VERIFIES 0x516320 (HoverLocomotionClass::Stop_Moving)
// VERIFIES 0x516370 (HoverLocomotionClass::Do_Turn)
// VERIFIES 0x516BF0 (HoverLocomotionClass::Power_Off)
// VERIFIES 0x516C70 (HoverLocomotionClass::Is_Powered)
// VERIFIES 0x516FC0 (HoverLocomotionClass::Shove)
// VERIFIES 0x517100 (HoverLocomotionClass::In_Which_Layer)
// VERIFIES 0x514C80 (HoverLocomotionClass::Is_Moving_Now)
// VERIFIES 0x5171C0 (HoverLocomotionClass::Mark_All_Occupation_Bits)
// VERIFIES 0x517210 (HoverLocomotionClass::Is_Moving_Here)
// VERIFIES 0x517070 (HoverLocomotionClass::GetClassID)
// VERIFIES 0x5172B0 (HoverLocomotionClass::Size)
// VERIFIES 0x5172C0 (HoverLocomotionClass::~HoverLocomotionClass, deleting)
// VERIFIES 0x5AFEF0 (MechLocomotionClass::MechLocomotionClass)
// VERIFIES 0x5AFF70 (MechLocomotionClass::Is_Moving)
// VERIFIES 0x5AFF80 (MechLocomotionClass::Destination)
// VERIFIES 0x5AFFE0 (MechLocomotionClass::Head_To_Coord)
// VERIFIES 0x5B0120 (MechLocomotionClass::Stop_Moving)
// VERIFIES 0x5B0170 (MechLocomotionClass::Do_Turn)
// VERIFIES 0x5B19D0 (MechLocomotionClass::In_Which_Layer)
// VERIFIES 0x5B01A0 (MechLocomotionClass::Force_Immediate_Destination)
// VERIFIES 0x5B19E0 (MechLocomotionClass::Is_Moving_Now)
// VERIFIES 0x5B1A50 (MechLocomotionClass::Mark_All_Occupation_Bits)
// VERIFIES 0x5B1AA0 (MechLocomotionClass::Is_Moving_Here)
// VERIFIES 0x5B1960 (MechLocomotionClass::GetClassID)
// VERIFIES 0x5B1B40 (MechLocomotionClass::Size)
// VERIFIES 0x5B1B50 (MechLocomotionClass::~MechLocomotionClass, deleting)
// Expected values worked out by hand from the pseudocode and the
// disassembly: cell numbers are leptons / 256 toward zero, a level is 104
// leptons (set here; the game computes its copies at startup), 0.005f is
// below the double 0.005 (0.004999999888...), and the shadow key of an
// untilted object on a flat cell facing 0 is key * 64 * 32. The size of a
// kick is not worked out: the two draws are repeated on a second generator
// with the same seed (Randomizer has its own test).
#include "locomotion/hoverlocomotionclass.h"
#include "locomotion/mechlocomotionclass.h"
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <limits>
#include <new>
#include <vector>
#include "w12a_typerules.h"

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// in the tree takes a techno out again: each test drops its own.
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

// A map of null cells; Put installs one.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(4)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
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

// (The hover locomotor's Link_To_Object reads the linked object's type
// for its rate of turn: the owner has one.)
class SpeedyFoot : public FakeFoot
{
public:
	SpeedyFoot()
	{
		static UnitTypeClass type;
		TypePtr = &type;
	}
	int GetCurrentSpeed() const override { return Speed; }
	int Speed = 0;
};

int destroyed = 0;

// A hover locomotor whose unconverted slots 18 and 26 count and answer
// what the test says.
class TestHover : public FakeHover
{
public:
	~TestHover() override { ++destroyed; }
	void OPENYR_SYSTEM_CALL Stop_Moving() override { ++Stops; }
	bool OPENYR_SYSTEM_CALL Push(DirStruct) override
	{
		++Pushes;
		return PushResult;
	}
	int Stops = 0;
	int Pushes = 0;
	bool PushResult = false;
};

class TestMech : public FakeMech
{
public:
	~TestMech() override { ++destroyed; }
};

// The kick of Power_Off and Shove for a generator seeded with `seed`.
int ExpectedKick(unsigned seed)
{
	Randomizer model(seed);
	int const size = model.RandomRanged(20, 30);
	return model.RandomRanged(0, 99) < 50 ? -size : size;
}

void TestHoverCoords()
{
	TechnoArrayGuard guard;
	SpeedyFoot owner;
	owner.Location = CoordStruct{1000, 2000, 30};
	TestHover hover;
	hover.Link_To_Object(&owner);

	Check("hover: a new one stands still", !hover.Is_Moving());
	Check("hover: no destination is the zero coordinate", Same(hover.Destination(), CoordStruct{0, 0, 0}));
	Check("hover: no head-to coordinate is where the object is", Same(hover.Head_To_Coord(), CoordStruct{1000, 2000, 30}));
	Check("hover: BoostSpeed starts at 1", hover.BoostSpeed == 1.0 && hover.MaxSpeed == 0.0 && hover.CurrentSpeed == 0.0);

	hover.MovingDestination = CoordStruct{0, 0, 7};
	Check("hover: a destination alone is moving", hover.Is_Moving());
	Check("hover: the destination", Same(hover.Destination(), CoordStruct{0, 0, 7}));
	Check("hover: not moving now without a MaxSpeed", !hover.Is_Moving_Now());
	hover.MaxSpeed = 1.5;
	Check("hover: moving now with one", hover.Is_Moving_Now());
	hover.MovingDestination = CoordStruct{0, 0, 0};
	Check("hover: a MaxSpeed alone is not moving now", !hover.Is_Moving_Now());
	hover.HeadToCoord = CoordStruct{-100, 300, 0};
	Check("hover: a head-to coordinate alone is moving", hover.Is_Moving() && hover.Is_Moving_Now());
	Check("hover: the head-to coordinate", Same(hover.Head_To_Coord(), CoordStruct{-100, 300, 0}));

	Check("hover: the ground layer", hover.In_Which_Layer() == Layer::Ground);
	Check("hover: 0x78 bytes", hover.Size() == 0x78);

	// Slot 39.
	hover.Mark_All_Occupation_Bits(MarkType::Down);
	Check("hover: putting down clears nothing", owner.Unmarks == 0);
	hover.Mark_All_Occupation_Bits(MarkType::Up);
	Check("hover: taking up clears the bit at the head-to coordinate",
		owner.Unmarks == 1 && Same(owner.LastUnmarked, CoordStruct{-100, 300, 0}));

	// Slot 40. -100 / 256 and 100 / 256 are both cell 0; 300 / 256 = 1.
	int const levelBefore = InitialValues::g_a8f1c0;
	InitialValues::g_a8f1c0 = 104;
	Check("hover: here, across the zero line", hover.Is_Moving_Here(CoordStruct{100, 511, 104}));
	Check("hover: here, a level below", hover.Is_Moving_Here(CoordStruct{0, 256, -104}));
	Check("hover: not here, more than a level up", !hover.Is_Moving_Here(CoordStruct{100, 511, 105}));
	Check("hover: not here, the next column", !hover.Is_Moving_Here(CoordStruct{256, 300, 0}));
	Check("hover: not here, the next row", !hover.Is_Moving_Here(CoordStruct{-100, 512, 0}));
	Check("hover: cell numbers are 16 bits", hover.Is_Moving_Here(CoordStruct{100 + 65536 * 256, 300, 0}));
	InitialValues::g_a8f1c0 = 0;
	Check("hover: the level height is the copy at 0xA8F1C0", !hover.Is_Moving_Here(CoordStruct{0, 256, 1})
		&& hover.Is_Moving_Here(CoordStruct{0, 256, 0}));
	InitialValues::g_a8f1c0 = levelBefore;

	// Slot 18 (TestHover counts the calls; the class's own is asked for
	// by name). Heading to the destination already: nothing changes.
	hover.MovingDestination = CoordStruct{-100, 300, 0};
	owner.PathDirections[0] = 5;
	owner.PathDirections[1] = 6;
	hover.HoverLocomotionClass::Stop_Moving();
	Check("hover: Stop_Moving keeps a destination it is heading to", Same(hover.MovingDestination, CoordStruct{-100, 300, 0})
		&& Same(hover.HeadToCoord, CoordStruct{-100, 300, 0}) && owner.PathDirections[0] == 5);
	// Any one coordinate apart: the destination and the path's first step go.
	for (CoordStruct const elsewhere : {CoordStruct{-99, 300, 0}, CoordStruct{-100, 301, 0}, CoordStruct{-100, 300, 1}}) {
		hover.MovingDestination = elsewhere;
		owner.PathDirections[0] = 5;
		hover.HoverLocomotionClass::Stop_Moving();
		Check("hover: Stop_Moving gives the destination up", Same(hover.MovingDestination, CoordStruct{0, 0, 0})
			&& Same(hover.HeadToCoord, CoordStruct{-100, 300, 0}) && owner.PathDirections[0] == -1
			&& owner.PathDirections[1] == 6);
	}
	// No destination but a head-to coordinate: the two differ, so the
	// path is forgotten again.
	owner.PathDirections[0] = 5;
	hover.HoverLocomotionClass::Stop_Moving();
	Check("hover: Stop_Moving without a destination forgets the path", owner.PathDirections[0] == -1
		&& Same(hover.MovingDestination, CoordStruct{0, 0, 0}) && hover.Stops == 0);
	// Nothing set at all: the two agree (both zero), nothing happens.
	hover.HeadToCoord = CoordStruct{0, 0, 0};
	owner.PathDirections[0] = 5;
	hover.HoverLocomotionClass::Stop_Moving();
	Check("hover: Stop_Moving standing still keeps the path", owner.PathDirections[0] == 5);
	owner.PathDirections[0] = -1;
	hover.HeadToCoord = CoordStruct{-100, 300, 0};

	// Slot 19.
	hover.Do_Turn(DirStruct{0x4000, 0});
	Check("hover: Do_Turn turns the body", owner.PrimaryFacing.DesiredFacing.Raw == 0x4000);

	// The class id.
	ClassID id{};
	Check("hover: GetClassID without a place", hover.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("hover: GetClassID", hover.GetClassID(&id) == 0 && id.Data1 == 0x4A582742u && id.Data2 == 0x9839
		&& id.Data3 == 0x11D1 && id.Data4[0] == 0xB7 && id.Data4[1] == 0x09 && id.Data4[2] == 0x00
		&& id.Data4[3] == 0xA0 && id.Data4[4] == 0x24 && id.Data4[5] == 0xDD && id.Data4[6] == 0xAF
		&& id.Data4[7] == 0xD1);
}

void TestHoverPower()
{
	TechnoArrayGuard guard;
	static ScenarioClass scenario;
	ScenarioClass * const scenarioBefore = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;

	SpeedyFoot owner;
	TestHover hover;
	hover.Link_To_Object(&owner);

	// Slot 24.
	Check("hover: powered", hover.Is_Powered());
	hover.Powered = false;
	Check("hover: unpowered on the ground", !hover.Is_Powered());
	owner.Height = 1;
	Check("hover: unpowered in the air still counts as powered", hover.Is_Powered());
	owner.Height = 0;

	// Slot 23: powered and busy: a kick; standing still, so no stop.
	hover.Powered = true;
	owner.CurrentMission = Mission::Guard;
	new (&scenario.Random) Randomizer(1234u);
	Check("hover: Power_Off on the ground answers unpowered", !hover.Power_Off());
	Check("hover: Power_Off kicks a busy craft", hover.unknown_bool_68 && hover.unknown_int_6C == ExpectedKick(1234u)
		&& hover.unknown_int_6C != 0 && hover.unknown_int_6C >= -30 && hover.unknown_int_6C <= 30);
	Check("hover: Power_Off does not stop a still craft", hover.Stops == 0 && !hover.Powered);

	// Sleeping and entering craft are not kicked; a moving one is stopped.
	for (Mission const quiet : {Mission::Sleep, Mission::Enter}) {
		hover.Powered = true;
		hover.unknown_bool_68 = false;
		hover.unknown_int_6C = 0;
		owner.CurrentMission = quiet;
		hover.Power_Off();
		Check("hover: Power_Off leaves a sleeping or entering craft alone", !hover.unknown_bool_68 && hover.unknown_int_6C == 0);
	}
	// Already unpowered on the ground: no kick either.
	owner.CurrentMission = Mission::Guard;
	hover.Power_Off();
	Check("hover: Power_Off twice kicks once", !hover.unknown_bool_68);
	// Unpowered but in the air: a kick, and the answer is still "powered".
	owner.Height = 50;
	hover.HeadToCoord = CoordStruct{1, 2, 3};
	new (&scenario.Random) Randomizer(77u);
	Check("hover: Power_Off in the air answers powered", hover.Power_Off());
	Check("hover: Power_Off in the air kicks", hover.unknown_bool_68 && hover.unknown_int_6C == ExpectedKick(77u));
	Check("hover: Power_Off stops a moving craft", hover.Stops == 1);

	// Slot 27.
	hover.unknown_bool_68 = false;
	hover.unknown_int_6C = 0;
	Check("hover: Shove without a push", !hover.Shove(DirStruct{0x2000, 0}) && hover.Pushes == 1
		&& !hover.unknown_bool_68 && hover.unknown_int_6C == 0);
	hover.PushResult = true;
	new (&scenario.Random) Randomizer(5u);
	Check("hover: Shove with a push kicks", hover.Shove(DirStruct{0x2000, 0}) && hover.Pushes == 2
		&& hover.unknown_bool_68 && hover.unknown_int_6C == ExpectedKick(5u));

	ScenarioClass::Instance = scenarioBefore;
}

void TestHoverShadow()
{
	TechnoArrayGuard guard;
	Board board;
	CellClass & flat = board.Put(11, 12);
	flat.SlopeIndex = 0;

	SpeedyFoot owner;
	owner.Location = CoordStruct{11 * 256 + 128, 12 * 256 + 128, 0};
	TestHover hover;
	hover.Link_To_Object(&owner);

	VoxelIndexKey key{5};
	hover.Shadow_Matrix(&key);
	Check("hover: an untilted shadow keeps its key (5 * 64 * 32)", key.Value == 10240);

	// 0.005f is below the double 0.005; the next float up is not.
	key.Value = 5;
	owner.AngleRotatedSideways = 0.005f;
	owner.AngleRotatedForwards = -0.005f;
	hover.Shadow_Matrix(&key);
	Check("hover: 0.005f either way is not a tilt", key.Value == 10240);

	key.Value = 5;
	owner.AngleRotatedSideways = -0.0051f;
	owner.AngleRotatedForwards = 0.0f;
	hover.Shadow_Matrix(&key);
	Check("hover: a sideways tilt voids the key", key.Value == -1);

	key.Value = 5;
	owner.AngleRotatedSideways = 0.0f;
	owner.AngleRotatedForwards = 0.25f;
	hover.Shadow_Matrix(&key);
	Check("hover: a forward tilt voids the key", key.Value == -1);

	key.Value = 5;
	owner.AngleRotatedSideways = std::numeric_limits<float>::quiet_NaN();
	owner.AngleRotatedForwards = 0.0f;
	hover.Shadow_Matrix(&key);
	Check("hover: a tilt that is not a number is no tilt", key.Value == 10240);

	owner.AngleRotatedSideways = 1.0f;
	hover.Shadow_Matrix(nullptr); // no key to void: must not crash
}

void TestHoverLifetime()
{
	destroyed = 0;
	TestHover * const hover = new TestHover;
	Check("hover: the first reference", hover->AddRef() == 1);
	Check("hover: the last reference deletes it", hover->Release() == 0 && destroyed == 1);
}

void TestMechAll()
{
	TechnoArrayGuard guard;
	SpeedyFoot owner;
	owner.Location = CoordStruct{1000, 2000, 30};
	TestMech mech;
	mech.Link_To_Object(&owner);

	Check("mech: a new one", !mech.IsMoving && Same(mech.MovingDestination, CoordStruct{0, 0, 0})
		&& Same(mech.HeadToCoord, CoordStruct{0, 0, 0}) && mech.Powered && mech.RefCount == 0);
	Check("mech: stands still", !mech.Is_Moving());
	Check("mech: 0x34 bytes", mech.Size() == 0x34);
	Check("mech: the ground layer", mech.In_Which_Layer() == Layer::Ground);

	// Slot 5 looks at the flag, not at the coordinate.
	mech.MovingDestination = CoordStruct{5, 6, 7};
	Check("mech: no destination while still", Same(mech.Destination(), CoordStruct{0, 0, 0}));
	mech.IsMoving = true;
	Check("mech: moving is the flag", mech.Is_Moving());
	Check("mech: the destination while moving", Same(mech.Destination(), CoordStruct{5, 6, 7}));

	// Slot 6 and slot 30.
	Check("mech: no head-to coordinate is where the object is", Same(mech.Head_To_Coord(), CoordStruct{1000, 2000, 30}));
	mech.Force_Immediate_Destination(CoordStruct{-100, 300, 0});
	Check("mech: Force_Immediate_Destination sets the head-to coordinate only",
		Same(mech.HeadToCoord, CoordStruct{-100, 300, 0}) && Same(mech.MovingDestination, CoordStruct{5, 6, 7}) && mech.IsMoving);
	Check("mech: the head-to coordinate", Same(mech.Head_To_Coord(), CoordStruct{-100, 300, 0}));

	// Slot 32.
	Check("mech: not moving now at speed 0", !mech.Is_Moving_Now());
	owner.Speed = 3;
	Check("mech: moving now at a speed", mech.Is_Moving_Now());
	mech.IsMoving = false;
	Check("mech: not moving now without the flag", !mech.Is_Moving_Now());
	owner.PrimaryFacing.ROT.Raw = 5;
	owner.PrimaryFacing.RotationTimer.TimeLeft = 3;
	Check("mech: a turning body is moving now", mech.Is_Moving_Now());
	owner.PrimaryFacing.RotationTimer.TimeLeft = 0;
	Check("mech: a body that finished turning is not", !mech.Is_Moving_Now());
	mech.IsMoving = true;

	// Slot 18: mid-step the flag stays.
	mech.Stop_Moving();
	Check("mech: Stop_Moving mid-step keeps the flag", Same(mech.MovingDestination, CoordStruct{0, 0, 0}) && mech.IsMoving
		&& Same(mech.HeadToCoord, CoordStruct{-100, 300, 0}));
	Check("mech: a walker in mid-step at a speed is moving now", mech.Is_Moving_Now());

	// Slot 39.
	mech.Mark_All_Occupation_Bits(MarkType::Change);
	Check("mech: a change clears nothing", owner.Unmarks == 0);
	mech.Mark_All_Occupation_Bits(MarkType::Up);
	Check("mech: taking up clears the bit at the head-to coordinate",
		owner.Unmarks == 1 && Same(owner.LastUnmarked, CoordStruct{-100, 300, 0}));

	// Slot 40, with this class's own copy of the level height.
	int const levelBefore = InitialValues::g_abee50;
	InitialValues::g_abee50 = 104;
	Check("mech: here, across the zero line", mech.Is_Moving_Here(CoordStruct{100, 511, 104}));
	Check("mech: not here, more than a level down", !mech.Is_Moving_Here(CoordStruct{100, 511, -105}));
	Check("mech: not here, the next column", !mech.Is_Moving_Here(CoordStruct{256, 300, 0}));
	Check("mech: not here, the next row", !mech.Is_Moving_Here(CoordStruct{-100, 255, 0}));
	InitialValues::g_abee50 = 10;
	Check("mech: the level height is the copy at 0xABEE50", !mech.Is_Moving_Here(CoordStruct{0, 256, 11})
		&& mech.Is_Moving_Here(CoordStruct{0, 256, 10}));
	InitialValues::g_abee50 = levelBefore;

	mech.HeadToCoord = CoordStruct{0, 0, 0};
	mech.Stop_Moving();
	Check("mech: Stop_Moving between steps clears the flag", !mech.IsMoving);

	// Slot 19.
	mech.Do_Turn(DirStruct{0xC000, 0});
	Check("mech: Do_Turn turns the body", owner.PrimaryFacing.DesiredFacing.Raw == 0xC000);

	ClassID id{};
	Check("mech: GetClassID without a place", mech.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("mech: GetClassID", mech.GetClassID(&id) == 0 && id.Data1 == 0x55D141B8u && id.Data2 == 0xDB94
		&& id.Data3 == 0x11D1 && id.Data4[0] == 0xAC && id.Data4[1] == 0x98 && id.Data4[2] == 0x00
		&& id.Data4[3] == 0x60 && id.Data4[4] == 0x08 && id.Data4[5] == 0x05 && id.Data4[6] == 0x5B
		&& id.Data4[7] == 0xB5);

	destroyed = 0;
	TestMech * const heap = new TestMech;
	Check("mech: the first reference", heap->AddRef() == 1);
	Check("mech: the last reference deletes it", heap->Release() == 0 && destroyed == 1);
}

} // namespace

int main()
{
	RulesToTheEnd(); // unit types die announcing themselves to the rules (0x748190)
	TestHoverCoords();
	TestHoverPower();
	TestHoverShadow();
	TestHoverLifetime();
	TestMechAll();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
