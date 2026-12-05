#include "isotiletype/isometrictiletypeclass.h"

#include "cell/cellclass.h"  // LandType
#include "color/colorstruct.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <vector>

namespace {

// A little-endian 32-bit value of the file.
unsigned ReadDword(unsigned char const * bytes)
{
	return static_cast<unsigned>(bytes[0]) | static_cast<unsigned>(bytes[1]) << 8
		| static_cast<unsigned>(bytes[2]) << 16 | static_cast<unsigned>(bytes[3]) << 24;
}

// The pixel value of a colour as BuildCellColors packs it (inlined there,
// twice per step): each channel shifted down as a byte and then up, by the
// display's counts, and the sum cut to 16 bits. The counts are masked to
// five bits as the x86 does; a shift down by 8 or more leaves nothing of a
// byte.
unsigned short PixelOf(ColorStruct const & color)
{
	unsigned const blue = (static_cast<unsigned>(color.B) >> (Drawing::BlueShiftRight & 0x1F)) << (Drawing::BlueShiftLeft & 0x1F);
	unsigned const green = (static_cast<unsigned>(color.G) >> (Drawing::GreenShiftRight & 0x1F)) << (Drawing::GreenShiftLeft & 0x1F);
	unsigned const red = (static_cast<unsigned>(color.R) >> (Drawing::RedShiftRight & 0x1F)) << (Drawing::RedShiftLeft & 0x1F);
	return static_cast<unsigned short>(blue | green | red);
}

} // namespace

// gamemd 0x4E76E0 IsometricTileTypeClass::Array initializer (?)
// gamemd 0x4E7720 IsometricTileTypeClass::Array exit routine (?)
DynamicVectorClass<IsometricTileTypeClass *> IsometricTileTypeClass::Array;

// Made by the static initializer 0x543E70 (an empty list, increment 10).
// gamemd 0x543E70 IsometricTileTypeClass::TileInserts initializer (?)
// gamemd 0x543EB0 IsometricTileTypeClass::TileInserts exit routine (?)
DynamicVectorClass<IsometricTileTypeClass::TileInsertType *> IsometricTileTypeClass::TileInserts;

#include "object/pointerexpirednotification.h"

// gamemd 0x5447C0 IsometricTileTypeClass::IsometricTileTypeClass(int, int, int, char const *, bool)
// (YRpp also lists this address as TagTypeClass::TagTypeClass(char const*);
// the vtable written, 0x7ECC48, and the array joined are the tile type's.)
IsometricTileTypeClass::IsometricTileTypeClass(int arrayIndex, int minus65, int zero1, char const * name, bool unlisted)
	: ObjectTypeClass(name) // 0x5F7090
{
	ArrayIndex = arrayIndex;        // +0x294
	MarbleMadnessTile = 0xFFFF;     // +0x298
	NonMarbleMadnessTile = 0xFFFF;  // +0x29C
	unknown_2A0 = 0;                // +0x2A0
	// CellColors (+0x2A4): its vtable (0x7ECCEC), no items, IsInitialized
	// set, Count 0, CapacityIncrement 10: what its member initializers
	// give.
	TileOffset = Point2D{0, 0};     // +0x2CC
	ToSnowTheater = -1;             // +0x2C0
	ToTemperateTheater = -1;        // +0x2C4
	TileAnimIndex = -1;             // +0x2C8
	TileAttachesTo = -1;            // +0x2D4
	NextVariant = nullptr;          // +0x2BC
	TileZAdjust = 0;                // +0x2D8
	unknown_2DC = minus65 & 0xFF;   // +0x2DC
	Morphable = false;              // +0x2E0
	ShadowCaster = false;           // +0x2E1
	AllowToPlace = true;            // +0x2E2
	RequiredByRMG = false;          // +0x2E3
	CellsAcross = 0;                // +0x2E4
	CellsDown = 0;                  // +0x2E8
	unknown_2EC = zero1 & 0xFF;     // +0x2EC
	VariantCount = 1;               // +0x2F0
	DemandLoad = false;             // +0x2F4
	AllowBurrowing = true;          // +0x305
	AllowTiberium = false;          // +0x306
	unknown_308 = 0;                // +0x308
	// The four vtables (0x7ECC48, 0x7ECC2C, 0x7ECC24, 0x7ECC1C).

	// DynamicVectorClass::AddItem inlined twice (growth through slot 2):
	// the invalid-type notification list (0xB0F670), then Array unless
	// `unlisted` (the fifth argument's low byte).
	AbstractClass * const listener = this;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener);
	if (!unlisted) {
		IsometricTileTypeClass * const self = this;
		Array.AddItem(self); // 0xA8ED28
	}

	// strncpy of 0x30 characters into a stack buffer of 0x31 whose last
	// byte is then cleared, and the 0x31 bytes copied to Name. For a null
	// name only the buffer's first byte is cleared and the rest of the
	// copy is the stack's leftovers; here they are zero.
	char buffer[0x31] = {};
	if (name != nullptr) {
		std::strncpy(buffer, name, 0x30); // 0x7C91D0
		buffer[0x30] = 0;
	}
	std::memcpy(Name, buffer, sizeof buffer); // +0x64
	FileName[0] = 0;                // +0x2F5
	RadarInvisible = true;          // +0x22F
	Selectable = false;             // +0x230
	LegalTarget = false;            // +0x231
	Insignificant = true;           // +0x232
	Immune = true;                  // +0x233
	AllowCellContent = false;       // +0x235
}

