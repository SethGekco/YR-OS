// The voxel file readers (wave 14b, upper range): the .vpl palette class
// (its blocks, its file, the shade table and the color match), the start-up
// loader into the voxel palette, and VoxLib's .vxl reader. Expected values
// by hand from the disassembly; the default scales and the shade entries
// from a small Python model of the chopped arithmetic (exact fractions,
// chopped to floats).
// VERIFIES 0x758950
// VERIFIES 0x7589C0
// VERIFIES 0x758A30
// VERIFIES 0x758B70
// VERIFIES 0x758EA0
// VERIFIES 0x753B70
// VERIFIES 0x755CD0
// VERIFIES 0x755D60
// VERIFIES 0x755DB0
#include "file/ccfileclass.h"
#include "graphics/voxeldraw.h"
#include "graphics/voxelpalette.h"
#include "graphics/voxlib.h"

#include <cstdint>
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
	int Seek(int offset, FileSeekMode mode) override
	{
		++Seeks;
		LastSeekOffset = offset;
		LastSeekMode = mode;
		Position = (mode == FileSeekMode::End ? static_cast<int>(Bytes.size()) : mode == FileSeekMode::Current ? Position : 0)
			+ offset;
		return Position;
	}
	void Close() override { ++Closes; }

	std::vector<unsigned char> Bytes;
	int Position = 0;
	bool Openable = true;
	int Opens = 0;
	FileAccessMode OpenedFor = FileAccessMode::None;
	int Reads = 0;
	int Seeks = 0;
	int LastSeekOffset = 0;
	FileSeekMode LastSeekMode = FileSeekMode::Set;
	int Closes = 0;
};

void Put32(std::vector<unsigned char> & to, std::uint32_t value)
{
	for (int i = 0; i < 4; ++i) {
		to.push_back(static_cast<unsigned char>(value >> (8 * i)));
	}
}

void PutFloat(std::vector<unsigned char> & to, float value)
{
	std::uint32_t bits;
	std::memcpy(&bits, &value, sizeof bits);
	Put32(to, bits);
}

std::uint32_t Bits(float value)
{
	std::uint32_t bits;
	std::memcpy(&bits, &value, sizeof bits);
	return bits;
}

// Color i is the gray (i, i, i).
void GrayPalette(unsigned char * palette)
{
	for (int i = 0; i < 256; ++i) {
		palette[i * 3] = palette[i * 3 + 1] = palette[i * 3 + 2] = static_cast<unsigned char>(i);
	}
}

void TestBlocks()
{
	{
		VoxelPalette own(nullptr, nullptr);
		Check("blocks: its own", own.Palette != nullptr && own.Remap != nullptr && own.OwnsPalette == 1
			&& own.OwnsRemap == 1);
	}
	unsigned char palette[0x300];
	unsigned char remap[0x8000];
	{
		VoxelPalette given(palette, remap);
		Check("blocks: given", given.Palette == palette && given.Remap == remap && given.OwnsPalette == 0
			&& given.OwnsRemap == 0);
	}
	{
		VoxelPalette mixed(palette, nullptr);
		Check("blocks: one given, one made", mixed.Palette == palette && mixed.OwnsPalette == 0
			&& mixed.Remap != nullptr && mixed.OwnsRemap == 1);
	}
}

void TestClosest()
{
	VoxelPalette palette(nullptr, nullptr);
	GrayPalette(palette.Palette);
	palette.First = 128;
	palette.Last = 143;
	Check("closest: outside the range", palette.ClosestColor(60.0f, 60.0f, 60.0f, false) == 60);
	Check("closest: inside", palette.ClosestColor(130.2f, 130.2f, 130.2f, true) == 130);
	Check("closest: kept to the range", palette.ClosestColor(60.0f, 60.0f, 60.0f, true) == 128);
	Check("closest: kept out of it", palette.ClosestColor(135.0f, 135.0f, 135.0f, false) == 127);
	Check("closest: the first of equal ones", palette.ClosestColor(135.5f, 135.5f, 135.5f, false) == 127);
	Check("closest: nothing near, in range: First", palette.ClosestColor(1000.0f, 1000.0f, 1000.0f, true) == 128);
	Check("closest: nothing near, outside: 1", palette.ClosestColor(-1000.0f, -1000.0f, -1000.0f, false) == 1);
	Check("closest: color 0 never", palette.ClosestColor(0.0f, 0.0f, 0.0f, false) == 1);
	// Per component: (10, 20, 30) is nearer (12, 20, 30) than (10, 23, 30).
	palette.Palette[5 * 3] = 12;
	palette.Palette[5 * 3 + 1] = 20;
	palette.Palette[5 * 3 + 2] = 30;
	palette.Palette[6 * 3] = 10;
	palette.Palette[6 * 3 + 1] = 23;
	palette.Palette[6 * 3 + 2] = 30;
	Check("closest: the squared distance", palette.ClosestColor(10.0f, 20.0f, 30.0f, false) == 5);
}

