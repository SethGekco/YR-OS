// The stream side of the locomotors and of TubeClass, the Jumpjet
// locomotor, and the Hover drawing matrix. Expected values are worked out
// by hand from the disassembly; the tilted matrices are built in the test
// from hand-computed lifts and shifts with the converted matrix primitives.
//
// VERIFIES 0x55AA60 (LocomotionClass::Save)
// VERIFIES 0x55AAC0 (LocomotionClass::Load, the worker Load_Image)
// VERIFIES 0x5B19A0 (MechLocomotionClass::Load)
// VERIFIES 0x5170B0 (HoverLocomotionClass::Load)
// VERIFIES 0x513F40 (HoverLocomotionClass::Draw_Matrix, slot 9)
// VERIFIES 0x5163B0 (HoverLocomotionClass::CutPathShort, named by behavior)
// VERIFIES 0x7281A0 (TubeClass::Load)
// VERIFIES 0x7281E0 (TubeClass::Save)
// VERIFIES 0x54AC40 (JumpjetLocomotionClass::JumpjetLocomotionClass)
// VERIFIES 0x54DFA0 (JumpjetLocomotionClass::~JumpjetLocomotionClass)
// VERIFIES 0x54DC60 (JumpjetLocomotionClass::QueryInterface)
// VERIFIES 0x54DFF0 (the same, entered on ILocomotion)
// VERIFIES 0x54E020 (the same, entered on IPiggyback)
// VERIFIES 0x54DF50 (JumpjetLocomotionClass::AddRef)
// VERIFIES 0x54E000 (the same, entered on ILocomotion)
// VERIFIES 0x54E030 (the same, entered on IPiggyback)
// VERIFIES 0x54DF60 (JumpjetLocomotionClass::Release)
// VERIFIES 0x54E010 (the same, entered on ILocomotion)
// VERIFIES 0x54E040 (the same, entered on IPiggyback)
// VERIFIES 0x54B710 (JumpjetLocomotionClass::GetClassID)
// VERIFIES 0x54DF90 (JumpjetLocomotionClass::Size)
// VERIFIES 0x54AD30 (JumpjetLocomotionClass::Link_To_Object, slot 3)
// VERIFIES 0x54AE50 (JumpjetLocomotionClass::Is_Moving, slot 4)
// VERIFIES 0x54AE60 (JumpjetLocomotionClass::Destination, slot 5)
// VERIFIES 0x54D9B0 (JumpjetLocomotionClass::Head_To_Coord, slot 6)
// VERIFIES 0x54DCC0 (JumpjetLocomotionClass::Draw_Matrix, slot 9)
// VERIFIES 0x54B6E0 (JumpjetLocomotionClass::Do_Turn, slot 19)
// VERIFIES 0x54B8D0 (JumpjetLocomotionClass::In_Which_Layer, slot 29)
// VERIFIES 0x54D0D0 (JumpjetLocomotionClass::Is_Moving_Now, slot 32)
// VERIFIES 0x54D930 (JumpjetLocomotionClass::Mark_All_Occupation_Bits, slot 39)
// VERIFIES 0x54DA00 (JumpjetLocomotionClass::Begin_Piggyback)
// VERIFIES 0x54DA50 (JumpjetLocomotionClass::End_Piggyback)
// VERIFIES 0x54DB00 (JumpjetLocomotionClass::Is_Ok_To_End)
// VERIFIES 0x54DF70 (JumpjetLocomotionClass::Is_Piggybacking)
// VERIFIES 0x54B750 (JumpjetLocomotionClass::Load)
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "tube/tubeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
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

World & TheWorld()
{
	static World world;
	return world;
}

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

// A stream over a byte vector. Call number FailAt (counting reads and
// writes from 1) fails with E_FAIL and moves nothing.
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
		if (++Calls == FailAt) {
			return static_cast<long>(0x80004005u);
		}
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

unsigned Id(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

// A base locomotor with a size, so it has an image.
struct SizedLoco : LocomotionClass
{
	int Size() const override { return 0x18; }
};

struct TestMech : MechLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
};

struct TestHover : HoverLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct) override {}
};

struct TestJump : JumpjetLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct) override {}
	void OPENYR_SYSTEM_CALL Stop_Moving() override {}
	long OPENYR_SYSTEM_CALL Save(IStream *, int) override { return 0; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
};