// The destructor and, in the vtable (slot 8), its deleting variant
// (destructor, then the block when bit 0 of the argument is set).
// gamemd 0x544A70 IsometricTileTypeClass::~IsometricTileTypeClass()
// gamemd 0x54A170 IsometricTileTypeClass::~IsometricTileTypeClass() (deleting)
IsometricTileTypeClass::~IsometricTileTypeClass()
{
	// The four vtables (0x7ECC48, 0x7ECC2C, 0x7ECC24, 0x7ECC1C) first.
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// The next variant goes with this one: the field cleared, then its
	// deleting destructor (slot 8 with 1), which takes the rest of the
	// chain.
	if (NextVariant != nullptr) { // +0x2BC
		IsometricTileTypeClass * const next = NextVariant;
		NextVariant = nullptr;
		delete next;
	}
	// Array's search (its slot 4, an equality scan from the first) and
	// DynamicVectorClass::RemoveItem inlined (0xA8ED28).
	IsometricTileTypeClass * const self = this;
	int index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// The invalid-type notification list (0xB0F670) likewise.
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const listener = this;
	index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	// CellColors from its last place down: the block freed (operator
	// delete, 0x7C8B3D) unless null, the place removed (RemoveItem's body
	// inlined; the count read again each step).
	for (int i = CellColors.Count - 1; i >= 0; --i) { // +0x2B4
		if (CellColors.Items[i] != nullptr) { // +0x2A8
			::operator delete(CellColors.Items[i]);
		}
		CellColors.RemoveItem(i);
	}
	// CellColors' own destructor (inlined: its vtable 0x7ECD0C, the items
	// block freed when the list owns it, the words cleared), then
	// ObjectTypeClass::~ObjectTypeClass (0x5F7400).
}

// gamemd 0x544E30 IsometricTileTypeClass::Adjust_Tile_Index(int index) (?)
int IsometricTileTypeClass::Adjust_Tile_Index(int index)
{
	if (index == 0xFFFF) {
		return index;
	}
	int adjusted = index;
	for (int i = 0; i < TileInserts.Count; ++i) { // +0x10 (0xAA1088)
		TileInsertType const * const insert = TileInserts.Items[i]; // +0x04 (0xAA107C)
		if (insert->Position > index) {
			break;
		}
		adjusted += insert->Count;
	}
	return adjusted;
}

// The table's 16 ints as the executable holds them: 0, 8, 8, 8, 8, 10, 9,
// 3, 3, 2, 6, 1, 1, 0, 7, 3.
LandType const IsometricTileTypeClass::LandKinds[16] = {
	LandType::Clear, LandType::Ice, LandType::Ice, LandType::Ice, LandType::Ice, LandType::Tunnel,
	LandType::Railroad, LandType::Rock, LandType::Rock, LandType::Water, LandType::Beach, LandType::Road,
	LandType::Road, LandType::Clear, LandType::Rough, LandType::Rock,
};

// gamemd 0x544BE0 IsometricTileTypeClass::GetLandType(int) const (?)
LandType IsometricTileTypeClass::GetLandType(int subTile) const
{
	IsoTileFile const * const file = GetTileFile();
	if (file != nullptr) {
		IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
		if (cell != nullptr) {
			// The byte is signed and not checked: one outside 0..15 reads
			// the executable's data around the table. Such a kind is
			// Clear here.
			if (cell->LandKind < 0 || cell->LandKind > 15) {
				return LandType::Clear;
			}
			return LandKinds[cell->LandKind];
		}
	}
	return LandType::Clear;
}

// gamemd 0x5471B0 IsometricTileTypeClass::GetRampKind(int) const (?)
int IsometricTileTypeClass::GetRampKind(int subTile) const
{
	IsoTileFile const * const file = GetTileFile();
	if (file != nullptr) {
		IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
		if (cell != nullptr) {
			return cell->RampKind; // sign-extended
		}
	}
	return 0;
}

// gamemd 0x547150 IsometricTileTypeClass::GetCellSize(int, int*, int*) const (?)
bool IsometricTileTypeClass::GetCellSize(int subTile, int * width, int * height) const
{
	IsoTileFile const * const file = GetTileFile();
	if (file == nullptr) {
		return false;
	}
	IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
	*width = file->CellWidth;
	*height = file->CellHeight;
	if (cell != nullptr && (cell->Flags & 1) != 0) {
		*height = cell->Y - cell->ExtraY + file->CellHeight;
	}
	return true;
}

// gamemd 0x544CB0 IsometricTileTypeClass::GetImage() const
SHPStruct * IsometricTileTypeClass::GetImage() const
{
	if (Image == nullptr && DemandLoad) {
		const_cast<IsometricTileTypeClass *>(this)->LoadTileFile();
	}
	return Image;
}

