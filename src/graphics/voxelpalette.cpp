#include "graphics/voxelpalette.h"

#include "file/fileclass.h"
#include "graphics/voxeldraw.h"
#include "runtime/fpu.h"

#include <new>
#include <vector>

float VoxelPalette::DefaultScales[32] = {};

namespace VoxelDraw {

int RemapFirst = 0;
int RemapLast = 0;
int RemapCount = 0;
int RemapUnknown = 0;

} // namespace VoxelDraw

// gamemd 0x758950 VoxelPalette::VoxelPalette(unsigned char *, unsigned char *) (?)
VoxelPalette::VoxelPalette(unsigned char * palette, unsigned char * remap)
{
	if (palette == nullptr) {
		Palette = static_cast<unsigned char *>(::operator new(PaletteBytes));
		OwnsPalette = 1;
	} else {
		Palette = palette;
		OwnsPalette = 0;
	}
	if (remap == nullptr) {
		Remap = static_cast<unsigned char *>(::operator new(RemapBytes));
		OwnsRemap = 1;
	} else {
		Remap = remap;
		OwnsRemap = 0;
	}
}

// gamemd 0x7589C0 VoxelPalette::~VoxelPalette() (?)
VoxelPalette::~VoxelPalette()
{
	if (OwnsPalette != 0) {
		::operator delete(Palette);
	}
	if (OwnsRemap != 0) {
		::operator delete(Remap);
	}
}

// gamemd 0x7589F0 VoxelPalette::ReadPalette(FileClass *) (?)
bool VoxelPalette::ReadPalette(FileClass * file)
{
	file->Open(FileAccessMode::Read); // slot 7 (+0x1C), the answer dropped
	bool const failed = file->ReadBytes(Palette, PaletteBytes) != PaletteBytes; // +0x10; slot 9 (+0x24)
	file->Close(); // slot 13 (+0x34)
	return failed;
}

// gamemd 0x758AD0 VoxelPalette::Write(FileClass *) const (?)
bool VoxelPalette::Write(FileClass * file) const
{
	bool failed = true;
	if (file->Open(FileAccessMode::Write)) { // slot 7 (+0x1C)
		int const header[4] = {First, Last, Count, Unknown};
		if (file->WriteBytes(header, 0x10) == 0x10 // slot 12 (+0x30)
			&& file->WriteBytes(Palette, PaletteBytes) == PaletteBytes) {
			// Count << 8 bytes of the shade table. The original writes them
			// all from it, reading past the table for a Count above its
			// rows (as Read fills past it); past the table zeros are
			// written here, so the count written is the same.
			int const capacity = OwnsRemap != 0 ? RemapBytes : static_cast<int>(sizeof VoxelDraw::Remap);
			int const bytes = static_cast<int>(static_cast<unsigned>(Count) << 8);
			int written = 0;
			if (bytes <= capacity) {
				written = file->WriteBytes(Remap, bytes);
			} else {
				written = file->WriteBytes(Remap, capacity);
				if (written == capacity) {
					std::vector<unsigned char> const rest(static_cast<std::size_t>(bytes - capacity));
					written += file->WriteBytes(rest.data(), bytes - capacity);
				}
			}
			failed = written != bytes;
		}
	}
	file->Close(); // slot 13 (+0x34)
	return failed;
}

// gamemd 0x758A30 VoxelPalette::Read(FileClass *) (?)
bool VoxelPalette::Read(FileClass * file)
{
	bool failed = true;
	// The file is closed even when it would not open.
	if (file->Open(FileAccessMode::Read)) {
		int header[4] = {};
		if (file->ReadBytes(header, 0x10) == 0x10) {
			First = header[0];
			Last = header[1];
			Count = header[2];
			Unknown = header[3];
			if (file->ReadBytes(Palette, PaletteBytes) == PaletteBytes) {
				// Count << 8 bytes into the shade table. The original reads
				// them all into it: past the 0x8000 bytes of a table of its
				// own for a Count above 128, past the voxel shade table (32
				// rows, the only table given to it) into the globals after
				// it for a Count above 32. The rest is read and dropped
				// here, so the count read (and what follows in the file)
				// is the same.
				int const capacity = OwnsRemap != 0 ? RemapBytes : static_cast<int>(sizeof VoxelDraw::Remap);
				int const bytes = static_cast<int>(static_cast<unsigned>(Count) << 8);
				int read = 0;
				if (bytes <= capacity) {
					read = file->ReadBytes(Remap, bytes);
				} else {
					read = file->ReadBytes(Remap, capacity);
					if (read == capacity) {
						std::vector<unsigned char> rest(static_cast<std::size_t>(bytes - capacity));
						read += file->ReadBytes(rest.data(), bytes - capacity);
					}
				}
				failed = read != bytes;
			}
		}
	}
	file->Close();
	return failed;
}

namespace {

// fild of a byte times a float, rounded to a float by fstps (53-bit
// precision, chop): the product is exact in 53 bits.
float Scaled(unsigned char component, float scale)
{
	return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(component), static_cast<double>(scale)));
}

} // namespace