void TestBaseStream()
{
	ClearSwizzles();
	FakeObject owner;
	FakeObject linked;

	// Save: the id, then the image.
	SizedLoco loco;
	loco.Owner = &owner;
	loco.LinkedTo = &linked;
	loco.Powered = true;
	loco.Dirty = true;
	loco.RefCount = 3;
	MemStream out;
	Check("save: ok", Is(loco.Save(&out, 1), 0));
	CheckIs("save: four bytes and the image", static_cast<long long>(out.Bytes.size()), 4 + 0x18);
	Check("save: the id is the address", out.Word(0) == Id(&loco));
	Check("save: the vtables of the class", out.Word(4) == 0x7EAEC0u && out.Word(8) == 0x7EADF4u);
	Check("save: the two pointers as ids", out.Word(4 + 0x08) == Id(&owner) && out.Word(4 + 0x0C) == Id(&linked));
	Check("save: the flags as they were when written", out.Bytes[4 + 0x10] == 1 && out.Bytes[4 + 0x11] == 1
		&& out.Bytes[4 + 0x12] == 0 && out.Bytes[4 + 0x13] == 0);
	CheckIs("save: the reference count", out.Word(4 + 0x14), 3);
	Check("save: Dirty cleared afterwards", !loco.Dirty);

	loco.Dirty = true;
	MemStream keep;
	Check("save: without clearDirty", Is(loco.Save(&keep, 0), 0) && loco.Dirty && keep.Bytes.size() == 4 + 0x18);
	Check("save: no stream", Is(loco.Save(nullptr, 1), 0x80004003u) && loco.Dirty);
	MemStream failFirst;
	failFirst.FailAt = 1;
	Check("save: the id cannot be written", Is(loco.Save(&failFirst, 1), 0x80004005u) && loco.Dirty
		&& failFirst.Bytes.empty() && failFirst.Calls == 1);
	MemStream failSecond;
	failSecond.FailAt = 2;
	Check("save: the image cannot be written", Is(loco.Save(&failSecond, 1), 0x80004005u) && loco.Dirty
		&& failSecond.Bytes.size() == 4);
	// The base itself answers size 0: only the id.
	LocomotionClass bare;
	MemStream small;
	Check("save: a class of size 0 has no image", Is(bare.Save(&small, 1), 0) && small.Bytes.size() == 4 && !bare.Dirty);

	// Load_Image: announces itself under the saved id, takes the fields
	// but keeps its reference count, and hands both pointers to the
	// swizzle manager, LinkedTo first.
	SizedLoco in;
	in.RefCount = 9;
	in.Powered = false;
	in.Dirty = false;
	out.Position = 0;
	Check("load: ok", Is(in.Load_Image(&out), 0));
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance;
	Check("load: here I am", swizzle.Swizzles_New.Count == 1 && swizzle.Swizzles_New.Items[0].ID == Id(&loco)
		&& swizzle.Swizzles_New.Items[0].Pointer == &in);
	Check("load: the flags", in.Powered && in.Dirty);
	CheckIs("load: the reference count is kept", in.RefCount, 9);
	Check("load: LinkedTo then Owner are to be fixed up", swizzle.Swizzles_Old.Count == 2
		&& swizzle.Swizzles_Old.Items[0].ID == Id(&linked) && swizzle.Swizzles_Old.Items[0].Pointer == &in.LinkedTo
		&& swizzle.Swizzles_Old.Items[1].ID == Id(&owner) && swizzle.Swizzles_Old.Items[1].Pointer == &in.Owner);
	Check("load: both are cleared until then", in.Owner == nullptr && in.LinkedTo == nullptr);
	CheckIs("load: all bytes taken", static_cast<long long>(out.Position), 4 + 0x18);
	ClearSwizzles();

	Check("load: no stream", Is(in.Load_Image(nullptr), 0x80004003u) && swizzle.Swizzles_New.Count == 0);
	out.Position = 0;
	out.Calls = 0;
	out.FailAt = 1;
	in.Powered = false;
	Check("load: the id cannot be read", Is(in.Load_Image(&out), 0x80004005u) && swizzle.Swizzles_New.Count == 0
		&& swizzle.Swizzles_Old.Count == 0 && !in.Powered);
	out.Position = 0;
	out.Calls = 0;
	out.FailAt = 2;
	in.Owner = &owner;
	in.LinkedTo = nullptr;
	Check("load: the image cannot be read", Is(in.Load_Image(&out), 0x80004005u));
	Check("load: announced all the same, the fields kept", swizzle.Swizzles_New.Count == 1 && !in.Powered);
	// The pointers are still swizzled: the one that is set is recorded.
	Check("load: the pointers are handed over all the same", swizzle.Swizzles_Old.Count == 1
		&& swizzle.Swizzles_Old.Items[0].ID == reinterpret_cast<std::uintptr_t>(&owner) && in.Owner == nullptr);
	out.FailAt = 0;
	ClearSwizzles();
}

void TestMechHoverStream()
{
	ClearSwizzles();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 777;

	TestMech mech;
	mech.MovingDestination = CoordStruct{100, -200, 300};
	mech.HeadToCoord = CoordStruct{7, 8, 9};
	mech.IsMoving = true;
	mech.RefCount = 1;
	MemStream stream;
	Check("mech: save", Is(mech.Save(&stream, 0), 0));
	CheckIs("mech: 0x34 bytes of image", static_cast<long long>(stream.Bytes.size()), 4 + 0x34);
	Check("mech: its vtables", stream.Word(4) == 0x7EDC38u && stream.Word(8) == 0x7EDB6Cu);
	Check("mech: the destination at +0x18", stream.Word(4 + 0x18) == 100 && static_cast<int>(stream.Word(4 + 0x1C)) == -200
		&& stream.Word(4 + 0x20) == 300);
	Check("mech: the head coordinate at +0x24 and the flag at +0x30", stream.Word(4 + 0x24) == 7
		&& stream.Word(4 + 0x2C) == 9 && stream.Bytes[4 + 0x30] == 1);
	TestMech other;
	other.RefCount = 5;
	Check("mech: load", Is(other.Load(&stream), 0));
	Check("mech: the fields came across", other.MovingDestination.X == 100 && other.MovingDestination.Y == -200
		&& other.MovingDestination.Z == 300 && other.HeadToCoord.X == 7 && other.HeadToCoord.Z == 9 && other.IsMoving);
	CheckIs("mech: its own reference count", other.RefCount, 5);
	Check("mech: load without a stream", Is(other.Load(nullptr), 0x80004003u));
	ClearSwizzles();

	TestHover hover;
	hover.MovingDestination = CoordStruct{1, 2, 3};
	hover.HeadToCoord = CoordStruct{4, 5, 6};
	hover.LocomotionFacing = FacingClass(20);
	hover.LocomotionFacing.DesiredFacing.Raw = 0x1234;
	hover.MaxSpeed = 1.5;
	hover.CurrentSpeed = 0.25;
	hover.BoostSpeed = 2.0;
	hover.CurrentWobbles = -0.5;
	hover.unknown_bool_68 = true;
	hover.unknown_int_6C = -25;
	hover.unknown_bool_70 = true;
	MemStream hoverStream;
	Check("hover: save", Is(hover.Save(&hoverStream, 0), 0));
	CheckIs("hover: 0x78 bytes of image", static_cast<long long>(hoverStream.Bytes.size()), 4 + 0x78);
	Check("hover: its vtables", hoverStream.Word(4) == 0x7EADC8u && hoverStream.Word(8) == 0x7EACFCu);
	Check("hover: the facing is in the image", hoverStream.Word(4 + 0x30) == 0x1234 && hoverStream.Word(4 + 0x44) == 0x1400);
	// 1.5 as a double: 0x3FF8000000000000.
	Check("hover: MaxSpeed at +0x48", hoverStream.Word(4 + 0x48) == 0 && hoverStream.Word(4 + 0x4C) == 0x3FF80000u);
	CheckIs("hover: the kick at +0x6C", static_cast<int>(hoverStream.Word(4 + 0x6C)), -25);
	TestHover back;
	Check("hover: load", Is(back.Load(&hoverStream), 0));
	Check("hover: the fields came across", back.MovingDestination.Z == 3 && back.HeadToCoord.X == 4
		&& back.MaxSpeed == 1.5 && back.CurrentSpeed == 0.25 && back.BoostSpeed == 2.0 && back.CurrentWobbles == -0.5
		&& back.unknown_bool_68 && back.unknown_int_6C == -25 && back.unknown_bool_70);
	// Quirk: the facing is constructed afresh after the load.
	Check("hover: the saved facing is lost", back.LocomotionFacing.DesiredFacing.Raw == 0
		&& back.LocomotionFacing.StartFacing.Raw == 0 && back.LocomotionFacing.ROT.Raw == 0
		&& back.LocomotionFacing.RotationTimer.StartTime == 777 && back.LocomotionFacing.RotationTimer.TimeLeft == 0);
	// A failed load leaves the facing alone.
	TestHover untouched;
	untouched.LocomotionFacing.DesiredFacing.Raw = 0x4321;
	hoverStream.Position = 0;
	hoverStream.Calls = 0;
	hoverStream.FailAt = 1;
	Check("hover: a failed load", Is(untouched.Load(&hoverStream), 0x80004005u)
		&& untouched.LocomotionFacing.DesiredFacing.Raw == 0x4321);
	ClearSwizzles();
	Unsorted::CurrentFrame = savedFrame;
}

