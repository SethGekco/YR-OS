// VoxelDraw's buffer helpers between the functions (wave 25b): the
// identity table, the pixel buffer's address and the whole and partial
// clears of the pixel and depth buffers, VoxLib's zeroing constructor and
// block size and the slope matrix copy, none of which the executable
// calls. Expected values by hand from the disassembly.
// VERIFIES 0x753BD0
// VERIFIES 0x753C60
// VERIFIES 0x754720
// VERIFIES 0x754740
// VERIFIES 0x7547C0
// VERIFIES 0x754840
// VERIFIES 0x754860
// VERIFIES 0x7548B0
// VERIFIES 0x755CB0
// VERIFIES 0x756570
// VERIFIES 0x755990
// VERIFIES 0x7589F0
// VERIFIES 0x758AD0
// VERIFIES 0x758E10
// VERIFIES 0x7564E0
// VERIFIES 0x758880
#include "file/ccfileclass.h"
#include "graphics/matrix3d.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxelpalette.h"
#include "graphics/voxlib.h"
#include "graphics/voxeltables.h"

#include <new>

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

// Every byte `value`.
void Fill(unsigned char * buffer, unsigned char value)
{
	std::memset(buffer, value, 0x10000);
}

bool All(unsigned char const * buffer, unsigned char value)
{
	for (int i = 0; i < 0x10000; ++i) {
		if (buffer[i] != value) {
			return false;
		}
	}
	return true;
}

// Rows y0 .. y1 cleared from x0 to x1, every other byte still 0xAA.
bool OnlyCleared(unsigned char const * buffer, int x0, int x1, int y0, int y1)
{
	for (int y = 0; y < 256; ++y) {
		for (int x = 0; x < 256; ++x) {
			bool const inside = y >= y0 && y <= y1 && x >= x0 && x <= x1;
			if (buffer[y * 256 + x] != (inside ? 0 : 0xAA)) {
				return false;
			}
		}
	}
	return true;
}

void TestRemap()
{
	std::memset(VoxelDraw::IdentityRemap, 0x55, sizeof(VoxelDraw::IdentityRemap));
	VoxelDraw::BuildIdentityRemap();
	bool ok = true;
	for (int i = 0; i < 256; ++i) {
		ok = ok && VoxelDraw::IdentityRemap[i] == i;
	}
	Check("identity remap", ok);
	Check("the pixel buffer", VoxelDraw::GetPixels() == VoxelDraw::Pixels);
}

void TestPixels()
{
	unsigned char * const pixels = VoxelDraw::Pixels;
	Fill(pixels, 0xAA);
	VoxelDraw::ClearPixels(2, 3, 4, 1);
	Check("pixels: width bytes, height + 1 rows", OnlyCleared(pixels, 2, 5, 3, 4));
	Fill(pixels, 0xAA);
	VoxelDraw::ClearPixels(1, 5, 2, -1);
	Check("pixels: a negative height clears nothing", All(pixels, 0xAA));
	VoxelDraw::ClearPixels(-1, 0, 1, 1);
	Check("pixels: starting before 0, the whole buffer", All(pixels, 0));
	Fill(pixels, 0xAA);
	VoxelDraw::ClearPixels(250, 0, 6, 0);
	Check("pixels: ending past 255, the whole buffer", All(pixels, 0));
	Fill(pixels, 0xAA);
	VoxelDraw::ClearPixels(250, 7, 5, 0);
	Check("pixels: up to 255", OnlyCleared(pixels, 250, 254, 7, 7));

	Fill(pixels, 0xAA);
	RectangleStruct rect{2, 3, 4, 1};
	VoxelDraw::ClearPixelsIn(&rect);
	Check("pixels in: width + 1 bytes, height + 1 rows", OnlyCleared(pixels, 2, 6, 3, 4));
	Fill(pixels, 0xAA);
	rect = RectangleStruct{0, 250, 4, 6};
	VoxelDraw::ClearPixelsIn(&rect);
	Check("pixels in: ending past 255, the whole buffer", All(pixels, 0));

	Fill(pixels, 0xAA);
	VoxelDraw::ClearAllPixels();
	Check("all pixels", All(pixels, 0));
}