// gamemd 0x758B70 VoxelPalette::BuildRemap(float const *, int) (?)
void VoxelPalette::BuildRemap(float const * scales, int count)
{
	if (scales != nullptr && count != 0) {
		Count = count;
	} else {
		Count = 32;
		// i * 0.0625f * 0.8f + 0.6f, then ((i - 16) + i) * 0.0625f + 0.4f,
		// each sum chopped to a float.
		for (int i = 0; i < 16; ++i) {
			double const step = FPU::Chop_Multiply(static_cast<double>(i), 0.0625f);
			double const scaled = FPU::Chop_Multiply(step, 0.8f);
			DefaultScales[i] = FPU::Chop_To_Float(FPU::Chop_Add(scaled, 0.6f));
		}
		for (int i = 16; i < 32; ++i) {
			double const sum = static_cast<double>(i - 16) + static_cast<double>(i);
			double const step = FPU::Chop_Multiply(sum, 0.0625f);
			DefaultScales[i] = FPU::Chop_To_Float(FPU::Chop_Add(step, 0.4f));
		}
		scales = DefaultScales;
	}
	// Color 0 of each row is never written.
	for (int row = 0; row < 16; ++row) {
		float const scale = scales[row];
		for (int color = 1; color < 256; ++color) {
			bool const inRange = color >= First && color <= Last;
			unsigned char const * const rgb = Palette + color * 3;
			Remap[(row << 8) | color] =
				ClosestColor(Scaled(rgb[0], scale), Scaled(rgb[1], scale), Scaled(rgb[2], scale), inRange);
		}
	}
	// The brighter rows: a component above 255 is 255. (The third is
	// compared before its rounding to a float; the outcome is the same.)
	for (int row = 16; row < 32; ++row) {
		float const scale = scales[row];
		for (int color = 1; color < 256; ++color) {
			bool const inRange = color >= First && color <= Last;
			unsigned char const * const rgb = Palette + color * 3;
			float r = Scaled(rgb[0], scale);
			float g = Scaled(rgb[1], scale);
			float b = Scaled(rgb[2], scale);
			if (r > 255.0f) {
				r = 255.0f;
			}
			if (g > 255.0f) {
				g = 255.0f;
			}
			if (b > 255.0f) {
				b = 255.0f;
			}
			Remap[(row << 8) | color] = ClosestColor(r, g, b, inRange);
		}
	}
}

// gamemd 0x758EA0 VoxelPalette::ClosestColor(float, float, float, bool) const (?)
unsigned char VoxelPalette::ClosestColor(float r, float g, float b, bool inRange) const
{
	int best = inRange ? First : 1;
	float bestDistance = 100000.0f;
	for (int color = 1; color < 256; ++color) {
		bool const inside = color >= First && color <= Last;
		if (inside != inRange) {
			continue;
		}
		unsigned char const * const rgb = Palette + color * 3;
		double const dr = FPU::Chop_Subtract(r, rgb[0]);
		double const dg = FPU::Chop_Subtract(g, rgb[1]);
		double const db = FPU::Chop_Subtract(b, rgb[2]);
		// db * db + dg * dg, then + dr * dr, at 53 bits with chop.
		double const distance =
			FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(db, db), FPU::Chop_Multiply(dg, dg)), FPU::Chop_Multiply(dr, dr));
		// fcom's "below" flag, which an unordered compare sets as well.
		if (!(distance >= bestDistance)) {
			bestDistance = FPU::Chop_To_Float(distance);
			best = color;
		}
	}
	return static_cast<unsigned char>(best);
}

// gamemd 0x758E10 VoxelPalette::ClosestColorOfAll(float, float, float) const (?)
unsigned char VoxelPalette::ClosestColorOfAll(float r, float g, float b) const
{
	int best = 0;
	float bestDistance = 100000.0f; // 0x47C35000
	for (int color = 0; color < 256; ++color) {
		unsigned char const * const rgb = Palette + color * 3; // +0x10
		double const dr = FPU::Chop_Subtract(r, rgb[0]);
		double const dg = FPU::Chop_Subtract(g, rgb[1]);
		double const db = FPU::Chop_Subtract(b, rgb[2]);
		// db * db + dg * dg, then + dr * dr, as ClosestColor has it.
		double const distance =
			FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(db, db), FPU::Chop_Multiply(dg, dg)), FPU::Chop_Multiply(dr, dr));
		if (!(distance >= bestDistance)) { // fcom's "below" (unordered too)
			bestDistance = FPU::Chop_To_Float(distance);
			best = color;
		}
	}
	return static_cast<unsigned char>(best);
}

namespace VoxelDraw {

// gamemd 0x753B70 VoxelDraw::LoadPalette(FileClass *) (?)
bool LoadPalette(FileClass * file)
{
	VoxelPalette palette(&Palette[0][0], &Remap[0][0]);
	bool const failed = palette.Read(file);
	// Copied whether or not the read worked (stack bytes in the original
	// when the header was not read; zero here).
	RemapFirst = palette.First;
	RemapLast = palette.Last;
	RemapCount = palette.Count;
	RemapUnknown = palette.Unknown;
	return failed;
}

} // namespace VoxelDraw