// gamemd 0x547020 IsometricTileTypeClass::LoadTileFile() (?)
int IsometricTileTypeClass::LoadTileFile()
{
	// A name that fills the field has no terminator of its own: the
	// executable then reads on into the fields behind it (AllowBurrowing,
	// AllowTiberium, as here).
	char const * name = FileName; // +0x2F5
	char held[sizeof(FileName) + 1];
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileNameUnterminated: the executable takes a name that
		// fills the 16 bytes of FileName on into the fields behind it;
		// this ends it with the field.
		std::memcpy(held, FileName, sizeof(FileName));
		held[sizeof(FileName)] = '\0';
		name = held;
	}

	CCFileClass file(name);
	int const size = file.GetFileSize();
	if (Image != nullptr) {
		::operator delete(Image); // ImageAllocated is not asked
		Image = nullptr;
	}
	// The executable reads straight into its new block; bytes the read
	// does not deliver are whatever the heap held there (uninitialized
	// here).
	std::size_t const bytes = size > 0 ? static_cast<std::size_t>(size) : 0;
	std::unique_ptr<unsigned char[]> read(new unsigned char[bytes]); // uninitialized, as the heap's bytes
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileReadZeroed: the executable leaves the bytes a short
		// read does not deliver as the heap held them (garbage C++ cannot
		// reproduce, read as the header, the table and the cells); this
		// zeroes the block before the read.
		std::memset(read.get(), 0, bytes);
	}
	file.ReadBytes(read.get(), size);
	std::vector<unsigned char> raw(read.get(), read.get() + bytes);
	read.reset();
	ImageAllocated = true;

	if constexpr (Fixes::Enabled) {
		// FIX IsoTileFileBounds: the executable reads a file's header, its
		// table of offsets and its cells' headers wherever they lie, past
		// its block for a file that ends before them (garbage C++ cannot
		// reproduce, then pointers to wherever the offsets lead); this
		// leaves no image for a file shorter than its header (16 bytes) or
		// its table, or whose counts multiply to less than 0, and no cell
		// whose 0x34 bytes of header do not lie in the file.
		if (bytes < 0x10) {
			CellsAcross = 0;
			CellsDown = 0;
			BuildCellColors();
			return size;
		}
	}
	// Past the file the executable's block holds whatever the heap had:
	// uninitialized here (the header's and the table's words read there).
	auto const extend = [&raw](std::size_t need) {
		if (need > raw.size()) {
			std::unique_ptr<unsigned char[]> grown(new unsigned char[need]); // uninitialized, as the heap's bytes
			std::memcpy(grown.get(), raw.data(), raw.size());
			raw.assign(grown.get(), grown.get() + need);
		}
	};
	extend(0x10);
	CellsAcross = raw[0]; // the low byte only, of both
	CellsDown = raw[4];
	// The count every reader goes by: the product of the full counts.
	int const cells = static_cast<int>(ReadDword(&raw[4]) * ReadDword(&raw[0]));
	if constexpr (Fixes::Enabled) {
		if (cells < 0 || static_cast<std::size_t>(cells) > (bytes - 0x10) / 4) {
			BuildCellColors(); // FIX IsoTileFileBounds (the table outside the file)
			return size;
		}
	}
	extend(0x10 + 4 * static_cast<std::size_t>(cells)); // a negative product: a huge request, as in the executable

	// The block: the header, a host pointer per cell, the file as it is.
	std::size_t const tableBytes = static_cast<std::size_t>(cells) * sizeof(IsoTileCellImage *);
	unsigned char * const block = static_cast<unsigned char *>(::operator new(0x10 + tableBytes + bytes));
	std::memcpy(block, raw.data(), 0x10);
	unsigned char * const copy = block + 0x10 + tableBytes;
	std::memcpy(copy, raw.data(), bytes);
	IsoTileCellImage ** const table = reinterpret_cast<IsoTileCellImage **>(block + 0x10);
	// The original adds the block's address to every offset that is not 0
	// and lies below that address (which an offset into the file does),
	// for the cells below the product of the two low bytes.
	int const converted = CellsAcross * CellsDown;
	for (int index = 0; index < cells; ++index) {
		unsigned const offset = ReadDword(&raw[0x10 + 4 * static_cast<std::size_t>(index)]);
		IsoTileCellImage * cell = nullptr;
		if constexpr (Fixes::Enabled) {
			if (index < converted && offset != 0 && bytes >= sizeof(IsoTileCellImage)
				&& offset <= bytes - sizeof(IsoTileCellImage)) { // FIX IsoTileFileBounds
				cell = reinterpret_cast<IsoTileCellImage *>(copy + offset);
			}
		} else if (index >= converted) {
			// Left an offset by the executable: a pointer to that address.
			cell = reinterpret_cast<IsoTileCellImage *>(static_cast<std::uintptr_t>(offset));
		} else if (offset != 0) {
			cell = reinterpret_cast<IsoTileCellImage *>(copy + offset); // wherever it leads
		}
		table[index] = cell;
	}
	Image = reinterpret_cast<SHPStruct *>(block);

	BuildCellColors();
	return size;
}