void TestDepths()
{
	unsigned char * const depths = VoxelDraw::Depths;
	Fill(depths, 0xAA);
	VoxelDraw::ClearDepths(2, 3, 4, 1);
	Check("depths: width bytes, height + 1 rows", OnlyCleared(depths, 2, 5, 3, 4));
	Fill(depths, 0xAA);
	VoxelDraw::ClearDepths(250, 0, 6, 0);
	Check("depths: no whole-buffer fallback", OnlyCleared(depths, 250, 255, 0, 0));
	Fill(depths, 0xAA);
	VoxelDraw::ClearDepths(1, 5, 2, -1);
	Check("depths: a negative height clears nothing", All(depths, 0xAA));

	RectangleStruct const rect{10, 20, 3, 2};
	VoxelDraw::ClearDepthsIn(&rect);
	Check("depths in: width + 1 bytes, height + 1 rows", OnlyCleared(depths, 10, 13, 20, 22));

	Fill(depths, 0xAA);
	VoxelDraw::ClearAllDepths();
	Check("all depths", All(depths, 0));
}

void TestVoxLib()
{
	alignas(VoxLib) unsigned char raw[sizeof(VoxLib)];
	std::memset(raw, 0x5A, sizeof(raw));
	VoxLib * const lib = new (raw) VoxLib;
	Check("VoxLib: every field zero", !lib->Initialized && lib->CountHeaders == 0 && lib->CountTailers == 0
		&& lib->TotalSize == 0 && lib->HeaderData == nullptr && lib->TailerData == nullptr && lib->BodyData == nullptr);
	Check("VoxLib: the size of nothing", lib->GetDataSize() == 0x1C);
	lib->CountHeaders = 3;
	lib->CountTailers = 2;
	lib->TotalSize = 1000;
	Check("VoxLib: the blocks' size", lib->GetDataSize() == 0x1C + 36 + 0x148 + 1000);
	lib->~VoxLib();

	// The middle of Bounds[4] and Bounds[2] of tailer limb + offset.
	VoxLib sections;
	VoxelSectionHeader headers[2] = {};
	headers[1].limb_number = 1;
	VoxelSectionTailer tailers[3] = {};
	tailers[2].Bounds[2] = Vector3D<float>{-3.0f, 1.0f, 0.25f};
	tailers[2].Bounds[4] = Vector3D<float>{5.0f, 2.0f, 0.5f};
	tailers[2].Bounds[0] = Vector3D<float>{100.0f, 100.0f, 100.0f};
	sections.HeaderData = headers;
	sections.TailerData = tailers;
	Vector3D<float> middle{9.0f, 9.0f, 9.0f};
	Check("section middle: the answer", sections.GetSectionMiddle(&middle, 1, 1) == &middle);
	Check("section middle: halved sums", middle.X == 1.0f && middle.Y == 1.5f && middle.Z == 0.375f);
	sections.HeaderData = nullptr;
	sections.TailerData = nullptr;
}

void TestSlope()
{
	Matrix3D const saved = VoxelSlopeMatrix[7];
	Matrix3D marked{};
	float * const words = reinterpret_cast<float *>(&marked);
	for (int i = 0; i < 12; ++i) {
		words[i] = static_cast<float>(i) + 0.5f;
	}
	VoxelSlopeMatrix[7] = marked;
	Matrix3D out{};
	CopyVoxelSlopeMatrix(7, &out);
	Check("slope matrix: the entry", std::memcmp(&out, &marked, sizeof(Matrix3D)) == 0);
	VoxelSlopeMatrix[7] = saved;
}