void TestRemap()
{
	VoxelPalette palette(nullptr, nullptr);
	GrayPalette(palette.Palette);
	palette.First = 128;
	palette.Last = 143;
	std::memset(palette.Remap, 0xEE, VoxelPalette::RemapBytes);
	palette.BuildRemap(nullptr, 0);
	Check("remap: 32 rows", palette.Count == 32);
	// 0.6f; 0.0625 * 0.8f + 0.6f chopped (0.65000004 to nearest); 1.0 + 0.4f
	// chopped; (15 + 31) * 0.0625 + 0.4f chopped (3.2750001 to nearest).
	Check("remap: scale 0", Bits(VoxelPalette::DefaultScales[0]) == 0x3F19999A);
	Check("remap: scale 1 chopped", Bits(VoxelPalette::DefaultScales[1]) == 0x3F266666);
	Check("remap: scale 15", Bits(VoxelPalette::DefaultScales[15]) == 0x3FACCCCD);
	Check("remap: scale 16", Bits(VoxelPalette::DefaultScales[16]) == 0x3FB33333);
	Check("remap: scale 17", Bits(VoxelPalette::DefaultScales[17]) == 0x3FC33333);
	Check("remap: scale 31 chopped", Bits(VoxelPalette::DefaultScales[31]) == 0x40519999);
	auto at = [&](int row, int color) { return palette.Remap[row * 256 + color]; };
	Check("remap: color 0 left alone", at(0, 0) == 0xEE && at(31, 0) == 0xEE);
	Check("remap: 100 at 0.6", at(0, 100) == 60);
	Check("remap: 130 (in range) at 0.6, kept to the range", at(0, 130) == 128);
	Check("remap: 100 at 0.65 (64.99999)", at(1, 100) == 65);
	Check("remap: 100 at 1.4 (139.99998), kept out of the range", at(16, 100) == 144);
	Check("remap: 200 at 1.4, capped", at(16, 200) == 255);
	Check("remap: 50 at 3.275 (163.75)", at(31, 50) == 164);
	Check("remap: 250 at 1.35 not capped (337.5)", at(15, 250) == 255);
	Check("remap: 1 at 0.85", at(5, 1) == 1);
	Check("remap: 143 at 2.0, capped, in range", at(20, 143) == 143);

	// Given scales: Count from the caller, the defaults untouched.
	float scales[32];
	for (float & s : scales) {
		s = 1.0f;
	}
	scales[3] = 0.5f;
	float const before = VoxelPalette::DefaultScales[2];
	VoxelPalette::DefaultScales[2] = 9.0f;
	palette.BuildRemap(scales, 5);
	Check("remap given: the count", palette.Count == 5);
	Check("remap given: the defaults untouched", VoxelPalette::DefaultScales[2] == 9.0f);
	Check("remap given: row 2 at 1", at(2, 50) == 50 && at(2, 135) == 135);
	Check("remap given: row 3 at 0.5", at(3, 50) == 25);
	Check("remap given: all 32 rows", at(31, 77) == 77);
	VoxelPalette::DefaultScales[2] = before;
	// Null scales with a count, or scales with none: the defaults.
	palette.BuildRemap(nullptr, 7);
	Check("remap: null scales, the defaults", palette.Count == 32 && at(0, 100) == 60);
	palette.BuildRemap(scales, 0);
	Check("remap: no count, the defaults", palette.Count == 32 && at(3, 50) != 25);
}

std::vector<unsigned char> VplFile(int first, int last, int count, int unknown)
{
	std::vector<unsigned char> bytes;
	Put32(bytes, static_cast<std::uint32_t>(first));
	Put32(bytes, static_cast<std::uint32_t>(last));
	Put32(bytes, static_cast<std::uint32_t>(count));
	Put32(bytes, static_cast<std::uint32_t>(unknown));
	for (int i = 0; i < 0x300; ++i) {
		bytes.push_back(static_cast<unsigned char>(i * 7));
	}
	for (int i = 0; i < count * 256; ++i) {
		bytes.push_back(static_cast<unsigned char>(i % 251));
	}
	return bytes;
}

