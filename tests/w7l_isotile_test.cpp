// VERIFIES 0x547020 (IsometricTileTypeClass::LoadTileFile)
// VERIFIES 0x549E90 (IsometricTileTypeClass::BuildCellColors)
// VERIFIES 0x544C20 (IsometricTileTypeClass::HasCell)
// VERIFIES 0x544C80 (IsometricTileTypeClass::HasTileFile)
// VERIFIES 0x544CB0 (IsometricTileTypeClass::GetImage)
// VERIFIES 0x549E50 (IsometricTileTypeClass::GetCellColors)
//
// The tile files are small files written to the working directory and
// removed again. What the loader makes of them is worked out by hand from
// the pseudocode. The colour tables come from a small Python model of
// 0x549E90 that does the game's chopped x87 arithmetic in exact fractions
// (each product and sum cut toward zero to 53 bits, the step's share cut to
// a float, each channel truncated); three entries checked by hand, with the
// display at 5-6-5 (red down 3 up 11, green down 2 up 5, blue down 3):
//
//   cell 0, step 0, first colour (100, 50, 200): 12 << 11 | 12 << 5 | 25
//     = 0x6199.
//   cell 0, step 12: the share is the float just below 1 (0x3F7FFFFF), so
//     (100, 50, 200) toward (139, 69, 255) stops at (138, 68, 254):
//     17 << 11 | 17 << 5 | 31 = 0x8A3F; and the second colour (6, 255, 0)
//     toward (8, 255, 0) stops at red 7, which is nothing after the shift:
//     0x07E0 (a share of exactly 1 would give 0x0FE0).
//   cell 3, step 6, second colour (8, 16, 24) toward (11, 22, 33): the
//     share is the float just below 0.5, so (9, 18, 28): 1 << 11 | 4 << 5
//     | 3 = 0x0883.
#include "isotiletype/isometrictiletypeclass.h"

#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "runtime/fixes.h"

#include <cstddef>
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

void WriteFile(char const * name, std::vector<unsigned char> const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(bytes.data(), 1, bytes.size(), file);
	std::fclose(file);
}

void PutDword(std::vector<unsigned char> & bytes, std::size_t at, unsigned value)
{
	bytes[at] = static_cast<unsigned char>(value);
	bytes[at + 1] = static_cast<unsigned char>(value >> 8);
	bytes[at + 2] = static_cast<unsigned char>(value >> 16);
	bytes[at + 3] = static_cast<unsigned char>(value >> 24);
}

struct CellSpec
{
	int Y;
	int ExtraY;
	unsigned Flags;
	int LandKind;
	int RampKind;
	unsigned char First[3];
	unsigned char Second[3];
};

// A cell's 0x34 bytes of header at `at`.
void PutCell(std::vector<unsigned char> & bytes, std::size_t at, CellSpec const & cell)
{
	PutDword(bytes, at + 0x04, static_cast<unsigned>(cell.Y));
	PutDword(bytes, at + 0x18, static_cast<unsigned>(cell.ExtraY));
	PutDword(bytes, at + 0x24, cell.Flags);
	bytes[at + 0x29] = static_cast<unsigned char>(cell.LandKind);
	bytes[at + 0x2A] = static_cast<unsigned char>(cell.RampKind);
	for (int i = 0; i < 3; ++i) {
		bytes[at + 0x2B + static_cast<std::size_t>(i)] = cell.First[i];
		bytes[at + 0x2E + static_cast<std::size_t>(i)] = cell.Second[i];
	}
}

CellSpec const SpecA{7, 3, 1, 9, 0, {100, 50, 200}, {6, 255, 0}};
CellSpec const SpecC{0, 0, 0, 11, 5, {255, 128, 1}, {37, 91, 183}};
CellSpec const SpecD{-2, 0, 0, 14, -1, {0, 0, 0}, {8, 16, 24}};