// A unit whose slot 21 is the test's.
class AirUnit : public FakeUnit
{
public:
	bool IsInAir() const override { return InAir; }
	bool InAir = false;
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

bool SameMatrix(Matrix3D const & left, Matrix3D const & right)
{
	return std::memcmp(&left, &right, sizeof(Matrix3D)) == 0;
}

// lift * base * tilt from the hand-computed numbers.
Matrix3D Tilted(Matrix3D const & base, int rise, int shiftX, int shiftY, float sideways, float forwards)
{
	Matrix3D lift;
	Matrix3D tilt;
	Matrix3D_MakeIdentity(&lift);
	Matrix3D_MakeIdentity(&tilt);
	Matrix3D_TranslateZ(&lift, static_cast<float>(rise));
	Matrix3D_TranslateX(&tilt, static_cast<float>(shiftX));
	Matrix3D_TranslateY(&tilt, static_cast<float>(shiftY));
	Matrix3D_RotateX(&tilt, sideways);
	Matrix3D_RotateY(&tilt, forwards);
	Matrix3D liftedBase;
	Matrix3D result;
	Matrix3D_MatrixMultiply(&liftedBase, &lift, &base);
	Matrix3D_MatrixMultiply(&result, &liftedBase, &tilt);
	return result;
}

void TestDrawMatrix()
{
	TechnoArrayGuard guard;
	Board board;
	CellClass & cell = board.Put(10, 10);
	cell.SlopeIndex = 3;
	static UnitTypeClass type;
	type.VoxelScaleX = 100.0;
	type.VoxelScaleY = 80.0;
	FakeUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	unit.PrimaryFacing = FacingClass(0);
	unit.PrimaryFacing.DesiredFacing.Raw = 0x2000; // north-east: direction 4 of 32
	unit.PrimaryFacing.StartFacing.Raw = 0x2000;

	TestHover hover;
	hover.Owner = &unit;
	hover.LinkedTo = &unit;
	LocomotionClass & base = hover;

	// Upright and powered: the base's matrix and key.
	hover.Powered = true;
	VoxelIndexKey key{1};
	VoxelIndexKey baseKey{1};
	Matrix3D const plain = base.LocomotionClass::Draw_Matrix(&baseKey);
	Check("hover matrix: powered and upright is the base's", SameMatrix(hover.Draw_Matrix(&key), plain));
	CheckIs("hover matrix: the key takes the direction", key.Value, (1 << 5) | 4);
	CheckIs("hover matrix: as the base's key", baseKey.Value, key.Value);

	// Upright without power, on the ground: the slope's matrix, and the
	// slope in the key.
	hover.Powered = false;
	unit.Height = 0;
	key.Value = 1;
	VoxelIndexKey shadowKey{1};
	Matrix3D const lying = base.LocomotionClass::Shadow_Matrix(&shadowKey);
	Check("hover matrix: without power it lies on the slope", SameMatrix(hover.Draw_Matrix(&key), lying));
	CheckIs("hover matrix: the key takes the slope and the direction", key.Value, ((((1 << 6) + 3) << 5) | 4));
	key.Value = -1;
	hover.Draw_Matrix(&key);
	CheckIs("hover matrix: a void key stays void", key.Value, -1);
	Check("hover matrix: no key", SameMatrix(hover.Draw_Matrix(nullptr), lying));
	// In the air it still counts as powered.
	unit.Height = 50;
	Check("hover matrix: in the air it is powered", SameMatrix(hover.Draw_Matrix(nullptr), plain));
	unit.Height = 0;

	// Tilted sideways by 0.5: sin 0.479.. * 100 = 47; cos 0.877.. * 100
	// = 87, 100 - 87 = 13, negated for a positive angle. No forward tilt:
	// cos 1 * 80 = 80, shift 0.
	unit.AngleRotatedSideways = 0.5f;
	unit.AngleRotatedForwards = 0.0f;
	key.Value = 7;
	Matrix3D const facing = base.LocomotionClass::Draw_Matrix(nullptr);
	Check("hover matrix: tilted sideways", SameMatrix(hover.Draw_Matrix(&key), Tilted(facing, 47, 0, -13, 0.5f, 0.0f)));
	CheckIs("hover matrix: a tilt voids the key", key.Value, -1);
	// Tilted forwards by -0.3: sin 0.295.. * 80 = 23; cos 0.955.. * 80 =
	// 76, 80 - 76 = 4, negated for a negative angle. No sideways tilt.
	unit.AngleRotatedSideways = 0.0f;
	unit.AngleRotatedForwards = -0.3f;
	Check("hover matrix: tilted forwards", SameMatrix(hover.Draw_Matrix(nullptr), Tilted(facing, 23, -4, 0, 0.0f, -0.3f)));
	// Both: 0.2 sideways (sin 0.198.. * 100 = 19.8; cos 0.980.. * 100 =
	// 98, shift 2, negated) and 0.4 forwards (sin 0.389.. * 80 = 31.1; cos
	// 0.921.. * 80 = 73, shift 7): rise 19.8 + 31.1 = 51 (50.9..: 50).
	unit.AngleRotatedSideways = 0.2f;
	unit.AngleRotatedForwards = 0.4f;
	Check("hover matrix: tilted both ways", SameMatrix(hover.Draw_Matrix(nullptr), Tilted(facing, 51, 7, -2, 0.2f, 0.4f)));
	// Just under the threshold either way: upright.
	unit.AngleRotatedSideways = 0.004f;
	unit.AngleRotatedForwards = -0.004f;
	hover.Powered = true;
	Check("hover matrix: under 0.005 is upright", SameMatrix(hover.Draw_Matrix(nullptr), plain));
	// The float nearest 0.005 is below the double 0.005 it is compared
	// with.
	unit.AngleRotatedForwards = -0.005f;
	Check("hover matrix: the float 0.005 is still upright", SameMatrix(hover.Draw_Matrix(nullptr), plain));
	unit.AngleRotatedForwards = -0.0051f;
	Check("hover matrix: just over 0.005 is tilted", !SameMatrix(hover.Draw_Matrix(nullptr), plain));

	// The jumpjet: only a TiltCrashJumpjet type tilts.
	TestJump jump;
	jump.Owner = &unit;
	jump.LinkedTo = &unit;
	unit.AngleRotatedSideways = 0.5f;
	unit.AngleRotatedForwards = 0.0f;
	type.TiltCrashJumpjet = false;
	key.Value = 1;
	Check("jumpjet matrix: a type that does not tilt", SameMatrix(jump.Draw_Matrix(&key), plain) && key.Value == ((1 << 5) | 4));
	// Library Delta 4 (Phobos 0.4): on the ground it tips all the same; in
	// the air not.
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	key.Value = 1;
	Check("delta4 jumpjet matrix: grounded, tilted", SameMatrix(jump.Draw_Matrix(&key), Tilted(facing, 47, 0, -13, 0.5f, 0.0f))
		&& key.Value == -1);
	jump.State = JumpjetLocomotionClass::Hovering;
	key.Value = 1;
	Check("delta4 jumpjet matrix: in the air, a type that does not tilt", SameMatrix(jump.Draw_Matrix(&key), plain)
		&& key.Value == ((1 << 5) | 4));
	jump.State = JumpjetLocomotionClass::Grounded;
	Library::Clear();
	type.TiltCrashJumpjet = true;
	key.Value = 1;
	Check("jumpjet matrix: tilted", SameMatrix(jump.Draw_Matrix(&key), Tilted(facing, 47, 0, -13, 0.5f, 0.0f))
		&& key.Value == -1);
	unit.AngleRotatedSideways = 0.001f;
	key.Value = 1;
	Check("jumpjet matrix: upright", SameMatrix(jump.Draw_Matrix(&key), plain) && key.Value == ((1 << 5) | 4));
	type.TiltCrashJumpjet = false;
	hover.LinkedTo = nullptr;
	jump.LinkedTo = nullptr;
}

void TestCutPathShort()
{
	TechnoArrayGuard guard;
	static UnitTypeClass type;
	FakeUnit unit;
	unit.Type = &type;
	unit.Location = CoordStruct{1000, 1000, 0};
	FakeUnit vehicle;
	vehicle.Type = &type;
	FakeInfantry soldier;
	FakeBuilding building;
	TestHover hover;
	hover.LinkedTo = &unit;
	auto Path = [&unit]() {
		for (int & step : unit.PathDirections) {
			step = 2;
		}
	};

	// Not moving, or no path: nothing.
	Path();
	unit.Destination = &vehicle;
	Check("cut: a craft at rest", !hover.CutPathShort() && unit.PathDirections[0] == 2);
	hover.MovingDestination = CoordStruct{1000 + 1408, 1000, 0}; // five and a half cells east
	unit.PathDirections[0] = -1;
	Check("cut: no path", !hover.CutPathShort());

	// Heading for a vehicle five and a half cells from the destination:
	// step 5 ends the path.
	Path();
	Check("cut: toward a vehicle", hover.CutPathShort() && unit.PathDirections[5] == -1 && unit.PathDirections[4] == 2
		&& unit.PathDirections[6] == 2 && unit.PathDirections[0] == 2);
	Path();
	unit.Destination = &soldier;
	hover.MovingDestination = CoordStruct{1000, 1000 - 3 * 256 - 100, 0};
	Check("cut: toward an infantry", hover.CutPathShort() && unit.PathDirections[3] == -1);
	// The height counts in the distance: 3-4-5 with 768 across, 1024 up.
	Path();
	hover.MovingDestination = CoordStruct{1000 + 768 + 60, 1000, 1024};
	Check("cut: the height counts", hover.CutPathShort() && unit.PathDirections[5] == -1 && unit.PathDirections[3] == 2);
	Path();
	hover.MovingDestination = CoordStruct{1000 + 100, 1000, 0};
	Check("cut: under a cell away ends the path at once", hover.CutPathShort() && unit.PathDirections[0] == -1);

	// 24 cells or more: only a target in range drops the path.
	Path();
	hover.MovingDestination = CoordStruct{1000 + 24 * 256 + 100, 1000, 0};
	Check("cut: 24 cells away, no target", !hover.CutPathShort() && unit.PathDirections[0] == 2);
	unit.Target = &vehicle;
	unit.CloseEnough = false;
	Check("cut: a target out of range", !hover.CutPathShort() && unit.PathDirections[0] == 2);
	unit.CloseEnough = true;
	Check("cut: a target in range drops the path", hover.CutPathShort() && unit.PathDirections[0] == -1
		&& unit.PathDirections[1] == 2);
	// Heading for anything else: only the target counts.
	Path();
	unit.Destination = &building;
	hover.MovingDestination = CoordStruct{1000 + 300, 1000, 0};
	unit.CloseEnough = false;
	Check("cut: toward a building, target out of range", !hover.CutPathShort() && unit.PathDirections[1] == 2);
	unit.Destination = nullptr;
	unit.CloseEnough = true;
	Check("cut: no destination, target in range", hover.CutPathShort() && unit.PathDirections[0] == -1);
	unit.Target = nullptr;
	unit.Destination = nullptr;
	hover.LinkedTo = nullptr;
}

void TestTubeStream()
{
	ClearSwizzles();
	CellStruct const nowhere{0, 0};
	TubeClass * const tube = new TubeClass(&nowhere, 5);
	tube->EnterCell = CellStruct{11, -12};
	tube->ExitCell = CellStruct{13, 14};
	tube->Faces[0] = 3;
	tube->Faces[1] = 4;
	tube->Faces[99] = 7;
	tube->FaceCount = 2;
	tube->Dirty = true;
	MemStream stream;
	Check("tube: save answers 0", Is(tube->Save(&stream, 1), 0));
	CheckIs("tube: the id and 0x1C4 bytes", static_cast<long long>(stream.Bytes.size()), 4 + 0x1C4);
	Check("tube: the id is the address", stream.Word(0) == Id(tube));
	// The cells are pairs of 16-bit words.
	Check("tube: the cells at +0x24 and +0x28", stream.Word(4 + 0x24) == (11u | 0xFFF4u << 16)
		&& stream.Word(4 + 0x28) == (13u | 14u << 16));
	Check("tube: the exit facing, the steps, the count", stream.Word(4 + 0x2C) == 5 && stream.Word(4 + 0x30) == 3
		&& stream.Word(4 + 0x34) == 4 && stream.Word(4 + 0x30 + 99 * 4) == 7 && stream.Word(4 + 0x1C0) == 2);
	Check("tube: Dirty cleared", !tube->Dirty);
	Check("tube: save without a stream", Is(tube->Save(nullptr, 1), 0x80004003u));
	MemStream failing;
	failing.FailAt = 1;
	Check("tube: a failed save answers the failure", Is(tube->Save(&failing, 1), 0x80004005u));

	TubeClass * const other = new TubeClass(&nowhere, 0);
	other->RefCount = 6;
	other->AbstractFlags = 0xFF;
	Check("tube: load answers 0", Is(other->Load(&stream), 0));
	Check("tube: the fields came across", other->EnterCell.X == 11 && other->EnterCell.Y == -12 && other->ExitCell.X == 13
		&& other->ExitCell.Y == 14 && other->ExitFace == 5 && other->Faces[0] == 3 && other->Faces[1] == 4
		&& other->Faces[2] == -1 && other->Faces[99] == 7 && other->FaceCount == 2);
	// Quirk: the AbstractClass constructor runs over the loaded object.
	Check("tube: the base part is as new after a load", other->UniqueID == -1 && other->RefCount == 0 && !other->Dirty
		&& other->Unknown18 == 0);
	Check("tube: here I am", SwizzleManagerClass::Instance.Swizzles_New.Count == 1
		&& SwizzleManagerClass::Instance.Swizzles_New.Items[0].ID == Id(tube)
		&& SwizzleManagerClass::Instance.Swizzles_New.Items[0].Pointer == other);
	other->RefCount = 6;
	other->UniqueID = 55;
	Check("tube: load without a stream", Is(other->Load(nullptr), 0x80004003u) && other->UniqueID == 55 && other->RefCount == 6);
	stream.Position = 0;
	stream.Calls = 0;
	stream.FailAt = 1;
	Check("tube: a failed load answers the failure and resets nothing", Is(other->Load(&stream), 0x80004005u)
		&& other->UniqueID == 55 && other->RefCount == 6);
	ClearSwizzles();
	delete other;
	delete tube;
}

int mechsMade = 0;

long MakeMech(ClassID const & interfaceId, void ** out)
{
	TestMech * const mech = new TestMech;
	++mechsMade;
	long const result = mech->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete mech;
	}
	return result;
}