// gamemd 0x549E90 IsometricTileTypeClass::BuildCellColors() (?)
void IsometricTileTypeClass::BuildCellColors()
{
	IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(Image);
	for (int index = 0; index < CellColors.Count; ++index) {
		if (CellColors.Items[index] != nullptr) {
			::operator delete(CellColors.Items[index]);
		}
	}
	CellColors.Clear(); // slot 3
	if (file == nullptr) {
		return; // the original reads the counts through the null pointer
	}
	for (int index = 0; index < file->CellsDown * file->CellsAcross; ++index) {
		IsoTileCellImage const * const cell = file->Cell(index);
		// DynamicVectorClass::AddItem is inlined in both branches.
		if (cell == nullptr) {
			CellColors.AddItem(nullptr);
			continue;
		}
		unsigned short * const colors = static_cast<unsigned short *>(::operator new(0x34));
		bool const kept = CellColors.AddItem(colors);
		ColorStruct const first{cell->FirstColor[0], cell->FirstColor[1], cell->FirstColor[2]};
		ColorStruct const second{cell->SecondColor[0], cell->SecondColor[1], cell->SecondColor[2]};
		ColorStruct brightFirst;
		ColorStruct brightSecond;
		ScaleColor(&brightFirst, &first, 1.4f);
		ScaleColor(&brightSecond, &second, 1.4f);
		for (int step = 0; step <= 12; ++step) {
			// fild, fmul by the double 1.0 / 12 (0x7ECD28), fstp as a float.
			float const amount = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(step), 0x1.5555555555555p-4));
			ColorStruct blend;
			colors[2 * step] = PixelOf(*BlendColors(&blend, &first, &brightFirst, amount));
			colors[2 * step + 1] = PixelOf(*BlendColors(&blend, &second, &brightSecond, amount));
		}
		if (!kept) {
			// A vector that cannot grow: the original fills the block
			// all the same and then loses it (a leak); freed here.
			::operator delete(colors);
		}
	}
}

// gamemd 0x544C20 IsometricTileTypeClass::HasCell(int, bool) (?)
bool IsometricTileTypeClass::HasCell(int subTile, bool load)
{
	if (load && Image == nullptr && DemandLoad) {
		LoadTileFile();
	}
	IsoTileFile const * const file = GetTileFile(); // slot 39, which loads on demand itself
	if (file == nullptr || subTile >= file->CellsDown * file->CellsAcross) {
		return false;
	}
	if (subTile < 0) {
		// Not checked: the slots before the table are the header.
		switch (subTile) {
		case -1:
			return file->CellHeight != 0;
		case -2:
			return file->CellWidth != 0;
		case -3:
			return file->CellsDown != 0;
		case -4:
			return file->CellsAcross != 0;
		default:
			return false; // before the block in the original
		}
	}
	return file->Cell(subTile) != nullptr;
}

// gamemd 0x544C80 IsometricTileTypeClass::HasTileFile() (?)
bool IsometricTileTypeClass::HasTileFile()
{
	if (Image == nullptr && DemandLoad) {
		LoadTileFile();
	}
	return Image != nullptr;
}

// gamemd 0x549E50 IsometricTileTypeClass::GetCellColors(int, int) (?)
unsigned short const * IsometricTileTypeClass::GetCellColors(int subTile, int level)
{
	if (Image == nullptr && DemandLoad) {
		LoadTileFile();
	}
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileCellColorsBound: the executable hands out
		// `CellColors.Items[subTile] + 2 * level` unchecked (an entry read
		// past the list, or a pointer outside its block or off a null
		// entry); this answers null then.
		if (subTile < 0 || subTile >= CellColors.Count || level < 0 || level > 12) {
			return nullptr;
		}
		unsigned short const * const colors = CellColors.Items[subTile];
		return colors != nullptr ? colors + 2 * level : nullptr;
	}
	return CellColors.Items[subTile] + 2 * level; // unchecked
}

// The values the loader resets them to before reading the theater.
int IsometricTileTypeClass::RampBase = -1;
SHPStruct * IsometricTileTypeClass::SlopeDepthShapes[4] = {nullptr, nullptr, nullptr, nullptr}; // 0xAA1060
int IsometricTileTypeClass::RampSmooth = -1;
int IsometricTileTypeClass::GreenTile = -1;
int IsometricTileTypeClass::PaveTile = -1;
int IsometricTileTypeClass::MiscPaveTile = -1;
int IsometricTileTypeClass::ClearToSandLat = -1;
int IsometricTileTypeClass::ClearToGreenLat = -1;
int IsometricTileTypeClass::BridgeSet = -1;
int IsometricTileTypeClass::WoodBridgeSet = -1;
int IsometricTileTypeClass::CliffSet = -1;
int IsometricTileTypeClass::ShorePieces = -1;
int IsometricTileTypeClass::WaterSet = -1;
int IsometricTileTypeClass::WaterfallEast = -1;
int IsometricTileTypeClass::WaterfallWest = -1;
int IsometricTileTypeClass::WaterfallNorth = -1;
int IsometricTileTypeClass::WaterfallSouth = -1;
int IsometricTileTypeClass::CliffRamps = -1;
int IsometricTileTypeClass::PavedRoads = -1;
int IsometricTileTypeClass::PavedRoadEnds = -1;
int IsometricTileTypeClass::Medians = -1;
int IsometricTileTypeClass::DestroyableCliffs = -2;
int IsometricTileTypeClass::SlopeSetPieces = -1;
int IsometricTileTypeClass::SlopeSetPieces2 = -1;
SHPStruct * IsometricTileTypeClass::ShadowShape = nullptr;
int IsometricTileTypeClass::WaterCliffs = -1;
int IsometricTileTypeClass::WaterCaves = -1;
int IsometricTileTypeClass::DirtRoadJunction = -1;
int IsometricTileTypeClass::DirtRoadCurve = -1;
int IsometricTileTypeClass::DirtRoadStraight = -1;
int IsometricTileTypeClass::PavedRoadSlopes = -1;
int IsometricTileTypeClass::ClearTile = -1;
int IsometricTileTypeClass::RoughTile = -1;
int IsometricTileTypeClass::SandTile = -1;
int IsometricTileTypeClass::ClearToRoughLat = -1;
int IsometricTileTypeClass::ClearToPaveLat = -1;
int IsometricTileTypeClass::WaterBridge = -1;
int IsometricTileTypeClass::Tunnels = -1;
int IsometricTileTypeClass::TrackTunnels = -1;
int IsometricTileTypeClass::DirtTunnels = -1;
int IsometricTileTypeClass::DirtTrackTunnels = -1;
int IsometricTileTypeClass::BridgeTopLeft1 = -1;
int IsometricTileTypeClass::BridgeTopLeft2 = -1;
int IsometricTileTypeClass::BridgeBottomRight1 = -1;
int IsometricTileTypeClass::BridgeBottomRight2 = -1;
int IsometricTileTypeClass::BridgeTopRight1 = -1;
int IsometricTileTypeClass::BridgeTopRight2 = -1;
int IsometricTileTypeClass::BridgeBottomLeft1 = -1;
int IsometricTileTypeClass::BridgeBottomLeft2 = -1;
int IsometricTileTypeClass::BridgeMiddle1 = -1;
int IsometricTileTypeClass::BridgeMiddle2 = -1;