void TestRead()
{
	VoxelPalette palette(nullptr, nullptr);
	{
		MemFile file;
		file.Bytes = VplFile(16, 31, 2, 9);
		bool const failed = palette.Read(&file);
		Check("read: worked", !failed && file.Opens == 1 && file.OpenedFor == FileAccessMode::Read
			&& file.Closes == 1);
		Check("read: the header", palette.First == 16 && palette.Last == 31 && palette.Count == 2
			&& palette.Unknown == 9);
		Check("read: the palette", palette.Palette[0] == 0 && palette.Palette[1] == 7
			&& palette.Palette[0x2FF] == static_cast<unsigned char>(0x2FF * 7));
		Check("read: the rows", palette.Remap[0] == 0 && palette.Remap[300] == 300 % 251
			&& palette.Remap[511] == 511 % 251);
	}
	{
		MemFile file;
		file.Bytes = VplFile(16, 31, 2, 9);
		file.Bytes.pop_back();
		Check("read: a short shade table fails", palette.Read(&file) && file.Closes == 1);
	}
	{
		MemFile file;
		file.Bytes = VplFile(1, 2, 0, 0);
		file.Bytes.resize(0x10 + 0x2FF);
		Check("read: a short palette fails", palette.Read(&file) && file.Closes == 1);
		file.Bytes.resize(0xF);
		file.Position = 0;
		Check("read: a short header fails", palette.Read(&file));
	}
	{
		MemFile file;
		file.Openable = false;
		Check("read: not opened fails, closed anyway", palette.Read(&file) && file.Closes == 1 && file.Reads == 0);
	}
	{
		// More rows than its own table holds (128): the rest read and
		// dropped.
		MemFile file;
		file.Bytes = VplFile(0, 0, 130, 0);
		Check("read: 130 rows", !palette.Read(&file) && palette.Count == 130
			&& file.Position == static_cast<int>(file.Bytes.size()));
		Check("read: the table's 128 rows", palette.Remap[0x7FFF] == 0x7FFF % 251);
		file.Bytes.pop_back();
		file.Position = 0;
		Check("read: 130 rows, one byte short", palette.Read(&file));
	}
}

void TestLoad()
{
	MemFile file;
	file.Bytes = VplFile(3, 4, 1, 77);
	VoxelDraw::Remap[0][5] = 0xAA;
	Check("load: worked", !VoxelDraw::LoadPalette(&file));
	Check("load: into the voxel palette", VoxelDraw::Palette[0][1] == 7 && VoxelDraw::Palette[255][2] == static_cast<unsigned char>(0x2FF * 7));
	Check("load: into the shade table", VoxelDraw::Remap[0][5] == 5 && VoxelDraw::Remap[0][255] == 255 % 251);
	Check("load: the header kept", VoxelDraw::RemapFirst == 3 && VoxelDraw::RemapLast == 4
		&& VoxelDraw::RemapCount == 1 && VoxelDraw::RemapUnknown == 77);
	// More rows than the voxel shade table holds (32): the rest dropped,
	// the globals after it untouched.
	MemFile more;
	more.Bytes = VplFile(3, 4, 33, 77);
	Check("load: 33 rows", !VoxelDraw::LoadPalette(&more) && VoxelDraw::RemapCount == 33
		&& more.Position == static_cast<int>(more.Bytes.size()) && VoxelDraw::Remap[31][255] == (32 * 256 - 1) % 251);
	MemFile none;
	none.Openable = false;
	Check("load: failed", VoxelDraw::LoadPalette(&none) && VoxelDraw::RemapFirst == 0 && VoxelDraw::RemapCount == 0);
}

