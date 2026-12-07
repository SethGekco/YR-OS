// The voxel renderer (wave 14b, upper range): the buffers and their
// surfaces, Begin, queueing sections and shadows, the lighting set-ups and
// shade tables, Draw / DrawInto, the section and shadow drawers and the
// twelve span drawers.
// VERIFIES 0x7539D0
// VERIFIES 0x753A50
// VERIFIES 0x753B10
// VERIFIES 0x753B40
// VERIFIES 0x753BF0
// VERIFIES 0x753C70
// VERIFIES 0x753C80
// VERIFIES 0x753D00
// VERIFIES 0x753E00
// VERIFIES 0x753F90
// VERIFIES 0x7540F0
// VERIFIES 0x7542F0
// VERIFIES 0x754510
// VERIFIES 0x756590
// VERIFIES 0x756860
// VERIFIES 0x757120
// VERIFIES 0x757360
// VERIFIES 0x757980
// VERIFIES 0x757BF0
// VERIFIES 0x7581F0
// VERIFIES 0x758430
// VERIFIES 0x758670
// VERIFIES 0x7586F0
// VERIFIES 0x7DF7C0
// VERIFIES 0x7DF8C0
// VERIFIES 0x7DF9C0
// VERIFIES 0x7DFAE0
// VERIFIES 0x7DFC00
// VERIFIES 0x7DFD00
//
// Expected values: the shade levels by a small Python model of the chopped
// x87 arithmetic over the executable's normal tables (exact rationals,
// every double operation cut to 53 bits, float stores to 24, _ftol
// truncating); everything else by hand from the disassembly, worked in the
// comments. Buffer positions are 8.8 fixed point, pixel = row * 256 +
// column from their high bytes.
#include "graphics/voxeldraw.h"

#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "graphics/voxeltables.h"
#include "graphics/voxlib.h"
#include "runtime/fixes.h"
#include "runtime/math.h"

#include <cstdio>
#include <cstring>