// A file in memory that counts its opens, reads and closes.
struct MemFile : CCFileClass
{
	bool Open(FileAccessMode access) override
	{
		++Opens;
		OpenedFor = access;
		return Openable;
	}
	int ReadBytes(void * buffer, int count) override
	{
		++Reads;
		int const left = static_cast<int>(Bytes.size()) - Position;
		int const n = count < left ? count : (left > 0 ? left : 0);
		if (n > 0) {
			std::memcpy(buffer, Bytes.data() + Position, static_cast<std::size_t>(n));
		}
		Position += n;
		return n;
	}
	int WriteBytes(void const * buffer, int count) override
	{
		++Writes;
		int const n = count < WriteRoom ? count : (WriteRoom > 0 ? WriteRoom : 0);
		auto const * const bytes = static_cast<unsigned char const *>(buffer);
		Written.insert(Written.end(), bytes, bytes + n);
		WriteRoom -= n;
		return n;
	}
	void Close() override { ++Closes; }

	std::vector<unsigned char> Written;
	int WriteRoom = 0x100000;
	int Writes = 0;
	std::vector<unsigned char> Bytes;
	int Position = 0;
	bool Openable = true;
	int Opens = 0;
	FileAccessMode OpenedFor = FileAccessMode::None;
	int Reads = 0;
	int Closes = 0;
};

void TestReadPalette()
{
	VoxelPalette palette(nullptr, nullptr);
	{
		MemFile file;
		for (int i = 0; i < 0x301; ++i) {
			file.Bytes.push_back(static_cast<unsigned char>(i * 3));
		}
		Check("palette only: read", !palette.ReadPalette(&file) && file.Opens == 1
			&& file.OpenedFor == FileAccessMode::Read && file.Reads == 1 && file.Closes == 1 && file.Position == 0x300);
		Check("palette only: the bytes", palette.Palette[0] == 0 && palette.Palette[1] == 3
			&& palette.Palette[0x2FF] == static_cast<unsigned char>(0x2FF * 3));
	}
	{
		MemFile file;
		file.Bytes.assign(0x2FF, 1);
		Check("palette only: short fails, closed", palette.ReadPalette(&file) && file.Closes == 1);
	}
	{
		// The open's answer is not looked at: read anyway.
		MemFile file;
		file.Openable = false;
		file.Bytes.assign(0x300, 9);
		Check("palette only: not opened, read anyway", !palette.ReadPalette(&file) && file.Reads == 1
			&& file.Closes == 1 && palette.Palette[5] == 9);
	}
}

void TestWrite()
{
	VoxelPalette palette(nullptr, nullptr);
	palette.First = 16;
	palette.Last = 31;
	palette.Count = 2;
	palette.Unknown = 9;
	for (int i = 0; i < 0x300; ++i) {
		palette.Palette[i] = static_cast<unsigned char>(i * 5);
	}
	for (int i = 0; i < 0x200; ++i) {
		palette.Remap[i] = static_cast<unsigned char>(i % 253);
	}
	{
		MemFile file;
		Check("write: worked", !palette.Write(&file) && file.Opens == 1 && file.OpenedFor == FileAccessMode::Write
			&& file.Writes == 3 && file.Closes == 1 && file.Written.size() == 0x10 + 0x300 + 0x200);
		int header[4] = {};
		std::memcpy(header, file.Written.data(), 0x10);
		Check("write: the header", header[0] == 16 && header[1] == 31 && header[2] == 2 && header[3] == 9);
		Check("write: the palette and rows", file.Written[0x10 + 1] == 5 && file.Written[0x10 + 0x2FF]
			== static_cast<unsigned char>(0x2FF * 5) && file.Written[0x310 + 0x1FF] == 0x1FF % 253);
		// Read back.
		VoxelPalette back(nullptr, nullptr);
		MemFile in;
		in.Bytes = file.Written;
		Check("write: read back", !back.Read(&in) && back.Count == 2 && back.Palette[7] == 35
			&& back.Remap[300] == 300 % 253);
	}
	{
		MemFile file;
		file.Openable = false;
		Check("write: not opened fails, closed anyway", palette.Write(&file) && file.Writes == 0 && file.Closes == 1);
	}
	{
		MemFile file;
		file.WriteRoom = 0x10 + 0x2FF;
		Check("write: a short palette stops it", palette.Write(&file) && file.Writes == 2 && file.Closes == 1);
		MemFile header;
		header.WriteRoom = 0xF;
		Check("write: a short header stops it", palette.Write(&header) && header.Writes == 1);
		MemFile rows;
		rows.WriteRoom = 0x10 + 0x300 + 0x1FF;
		Check("write: short rows fail", palette.Write(&rows) && rows.Writes == 3);
	}
}