int IsometricTileTypeClass::ShadowCasterSets[5] = {0, 0, 0, 0, 0};

namespace {

// The table GetShadowCells hands out (40 lists of six cells at 0xABAD34).
// The executable fills it on the first call (bit 0 of the flags at
// 0xABBEB8) with the constants below; Z is a copy of the CellStruct at
// 0xAA105C, which only its own initializer (0x543E00) writes, with zero
// (InitialValues::g_aa105c), so the table is a constant here. The atexit
// registration that goes with it (0x7C978A with the do-nothing 0x547CE0)
// has nothing to do.
CellStruct const Z{0, 0};
CellStruct const E{0x7FFF, 0x7FFF};
CellStruct const ShadowCells[40][6] = {
	{Z, Z, Z, Z, Z, E}, // 0
	{Z, Z, Z, Z, Z, E}, // 1
	{Z, Z, Z, Z, Z, E}, // 2
	{Z, Z, Z, Z, Z, E}, // 3
	{Z, Z, Z, Z, Z, E}, // 4
	{Z, Z, Z, Z, Z, E}, // 5
	{Z, Z, Z, Z, Z, E}, // 6
	{Z, Z, Z, Z, Z, E}, // 7
	{Z, Z, Z, Z, Z, E}, // 8
	{Z, Z, Z, Z, Z, E}, // 9
	{Z, Z, Z, Z, Z, E}, // 10
	{Z, Z, Z, Z, Z, E}, // 11
	{Z, Z, Z, Z, Z, E}, // 12
	{Z, Z, Z, Z, Z, E}, // 13
	{Z, Z, Z, Z, Z, E}, // 14
	{Z, Z, Z, Z, Z, E}, // 15
	{Z, Z, Z, Z, Z, E}, // 16
	{Z, Z, Z, Z, Z, E}, // 17
	{Z, Z, Z, Z, Z, E}, // 18
	{Z, Z, Z, Z, Z, E}, // 19
	{{0, -1}, {0, -1}, {-1, -2}, Z, Z, E}, // 20
	{{0, -1}, {0, -1}, {-1, -2}, Z, Z, E}, // 21
	{{-1, -3}, {0, -3}, Z, Z, Z, E}, // 22
	{{-1, -3}, {0, -3}, Z, Z, Z, E}, // 23
	{{-1, -3}, {0, -3}, Z, Z, Z, E}, // 24
	{{0, -3}, Z, Z, Z, Z, E}, // 25
	{{0, -3}, {1, -3}, {-1, -3}, {-2, -3}, Z, E}, // 26
	{{0, -3}, {-1, -3}, {-2, -3}, {-3, -2}, Z, E}, // 27
	{{0, -3}, {-1, -3}, {-2, -3}, Z, Z, E}, // 28
	{{0, -3}, {-1, -3}, {-2, -3}, Z, Z, E}, // 29
	{{-2, -3}, Z, Z, Z, Z, E}, // 30
	{{-2, -3}, Z, Z, Z, Z, E}, // 31
	{{0, -3}, Z, Z, Z, Z, E}, // 32
	{Z, Z, Z, Z, Z, E}, // 33
	{Z, Z, Z, Z, Z, E}, // 34
	{Z, Z, Z, Z, Z, E}, // 35
	{Z, Z, Z, Z, Z, E}, // 36
	{Z, Z, Z, Z, Z, E}, // 37
	{Z, Z, Z, Z, Z, E}, // 38
	{Z, Z, Z, Z, Z, E}, // 39
};

} // namespace

// gamemd 0x547370 IsometricTileTypeClass::GetShadowCells() const (?)
CellStruct const * IsometricTileTypeClass::GetShadowCells() const
{
	if (!ShadowCaster) { // +0x2E1
		return nullptr;
	}
	for (int const first : ShadowCasterSets) { // 0xAA102C .. 0xAA103C
		int const index = ArrayIndex - first; // +0x294
		if (index >= 0 && index < 40) {
			return ShadowCells[index];
		}
	}
	return nullptr;
}

// gamemd 0x5471F0 IsometricTileTypeClass::GetCellFlag4(int) const (?)
bool IsometricTileTypeClass::GetCellFlag4(int subTile) const
{
	IsoTileFile const * const file = GetTileFile(); // slot 39
	if (file != nullptr) {
		IsoTileCellImage const * const cell = file->Cell(subTile % (file->CellsDown * file->CellsAcross));
		if (cell != nullptr) {
			return ((cell->Flags >> 2) & 1) != 0;
		}
	}
	return false;
}

