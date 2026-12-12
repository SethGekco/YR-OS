// The map's tiles in the scenario's packed sections ([IsoMapPack] to
// [IsoMapPack5]): the writer of the last format and the readers of all
// five (wave 17a). The tile indices read go through
// IsometricTileTypeClass::Adjust_Tile_Index (0x544E30).
#include "map/mapclass.h"

#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "runtime/lcwpipe.h"
#include "runtime/lzopipe.h"
#include "runtime/pipe.h"
#include "runtime/straw.h"

namespace {

// The zero cell (0xABD480): the end of a list of entries.
bool IsEndMark(CellStruct const & position)
{
	return position.X == 0 && position.Y == 0;
}

// A cell's tile index as an entry gives it: 0xFFFF first, then `size`
// bytes over it (a short read keeps what is not read), then adjusted.
template <typename Read>
void ReadTileIndex(CellClass * cell, int size, Read read)
{
	cell->IsoTileTypeIndex = 0xFFFF; // +0x38
	read(&cell->IsoTileTypeIndex, size);
	cell->IsoTileTypeIndex = IsometricTileTypeClass::Adjust_Tile_Index(cell->IsoTileTypeIndex); // 0x544E30
}

// The list formats ([IsoMapPack2] to [IsoMapPack5]): positions until the
// zero cell, each followed by the cell's fields, or by `skip` bytes read and
// dropped for a position the map lacks. `withIce` reads IsIceGrowthAllowed
// too.
template <typename Read>
void ReadEntries(MapClass const & map, Read read, int skip, bool withIce)
{
	// The original's first position is whatever its stack slot held (the
	// packing straw's storage, or the argument for [IsoMapPack3]) when the
	// first read comes up short; the zero cell here, so an empty source
	// ends the list at once.
	CellStruct position{};
	for (;;) {
		read(&position, 4);
		if (IsEndMark(position)) { // 0xABD480
			break;
		}
		CellClass * const cell = map.GetCellAt(position); // in line
		if (cell == nullptr || cell == &MapClass::InvalidCell) {
			// 48 bytes on the stack in the original (8 for [IsoMapPack3]).
			unsigned char dropped[8];
			read(dropped, skip);
		} else {
			ReadTileIndex(cell, 4, read);
			read(&cell->SubTileIndex, 1); // +0x11A
			read(&cell->Level, 1);        // +0x11B
			if (withIce) {
				// The original reads the byte into the field as it is; a
				// bool here holds only 0 or 1, so any other nonzero byte
				// is kept as 1 (changed: a later Write_IsoMapPack5 writes
				// 1 where the original would write the byte read).
				unsigned char ice = cell->IsIceGrowthAllowed ? 1 : 0;
				read(&ice, 1);
				cell->IsIceGrowthAllowed = ice != 0; // +0x119
			}
		}
		position = CellStruct{}; // 0xABD480
	}
	// CellClass::CellClass (0x47BBF0) over InvalidCell (the original tests
	// its address for null first).
	MapClass::Reconstruct_Cell(&MapClass::InvalidCell);
}

} // namespace

// gamemd 0x56B3F0 MapClass::Write_IsoMapPack5(Pipe * sink) (?)
int MapClass::Write_IsoMapPack5(Pipe * sink) const
{
	LZOPipe pack(0, 0x2000); // 0x55C2B0
	pack.Pipe::Put_To(sink); // 0x631CC0, a direct call
	int total = 0;
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140, read each time round
		CellClass * const cell = Cells.Items[i]; // +0x13C
		// Index 0 is passed over (kept: the cell at 0,0 would fail the test
		// of the zero cell anyway).
		if (i == 0 || cell == nullptr) {
			continue;
		}
		CellStruct const position = cell->MapCoords; // +0x24
		if (!CoordinatesLegal(position)) { // 0x568300's test in line (+0xF4, +0xF8)
			continue;
		}
		if (IsEndMark(position) || cell == &InvalidCell) { // 0xABD480, 0xABDC50
			continue;
		}
		if (cell->IsoTileTypeIndex == 0xFFFF && cell->Level <= 0) { // +0x38, +0x11B (signed)
			continue;
		}
		CellStruct entry = position;
		total += pack.Put(&entry, 4); // 0x55C350, direct calls
		total += pack.Put(&cell->IsoTileTypeIndex, 4);
		total += pack.Put(&cell->SubTileIndex, 1);       // +0x11A
		total += pack.Put(&cell->Level, 1);              // +0x11B
		total += pack.Put(&cell->IsIceGrowthAllowed, 1); // +0x119
	}
	CellStruct end{}; // 0xABD480
	int const ended = pack.Put(&end, 4);
	int const flushed = pack.Flush(); // through the vtable (slot 1)
	return flushed + total + ended;
	// The pipe's destructor (0x55C310) runs here.
}