// The main file: 2 by 2 cells of 60 by 30; cell 0 at 0x20, no cell 1, cell
// 2 at the odd offset 0x55, cell 3 at 0x8C. 0xC0 bytes.
std::vector<unsigned char> MainFile()
{
	std::vector<unsigned char> bytes(0xC0, 0);
	PutDword(bytes, 0x00, 2);
	PutDword(bytes, 0x04, 2);
	PutDword(bytes, 0x08, 60);
	PutDword(bytes, 0x0C, 30);
	PutDword(bytes, 0x10, 0x20);
	PutDword(bytes, 0x14, 0);
	PutDword(bytes, 0x18, 0x55);
	PutDword(bytes, 0x1C, 0x8C);
	PutCell(bytes, 0x20, SpecA);
	PutCell(bytes, 0x55, SpecC);
	PutCell(bytes, 0x8C, SpecD);
	return bytes;
}

// A file of one cell whose header starts at `offset`; 0x48 bytes, so the
// header fits from 0x14 and no later.
std::vector<unsigned char> OneCellFile(unsigned offset)
{
	std::vector<unsigned char> bytes(0x48, 0);
	PutDword(bytes, 0x00, 1);
	PutDword(bytes, 0x04, 1);
	PutDword(bytes, 0x08, 60);
	PutDword(bytes, 0x0C, 30);
	PutDword(bytes, 0x10, offset);
	return bytes;
}

// From the Python model (see the top of the file).
// (100, 50, 200) -> (139, 69, 255), (6, 255, 0) -> (8, 255, 0)
unsigned short const Colors0[26] = {
	0x6199, 0x07E0, 0x6199, 0x07E0, 0x69BA, 0x07E0, 0x69BA, 0x07E0,
	0x71DB, 0x07E0, 0x71DB, 0x07E0, 0x71DC, 0x07E0, 0x79FD, 0x07E0,
	0x79FD, 0x07E0, 0x821E, 0x07E0, 0x821E, 0x07E0, 0x821F, 0x07E0,
	0x8A3F, 0x07E0,
};
// (255, 128, 1) -> (255, 179, 1), (37, 91, 183) -> (51, 127, 255)
unsigned short const Colors2[26] = {
	0xFC00, 0x22D6, 0xFC20, 0x22F7, 0xFC40, 0x2318, 0xFC60, 0x2B19,
	0xFC80, 0x2B39, 0xFCA0, 0x2B5A, 0xFCC0, 0x2B7B, 0xFCE0, 0x2B7C,
	0xFD00, 0x2B9C, 0xFD20, 0x2BBD, 0xFD40, 0x33DE, 0xFD60, 0x33DF,
	0xFD80, 0x33FF,
};
// (0, 0, 0) -> (0, 0, 0), (8, 16, 24) -> (11, 22, 33)
unsigned short const Colors3[26] = {
	0x0000, 0x0883, 0x0000, 0x0883, 0x0000, 0x0883, 0x0000, 0x0883,
	0x0000, 0x0883, 0x0000, 0x0883, 0x0000, 0x0883, 0x0000, 0x0883,
	0x0000, 0x0883, 0x0000, 0x08A3, 0x0000, 0x08A3, 0x0000, 0x08A4,
	0x0000, 0x08A4,
};

bool Same(unsigned short const * block, unsigned short const * expected)
{
	return block != nullptr && std::memcmp(block, expected, 26 * sizeof(unsigned short)) == 0;
}

// Drops what a load left, so the next one starts from nothing.
void Forget(IsometricTileTypeClass & type)
{
	if (type.Image != nullptr) {
		::operator delete(type.Image);
		type.Image = nullptr;
	}
	type.ImageAllocated = false;
	type.BuildCellColors(); // without an image: frees the blocks, empties the vector
}

struct HandFile
{
	IsoTileFile Header;
	IsoTileCellImage * Cells[2];
};

} // namespace