// gamemd 0x544E00 IsometricTileTypeClass::GetVariant(int) (?)
IsometricTileTypeClass * IsometricTileTypeClass::GetVariant(int variant)
{
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileVariantNoCount: with VariantCount 0 the executable
		// divides by zero (a fault for any step count of 0 or more); this
		// uses the count as it is then.
		if (variant > VariantCount - 1 && VariantCount != 0) {
			variant %= VariantCount;
		}
	} else if (variant > VariantCount - 1) {
		variant %= VariantCount; // a signed remainder, unchecked
	}
	IsometricTileTypeClass * tile = this;
	for (; variant != 0; --variant) {
		tile = tile->NextVariant; // not checked for null
	}
	return tile;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for IsometricTileTypeClass *: each
// is a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0BB0 VectorClass<IsometricTileTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0C00 DynamicVectorClass<IsometricTileTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<IsometricTileTypeClass *>::~VectorClass();
// gamemd 0x4EE900 VectorClass<IsometricTileTypeClass *>::operator==(VectorClass<IsometricTileTypeClass *> const &) const
template bool VectorClass<IsometricTileTypeClass *>::operator==(VectorClass<IsometricTileTypeClass *> const &) const;
// gamemd 0x4EE940 VectorClass<IsometricTileTypeClass *>::SetCapacity(int, IsometricTileTypeClass * *)
template bool VectorClass<IsometricTileTypeClass *>::SetCapacity(int, IsometricTileTypeClass * *);
// gamemd 0x4EEA80 DynamicVectorClass<IsometricTileTypeClass *>::SetCapacity(int, IsometricTileTypeClass * *)
template bool DynamicVectorClass<IsometricTileTypeClass *>::SetCapacity(int, IsometricTileTypeClass * *);
// gamemd 0x4EE9F0 VectorClass<IsometricTileTypeClass *>::Clear()
template void VectorClass<IsometricTileTypeClass *>::Clear();
// gamemd 0x4E9020 DynamicVectorClass<IsometricTileTypeClass *>::Clear()
template void DynamicVectorClass<IsometricTileTypeClass *>::Clear();
// gamemd 0x4EEA20 VectorClass<IsometricTileTypeClass *>::FindItemIndex(IsometricTileTypeClass * const &) const
template int VectorClass<IsometricTileTypeClass *>::FindItemIndex(IsometricTileTypeClass * const &) const;
// gamemd 0x4EEB30 DynamicVectorClass<IsometricTileTypeClass *>::FindItemIndex(IsometricTileTypeClass * const &) const
template int DynamicVectorClass<IsometricTileTypeClass *>::FindItemIndex(IsometricTileTypeClass * const &) const;
// gamemd 0x4EEA60 VectorClass<IsometricTileTypeClass *>::GetItemIndex(IsometricTileTypeClass * const *) const
// gamemd 0x4E9050 VectorClass<IsometricTileTypeClass *>::GetItemIndex(IsometricTileTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IsometricTileTypeClass *>::GetItemIndex(IsometricTileTypeClass * const *) const;
// gamemd 0x4E9070 VectorClass<IsometricTileTypeClass *>::GetItem(int) const
template IsometricTileTypeClass * VectorClass<IsometricTileTypeClass *>::GetItem(int) const;

#include "platform/stricmp.h"

// gamemd 0x544CE0 IsometricTileTypeClass::FindIndex(char const *) (?)
int IsometricTileTypeClass::FindIndex(char const * name)
{
	if (name != nullptr) {
		for (int i = 0; i < Array.Count; ++i) { // 0xA8ED38, read anew each time
			if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // 0xA8ED2C; +0x24; 0x7C8D20
				return i;
			}
		}
	}
	return 0xFFFF;
}

#include "game/initialvalues.h"
#include "isotile/isometrictileclass.h"
#include "runtime/gamenew.h"

// gamemd 0x549AA0 IsometricTileTypeClass::SpawnAtMapCoords(CellStruct *, HouseClass *)
bool IsometricTileTypeClass::SpawnAtMapCoords(CellStruct * mapCoords, HouseClass * owner)
{
	(void)owner;
	return GameNew<IsometricTileClass>(ArrayIndex, *mapCoords) != nullptr; // 0xB0 bytes; 0x543780; +0x294
}

// gamemd 0x549AE0 IsometricTileTypeClass::CreateObject(HouseClass *)
ObjectClass * IsometricTileTypeClass::CreateObject(HouseClass * owner)
{
	(void)owner;
	if (Image == nullptr && DemandLoad) { // +0xA4; +0x2F4
		LoadTileFile(); // 0x547020
	}
	// The zero cell at 0xAA105C, which only its own initializer writes.
	CellStruct const nowhere{InitialValues::g_aa105c, InitialValues::g_aa105e};
	return GameNew<IsometricTileClass>(ArrayIndex, nowhere);
}

// Wave 26 (w26a08): the tile file's helpers no caller in the executable
// reaches.

namespace {

// Row `row` of the cell mask: 28 - 2 * row spaces each side of the
// diamond above the middle row (14), the mirror below it, row 29 empty.
constexpr bool CellMaskInside(int row, int column)
{
	if (row >= 29) {
		return false;
	}
	int const fromMiddle = row <= 14 ? 14 - row : row - 14;
	int const margin = 2 * fromMiddle;
	return column >= margin && column < 60 - margin;
}

// Whether `at` has reached `end`, compared as the executable's unsigned
// pointer tests (jb / jae) do.
bool Reached(unsigned char const * at, unsigned char const * end)
{
	return reinterpret_cast<std::uintptr_t>(at) >= reinterpret_cast<std::uintptr_t>(end);
}

} // namespace