namespace {

// Whether Write_IsoMapPack2 to 5 write the cell at index `i` of the vector:
// not index 0 nor null, inside the diamond, not at 0,0 nor InvalidCell,
// with a tile or a Level above 0 (signed).
bool WrittenInList(MapClass const & map, int i, CellClass const * cell)
{
	if (i == 0 || cell == nullptr) {
		return false;
	}
	CellStruct const position = cell->MapCoords; // +0x24
	if (!map.CoordinatesLegal(position)) { // in line (+0xF4, +0xF8)
		return false;
	}
	if (IsEndMark(position) || cell == &MapClass::InvalidCell) { // 0xABD480, 0xABDC50
		return false;
	}
	return !(cell->IsoTileTypeIndex == 0xFFFF && cell->Level <= 0); // +0x38, +0x11B
}

} // namespace

// gamemd 0x56AE40 MapClass::Write_IsoMapPack(Pipe * sink) (?)
// gamemd 0x56AE60 MapClass::Write_IsoMapPack(Pipe * sink) (no function starts there: part of 0x56AE40)
int MapClass::Write_IsoMapPack(Pipe * sink) const
{
	LCWPipe pack(0, 0x2000);  // 0x551FF0
	pack.Pipe::Put_To(sink);  // 0x631CC0, a direct call
	int total = 0;
	// Three passes over the whole vector, null cells as InvalidCell.
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140, read each time round
		CellClass const * const cell = Cells.Items[i] != nullptr ? Cells.Items[i] : &InvalidCell; // +0x13C; 0xABDC50
		total += pack.LCWPipe::Put(&cell->IsoTileTypeIndex, 2); // +0x38 (0xABDC88); 0x5520A0
	}
	for (int i = 0; i < Cells.Capacity; ++i) {
		CellClass const * const cell = Cells.Items[i] != nullptr ? Cells.Items[i] : &InvalidCell;
		total += pack.LCWPipe::Put(&cell->SubTileIndex, 1); // +0x11A (0xABDD6A)
	}
	for (int i = 0; i < Cells.Capacity; ++i) {
		CellClass const * const cell = Cells.Items[i] != nullptr ? Cells.Items[i] : &InvalidCell;
		total += pack.LCWPipe::Put(&cell->Level, 1); // +0x11B (0xABDD6B)
	}
	return total;
	// The pipe's destructor (0x552060) runs here. Quirk kept: it does not
	// flush, so what is short of a full block is lost (the game's vector
	// of 0x40000 cells makes whole blocks).
}

// gamemd 0x56AF40 MapClass::Write_IsoMapPack2(Pipe * sink) (?)
int MapClass::Write_IsoMapPack2(Pipe * sink) const
{
	LCWPipe pack(0, 0x2000); // 0x551FF0
	pack.Pipe::Put_To(sink); // 0x631CC0
	int total = 0;
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140
		CellClass * const cell = Cells.Items[i]; // +0x13C
		if (!WrittenInList(*this, i, cell)) {
			continue;
		}
		CellStruct entry = cell->MapCoords;
		int const a = pack.LCWPipe::Put(&entry, 4); // 0x5520A0, direct calls
		int const b = pack.LCWPipe::Put(&cell->IsoTileTypeIndex, 4);
		int const c = pack.LCWPipe::Put(&cell->SubTileIndex, 1); // +0x11A
		int const d = pack.LCWPipe::Put(&cell->Level, 1);        // +0x11B
		total += a + b + c + d;
	}
	CellStruct end{}; // 0xABD480
	total += pack.LCWPipe::Put(&end, 4);
	// Quirk kept: the end mark is written 100 times more.
	for (int left = 100; left != 0; --left) {
		total += pack.LCWPipe::Put(&end, 4);
	}
	pack.Flush(); // through the vtable (slot 1); its answer dropped
	return total;
	// The pipe's destructor (0x552060) runs here.
}

// gamemd 0x56B0F0 MapClass::Write_IsoMapPack3(Pipe * sink) (?)
int MapClass::Write_IsoMapPack3(Pipe * sink) const
{
	int total = 0;
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140
		CellClass * const cell = Cells.Items[i]; // +0x13C
		if (!WrittenInList(*this, i, cell)) {
			continue;
		}
		CellStruct entry = cell->MapCoords;
		int const a = sink->Put(&entry, 4); // slot 4
		int const b = sink->Put(&cell->IsoTileTypeIndex, 4);
		int const c = sink->Put(&cell->SubTileIndex, 1);
		int const d = sink->Put(&cell->Level, 1);
		total += a + b + c + d;
	}
	CellStruct end{}; // 0xABD480
	return sink->Put(&end, 4) + total;
}