// A .vxl with two sections, five body bytes and `palettes` palettes.
std::vector<unsigned char> VxlFile(int palettes)
{
	std::vector<unsigned char> bytes;
	char const name[16] = "Voxel Animation";
	bytes.insert(bytes.end(), name, name + 16);
	Put32(bytes, static_cast<std::uint32_t>(palettes));
	Put32(bytes, 2); // headers
	Put32(bytes, 2); // tailers
	Put32(bytes, 5); // body
	for (int p = 0; p < palettes; ++p) {
		bytes.push_back(static_cast<unsigned char>(0x10 + p)); // start
		bytes.push_back(0x1F);                                  // end
		for (int i = 0; i < 0x300; ++i) {
			bytes.push_back(static_cast<unsigned char>(p == 0 ? i / 3 : 0x55));
		}
	}
	for (int h = 0; h < 2; ++h) {
		for (int i = 0; i < 16; ++i) {
			bytes.push_back('A');
		}
		Put32(bytes, static_cast<std::uint32_t>(h));
		Put32(bytes, static_cast<std::uint32_t>(7 + h));
		Put32(bytes, 0xAABBCC55u + static_cast<std::uint32_t>(h));
	}
	for (int i = 0; i < 5; ++i) {
		bytes.push_back(static_cast<unsigned char>(0xB0 + i));
	}
	for (int t = 0; t < 2; ++t) {
		Put32(bytes, static_cast<std::uint32_t>(t * 100));     // span starts
		Put32(bytes, static_cast<std::uint32_t>(t * 100 + 4)); // span ends
		Put32(bytes, 0xFFFFFFFFu);                              // span data
		PutFloat(bytes, 0.083333f * static_cast<float>(t + 1));
		for (int m = 0; m < 12; ++m) {
			PutFloat(bytes, static_cast<float>(m + 10 * t));
		}
		PutFloat(bytes, -1.0f); // minimum
		PutFloat(bytes, -2.0f);
		PutFloat(bytes, -3.0f);
		PutFloat(bytes, 1.0f); // maximum
		PutFloat(bytes, 2.0f);
		PutFloat(bytes, 3.5f + static_cast<float>(t));
		bytes.push_back(static_cast<unsigned char>(10 + t));
		bytes.push_back(20);
		bytes.push_back(30);
		bytes.push_back(static_cast<unsigned char>(2 + 2 * t));
	}
	return bytes;
}

bool Is(Vector3D<float> const & v, float x, float y, float z)
{
	return v.X == x && v.Y == y && v.Z == z;
}