// The mask's bytes as the executable holds them (checked against them by
// the w26a08 test's counts and rows).
char const IsometricTileTypeClass::CellMask[1801] = {
#define W26A08_ROW(r) \
	CellMaskInside(r, 0) ? '\xDB' : ' ', CellMaskInside(r, 1) ? '\xDB' : ' ', CellMaskInside(r, 2) ? '\xDB' : ' ', \
	CellMaskInside(r, 3) ? '\xDB' : ' ', CellMaskInside(r, 4) ? '\xDB' : ' ', CellMaskInside(r, 5) ? '\xDB' : ' ', \
	CellMaskInside(r, 6) ? '\xDB' : ' ', CellMaskInside(r, 7) ? '\xDB' : ' ', CellMaskInside(r, 8) ? '\xDB' : ' ', \
	CellMaskInside(r, 9) ? '\xDB' : ' ', CellMaskInside(r, 10) ? '\xDB' : ' ', CellMaskInside(r, 11) ? '\xDB' : ' ', \
	CellMaskInside(r, 12) ? '\xDB' : ' ', CellMaskInside(r, 13) ? '\xDB' : ' ', CellMaskInside(r, 14) ? '\xDB' : ' ', \
	CellMaskInside(r, 15) ? '\xDB' : ' ', CellMaskInside(r, 16) ? '\xDB' : ' ', CellMaskInside(r, 17) ? '\xDB' : ' ', \
	CellMaskInside(r, 18) ? '\xDB' : ' ', CellMaskInside(r, 19) ? '\xDB' : ' ', CellMaskInside(r, 20) ? '\xDB' : ' ', \
	CellMaskInside(r, 21) ? '\xDB' : ' ', CellMaskInside(r, 22) ? '\xDB' : ' ', CellMaskInside(r, 23) ? '\xDB' : ' ', \
	CellMaskInside(r, 24) ? '\xDB' : ' ', CellMaskInside(r, 25) ? '\xDB' : ' ', CellMaskInside(r, 26) ? '\xDB' : ' ', \
	CellMaskInside(r, 27) ? '\xDB' : ' ', CellMaskInside(r, 28) ? '\xDB' : ' ', CellMaskInside(r, 29) ? '\xDB' : ' ', \
	CellMaskInside(r, 30) ? '\xDB' : ' ', CellMaskInside(r, 31) ? '\xDB' : ' ', CellMaskInside(r, 32) ? '\xDB' : ' ', \
	CellMaskInside(r, 33) ? '\xDB' : ' ', CellMaskInside(r, 34) ? '\xDB' : ' ', CellMaskInside(r, 35) ? '\xDB' : ' ', \
	CellMaskInside(r, 36) ? '\xDB' : ' ', CellMaskInside(r, 37) ? '\xDB' : ' ', CellMaskInside(r, 38) ? '\xDB' : ' ', \
	CellMaskInside(r, 39) ? '\xDB' : ' ', CellMaskInside(r, 40) ? '\xDB' : ' ', CellMaskInside(r, 41) ? '\xDB' : ' ', \
	CellMaskInside(r, 42) ? '\xDB' : ' ', CellMaskInside(r, 43) ? '\xDB' : ' ', CellMaskInside(r, 44) ? '\xDB' : ' ', \
	CellMaskInside(r, 45) ? '\xDB' : ' ', CellMaskInside(r, 46) ? '\xDB' : ' ', CellMaskInside(r, 47) ? '\xDB' : ' ', \
	CellMaskInside(r, 48) ? '\xDB' : ' ', CellMaskInside(r, 49) ? '\xDB' : ' ', CellMaskInside(r, 50) ? '\xDB' : ' ', \
	CellMaskInside(r, 51) ? '\xDB' : ' ', CellMaskInside(r, 52) ? '\xDB' : ' ', CellMaskInside(r, 53) ? '\xDB' : ' ', \
	CellMaskInside(r, 54) ? '\xDB' : ' ', CellMaskInside(r, 55) ? '\xDB' : ' ', CellMaskInside(r, 56) ? '\xDB' : ' ', \
	CellMaskInside(r, 57) ? '\xDB' : ' ', CellMaskInside(r, 58) ? '\xDB' : ' ', CellMaskInside(r, 59) ? '\xDB' : ' '
	W26A08_ROW(0), W26A08_ROW(1), W26A08_ROW(2), W26A08_ROW(3), W26A08_ROW(4), W26A08_ROW(5),
	W26A08_ROW(6), W26A08_ROW(7), W26A08_ROW(8), W26A08_ROW(9), W26A08_ROW(10), W26A08_ROW(11),
	W26A08_ROW(12), W26A08_ROW(13), W26A08_ROW(14), W26A08_ROW(15), W26A08_ROW(16), W26A08_ROW(17),
	W26A08_ROW(18), W26A08_ROW(19), W26A08_ROW(20), W26A08_ROW(21), W26A08_ROW(22), W26A08_ROW(23),
	W26A08_ROW(24), W26A08_ROW(25), W26A08_ROW(26), W26A08_ROW(27), W26A08_ROW(28), W26A08_ROW(29),
	'\0'
#undef W26A08_ROW
};

