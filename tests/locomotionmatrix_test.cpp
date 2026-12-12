// VERIFIES 0x55A730 (LocomotionClass::Draw_Matrix) and VERIFIES 0x55A7D0
// (LocomotionClass::Shadow_Matrix). The facing rounding ((raw >> 10) + 1 >>
// 1 & 31) and the key arithmetic are worked out by hand from the
// disassembly. The 32 angles come from a small Python model (exact
// fractions): (direction - 8) times the double at 0x7E4408 (-pi/16),
// chopped to 53 bits and then to a float, as the x87 does under the game's
// control word; direction 8 is 0 times a negative number, a negative zero.
// The expected matrices are those angles through Matrix3D_RotateZ, which
// has its own test, compared bit for bit.
#include "fakes.h"

#include "cell/cellclass.h"
#include "graphics/matrix3dmath.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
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

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// takes a techno out again: the test drops its own.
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

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(8)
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

// From the Python model (see the top of the file).
unsigned const AngleBits[32] = {
	0x3FC90FDAu, 0x3FAFEDDFu, 0x3F96CBE3u, 0x3F7B53D1u, 0x3F490FDAu, 0x3F16CBE3u, 0x3EC90FDAu, 0x3E490FDAu,
	0x80000000u, 0xBE490FDAu, 0xBEC90FDAu, 0xBF16CBE3u, 0xBF490FDAu, 0xBF7B53D1u, 0xBF96CBE3u, 0xBFAFEDDFu,
	0xBFC90FDAu, 0xBFE231D5u, 0xBFFB53D1u, 0xC00A3AE6u, 0xC016CBE3u, 0xC0235CE1u, 0xC02FEDDFu, 0xC03C7EDCu,
	0xC0490FDAu, 0xC055A0D8u, 0xC06231D5u, 0xC06EC2D3u, 0xC07B53D1u, 0xC083F267u, 0xC08A3AE6u, 0xC0908365u,
};

float Angle(int direction)
{
	float angle;
	std::memcpy(&angle, &AngleBits[direction], sizeof(angle));
	return angle;
}

Matrix3D Turned(Matrix3D matrix, int direction)
{
	Matrix3D_RotateZ(&matrix, Angle(direction));
	return matrix;
}

Matrix3D Identity()
{
	Matrix3D matrix;
	Matrix3D_MakeIdentity(&matrix);
	return matrix;
}

bool Same(Matrix3D const & a, Matrix3D const & b)
{
	return std::memcmp(&a, &b, sizeof(Matrix3D)) == 0;
}

bool Near(float value, double wanted)
{
	return std::fabs(static_cast<double>(value) - wanted) < 5e-3;
}

} // namespace