void TestVoxLib()
{
	{
		MemFile file;
		file.Bytes = VxlFile(1);
		std::memset(VoxelDraw::Palette, 0, sizeof VoxelDraw::Palette);
		VoxLib lib(&file, false);
		Check("vxl: read", !lib.Initialized && file.Closes == 1 && file.OpenedFor == FileAccessMode::Read);
		Check("vxl: the counts", lib.CountHeaders == 2 && lib.CountTailers == 2 && lib.TotalSize == 5);
		Check("vxl: the palette skipped, 770 bytes", file.Seeks == 1 && file.LastSeekOffset == 770
			&& file.LastSeekMode == FileSeekMode::Current && VoxelDraw::Palette[255][0] == 0);
		Check("vxl: the headers", lib.HeaderData[0].limb_number == 0 && lib.HeaderData[1].limb_number == 1
			&& lib.HeaderData[0].unk1 == 7 && lib.HeaderData[1].unk1 == 8 && lib.HeaderData[0].unk2 == 0x55
			&& lib.HeaderData[1].unk2 == 0x56);
		Check("vxl: the body", lib.BodyData[0] == 0xB0 && lib.BodyData[4] == 0xB4);
		VoxelSectionTailer const & first = lib.TailerData[0];
		VoxelSectionTailer const & second = lib.TailerData[1];
		Check("vxl: the span offsets stay offsets", first.span_start_off == 0 && first.span_end_off == 4
			&& first.span_data_off == -1 && second.span_start_off == 100 && second.span_end_off == 104);
		Check("vxl: the scale", first.HVAMultiplier == 0.083333f && second.HVAMultiplier == 0.083333f * 2.0f);
		Check("vxl: the matrix", first.TransformationMatrix.row[0][0] == 0.0f
			&& first.TransformationMatrix.row[2][3] == 11.0f && second.TransformationMatrix.row[1][2] == 16.0f);
		Check("vxl: the sizes", first.size_X == 10 && second.size_X == 11 && first.size_Y == 20 && first.size_Z == 30
			&& first.NormalsMode == 2 && second.NormalsMode == 4);
		Check("vxl: corners 0-3 (z min)", Is(first.Bounds[0], 1, 2, -3) && Is(first.Bounds[1], 1, -2, -3)
			&& Is(first.Bounds[2], -1, -2, -3) && Is(first.Bounds[3], -1, 2, -3));
		Check("vxl: corners 4-7 (z max)", Is(first.Bounds[4], 1, 2, 3.5f) && Is(first.Bounds[5], 1, -2, 3.5f)
			&& Is(first.Bounds[6], -1, -2, 3.5f) && Is(first.Bounds[7], -1, 2, 3.5f));
		Check("vxl: second's z max", Is(second.Bounds[4], 1, 2, 4.5f));
		Check("vxl: the whole file", file.Position == static_cast<int>(file.Bytes.size()));
		// Read again: the old blocks are freed first, new ones made.
		file.Position = 0;
		Check("vxl: read again", lib.ReadFile(&file, false) && lib.BodyData[2] == 0xB2);
		// Clear (0x755D60).
		lib.Clear();
		Check("clear: forgotten", lib.HeaderData == nullptr && lib.TailerData == nullptr && lib.BodyData == nullptr);
		lib.Clear();
	}
	{
		// The palette read: into the voxel palette, the range kept by the
		// remap built from it.
		MemFile file;
		file.Bytes = VxlFile(1);
		std::memset(VoxelDraw::Remap, 0xEE, sizeof VoxelDraw::Remap);
		VoxLib lib(&file, true);
		Check("vxl palette: read", !lib.Initialized && file.Seeks == 0
			&& file.Position == static_cast<int>(file.Bytes.size()));
		Check("vxl palette: the colors", VoxelDraw::Palette[0][0] == 0 && VoxelDraw::Palette[1][2] == 1
			&& VoxelDraw::Palette[255][1] == 255);
		// Gray palette, range 16..31: 100 at 0.6 = 60; 20 (in range) at 0.6
		// = 12, kept to the range: 16. Color 0 left alone.
		Check("vxl palette: the remap", VoxelDraw::Remap[0][100] == 60 && VoxelDraw::Remap[0][20] == 16
			&& VoxelDraw::Remap[0][0] == 0xEE && VoxelDraw::Remap[16][200] == 255);
		Check("vxl palette: the body after it", lib.BodyData[0] == 0xB0 && lib.TailerData[1].size_X == 11);
	}
	{
		// Two palettes: the second skipped 768 bytes, two short of it, so
		// everything after is read two bytes early (the first header's
		// number from the last two name bytes and its own two).
		MemFile file;
		file.Bytes = VxlFile(2);
		VoxLib lib(&file, true);
		Check("vxl two palettes: seek 768", file.Seeks == 1 && file.LastSeekOffset == 768);
		Check("vxl two palettes: off by two", !lib.Initialized && lib.HeaderData[0].limb_number == 0x4141
			&& file.Position == static_cast<int>(file.Bytes.size()) - 2);
	}
	{
		MemFile file;
		file.Bytes = VxlFile(2);
		VoxLib lib(&file, false);
		Check("vxl two palettes skipped: 1540", !lib.Initialized && file.LastSeekOffset == 1540);
	}
	{
		MemFile file;
		file.Openable = false;
		VoxLib lib(&file, false);
		Check("vxl: not opened", lib.Initialized && file.Closes == 0 && lib.HeaderData == nullptr);
	}
	{
		// Short in each part: everything freed, the file closed.
		std::vector<unsigned char> const whole = VxlFile(1);
		int const headersAt = 0x20 + 770;
		int const bodyAt = headersAt + 2 * 0x1C;
		int const tailersAt = bodyAt + 5;
		int const cuts[] = {0x20 + 1, headersAt + 0x1C + 3, bodyAt + 4, tailersAt + 0x5C + 0x5B};
		for (int cut : cuts) {
			MemFile file;
			file.Bytes.assign(whole.begin(), whole.begin() + cut);
			VoxLib lib(&file, cut == 0x20 + 1);
			char what[64];
			std::snprintf(what, sizeof what, "vxl: cut at %d", cut);
			Check(what, lib.Initialized && lib.HeaderData == nullptr && lib.TailerData == nullptr
				&& lib.BodyData == nullptr && file.Closes == 1 && lib.CountTailers == 2);
		}
	}
	{
		// No sections: nothing to read after the body.
		std::vector<unsigned char> bytes;
		bytes.resize(0x20, 0);
		bytes[0x1C] = 2; // body
		bytes.push_back(1);
		bytes.push_back(2);
		MemFile file;
		file.Bytes = bytes;
		VoxLib lib(&file, false);
		Check("vxl: empty", !lib.Initialized && lib.CountHeaders == 0 && lib.HeaderData != nullptr
			&& lib.BodyData[1] == 2 && file.LastSeekOffset == 0);
	}
}

} // namespace

int main()
{
	TestBlocks();
	TestClosest();
	TestRemap();
	TestRead();
	TestLoad();
	TestVoxLib();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