int main()
{
	RulesToTheEnd(); // the static types die announcing themselves (wave 20a)
	int const savedShifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;

	std::remove("w7l_iso.tmp");
	std::remove("w7l_is2.tmp");

	static IsometricTileTypeClass type;
	std::strcpy(type.FileName, "w7l_iso.tmp");
	WriteFile("w7l_iso.tmp", MainFile());

	// LoadTileFile
	{
		Check("a new type has no colours and does not load on demand", type.CellColors.Count == 0 && !type.DemandLoad && type.Image == nullptr);
		int const size = type.LoadTileFile();
		Check("LoadTileFile: answers the file's size", size == 0xC0);
		Check("LoadTileFile: the file is the type's own image", type.Image != nullptr && type.ImageAllocated);
		Check("LoadTileFile: the low bytes of the counts", type.CellsAcross == 2 && type.CellsDown == 2);
		IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(type.Image);
		if (file != nullptr) {
			Check("LoadTileFile: the header", file->CellsAcross == 2 && file->CellsDown == 2 && file->CellWidth == 60 && file->CellHeight == 30);
			IsoTileCellImage const * const a = file->Cell(0);
			IsoTileCellImage const * const c = file->Cell(2);
			IsoTileCellImage const * const d = file->Cell(3);
			Check("LoadTileFile: an offset of 0 is no cell", file->Cell(1) == nullptr);
			Check("LoadTileFile: cell 0", a != nullptr && a->Y == 7 && a->ExtraY == 3 && a->Flags == 1 && a->LandKind == 9 && a->RampKind == 0
				&& a->FirstColor[0] == 100 && a->FirstColor[1] == 50 && a->FirstColor[2] == 200
				&& a->SecondColor[0] == 6 && a->SecondColor[1] == 255 && a->SecondColor[2] == 0);
			Check("LoadTileFile: cell 2, at an odd offset", c != nullptr && c->Y == 0 && c->Flags == 0 && c->LandKind == 11 && c->RampKind == 5
				&& c->FirstColor[0] == 255 && c->SecondColor[2] == 183);
			Check("LoadTileFile: cell 3", d != nullptr && d->Y == -2 && d->LandKind == 14 && d->RampKind == -1 && d->SecondColor[1] == 16);
			Check("LoadTileFile: the cells lie 0x35 and 0x37 bytes apart, as in the file", a != nullptr && c != nullptr && d != nullptr
				&& reinterpret_cast<char const *>(c) - reinterpret_cast<char const *>(a) == 0x35
				&& reinterpret_cast<char const *>(d) - reinterpret_cast<char const *>(c) == 0x37);
		}
		// What the readers make of it.
		int width = 0;
		int height = 0;
		Check("the loaded file: ground kinds", type.GetLandType(0) == LandType::Water && type.GetLandType(2) == LandType::Road && type.GetLandType(3) == LandType::Rough
			&& type.GetLandType(1) == LandType::Clear);
		Check("the loaded file: ramp kinds", type.GetRampKind(2) == 5 && type.GetRampKind(3) == -1 && type.GetRampKind(1) == 0);
		Check("the loaded file: cell 0 is 60 by 30 + 7 - 3", type.GetCellSize(0, &width, &height) && width == 60 && height == 34);

		// BuildCellColors, as the loader called it.
		Check("BuildCellColors: one entry per cell", type.CellColors.Count == 4);
		if (type.CellColors.Count == 4) {
			Check("BuildCellColors: no block for a cell the tile does not have", type.CellColors.Items[1] == nullptr);
			Check("BuildCellColors: cell 0", Same(type.CellColors.Items[0], Colors0));
			Check("BuildCellColors: cell 2", Same(type.CellColors.Items[2], Colors2));
			Check("BuildCellColors: cell 3", Same(type.CellColors.Items[3], Colors3));
			Check("BuildCellColors: the last step stops one short of the brightened colour",
				type.CellColors.Items[0] != nullptr && type.CellColors.Items[0][24] == 0x8A3F && type.CellColors.Items[0][25] == 0x07E0);
		}

		// Called again: the old entries go, the vector is not appended to.
		type.BuildCellColors();
		Check("BuildCellColors again: four entries, not eight", type.CellColors.Count == 4 && Same(type.CellColors.Items[3], Colors3));

		// The shift counts are masked to five bits, and the shift down is
		// a byte's: red down 35 is down 3, up 43 is up 11; green down 9
		// leaves nothing. (The model: 0x6019, 0, ..., 0x881F, 0.)
		Drawing::RedShiftLeft = 43;
		Drawing::RedShiftRight = 35;
		Drawing::GreenShiftRight = 9;
		type.BuildCellColors();
		{
			unsigned short const * const block = type.CellColors.Count == 4 ? type.CellColors.Items[0] : nullptr;
			Check("BuildCellColors: shift counts masked, a byte shifted down by 9 is gone",
				block != nullptr && block[0] == 0x6019 && block[1] == 0 && block[24] == 0x881F && block[25] == 0);
		}
		Drawing::RedShiftLeft = 11;
		Drawing::RedShiftRight = 3;
		Drawing::GreenShiftRight = 2;

		// A vector that cannot grow gets nothing.
		type.CellColors.CapacityIncrement = 0;
		type.BuildCellColors();
		Check("BuildCellColors: a vector that cannot grow stays empty", type.CellColors.Count == 0);
		type.CellColors.CapacityIncrement = 10;

		// A second load replaces the image and the colours: the file is
		// now a single cell with cell 3's colours.
		{
			std::vector<unsigned char> one = OneCellFile(0x14);
			PutCell(one, 0x14, SpecD);
			WriteFile("w7l_iso.tmp", one);
			Check("LoadTileFile again: the new file's size", type.LoadTileFile() == 0x48);
			IsoTileFile const * const again = reinterpret_cast<IsoTileFile const *>(type.Image);
			Check("LoadTileFile again: the new image", again != nullptr && again->CellsAcross == 1 && again->CellsDown == 1 && again->Cell(0) != nullptr
				&& again->Cell(0)->LandKind == 14 && type.CellsAcross == 1 && type.CellsDown == 1);
			Check("LoadTileFile again: the colours are the new file's", type.CellColors.Count == 1 && Same(type.CellColors.Items[0], Colors3));
		}

		// A cell whose header does not lie in the file: the executable
		// reads its header past the block (garbage); FIX IsoTileFileBounds
		// leaves no cell.
		if constexpr (Fixes::Enabled) {
			WriteFile("w7l_iso.tmp", OneCellFile(0x15));
			Check("LoadTileFile: a cell header past the file's end, size (fix)", type.LoadTileFile() == 0x48);
			IsoTileFile const * const past = reinterpret_cast<IsoTileFile const *>(type.Image);
			Check("LoadTileFile: a cell header past the file's end is no cell (fix)", past != nullptr && past->Cell(0) == nullptr
				&& type.CellColors.Count == 1 && type.CellColors.Items[0] == nullptr);
		}

		// A file without its header, or without its table: the executable
		// reads past its end (garbage); FIX IsoTileFileBounds leaves no
		// image.
		if constexpr (Fixes::Enabled) {
			WriteFile("w7l_iso.tmp", std::vector<unsigned char>(10, 3));
			Check("LoadTileFile: ten bytes, size (fix)", type.LoadTileFile() == 10);
			Check("LoadTileFile: ten bytes are no image (fix)", type.Image == nullptr && type.CellsAcross == 0
				&& type.CellsDown == 0 && type.CellColors.Count == 0);
			std::vector<unsigned char> shortTable(24, 0);
			PutDword(shortTable, 0x00, 3);
			PutDword(shortTable, 0x04, 3);
			WriteFile("w7l_iso.tmp", shortTable);
			Check("LoadTileFile: a table past the file's end, size (fix)", type.LoadTileFile() == 24);
			Check("LoadTileFile: a table past the file's end is no image (fix)", type.Image == nullptr
				&& type.CellsAcross == 3 && type.CellsDown == 3 && type.CellColors.Count == 0);
		}
		Forget(type);
	}

	// Counts above 255: only the low bytes go into the type, and only the
	// cells below their product get a pointer. 0x102 by 1 cells; the
	// table is 258 offsets, the one cell header lies behind it at 0x418.
	{
		static IsometricTileTypeClass wide;
		std::strcpy(wide.FileName, "w7l_is2.tmp");
		std::vector<unsigned char> bytes(0x418 + 0x34, 0);
		PutDword(bytes, 0x00, 0x102);
		PutDword(bytes, 0x04, 1);
		PutDword(bytes, 0x08, 60);
		PutDword(bytes, 0x0C, 30);
		PutDword(bytes, 0x10, 0x418);          // cell 0
		if constexpr (Fixes::Enabled) {
			// Cell 2, beyond 2 * 1, with an offset: the executable leaves the
			// offset as a pointer and reads a cell there (a fault); FIX
			// IsoTileFileBounds gives it no cell. Without Fixes its offset
			// is 0, a null pointer either way.
			PutDword(bytes, 0x10 + 4 * 2, 0x418);
		}
		PutCell(bytes, 0x418, SpecA);
		WriteFile("w7l_is2.tmp", bytes);
		Check("counts above 255: size", wide.LoadTileFile() == 0x418 + 0x34);
		Check("counts above 255: the type keeps the low bytes", wide.CellsAcross == 2 && wide.CellsDown == 1);
		IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(wide.Image);
		Check("counts above 255: the image keeps the counts", file != nullptr && file->CellsAcross == 0x102 && file->CellsDown == 1);
		Check("counts above 255: cell 0 is there, cell 2 is not", file != nullptr && file->Cell(0) != nullptr && file->Cell(0)->LandKind == 9
			&& file->Cell(1) == nullptr && file->Cell(2) == nullptr && file->Cell(257) == nullptr);
		Check("counts above 255: an entry per cell of the full count", wide.CellColors.Count == 258 && Same(wide.CellColors.Items[0], Colors0)
			&& wide.CellColors.Items[2] == nullptr && wide.CellColors.Items[257] == nullptr);
		Check("counts above 255: HasCell goes by the full count", wide.HasCell(0, false) && !wide.HasCell(257, false) && !wide.HasCell(258, false));
		Forget(wide);
		std::remove("w7l_is2.tmp");
	}

	// GetImage, HasTileFile, HasCell, GetCellColors: loading on demand.
	WriteFile("w7l_iso.tmp", MainFile());
	{
		ObjectTypeClass const * const base = &type;

		type.DemandLoad = false;
		Check("GetImage: no image and no loading on demand", base->GetImage() == nullptr && type.Image == nullptr);
		Check("HasTileFile: no image and no loading on demand", !type.HasTileFile() && type.Image == nullptr);
		Check("HasCell: no image and no loading on demand", !type.HasCell(0, true) && !type.HasCell(0, false) && type.Image == nullptr);
		if constexpr (Fixes::Enabled) {
			// No entries: the executable reads the empty list's first.
			Check("GetCellColors: no image and no loading on demand (fix)", type.GetCellColors(0, 0) == nullptr
				&& type.Image == nullptr);
		}

		type.DemandLoad = true;
		SHPStruct * const image = base->GetImage();
		Check("GetImage: slot 39 reads the file", image != nullptr && type.Image == image && type.ImageAllocated && type.CellColors.Count == 4);
		std::remove("w7l_iso.tmp");
		Check("GetImage: an image once had is answered without reading", base->GetImage() == image);
		Check("HasTileFile: with an image", type.HasTileFile() && type.Image == image);
		Check("HasCell: the cells of the file", type.HasCell(0, false) && !type.HasCell(1, false) && type.HasCell(2, true) && type.HasCell(3, false));
		Check("HasCell: at and past the count", !type.HasCell(4, true) && !type.HasCell(1000, false));

		// GetCellColors: the pair at a level.
		Check("GetCellColors: level 0 is the block's start", type.GetCellColors(0, 0) == type.CellColors.Items[0]);
		{
			unsigned short const * const pair = type.GetCellColors(2, 3);
			Check("GetCellColors: level 3 is two words per level on", pair == type.CellColors.Items[2] + 6 && pair != nullptr && pair[0] == 0xFC60 && pair[1] == 0x2B19);
			unsigned short const * const top = type.GetCellColors(3, 12);
			Check("GetCellColors: level 12 is the last pair", top == type.CellColors.Items[3] + 24 && top != nullptr && top[0] == 0 && top[1] == 0x08A4);
		}
		// The executable hands out the pointer whatever it points at; FIX
		// IsoTileCellColorsBound answers null outside a block.
		if constexpr (!Fixes::Enabled) {
			Check("GetCellColors: levels past 12 point behind the block", type.GetCellColors(0, 13) == type.CellColors.Items[0] + 26);
		} else {
			Check("GetCellColors: a cell the tile does not have (fix)", type.GetCellColors(1, 0) == nullptr);
			Check("GetCellColors: levels outside 0 to 12 (fix)", type.GetCellColors(0, 13) == nullptr
				&& type.GetCellColors(0, -1) == nullptr);
			Check("GetCellColors: entries outside the vector (fix)", type.GetCellColors(4, 0) == nullptr
				&& type.GetCellColors(-1, 0) == nullptr);
		}
		Forget(type);

		// Each of the other three reads the file when there is none.
		WriteFile("w7l_iso.tmp", MainFile());
		Check("HasTileFile: reads the file", type.HasTileFile() && type.Image != nullptr && type.CellColors.Count == 4);
		Forget(type);
		Check("HasCell: reads the file when asked to", type.HasCell(2, true) && type.Image != nullptr);
		Forget(type);
		// Quirk kept: the file is asked for through slot 39, which reads
		// it whatever `load` says.
		Check("HasCell: reads the file when not asked to", type.HasCell(2, false) && type.Image != nullptr);
		Forget(type);
		{
			unsigned short const * const pair = type.GetCellColors(0, 12);
			Check("GetCellColors: reads the file", type.Image != nullptr && pair != nullptr && pair[0] == 0x8A3F && pair[1] == 0x07E0);
		}
		Forget(type);
		type.DemandLoad = false;
		std::remove("w7l_iso.tmp");
	}

	// HasCell with an index below 0: the four slots before the table are
	// the header's ints (kept), and nothing before those (false here).
	{
		static IsometricTileTypeClass hand;
		static IsoTileCellImage picture{};
		static HandFile file{};
		file.Header.CellsAcross = 2;
		file.Header.CellsDown = 1;
		file.Header.CellWidth = 60;
		file.Header.CellHeight = 30;
		file.Cells[0] = nullptr;
		file.Cells[1] = &picture;
		hand.Image = reinterpret_cast<SHPStruct *>(&file);
		Check("HasCell: a file built by hand", !hand.HasCell(0, false) && hand.HasCell(1, false) && !hand.HasCell(2, false));
		Check("HasCell: -1 to -4 answer for the header's ints", hand.HasCell(-1, false) && hand.HasCell(-2, false) && hand.HasCell(-3, false) && hand.HasCell(-4, false));
		file.Header.CellHeight = 0;
		Check("HasCell: -1 with a cell height of 0", !hand.HasCell(-1, false) && hand.HasCell(-2, false));
		file.Header.CellWidth = 0;
		Check("HasCell: -2 with a cell width of 0", !hand.HasCell(-2, false) && hand.HasCell(-3, false));
		Check("HasCell: -5 and below", !hand.HasCell(-5, false) && !hand.HasCell(-1000, true));
		// The colours of a file built by hand: one entry per cell.
		picture.FirstColor[0] = 100;
		picture.FirstColor[1] = 50;
		picture.FirstColor[2] = 200;
		picture.SecondColor[0] = 6;
		picture.SecondColor[1] = 255;
		picture.SecondColor[2] = 0;
		hand.BuildCellColors();
		Check("BuildCellColors: from the image, not from a file", hand.CellColors.Count == 2 && hand.CellColors.Items[0] == nullptr && Same(hand.CellColors.Items[1], Colors0));
		hand.Image = nullptr;
		hand.BuildCellColors();
		Check("BuildCellColors: no image, no colours", hand.CellColors.Count == 0);
	}

	Drawing::RedShiftLeft = savedShifts[0];
	Drawing::RedShiftRight = savedShifts[1];
	Drawing::GreenShiftLeft = savedShifts[2];
	Drawing::GreenShiftRight = savedShifts[3];
	Drawing::BlueShiftLeft = savedShifts[4];
	Drawing::BlueShiftRight = savedShifts[5];
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