int main()
{
	TechnoArrayGuard guard;
	Board board;
	CellClass & slope = board.Put(10, 12);
	slope.SlopeIndex = 7;
	CellClass & flat = board.Put(11, 12);
	flat.SlopeIndex = 0;

	// Two slope matrices no rotation would produce.
	Matrix3D const ramp0Before = VoxelRampMatrix[0];
	Matrix3D const ramp7Before = VoxelRampMatrix[7];
	for (int row = 0; row < 3; ++row) {
		for (int column = 0; column < 4; ++column) {
			VoxelRampMatrix[0].row[row][column] = static_cast<float>(1 + row * 4 + column);
			VoxelRampMatrix[7].row[row][column] = static_cast<float>(100 - row * 7 - column * 3);
		}
	}

	FakeFoot owner;
	owner.Location = CoordStruct{10 * 256 + 128, 12 * 256 + 128, 0};
	FakeLocomotion locomotor;
	locomotor.Link_To_Object(&owner);

	// Every direction: the matrix, and the direction in the low five bits of
	// a zero key.
	{
		bool draws = true;
		bool shadows = true;
		bool drawKeys = true;
		bool shadowKeys = true;
		for (int direction = 0; direction < 32; ++direction) {
			owner.PrimaryFacing.DesiredFacing.Raw = static_cast<unsigned short>(direction << 11);
			VoxelIndexKey key{0};
			draws = draws && Same(locomotor.Draw_Matrix(&key), Turned(Identity(), direction));
			drawKeys = drawKeys && key.Value == direction;
			// Slope 7 goes in above the direction: 7 * 32.
			key.Value = 0;
			shadows = shadows && Same(locomotor.Shadow_Matrix(&key), Turned(VoxelRampMatrix[7], direction));
			shadowKeys = shadowKeys && key.Value == 7 * 32 + direction;
		}
		Check("Draw_Matrix: the identity turned to each of the 32 directions", draws);
		Check("Draw_Matrix: a zero key becomes the direction", drawKeys);
		Check("Shadow_Matrix: the slope matrix turned to each direction", shadows);
		Check("Shadow_Matrix: a zero key becomes slope * 32 + direction", shadowKeys);
	}

	// The turn by hand. East (direction 8) is no turn; north (0) is a
	// quarter turn one way, south (16) the other. The trigonometry tables
	// step by about 0.0015 radians, hence the tolerance.
	{
		owner.PrimaryFacing.DesiredFacing.Raw = 0x4000;
		Matrix3D const east = locomotor.Draw_Matrix(nullptr);
		Check("east: the identity", east.row[0][0] == 1.0f && east.row[0][1] == 0.0f && east.row[1][0] == 0.0f
			&& east.row[1][1] == 1.0f && east.row[2][2] == 1.0f && east.row[0][2] == 0.0f && east.row[1][2] == 0.0f
			&& east.row[2][0] == 0.0f && east.row[2][1] == 0.0f && east.row[0][3] == 0.0f && east.row[1][3] == 0.0f
			&& east.row[2][3] == 0.0f);
		owner.PrimaryFacing.DesiredFacing.Raw = 0x0000;
		Matrix3D const north = locomotor.Draw_Matrix(nullptr);
		Check("north: a quarter turn", Near(north.row[0][0], 0.0) && Near(north.row[0][1], -1.0)
			&& Near(north.row[1][0], 1.0) && Near(north.row[1][1], 0.0) && north.row[2][2] == 1.0f);
		owner.PrimaryFacing.DesiredFacing.Raw = 0x8000;
		Matrix3D const south = locomotor.Draw_Matrix(nullptr);
		Check("south: a quarter turn the other way", Near(south.row[0][0], 0.0) && Near(south.row[0][1], 1.0)
			&& Near(south.row[1][0], -1.0) && Near(south.row[1][1], 0.0) && south.row[2][2] == 1.0f);
	}

	// The rounding to 32 directions: (raw >> 10) + 1 >> 1 & 31.
	{
		struct Case { unsigned short raw; int direction; };
		Case const cases[] = {
			{0x0000, 0}, {0x03FF, 0}, {0x0400, 1}, {0x0BFF, 1}, {0x0C00, 2}, {0x3C00, 8}, {0x43FF, 8},
			{0x4400, 9}, {0x8000, 16}, {0xFBFF, 31}, {0xFC00, 0}, {0xFFFF, 0},
		};
		bool rounds = true;
		for (Case const & c : cases) {
			owner.PrimaryFacing.DesiredFacing.Raw = c.raw;
			// The padding word of the facing does not reach the direction.
			owner.PrimaryFacing.DesiredFacing.Padding = 0xFFFF;
			VoxelIndexKey key{0};
			Matrix3D const drawn = locomotor.Draw_Matrix(&key);
			if (key.Value != c.direction || !Same(drawn, Turned(Identity(), c.direction))) {
				std::printf("  raw %04X: direction %d, wanted %d\n", c.raw, key.Value, c.direction);
				rounds = false;
			}
			owner.PrimaryFacing.DesiredFacing.Padding = 0;
		}
		Check("the facing rounds to the nearest of 32 directions", rounds);
	}

	// The keys. Draw: key * 32 | direction. Shadow: (key * 64 + slope) * 32
	// | direction. -1 and no key at all are left alone.
	{
		owner.PrimaryFacing.DesiredFacing.Raw = 0x4000; // direction 8
		VoxelIndexKey key{5};
		locomotor.Draw_Matrix(&key);
		Check("Draw_Matrix: key 5 becomes 5 * 32 + 8", key.Value == 168);
		key.Value = static_cast<int>(0x88000001u);
		locomotor.Draw_Matrix(&key);
		Check("Draw_Matrix: the top five bits fall off", key.Value == 0x00000028);
		key.Value = -1;
		Matrix3D const unkeyed = locomotor.Draw_Matrix(&key);
		Check("Draw_Matrix: a key of -1 stays", key.Value == -1 && Same(unkeyed, Turned(Identity(), 8)));
		Check("Draw_Matrix: no key", Same(locomotor.Draw_Matrix(nullptr), Turned(Identity(), 8)));

		key.Value = 3;
		locomotor.Shadow_Matrix(&key);
		Check("Shadow_Matrix: key 3 on slope 7 becomes (3 * 64 + 7) * 32 + 8", key.Value == 6376);
		key.Value = -1;
		Matrix3D const unkeyedShadow = locomotor.Shadow_Matrix(&key);
		Check("Shadow_Matrix: a key of -1 stays", key.Value == -1 && Same(unkeyedShadow, Turned(VoxelRampMatrix[7], 8)));
		Check("Shadow_Matrix: no key", Same(locomotor.Shadow_Matrix(nullptr), Turned(VoxelRampMatrix[7], 8)));

		// The cell is the one under the owner: next door the ground is flat.
		owner.Location = CoordStruct{11 * 256 + 5, 12 * 256 + 250, 300};
		key.Value = 3;
		Matrix3D const onFlat = locomotor.Shadow_Matrix(&key);
		Check("Shadow_Matrix: the flat cell's matrix", Same(onFlat, Turned(VoxelRampMatrix[0], 8)));
		Check("Shadow_Matrix: key 3 on flat ground becomes 3 * 64 * 32 + 8", key.Value == 6152);
		// Draw_Matrix does not look at the ground.
		Check("Draw_Matrix: the same on any ground", Same(locomotor.Draw_Matrix(nullptr), Turned(Identity(), 8)));
	}

	VoxelRampMatrix[0] = ramp0Before;
	VoxelRampMatrix[7] = ramp7Before;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