void TestJumpjet()
{
	TechnoArrayGuard guard;
	World & world = TheWorld();
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 400;
	CheckIs("jumpjet: this file's level height", InitialValues::g_abc5e8, 104);
	CheckIs("jumpjet: this file's bridge height", InitialValues::g_abc5dc, 416);

	// The constructor, with the rules' [JumpjetControls] TurnRate 0 (the
	// constructor's is 3).
	world.Rules.TurnRate = 0;
	TestJump * const jump = new TestJump;
	Check("ctor: the base's part", jump->Owner == nullptr && jump->LinkedTo == nullptr && jump->Powered && jump->Dirty
		&& jump->RefCount == 0);
	Check("ctor: at rest on the ground", jump->DestinationCoords.X == 0 && jump->DestinationCoords.Y == 0
		&& jump->DestinationCoords.Z == 0 && !jump->IsMoving && jump->State == JumpjetLocomotionClass::Grounded
		&& jump->CurrentSpeed == 0.0 && jump->MaxSpeed == 0.0 && jump->CurrentHeight == 0 && jump->CurrentWobbles == 0.0
		&& !jump->DestinationReached && !jump->unknown_bool_91 && jump->Piggybackee == nullptr);
	// The rules' turn rate is 0 here: a facing that does not turn is at
	// its target at once, so SetCurrent finds it there already and leaves
	// the start (north, from SetDesired) alone; the timer is restarted.
	Check("ctor: the facing looks east", jump->LocomotionFacing.DesiredFacing.Raw == 0x4000
		&& jump->LocomotionFacing.StartFacing.Raw == 0 && jump->LocomotionFacing.ROT.Raw == 0
		&& jump->LocomotionFacing.Current().Raw == 0x4000 && jump->LocomotionFacing.RotationTimer.StartTime == 400
		&& jump->LocomotionFacing.RotationTimer.TimeLeft == 0);
	CheckIs("size: 0x98", jump->Size(), 0x98);

	// GetClassID.
	ClassID id{};
	Check("class id: ok", Is(jump->GetClassID(&id), 0) && id.Data1 == 0x92612C46u && id.Data2 == 0xF71F && id.Data3 == 0x11D1
		&& id.Data4[0] == 0xAC && id.Data4[1] == 0x9F && id.Data4[2] == 0x00 && id.Data4[3] == 0x60 && id.Data4[4] == 0x08
		&& id.Data4[5] == 0x05 && id.Data4[6] == 0x5B && id.Data4[7] == 0xB5);
	Check("class id: no pointer", Is(jump->GetClassID(nullptr), 0x80004003u));

	// QueryInterface, AddRef, Release: the base's count; IPiggyback is
	// this class's own answer.
	void * out = nullptr;
	Check("query: ILocomotion is the base's answer", Is(jump->QueryInterface(LocomotionClass::IID_ILocomotion, &out), 0)
		&& out == static_cast<ILocomotion *>(jump) && jump->RefCount == 1);
	out = nullptr;
	Check("query: IPiggyback", Is(jump->QueryInterface(LocomotionClass::IID_IPiggyback, &out), 0)
		&& out == static_cast<IPiggyback *>(jump) && jump->RefCount == 2);
	IPiggyback * const piggy = static_cast<IPiggyback *>(out);
	out = &id;
	ClassID const unknown{0x12345678u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};
	Check("query: an unknown id", Is(jump->QueryInterface(unknown, &out), 0x80004002u) && out == nullptr
		&& jump->RefCount == 2);
	Check("query: no out pointer", Is(jump->QueryInterface(LocomotionClass::IID_IPiggyback, nullptr), 0x80004003u));
	// The entries on the other interfaces are the same functions.
	out = nullptr;
	Check("query: through the piggyback interface", Is(piggy->QueryInterface(LocomotionClass::IID_IPersist, &out), 0)
		&& out == static_cast<COM::IPersist *>(jump) && jump->RefCount == 3);
	CheckIs("addref: counts", static_cast<long long>(jump->AddRef()), 4);
	CheckIs("addref: through the piggyback interface", static_cast<long long>(piggy->AddRef()), 5);
	CheckIs("release: counts down", static_cast<long long>(piggy->Release()), 4);
	CheckIs("release: again", static_cast<long long>(jump->Release()), 3);
	jump->Release();
	jump->Release();
	CheckIs("release: one left", jump->RefCount, 1);

	// Link_To_Object.
	static UnitTypeClass type;
	type.JumpjetTurnRate = 4;
	type.JumpjetSpeed = 14;
	type.JumpjetClimb = 5.0f;
	type.JumpjetCrash = 5.5f;
	type.JumpjetHeight = 500;
	type.JumpjetAccel = 2.0f;
	type.JumpjetWobbles = 0.15f;
	type.JumpjetNoWobbles = true;
	type.JumpjetDeviation = 40;
	AirUnit unit;
	unit.Type = &type;
	Unsorted::CurrentFrame = 450;
	jump->LocomotionFacing.DesiredFacing.Raw = 0;
	CheckIs("link: answers the base", jump->Link_To_Object(&unit), 0);
	Check("link: both pointers", jump->Owner == &unit && jump->LinkedTo == &unit);
	Check("link: the type's settings", jump->TurnRate == 4 && jump->Speed == 14 && jump->Climb == 5.0f && jump->Crash == 5.5f
		&& jump->Height == 500 && jump->Accel == 2.0f && jump->Wobbles == 0.15f && jump->NoWobbles && jump->Deviation == 40);
	Check("link: a fresh facing at the turn rate, looking east", jump->LocomotionFacing.ROT.Raw == 0x0400
		&& jump->LocomotionFacing.DesiredFacing.Raw == 0x4000 && jump->LocomotionFacing.StartFacing.Raw == 0x4000
		&& jump->LocomotionFacing.RotationTimer.StartTime == 450);
	type.JumpjetHeight = 150;
	jump->Link_To_Object(&unit);
	CheckIs("link: a height under two levels is two levels", jump->Height, 208);
	type.JumpjetHeight = 208;
	jump->Link_To_Object(&unit);
	CheckIs("link: exactly two levels", jump->Height, 208);
	type.JumpjetHeight = 209;
	jump->Link_To_Object(&unit);
	CheckIs("link: just above", jump->Height, 209);
	type.JumpjetHeight = 500;
	jump->Link_To_Object(&unit);

	// Is_Moving, Destination, Head_To_Coord, Is_Moving_Now.
	unit.Location = CoordStruct{3000, 4000, 50};
	jump->DestinationCoords = CoordStruct{70, 80, 90};
	Check("moving: the flag", !jump->Is_Moving());
	CoordStruct where = jump->Destination();
	Check("destination: none at rest", where.X == 0 && where.Y == 0 && where.Z == 0);
	where = jump->Head_To_Coord();
	Check("head: on the ground, where the object is", where.X == 3000 && where.Y == 4000 && where.Z == 50);
	jump->IsMoving = true;
	Check("moving: set", jump->Is_Moving());
	where = jump->Destination();
	Check("destination: while moving", where.X == 70 && where.Y == 80 && where.Z == 90);
	static int const states[] = {0, 1, 2, 3, 4, 5};
	static bool const movingNow[] = {false, true, false, true, true, true};
	for (int state : states) {
		jump->State = state;
		if (jump->Is_Moving_Now() != movingNow[state]) {
			std::printf("FAIL moving now: state %d\n", state);
			++failures;
		}
		where = jump->Head_To_Coord();
		bool const ok = state == 0 ? (where.X == 3000 && where.Z == 50) : (where.X == 70 && where.Z == 90);
		if (!ok) {
			std::printf("FAIL head: state %d\n", state);
			++failures;
		}
	}
	jump->State = JumpjetLocomotionClass::Grounded;
	jump->IsMoving = false;

	// Do_Turn: the body looks there at once.
	unit.PrimaryFacing = FacingClass(8);
	jump->Do_Turn(DirStruct{0x8000, 0});
	Check("turn: target and start", unit.PrimaryFacing.DesiredFacing.Raw == 0x8000
		&& unit.PrimaryFacing.StartFacing.Raw == 0x8000);

	// In_Which_Layer.
	{
		Board board;
		CellClass & cell = board.Put(11, 15);
		unit.Location = CoordStruct{11 * 256 + 128, 15 * 256 + 128, 0};
		jump->Height = 300;
		unit.InAir = false;
		unit.Height = 700;
		Check("layer: not in the air", jump->In_Which_Layer() == Layer::Ground);
		unit.InAir = true;
		unit.Height = 0;
		Check("layer: at height 0", jump->In_Which_Layer() == Layer::Ground);
		unit.Height = 299;
		Check("layer: below the cruise height", jump->In_Which_Layer() == Layer::Air);
		unit.Height = 300;
		Check("layer: at the cruise height", jump->In_Which_Layer() == Layer::Top);
		// Over a bridge head the bridge's four levels come off.
		cell.Flags = 0x100;
		unit.Height = 700;
		Check("layer: over a bridge head (700 - 416 = 284)", jump->In_Which_Layer() == Layer::Air);
		unit.Height = 716;
		Check("layer: over a bridge head (716 - 416 = 300)", jump->In_Which_Layer() == Layer::Top);
		unit.Height = 416;
		Check("layer: level with the bridge is the ground layer", jump->In_Which_Layer() == Layer::Ground);
		unit.Height = 415;
		Check("layer: lower than the bridge, nothing comes off", jump->In_Which_Layer() == Layer::Top);
		unit.Height = 700;
		unit.OnBridge = true;
		Check("layer: on the bridge itself", jump->In_Which_Layer() == Layer::Top);
		unit.OnBridge = false;
		unit.IsFallingDown = true;
		Check("layer: falling", jump->In_Which_Layer() == Layer::Top);
		unit.IsFallingDown = false;
		unit.Height = 0;
		unit.InAir = false;
	}

	// Mark_All_Occupation_Bits.
	unit.Location = CoordStruct{3000, 4000, 50};
	jump->State = JumpjetLocomotionClass::Grounded;
	jump->DestinationReached = true;
	jump->Mark_All_Occupation_Bits(MarkType::Down);
	Check("mark: only Up acts", unit.Unmarks == 0 && jump->DestinationReached);
	jump->Mark_All_Occupation_Bits(MarkType::Up);
	Check("mark: on the ground, the object's own place", unit.Unmarks == 1 && unit.LastUnmarked.X == 3000
		&& unit.LastUnmarked.Z == 50 && !jump->DestinationReached);
	jump->State = JumpjetLocomotionClass::Cruising;
	jump->Mark_All_Occupation_Bits(MarkType::Up);
	Check("mark: flying and not arrived", unit.Unmarks == 1);
	jump->DestinationReached = true;
	jump->Mark_All_Occupation_Bits(MarkType::Up);
	Check("mark: arrived, the destination", unit.Unmarks == 2 && unit.LastUnmarked.X == 70 && !jump->DestinationReached);
	jump->DestinationReached = true;
	jump->DestinationCoords = CoordStruct{0, 0, 0};
	jump->Mark_All_Occupation_Bits(MarkType::Up);
	Check("mark: an unset coordinate", unit.Unmarks == 2 && jump->DestinationReached);
	jump->DestinationReached = false;
	jump->State = JumpjetLocomotionClass::Grounded;

	// Piggybacking.
	SizedLoco * const under = new SizedLoco;
	under->AddRef();
	Check("piggy: not riding", !jump->Is_Piggybacking());
	Check("piggy: begin without a locomotor", Is(jump->Begin_Piggyback(nullptr), 0x80004003u));
	Check("piggy: begin", Is(jump->Begin_Piggyback(under), 0) && jump->Piggybackee == under && under->RefCount == 2
		&& jump->Is_Piggybacking());
	SizedLoco second;
	Check("piggy: a second one is refused", Is(jump->Begin_Piggyback(&second), 0x80004005u) && jump->Piggybackee == under
		&& second.RefCount == 0);

	// Is_Ok_To_End.
	unit.IsAttackedByLocomotor = true;
	unit.IsLetGoByLocomotor = false;
	Check("ok to end: still held", !jump->Is_Ok_To_End());
	unit.IsLetGoByLocomotor = true;
	Check("ok to end: let go", jump->Is_Ok_To_End());
	unit.IsAttackedByLocomotor = false;
	unit.IsLetGoByLocomotor = false;
	Check("ok to end: never held", jump->Is_Ok_To_End());
	jump->unknown_bool_91 = true;
	Check("ok to end: blocked by +0x91", !jump->Is_Ok_To_End());
	jump->unknown_bool_91 = false;
	jump->IsMoving = true;
	Check("ok to end: not while moving", !jump->Is_Ok_To_End());
	jump->IsMoving = false;

	// End_Piggyback.
	static HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	unit.Owner = house.get();
	ILocomotion * given = nullptr;
	Check("end: no pointer", Is(jump->End_Piggyback(nullptr), 0x80004003u) && jump->Piggybackee == under);
	unit.IsAttackedByLocomotor = true;
	unit.BeingManipulatedBy = &unit;
	unit.ChronoWarpedByHouse = house.get();
	type.ResourceGatherer = true;
	house->IsHumanPlayer = false;
	unit.CurrentMission = Mission::Guard;
	unit.QueuedMission = Mission::None;
	Check("end: hands the locomotor over", Is(jump->End_Piggyback(&given), 0) && given == under
		&& jump->Piggybackee == nullptr && under->RefCount == 2 && !jump->Is_Piggybacking());
	Check("end: the object is let go", !unit.IsAttackedByLocomotor && !unit.IsLetGoByLocomotor
		&& unit.BeingManipulatedBy == nullptr && unit.ChronoWarpedByHouse == nullptr);
	Check("end: a computer's gatherer goes back to harvesting", unit.QueuedMission == Mission::Harvest);
	given = &second;
	unit.QueuedMission = Mission::None;
	unit.BeingManipulatedBy = &unit;
	Check("end: nothing underneath answers 1", Is(jump->End_Piggyback(&given), 1) && given == &second
		&& unit.BeingManipulatedBy == nullptr && unit.QueuedMission == Mission::None);
	// A human's gatherer, and an object that was not held, get no order.
	unit.IsLetGoByLocomotor = true;
	house->IsHumanPlayer = true;
	jump->End_Piggyback(&given);
	Check("end: a human's gatherer gets no order", unit.QueuedMission == Mission::None && !unit.IsLetGoByLocomotor);
	house->IsHumanPlayer = false;
	type.ResourceGatherer = false;
	unit.IsAttackedByLocomotor = true;
	jump->End_Piggyback(&given);
	Check("end: not a gatherer", unit.QueuedMission == Mission::None && !unit.IsAttackedByLocomotor);
	type.ResourceGatherer = true;
	jump->End_Piggyback(&given);
	Check("end: not held, no order", unit.QueuedMission == Mission::None);
	type.ResourceGatherer = false;
	unit.Owner = nullptr;

	// The destructor releases what is underneath.
	jump->Begin_Piggyback(under);
	CheckIs("dtor: three references before", under->RefCount, 3);
	jump->LinkedTo = nullptr;
	delete jump;
	CheckIs("dtor: the locomotor underneath is released", under->RefCount, 2);
	under->Release();
	under->Release();

	// Load: the image, then one byte and, when it is set, the locomotor
	// underneath (its class id, then its own save).
	ClearSwizzles();
	TestJump saved;
	saved.TurnRate = 4;
	saved.Speed = 14;
	saved.Climb = 5.0f;
	saved.Crash = 6.0f;
	saved.Height = 500;
	saved.Accel = 2.0f;
	saved.Wobbles = 0.25f;
	saved.Deviation = 40;
	saved.NoWobbles = true;
	saved.DestinationCoords = CoordStruct{1, 2, 3};
	saved.IsMoving = true;
	saved.State = JumpjetLocomotionClass::Cruising;
	saved.LocomotionFacing.DesiredFacing.Raw = 0x6000;
	saved.CurrentSpeed = 3.5;
	saved.MaxSpeed = 7.0;
	saved.CurrentHeight = 222;
	saved.CurrentWobbles = 0.75;
	saved.DestinationReached = true;
	saved.unknown_bool_91 = true;
	SizedLoco pretend;
	saved.Piggybackee = &pretend;
	MemStream stream;
	Check("load: the base's save writes the jumpjet's image", Is(saved.LocomotionClass::Save(&stream, 0), 0)
		&& stream.Bytes.size() == 4 + 0x98);
	Check("load: the three vtables in the image", stream.Word(4) == 0x7ECE34u && stream.Word(8) == 0x7ECD68u
		&& stream.Word(4 + 0x18) == 0x7ECD44u);
	Check("load: the saved pointer in the image", stream.Word(4 + 0x94) == Id(static_cast<ILocomotion *>(&pretend)));
	saved.Piggybackee = nullptr;
	stream.Bytes.push_back(0); // nothing underneath
	TestJump loaded;
	loaded.RefCount = 2;
	Check("load: ok", Is(loaded.Load(&stream), 0));
	Check("load: the fields", loaded.TurnRate == 4 && loaded.Speed == 14 && loaded.Climb == 5.0f && loaded.Crash == 6.0f
		&& loaded.Height == 500 && loaded.Accel == 2.0f && loaded.Wobbles == 0.25f && loaded.Deviation == 40
		&& loaded.NoWobbles && loaded.DestinationCoords.X == 1 && loaded.DestinationCoords.Z == 3 && loaded.IsMoving
		&& loaded.State == JumpjetLocomotionClass::Cruising && loaded.LocomotionFacing.DesiredFacing.Raw == 0x6000
		&& loaded.CurrentSpeed == 3.5 && loaded.MaxSpeed == 7.0 && loaded.CurrentHeight == 222
		&& loaded.CurrentWobbles == 0.75 && loaded.DestinationReached && loaded.unknown_bool_91);
	Check("load: the saved pointer is dropped, the count kept", loaded.Piggybackee == nullptr && loaded.RefCount == 2);
	CheckIs("load: one byte after the image", static_cast<long long>(stream.Position), 4 + 0x98 + 1);
	ClearSwizzles();

	// With a locomotor underneath.
	TestMech mech;
	mech.MovingDestination = CoordStruct{9, 8, 7};
	mech.IsMoving = true;
	ClassID mechId{};
	mech.GetClassID(&mechId);
	Platform_RegisterComClass(mechId, MakeMech);
	MemStream riding;
	saved.LocomotionClass::Save(&riding, 0);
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
	TestJump rider;
	mechsMade = 0;
	Check("load: with a locomotor underneath", Is(rider.Load(&riding), 0) && mechsMade == 1 && rider.Piggybackee != nullptr);
	if (rider.Piggybackee != nullptr) {
		TestMech * const made = static_cast<TestMech *>(rider.Piggybackee);
		Check("load: that locomotor loaded itself", made->MovingDestination.X == 9 && made->MovingDestination.Z == 7
			&& made->IsMoving && made->RefCount == 1);
		CheckIs("load: the whole stream was read", static_cast<long long>(riding.Position), static_cast<long long>(riding.Bytes.size()));
	}
	// A class nobody registered: the failure is the answer.
	Platform_ClearComClasses();
	riding.Position = 0;
	TestJump lost;
	Check("load: an unknown class underneath", Is(lost.Load(&riding), 0x80040154u) && lost.Piggybackee == nullptr);
	// A failed image: nothing more is read.
	riding.Position = 0;
	riding.Calls = 0;
	riding.FailAt = 2;
	TestJump failed;
	SizedLoco * const stays = new SizedLoco;
	stays->AddRef();
	stays->AddRef();
	failed.Piggybackee = stays;
	Check("load: a failed image", Is(failed.Load(&riding), 0x80004005u) && failed.Piggybackee == stays && riding.Calls == 2);
	failed.Piggybackee = nullptr;
	stays->Release();
	stays->Release();
	Check("load: no stream", Is(failed.Load(nullptr), 0x80004003u));
	ClearSwizzles();
	Unsorted::CurrentFrame = savedFrame;
}

} // namespace

int main()
{
#ifdef _WIN32
	// The game has OLE running before any of this (WinMain's OleInitialize);
	// without it the system's CoCreateInstance answers CO_E_NOTINITIALIZED
	// for a class the game does not register.
	Platform_OleInitialize(nullptr);
#endif
	TheWorld();
	TestBaseStream();
	TestMechHoverStream();
	TestDrawMatrix();
	TestCutPathShort();
	TestTubeStream();
	TestJumpjet();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