// gamemd 0x56B250 MapClass::Write_IsoMapPack4(Pipe * sink) (?)
int MapClass::Write_IsoMapPack4(Pipe * sink) const
{
	LZOPipe pack(0, 0x2000); // 0x55C2B0
	pack.Pipe::Put_To(sink); // 0x631CC0
	int total = 0;
	for (int i = 0; i < Cells.Capacity; ++i) { // +0x140
		CellClass * const cell = Cells.Items[i]; // +0x13C
		if (!WrittenInList(*this, i, cell)) {
			continue;
		}
		CellStruct entry = cell->MapCoords;
		int const a = pack.LZOPipe::Put(&entry, 4); // 0x55C350, direct calls
		int const b = pack.LZOPipe::Put(&cell->IsoTileTypeIndex, 4);
		int const c = pack.LZOPipe::Put(&cell->SubTileIndex, 1);
		int const d = pack.LZOPipe::Put(&cell->Level, 1);
		total += a + b + c + d;
	}
	CellStruct end{}; // 0xABD480
	int const ended = pack.LZOPipe::Put(&end, 4);
	int const flushed = pack.Flush(); // through the vtable (slot 1)
	return flushed + total + ended;
	// The pipe's destructor (0x55C310) runs here.
}

// gamemd 0x56B5A0 MapClass::Read_IsoMapPack(Straw * source) (?)
bool MapClass::Read_IsoMapPack(Straw * source)
{
	LCWStraw unpack(1, 0x2000);     // 0x5523E0
	unpack.Straw::Get_From(source); // 0x6C9890, a direct call
	auto read = [&unpack](void * buffer, int length) { return unpack.LCWStraw::Get(buffer, length); }; // 0x552490
	// The cell of each step: X the remainder of the step by 128, Y the
	// quotient (the original's signed division; the step is never
	// negative).
	auto cellOf = [this](int step) {
		return GetCellAt(CellStruct{static_cast<short>(step % 128), static_cast<short>(step / 128)}); // in line
	};
	for (int step = 0; step < 0x4000; ++step) {
		ReadTileIndex(cellOf(step), 2, read);
	}
	for (int step = 0; step < 0x4000; ++step) {
		read(&cellOf(step)->SubTileIndex, 1); // +0x11A
	}
	for (int step = 0; step < 0x4000; ++step) {
		read(&cellOf(step)->Level, 1); // +0x11B
	}
	Reconstruct_Cell(&InvalidCell); // 0x47BBF0
	return true;
	// The straw's destructor (0x552450) runs here.
}

// gamemd 0x56B780 MapClass::Read_IsoMapPack2(Straw * source) (?)
bool MapClass::Read_IsoMapPack2(Straw * source)
{
	LCWStraw unpack(1, 0x2000);     // 0x5523E0
	unpack.Straw::Get_From(source); // 0x6C9890
	ReadEntries(*this, [&unpack](void * buffer, int length) { return unpack.LCWStraw::Get(buffer, length); }, 6, false); // 0x552490
	return true;
	// The straw's destructor (0x552450) runs here.
}

// gamemd 0x56B8A0 MapClass::Read_IsoMapPack3(Straw * source) (?)
bool MapClass::Read_IsoMapPack3(Straw * source)
{
	ReadEntries(*this, [source](void * buffer, int length) { return source->Get(buffer, length); }, 6, false); // slot 2
	return true;
}

// gamemd 0x56B9A0 MapClass::Read_IsoMapPack4(Straw * source) (?)
bool MapClass::Read_IsoMapPack4(Straw * source)
{
	LZOStraw unpack(1, 0x2000);     // 0x55C720
	unpack.Straw::Get_From(source); // 0x6C9890
	ReadEntries(*this, [&unpack](void * buffer, int length) { return unpack.LZOStraw::Get(buffer, length); }, 6, false); // 0x55C7C0
	return true;
	// The straw's destructor (0x55C780) runs here.
}

// gamemd 0x56BAC0 MapClass::Read_IsoMapPack5(Straw * source) (?)
bool MapClass::Read_IsoMapPack5(Straw * source)
{
	LZOStraw unpack(1, 0x2000);     // 0x55C720
	unpack.Straw::Get_From(source); // 0x6C9890
	ReadEntries(*this, [&unpack](void * buffer, int length) { return unpack.LZOStraw::Get(buffer, length); }, 7, true); // 0x55C7C0
	return true;
	// The straw's destructor (0x55C780) runs here.
}