using namespace VoxelDraw;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(Vector3D<float> const & a, float x, float y, float z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

void PutInt(unsigned char * at, int value)
{
	std::memcpy(at, &value, sizeof value);
}

// One header, three 2 x 1 x 3 sections over one body:
//   tailer 0 (normals mode 1): column 0 = skip 1, two voxels (color 5,
//     normal 0) (color 6, normal 1); column 1 = skip 0, one voxel (9, 2),
//     then skip 2.
//   tailer 1 (mode 1): column 0 = skip 1, (7, 0) (8, 1); column 1 empty.
//   tailer 2 (mode 0, one-byte voxels): column 0 = skip 1, 31, 32;
//     column 1 empty.
// Bounds: x -1..1, y -0.5..0.5, z -1.5..1.5, corner 0 at (x1, y1, z0),
// 1 (x1, y0, z0), 2 (x0, y0, z0), 3 (x0, y1, z0), 4 to 7 the same at z1.
struct TestVoxel
{
	TestVoxel()
	{
		header.limb_number = 0;
		for (int i = 0; i < 3; ++i) {
			VoxelSectionTailer & t = tailers[i];
			t.size_X = 2;
			t.size_Y = 1;
			t.size_Z = 3;
			t.NormalsMode = i == 2 ? 0 : 1;
			float const x[2] = {-1.0f, 1.0f};
			float const y[2] = {-0.5f, 0.5f};
			float const z[2] = {-1.5f, 1.5f};
			int const xs[4] = {1, 1, 0, 0};
			int const ys[4] = {1, 0, 0, 1};
			for (int c = 0; c < 8; ++c) {
				t.Bounds[c] = Vector3D<float>{x[xs[c % 4]], y[ys[c % 4]], z[c / 4]};
			}
		}
		tailers[0].span_start_off = 0;
		tailers[0].span_end_off = 8;
		tailers[0].span_data_off = 16;
		PutInt(body + 0, 0);
		PutInt(body + 4, 7);
		PutInt(body + 8, 6);
		PutInt(body + 12, 14);
		unsigned char const data0[15] = {1, 2, 5, 0, 6, 1, 2, 0, 1, 9, 2, 1, 2, 0, 0};
		std::memcpy(body + 16, data0, sizeof data0);
		tailers[1].span_start_off = 32;
		tailers[1].span_end_off = 40;
		tailers[1].span_data_off = 48;
		PutInt(body + 32, 0);
		PutInt(body + 36, -1);
		PutInt(body + 40, 6);
		PutInt(body + 44, -1);
		unsigned char const data1[7] = {1, 2, 7, 0, 8, 1, 2};
		std::memcpy(body + 48, data1, sizeof data1);
		tailers[2].span_start_off = 64;
		tailers[2].span_end_off = 72;
		tailers[2].span_data_off = 80;
		PutInt(body + 64, 0);
		PutInt(body + 68, -1);
		PutInt(body + 72, 4);
		PutInt(body + 76, -1);
		unsigned char const data2[5] = {1, 2, 31, 32, 2};
		std::memcpy(body + 80, data2, sizeof data2);
		lib.Initialized = true;
		lib.CountHeaders = 1;
		lib.CountTailers = 3;
		lib.TotalSize = sizeof body;
		lib.HeaderData = &header;
		lib.TailerData = tailers;
		lib.BodyData = body;
	}

	~TestVoxel()
	{
		lib.HeaderData = nullptr;
		lib.TailerData = nullptr;
		lib.BodyData = nullptr;
	}

	VoxelSectionHeader header{};
	VoxelSectionTailer tailers[3]{};
	unsigned char body[96]{};
	VoxLib lib{};
};

Matrix3D Identity()
{
	Matrix3D m;
	Matrix3D_MakeIdentity(&m);
	return m;
}

// A quarter turn about X: rows (1, 0, 0), (0, 0, 1), (0, -1, 0). Its
// transpose turns (0, 1, 0) into (0, 0, 1) and (0.6, 0.8, 0) into (0.6, 0,
// 0.8).
Matrix3D QuarterTurn()
{
	Matrix3D m = Identity();
	m.row[1][1] = 0.0f;
	m.row[1][2] = 1.0f;
	m.row[2][1] = -1.0f;
	m.row[2][2] = 0.0f;
	return m;
}

void ClearBuffers()
{
	std::memset(Pixels, 0, sizeof Pixels);
	std::memset(Depths, 0, sizeof Depths);
}

int Drawn()
{
	int count = 0;
	for (unsigned char pixel : Pixels) {
		count += pixel != 0;
	}
	return count;
}

void TestStatics()
{
	// Before anything is queued: zeroed tables of 64.
	Check("64 sections", sizeof Sections / sizeof Sections[0] == 64 && Sections[63].Corners[7].Z == 0.0f);
	Check("64 shadows", sizeof Shadows / sizeof Shadows[0] == 64 && Shadows[63].Corners[3].X == 0.0f);
	Check("the surface asked for", GetSurface() == &BSurface::VoxelSurface);
	BSurface & surface = BSurface::VoxelSurface;
	Check("the pixel surface: 256 x 256, one byte, over Pixels",
		surface.GetWidth() == 256 && surface.GetHeight() == 256 && surface.GetBytesPerPixel() == 1
			&& surface.Buffer.Block == Pixels && surface.Buffer.Size == 0x10000);
	Check("the depth surface: the same over Depths",
		DepthSurface.GetWidth() == 256 && DepthSurface.GetHeight() == 256 && DepthSurface.GetBytesPerPixel() == 1
			&& DepthSurface.Buffer.Block == Depths);
	Check("the first dirty rectangle: the whole buffer",
		DirtyRect.X == 0 && DirtyRect.Y == 0 && DirtyRect.Width == 255 && DirtyRect.Height == 255);
}

void TestBegin()
{
	// The first Begin clears both buffers whole, once.
	Check("cleared whole at first", ClearAll == 1);
	std::memset(Pixels, 7, sizeof Pixels);
	std::memset(Depths, 7, sizeof Depths);
	SectionCount = 5;
	ShadowCount = 6;
	Begin();
	bool zero = true;
	for (int i = 0; i < 0x10000; ++i) {
		zero = zero && Pixels[i] == 0 && Depths[i] == 0;
	}
	Check("first: both buffers cleared", zero && ClearAll == 0);
	Check("first: nothing queued, an empty extent", SectionCount == 0 && ShadowCount == 0
		&& Same(Min, 10000.0f, 10000.0f, 10000.0f) && Same(Max, -10000.0f, -10000.0f, -10000.0f));

	// Inside: rows 20 to 22, columns 10 to 13 (one more each way than the
	// rectangle's 3 x 2).
	std::memset(Pixels, 7, sizeof Pixels);
	std::memset(Depths, 7, sizeof Depths);
	DirtyRect = RectangleStruct{10, 20, 3, 2};
	UseBuffer = 0;
	Begin();
	int cleared = 0;
	for (int i = 0; i < 0x10000; ++i) {
		cleared += Pixels[i] == 0;
	}
	Check("inside: 12 pixels cleared", cleared == 12 && Pixels[20 * 256 + 10] == 0 && Pixels[22 * 256 + 13] == 0);
	Check("inside: the edges kept", Pixels[20 * 256 + 9] == 7 && Pixels[20 * 256 + 14] == 7
		&& Pixels[19 * 256 + 10] == 7 && Pixels[23 * 256 + 10] == 7);
	Check("inside, no depth buffer: depths kept", Depths[20 * 256 + 10] == 7);
	UseBuffer = 1;
	Begin();
	Check("inside, depth buffer: the same depths cleared", Depths[20 * 256 + 10] == 0 && Depths[22 * 256 + 13] == 0
		&& Depths[20 * 256 + 14] == 7 && Depths[23 * 256 + 10] == 7);

	// Outside: the pixels whole; the depths by the rectangle, rows 0 to 10
	// of 301 bytes from -4: bytes -4 to 2856. The executable writes the
	// four before the buffer (the end of IdentityRemap); under Fixes the
	// clear is cut to the buffer, and only there are the depths cleared
	// here.
	std::memset(Pixels, 7, sizeof Pixels);
	std::memset(Depths, 7, sizeof Depths);
	DirtyRect = RectangleStruct{-4, 0, 300, 10};
	UseBuffer = Fixes::Enabled ? 1 : 0;
	Begin();
	UseBuffer = 1;
	cleared = 0;
	for (int i = 0; i < 0x10000; ++i) {
		cleared += Pixels[i] == 0;
	}
	Check("outside: the pixels whole", cleared == 0x10000);
	if constexpr (Fixes::Enabled) {
		Check("outside: depths 0 to 2856 (fixed)", Depths[0] == 0 && Depths[2856] == 0 && Depths[2857] == 7);
	}
	// A rectangle of negative height clears nothing.
	std::memset(Pixels, 7, sizeof Pixels);
	DirtyRect = RectangleStruct{10, 20, 3, -1};
	Begin();
	Check("negative height: nothing", Pixels[20 * 256 + 10] == 7 && Depths[0x8000] == 7);
	UseBuffer = 0;
}

void TestMakePalette16()
{
	Palette[0][0] = 0xF8;
	Palette[0][1] = 0xFC;
	Palette[0][2] = 0xF8;
	Palette[1][0] = 0x10;
	Palette[1][1] = 0x20;
	Palette[1][2] = 0x30;
	Palette[255][0] = 0xFF;
	Palette[255][1] = 0xFF;
	Palette[255][2] = 0xFF;
	// 5-6-5: the first byte >> 3 << 11, the second >> 2 << 5, the third >> 3.
	MakePalette16(3, 11, 2, 5, 3, 0);
	Check("565: white", Palette16[0] == 0xFFFF);
	Check("565: 10 20 30", Palette16[1] == (2 << 11 | 8 << 5 | 6));
	Check("565: the last entry", Palette16[255] == 0xFFFF);
	// Counts are taken modulo 32; bits past 16 are lost.
	MakePalette16(35, 11, 2, 5, 3, 20);
	Check("shift counts modulo 32, the high bits lost", Palette16[1] == (2 << 11 | 8 << 5));
}

void TestShades(TestVoxel & voxel)
{
	// One light, mode 1 (16 normals), through the section's frame: (0.6,
	// 0.8, 0) turned by the quarter turn's transpose is (0.6, 0, 0.8).
	unsigned char const single[16] = {0, 0, 0, 0, 5, 0, 0, 0, 13, 3, 0, 3, 15, 10, 5, 10};
	Matrix3D const turn = QuarterTurn();
	Vector3D<float> const light{0.6f, 0.8f, 0.0f};
	std::memset(Shades, 77, sizeof Shades);
	Drawing::SetupVoxelSingleLighting(&voxel.lib, 0, 0, &turn, &light);
	Check("single: the 16 levels", std::memcmp(Shades, single, 16) == 0);
	Check("single: 16 past the table kept, 253 to 255 full", Shades[16] == 77 && Shades[252] == 77
		&& Shades[253] == 16 && Shades[254] == 16 && Shades[255] == 16);

	// Along Z at 20: 320 * z truncated, kept to a byte (z 0.30967: 99;
	// z 0.83360: 266, kept 10).
	unsigned char const strong[16] = {0, 0, 0, 0, 0, 0, 0, 0, 99, 99, 99, 99, 10, 10, 10, 10};
	Vector3D<float> const down{0.0f, 0.0f, 20.0f};
	SingleShades(&down, 1);
	Check("single at 20: levels kept to a byte", std::memcmp(Shades, strong, 16) == 0);
	Vector3D<float> const one{0.0f, 0.0f, 1.0f};
	SingleShades(&one, 4);
	Check("single, mode 4: entries 0, 100 and 244", Shades[0] == 0 && Shades[100] == 0 && Shades[244] == 14);
	// Mode 0 has no normals; a mode past 4 none here.
	std::memset(Shades, 9, sizeof Shades);
	SingleShades(&one, 0);
	Check("mode 0: only 253 to 255", Shades[0] == 9 && Shades[252] == 9 && Shades[253] == 16);
	std::memset(Shades, 9, sizeof Shades);
	SingleShades(&one, 7);
	Check("mode 7: only 253 to 255", Shades[0] == 9 && Shades[255] == 16);

	// Light and view both (0, 0, 1), intensity 2: half vector (0, 0, 1),
	// level 16 * (z + z / (2 - z)). The light (0, 1, 0) turned as above;
	// the view by the identity's transpose.
	Check("sqrt(4) is 2 (the half vector's length)", Math::sqrt(4.0) == 2.0);
	unsigned char const lit[16] = {0, 0, 0, 0, 0, 0, 0, 0, 7, 7, 7, 7, 24, 24, 24, 24};
	Matrix3D const identity = Identity();
	Vector3D<float> const up{0.0f, 1.0f, 0.0f};
	std::memset(Shades, 77, sizeof Shades);
	Drawing::SetupVoxelDoubleLighting(&voxel.lib, 0, 0, &turn, &identity, &up, 2.0f);
	Check("double: the 16 levels", std::memcmp(Shades, lit, 16) == 0);
	Check("double: 253 to 255 full", Shades[16] == 77 && Shades[253] == 16 && Shades[255] == 16);
	// Light against view: a half vector of length 0 is left as it is (0),
	// no highlight: the plain level.
	unsigned char const flat[16] = {0, 0, 0, 0, 0, 0, 0, 0, 4, 4, 4, 4, 13, 13, 13, 13};
	Vector3D<float> const back{0.0f, 0.0f, -1.0f};
	DoubleShades(&one, &back, 2.0f, 1);
	Check("double, opposed: no highlight", std::memcmp(Shades, flat, 16) == 0);
}

void TestAddSection(TestVoxel & voxel)
{
	Begin();
	Matrix3D const identity = Identity();
	AddSection(&voxel.lib, 0, 0, &identity);
	SectionEntry const & e = Sections[0];
	Check("section: queued", SectionCount == 1 && e.Voxel == &voxel.lib && e.HeaderIndex == 0 && e.TailerOffset == 0);
	Check("section: corners with Y turned", Same(e.Corners[0], 1.0f, -0.5f, -1.5f)
		&& Same(e.Corners[1], 1.0f, 0.5f, -1.5f) && Same(e.Corners[2], -1.0f, 0.5f, -1.5f)
		&& Same(e.Corners[3], -1.0f, -0.5f, -1.5f) && Same(e.Corners[6], -1.0f, 0.5f, 1.5f));
	Check("section: the first corner of least Z", e.NearCorner == 0);
	Check("section: its extent", Same(e.Min, -1.0f, -0.5f, -1.5f) && Same(e.Max, 1.0f, 0.5f, 1.5f));
	Check("section: the frame's extent", Same(Min, -1.0f, -0.5f, -1.5f) && Same(Max, 1.0f, 0.5f, 1.5f));

	// Every corner at Z 10000 or more: the slot's near corner is kept.
	Begin();
	Sections[0].NearCorner = 5;
	Matrix3D far = identity;
	far.row[2][3] = 20000.0f;
	AddSection(&voxel.lib, 0, 0, &far);
	Check("far: the old near corner", Sections[0].NearCorner == 5 && Sections[0].Min.Z == 10000.0f
		&& Sections[0].Max.Z == 20001.5f && Min.Z == 10000.0f);

	// Not past 64.
	Begin();
	for (int i = 0; i < 65; ++i) {
		AddSection(&voxel.lib, 0, i == 64 ? 1 : 0, &identity);
	}
	Check("64 at most", SectionCount == 64 && Sections[63].TailerOffset == 0);
}

void TestAddShadow(TestVoxel & voxel)
{
	Begin();
	Matrix3D const identity = Identity();
	Matrix3D moved = identity;
	moved.row[0][3] = 1.0f;
	moved.row[1][3] = 2.0f;
	moved.row[2][3] = 3.0f;
	Vector3D<float> const shift{5.0f, 6.0f, 7.0f};
	BSurface ground(4, 4, 1, nullptr);
	AddShadow(&voxel.lib, 0, 0, &identity, &moved, &shift, &ground, 3, 4);
	ShadowEntry const & s = Shadows[0];
	// Bounds + (1, 2, 3), Z dropped, + (5, 6, 7), Y turned.
	Check("shadow: queued", ShadowCount == 1 && s.Voxel == &voxel.lib && s.Ground == &ground && s.X == 3 && s.Y == 4);
	Check("shadow: corners", Same(s.Corners[0], 7.0f, -8.5f, 7.0f) && Same(s.Corners[1], 7.0f, -7.5f, 7.0f)
		&& Same(s.Corners[2], 5.0f, -7.5f, 7.0f) && Same(s.Corners[3], 5.0f, -8.5f, 7.0f));
	Check("shadow: the extent in X and Y only", Same(Min, 5.0f, -8.5f, 10000.0f) && Same(Max, 7.0f, -7.5f, -10000.0f));
	for (int i = 0; i < 64; ++i) {
		AddShadow(&voxel.lib, 0, 0, &identity, &moved, &shift, nullptr, i, 0);
	}
	Check("64 shadows at most", ShadowCount == 64 && Shadows[63].X == 62);
	Begin();
}

void TestDraw(TestVoxel & voxel)
{
	Matrix3D const identity = Identity();

	// One section, plain spans. Center (0, 0, 0); the near corner 0 (1,
	// -0.5, -1.5): U = 129 * 256 = 0x8100, V = 127.5 * 256 = 0x7F80; a column
	// is -1 in X (0xFF00), the voxels stack in Z. Column 1 first (9 at
	// 0x7F81), then column 0, whose U carries into V (5, then 6, at 0x7F80).
	Begin();
	ClearBuffers();
	AddSection(&voxel.lib, 0, 0, &identity);
	DrawnArea const area = Draw();
	Check("draw: two pixels", Pixels[0x7F80] == 6 && Pixels[0x7F81] == 9 && Drawn() == 2);
	// 2 x 1 wide: (128 - 1 - 4, 128 - 0 - 4, 10, 9); offset (0 - 5, 0 - 4).
	Check("draw: the area", area.Rect.X == 123 && area.Rect.Y == 124 && area.Rect.Width == 10 && area.Rect.Height == 9
		&& area.Offset.X == -5 && area.Offset.Y == -4);
	Check("draw: the dirty rectangle", DirtyRect.X == 123 && DirtyRect.Y == 124 && DirtyRect.Width == 10
		&& DirtyRect.Height == 9);
	Check("draw: the order", Order[0] == &Sections[0]);

	// Into: the same, through OtherOrder.
	Begin();
	ClearBuffers();
	OtherOrder[0] = nullptr;
	Order[0] = nullptr;
	AddSection(&voxel.lib, 0, 0, &identity);
	RectangleStruct rect{};
	int x = 0;
	int y = 0;
	DrawInto(&rect, &x, &y);
	Check("into: the pixels", Pixels[0x7F80] == 6 && Pixels[0x7F81] == 9 && Drawn() == 2);
	Check("into: the area", rect.X == 123 && rect.Y == 124 && rect.Width == 10 && rect.Height == 9 && x == -5 && y == -4
		&& DirtyRect.X == 123);
	Check("into: its own order", OtherOrder[0] == &Sections[0] && Order[0] == nullptr);

	// Shaded: Remap[Shades[normal]][color].
	Begin();
	ClearBuffers();
	UseShades = 1;
	Shades[0] = 1;
	Shades[1] = 2;
	Shades[2] = 3;
	Remap[1][5] = 55;
	Remap[2][6] = 66;
	Remap[3][9] = 99;
	AddSection(&voxel.lib, 0, 0, &identity);
	Draw();
	Check("shaded: remapped", Pixels[0x7F80] == 66 && Pixels[0x7F81] == 99 && Drawn() == 2);
	UseShades = 0;

	// Depth: Z = 126.5 * 256 = 0x7E80, one voxel up 256. Column 1's voxel at
	// depth 0x7E (pixels 0x7F81, 0x7F82); column 0's U moves apart (no
	// carry): 5 at 0x7F, then 6 at 0x80 over it (0x7F80, 0x7F81).
	Begin();
	ClearBuffers();
	UseBuffer = 1;
	AddSection(&voxel.lib, 0, 0, &identity);
	Draw();
	Check("depth: pixel pairs", Pixels[0x7F80] == 6 && Pixels[0x7F81] == 6 && Pixels[0x7F82] == 9 && Drawn() == 3);
	Check("depth: depths", Depths[0x7F80] == 0x80 && Depths[0x7F81] == 0x80 && Depths[0x7F82] == 0x7E);
	UseBuffer = 0;

	// Sorted by Max.Z: B (raised 10) queued first, A drawn first, B over it.
	Matrix3D raised = identity;
	raised.row[2][3] = 10.0f;
	Begin();
	ClearBuffers();
	AddSection(&voxel.lib, 0, 1, &raised);
	AddSection(&voxel.lib, 0, 0, &identity);
	Draw();
	Check("sorted: least Max.Z first", Order[0] == &Sections[1] && Order[1] == &Sections[0]);
	Check("sorted: the higher drawn last", Pixels[0x7F80] == 8 && Pixels[0x7F81] == 9);
	// Depth-tested, nearest first: center Z 5, B at 0x8380 + steps (7 then
	// 8 at depth 0x85), A at 0x7980 below it: not drawn.
	Begin();
	ClearBuffers();
	UseBuffer = 1;
	AddSection(&voxel.lib, 0, 1, &raised);
	AddSection(&voxel.lib, 0, 0, &identity);
	Draw();
	Check("sorted, depth: the nearer kept", Pixels[0x7F80] == 8 && Pixels[0x7F81] == 8 && Pixels[0x7F82] == 0
		&& Depths[0x7F81] == 0x85);
	UseBuffer = 0;

	// A shadow: its corner 2 (-1, 0.5): U 0x7F00, V 0x8080, a column +256 in
	// U; both columns have spans: 0x807F, 0x8080 and 0x8080, 0x8081 marked.
	Begin();
	ClearBuffers();
	Vector3D<float> const none{0.0f, 0.0f, 0.0f};
	AddSection(&voxel.lib, 0, 0, &identity);
	AddShadow(&voxel.lib, 0, 0, &identity, &identity, &none, nullptr, 3, 4);
	Draw();
	Check("shadow drawn: marks", Pixels[0x807F] == 1 && Pixels[0x8080] == 1 && Pixels[0x8081] == 1);
	Check("shadow drawn: and the section", Pixels[0x7F80] == 6 && Pixels[0x7F81] == 9 && Drawn() == 5);
	Check("shadow drawn: moved by the center", Shadows[0].X == 3 && Shadows[0].Y == 4);
}

void TestDrawSection(TestVoxel & voxel)
{
	Matrix3D const identity = Identity();
	Vector3D<float> const center{0.0f, 0.0f, 0.0f};
	Begin();
	AddSection(&voxel.lib, 0, 0, &identity);
	SectionEntry const plain = Sections[0];

	// The same section from near corner 4 (the same geometry in corners 4,
	// 7, 5 and 0): its spans walked from their ends.
	SectionEntry reversed = plain;
	reversed.NearCorner = 4;
	reversed.Corners[4] = plain.Corners[0];
	reversed.Corners[7] = plain.Corners[3];
	reversed.Corners[5] = plain.Corners[1];
	reversed.Corners[0] = plain.Corners[4];
	ClearBuffers();
	DrawSection(&voxel.lib, &reversed, &center);
	Check("reversed: 5 last at 0x7F80", Pixels[0x7F80] == 5 && Pixels[0x7F81] == 9 && Drawn() == 2);

	// One-byte voxels (mode 0): plain, shaded (the same drawer) and depth.
	SectionEntry bytes = plain;
	bytes.TailerOffset = 2;
	ClearBuffers();
	DrawSection(&voxel.lib, &bytes, &center);
	Check("mode 0: 32 last", Pixels[0x7F80] == 32 && Drawn() == 1);
	ClearBuffers();
	UseShades = 1;
	DrawSection(&voxel.lib, &bytes, &center);
	Check("mode 0, shaded: not remapped", Pixels[0x7F80] == 32 && Drawn() == 1);
	UseShades = 0;
	ClearBuffers();
	UseBuffer = 1;
	DrawSection(&voxel.lib, &bytes, &center);
	Check("mode 0, depth: a pair", Pixels[0x7F80] == 32 && Pixels[0x7F81] == 32 && Depths[0x7F80] == 0x80
		&& Drawn() == 2);
	UseBuffer = 0;
}

void TestDrawShadow(TestVoxel & voxel)
{
	// Corner 2 at the origin, 1 two along X, 3 one along Y; center (1.5,
	// -2.25): U = 126.5 * 256 = 0x7E80, V = 130.25 * 256 = 0x8240; the
	// ground offset (10, 20) becomes (11, 17). Column 0 (spans): pixel
	// 0x827E, the ground read at (11 + 0x7E, 17 + 0x82) = (137, 147) and
	// (138, 147). Column 1 is empty.
	static unsigned char block[160 * 160];
	BSurface ground(160, 160, 1, block);
	block[147 * 160 + 137] = 0;
	block[147 * 160 + 138] = 4;
	ShadowEntry entry;
	entry.Voxel = &voxel.lib;
	entry.HeaderIndex = 0;
	entry.TailerOffset = 1;
	entry.Corners[2] = Vector3D<float>{0.0f, 0.0f, 0.0f};
	entry.Corners[1] = Vector3D<float>{2.0f, 0.0f, 0.0f};
	entry.Corners[3] = Vector3D<float>{0.0f, 1.0f, 0.0f};
	entry.Ground = &ground;
	entry.X = 10;
	entry.Y = 20;
	Vector3D<float> const center{1.5f, -2.25f, 0.0f};
	ClearBuffers();
	Pixels[0x827F] = 9;
	DrawShadow(&voxel.lib, &entry, &center);
	Check("ground: blank 1, drawn 0", Pixels[0x827E] == 1 && Pixels[0x827F] == 0 && Drawn() == 1);
	Check("ground: moved by the center", entry.X == 11 && entry.Y == 17);
	// No ground: both marked.
	entry.Ground = nullptr;
	ClearBuffers();
	DrawShadow(&voxel.lib, &entry, &center);
	Check("no ground: both marked", Pixels[0x827E] == 1 && Pixels[0x827F] == 1 && Drawn() == 2);
}

// One column (1 x 1), four voxels high: skip 1, two voxels, skip 1.
//   two-byte: 1 2 (11, 0) (12, 1) 2 | 1 0 0, ends at byte 9
//   one-byte: 1 2 21 22 2 | 1 0 0, ends at byte 7
// From U 0x0500, V 0x0700, Z 0x1000; a voxel 0x100 in U and Z.
struct Column
{
	unsigned char two[10] = {1, 2, 11, 0, 12, 1, 2, 1, 0, 0};
	unsigned char one[8] = {1, 2, 21, 22, 2, 1, 0, 0};
	unsigned char starts[4] = {};
	unsigned char twoEnds[4] = {};
	unsigned char oneEnds[4] = {};

	Column()
	{
		PutInt(starts, 0);
		PutInt(twoEnds, 9);
		PutInt(oneEnds, 7);
	}

	SpanParams Params(bool oneByte)
	{
		SpanParams p;
		p.Starts = starts;
		p.Ends = oneByte ? oneEnds : twoEnds;
		p.Data = oneByte ? one : two;
		p.Index = 0;
		p.ColumnStep = 1;
		p.RowStep = 1;
		p.U = 0x0500;
		p.V = 0x0700;
		p.Z = 0x1000;
		p.StepU = 0x0100;
		p.StepZ = 0x0100;
		p.SizeX = 1;
		p.SizeY = 1;
		p.SizeZ = 4;
		return p;
	}
};

void Fill(unsigned char value)
{
	std::memset(Pixels, value, sizeof Pixels);
	std::memset(Depths, 0, sizeof Depths);
}

bool Row7(int a, int b, int c)
{
	return Pixels[0x706] == a && Pixels[0x707] == b && Pixels[0x708] == c;
}

void TestSpanDrawers()
{
	Column column;
	Shades[0] = 3;
	// Past the 32 levels: the executable reads color 12 of shade 40 from the
	// globals after the table, here byte 0x80C past Remap's end: after the
	// four header words and VoxelRampQuaternion, in VoxelFacingLight.
	// Under Fixes color 0.
	Shades[1] = 40;
	unsigned char * const past = reinterpret_cast<unsigned char *>(VoxelFacingLight) + 0x80C - 16 - 21 * 16;
	*past = 0x5A;
	unsigned char const pastColor = Fixes::Enabled ? 0 : 0x5A;
	Remap[3][11] = 99;

	// The hand-written drawers: one pixel a voxel.
	SpanParams p = column.Params(false);
	Fill(0xEE);
	Steps[4] = 0x12345678;
	Spans(&p);
	Check("plain: 11, 12", Row7(11, 12, 0xEE));
	Check("plain: steps for 4", Steps[3] == 0x300 && Steps[4] == 0x12345678);
	Check("plain: the last column's start, the next row's index", p.U == 0x0500 && p.V == 0x0700 && p.Index == 1);
	p = column.Params(false);
	Fill(0xEE);
	SpansReversed(&p);
	Check("plain reversed: 12, 11", Row7(12, 11, 0xEE));
	p = column.Params(false);
	Fill(0xEE);
	ShadedSpans(&p);
	Check("shaded: 99, the past byte", Row7(99, pastColor, 0xEE));
	p = column.Params(false);
	Fill(0xEE);
	ShadedSpansReversed(&p);
	Check("shaded reversed: the past byte, 99", Row7(pastColor, 99, 0xEE));
	p = column.Params(true);
	Fill(0xEE);
	Steps[251] = 0x12345678;
	ColorSpans(&p);
	Check("color: 21, 22", Row7(21, 22, 0xEE));
	Check("color: steps for 255 - 4", Steps[250] == 0xFA00 && Steps[251] == 0x12345678);
	p = column.Params(true);
	Fill(0xEE);
	ColorSpansReversed(&p);
	Check("color reversed: 22, 21", Row7(22, 21, 0xEE));

	// U and V one word: from U 0xFE00, V 0x07FF the second voxel's U carries
	// into V's row: 11 at (0xFF, 7), 12 at (0, 8).
	p = column.Params(false);
	p.U = 0xFE00;
	p.V = 0x07FF;
	Fill(0);
	Spans(&p);
	Check("plain: the carry", Pixels[0x7FF] == 11 && Pixels[0x800] == 12 && Drawn() == 2);
	// No height: the whole step table, nothing drawn; no width: nothing.
	p = column.Params(false);
	p.SizeZ = 0;
	Fill(0);
	Spans(&p);
	Check("no height: 256 steps, nothing", Steps[255] == 0xFF00 && Drawn() == 0);
	p = column.Params(false);
	p.SizeX = 0;
	Spans(&p);
	Check("no width: nothing", Drawn() == 0 && p.Index == 0);

	// The depth-testing drawers: two pixels a voxel, the first one's depth
	// tested (0x11 against 0x11: not drawn), the second's written over.
	p = column.Params(false);
	Fill(0xEE);
	Depths[0x706] = 0x11;
	Depths[0x708] = 0x30;
	Steps[4] = 0x12345678;
	DepthSpans(&p);
	Check("depth: 11 hidden, 12 a pair", Row7(0xEE, 12, 12));
	Check("depth: depths", Depths[0x706] == 0x11 && Depths[0x707] == 0x12 && Depths[0x708] == 0x12);
	Check("depth: steps for 4, the next row's index", Steps[3] == 0x300 && Steps[4] == 0x12345678 && p.Index == 1
		&& p.U == 0x0500);
	p = column.Params(false);
	Fill(0xEE);
	DepthSpansReversed(&p);
	Check("depth reversed", Row7(12, 11, 11) && Depths[0x706] == 0x11 && Depths[0x708] == 0x12);
	p = column.Params(false);
	Fill(0xEE);
	DepthShadedSpans(&p);
	Check("depth shaded", Row7(99, pastColor, pastColor));
	p = column.Params(false);
	Fill(0xEE);
	DepthShadedSpansReversed(&p);
	Check("depth shaded reversed", Row7(pastColor, 99, 99));
	p = column.Params(true);
	Fill(0xEE);
	DepthColorSpans(&p);
	Check("depth color", Row7(21, 22, 22));
	p = column.Params(true);
	Fill(0xEE);
	DepthColorSpansReversed(&p);
	Check("depth color reversed", Row7(22, 21, 21));

	// U and V apart: from U 0xFE00, V 0xFF00 the first pair at 0xFFFF (its
	// second half dropped), then U wraps to 0 in the same row.
	p = column.Params(false);
	p.U = 0xFE00;
	p.V = 0xFF00;
	Fill(0);
	DepthSpans(&p);
	Check("depth: the last pixel, then U wrapped", Pixels[0xFFFF] == 11 && Pixels[0xFF00] == 12 && Pixels[0xFF01] == 12
		&& Drawn() == 3);

	// The table: reversed | 2 depth | 4 shaded | 8 one-byte.
	Check("the drawer table", SpanDrawers[0] == Spans && SpanDrawers[1] == SpansReversed && SpanDrawers[2] == DepthSpans
		&& SpanDrawers[7] == DepthShadedSpansReversed && SpanDrawers[12] == ColorSpans
		&& SpanDrawers[15] == DepthColorSpansReversed);
}

} // namespace

int main()
{
	static TestVoxel voxel;
	TestStatics();
	TestBegin();
	TestMakePalette16();
	TestShades(voxel);
	TestAddSection(voxel);
	TestAddShadow(voxel);
	TestDraw(voxel);
	TestDrawSection(voxel);
	TestDrawShadow(voxel);
	TestSpanDrawers();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