void TestClosestOfAll()
{
	VoxelPalette palette(nullptr, nullptr);
	for (int i = 0; i < 0x300; ++i) {
		palette.Palette[i] = 200;
	}
	// Color 0 black, color 5 (10, 20, 30), color 9 the same again, color
	// 200 inside a range that is not looked at.
	palette.Palette[0] = palette.Palette[1] = palette.Palette[2] = 0;
	unsigned char * const five = palette.Palette + 5 * 3;
	five[0] = 10;
	five[1] = 20;
	five[2] = 30;
	unsigned char * const nine = palette.Palette + 9 * 3;
	nine[0] = 10;
	nine[1] = 20;
	nine[2] = 30;
	palette.First = 200;
	palette.Last = 255;
	Check("closest of all: color 0 counts", palette.ClosestColorOfAll(1.0f, 1.0f, 1.0f) == 0);
	Check("closest of all: the first of equal ones", palette.ClosestColorOfAll(11.0f, 19.0f, 30.5f) == 5);
	Check("closest of all: the range not looked at", palette.ClosestColorOfAll(199.0f, 201.0f, 200.0f) == 1);
	// Nothing nearer than 100000 (a distance of 3 * 200^2 = 120000 from
	// the far corner to the 200s is not nearer; black 3 * 400^2 farther).
	for (int i = 0; i < 3; ++i) {
		palette.Palette[i] = 200;
		five[i] = 200;
		nine[i] = 200;
	}
	Check("closest of all: none near, 0", palette.ClosestColorOfAll(400.0f, 400.0f, 400.0f) == 0);
}

void TestNearestNormal()
{
	Vector3D<float> const * const normals = VoxelDraw::NormalTables[2];
	bool own = true;
	for (int i = 0; i < 36; ++i) {
		Vector3D<float> const twice{normals[i].X * 2.0f, normals[i].Y * 2.0f, normals[i].Z * 2.0f};
		own = own && VoxelDraw::NearestNormal(&twice, 2) == i;
	}
	Check("nearest normal: each normal its own", own);
	Vector3D<float> const shortOne{0.1f, 0.1f, 0.0f};
	Check("nearest normal: shorter than 0.2, 0xFF", VoxelDraw::NearestNormal(&shortOne, 2) == 0xFF);
	// (Math::sqrt is the game's table root, not exact: 0.25 rather than
	// 0.2 itself.)
	Vector3D<float> const quarter{0.25f, 0.0f, 0.0f};
	Check("nearest normal: 0.25 is long enough", VoxelDraw::NearestNormal(&quarter, 2) != 0xFF);
	Vector3D<float> const any{1.0f, 0.0f, 0.0f};
	Check("nearest normal: mode 0 has none, 0", VoxelDraw::NearestNormal(&any, 0) == 0);
}

} // namespace

int main()
{
	TestRemap();
	TestPixels();
	TestDepths();
	TestVoxLib();
	TestSlope();
	TestReadPalette();
	TestWrite();
	TestClosestOfAll();
	TestNearestNormal();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w25u_voxelbuffers_test: all passed\n");
	return 0;
}