// gamemd 0x549830 IsometricTileTypeClass::DrawCellToBuffer(int, unsigned char * const *, int, int) (?)
bool IsometricTileTypeClass::DrawCellToBuffer(int subTile, unsigned char * const * pixels, int width, int height)
{
	unsigned const size = static_cast<unsigned>(width * height);
	std::memset(*pixels, 0, size); // rep stosd, rep stosb
	IsoTileFile const * const file = GetTileFile(); // slot 39
	if (file == nullptr) {
		return true;
	}
	int const index = subTile % (file->CellsDown * file->CellsAcross); // idiv: no cells is a fault
	IsoTileCellImage const * const cell = file->Cell(index);
	if (cell == nullptr) {
		return false;
	}
	// The cell's size, asked through slot 39 once more.
	int cellWidth = 0;
	int cellHeight = 0;
	if (IsoTileFile const * const again = GetTileFile()) {
		cellWidth = again->CellWidth;   // +0x08
		cellHeight = again->CellHeight; // +0x0C
		IsoTileCellImage const * const same = again->Cell(index % (again->CellsDown * again->CellsAcross));
		if (same != nullptr && (same->Flags & 1) != 0) {
			cellHeight += same->Y - same->ExtraY;
		}
	}
	if (cellWidth > width || cellHeight > height) {
		return false;
	}
	unsigned char * at = *pixels;
	unsigned char * const end = at + size;
	if ((cell->Flags & 1) != 0) { // +0x24
		at += (cell->Y - cell->ExtraY) * width;
		if (Reached(at, end)) {
			return false;
		}
	}
	// The diamond: the mask walked straight on, row after row.
	unsigned char const * source = reinterpret_cast<unsigned char const *>(cell) + sizeof(IsoTileCellImage); // +0x34
	char const * mask = CellMask; // 0x828924
	for (int row = 0; row < file->CellHeight; ++row) {
		for (int column = 0; column < file->CellWidth; ++column) {
			char inside;
			if constexpr (Fixes::Enabled) {
				// FIX IsoTileMaskBound: the executable reads on past the
				// mask's 1,801 bytes for a cell larger than 60 by 30 (the
				// RTTI names behind it); this counts such bytes as spaces.
				inside = mask < CellMask + sizeof(CellMask) ? *mask : ' ';
			} else {
				inside = *mask;
			}
			++mask;
			if (inside != ' ') {
				*at = *source++;
			}
			++at;
			if (Reached(at, end)) {
				return false;
			}
		}
		at += width - file->CellWidth;
		if (Reached(at, end)) {
			return false;
		}
	}
	if ((cell->Flags & 1) != 0) {
		// The extra picture from the block's first row.
		at = *pixels + (cell->ExtraX - cell->X); // +0x14, +0x00
		if (Reached(at, end)) {
			return false;
		}
		unsigned char const * extra = reinterpret_cast<unsigned char const *>(cell) + cell->ExtraOffset; // +0x08
		for (int row = 0; row < cell->ExtraHeight; ++row) {      // +0x20
			for (int column = 0; column < cell->ExtraWidth; ++column) { // +0x1C
				if (*extra != 0) {
					*at = *extra;
				}
				++at;
				++extra;
				if (Reached(at, end)) {
					return false;
				}
			}
			at += width - cell->ExtraWidth;
			if (Reached(at, end)) {
				return false;
			}
		}
	}
	return true;
}

// gamemd 0x549A00 IsometricTileTypeClass::CellToPixel(int, int, int *, int *) (?)
void IsometricTileTypeClass::CellToPixel(int x, int y, int * px, int * py)
{
	*px = (x * 60) / 2;
	*py = (x * 30) / 2;
	*px = *px + (y * -60) / 2; // read back after both stores
	*py = *py + (y * 30) / 2;
}

// gamemd 0x549A60 IsometricTileTypeClass::GetExtraRise(int) (?)
int IsometricTileTypeClass::GetExtraRise(int subTile)
{
	IsoTileFile const * const file = GetTileFile(); // slot 39
	if (file == nullptr || subTile >= file->CellsDown * file->CellsAcross) {
		return 0;
	}
	IsoTileCellImage const * const cell = file->Cell(subTile);
	if (cell == nullptr || (cell->Flags & 1) == 0) {
		return 0;
	}
	return cell->ExtraY - cell->Y; // +0x18, +0x04
}

// gamemd 0x549B30 IsometricTileTypeClass::ForgetTheaterShapes() (?)
void IsometricTileTypeClass::ForgetTheaterShapes()
{
	ShadowShape = nullptr; // 0xABC554
	for (SHPStruct *& shape : SlopeDepthShapes) { // 0xAA1060 .. 0xAA106C
		shape = nullptr;
	}
}

// gamemd 0x549E20 IsometricTileTypeClass::GetCellColor(int, int, bool) (?)
unsigned short IsometricTileTypeClass::GetCellColor(int subTile, int level, bool second)
{
	int const word = (second ? 1 : 0) + level * 2;
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileCellColorBound: the executable reads
		// CellColors.Items[subTile][word] unchecked; this answers 0 for an
		// entry outside the list, a null block or a level outside 0 to 12.
		if (subTile < 0 || subTile >= CellColors.Count || level < 0 || level > 12
			|| CellColors.Items[subTile] == nullptr) {
			return 0;
		}
	}
	return CellColors.Items[subTile][word]; // +0x2A8
}
