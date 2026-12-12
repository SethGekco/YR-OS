// The scenario's overlays in its INI (wave 17a): [OverlayPack] and
// [OverlayDataPack], a byte per cell packed with LCW and written as base64.
#include "overlay/overlayclass.h"

#include "abstract/abstractclass.h"
#include "cell/cellclass.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/bufferpipe.h"
#include "runtime/bufferstraw.h"
#include "runtime/fixes.h"
#include "runtime/lcwpipe.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

namespace {

// The bridge overlays whose cells keep the OverlayData they had (the
// original compares the index with the four values).
bool KeepsData(unsigned index)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 TrainBridgeSet (1.05): the rail bridge overlays
		// too.
		if (Library::Alpha2::Is_Rail_Overlay(static_cast<int>(index))) {
			return true;
		}
	}
	return index == 0x18 || index == 0x19 || index == 0xED || index == 0xEE;
}

// A byte of each of the 512 x 512 cells (X the faster, as GetCellAt finds
// them) put into `packer` (LCWPipe::Put 0x5520A0, a direct call): the low
// byte of OverlayTypeIndex (+0x44), or with `data` OverlayData (+0x11E).
// Answers what the pipe reported (the packed bytes it put on).
int PackCells(LCWPipe & packer, bool data)
{
	int total = 0;
	for (int y = 0; y < 0x200; ++y) {
		for (int x = 0; x < 0x200; ++x) {
			CellClass * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)}); // 0x5657A0
			unsigned char const byte = data ? cell->OverlayData : static_cast<unsigned char>(cell->OverlayTypeIndex & 0xFF);
			total += packer.LCWPipe::Put(&byte, 1);
		}
	}
	return total;
}

// The packed bytes in the locked pixels of DSurface::Alternate written as
// `section` (WriteUUBlock 0x526E80) when there are any; then the lock the
// sink was made under is taken off. The original reads `total` bytes from
// the pixels whatever the sink kept (its room is width x height; the
// pixels hold that times the bytes per pixel).
void WriteSection(CCINIClass & ini, char const * section, int total)
{
	if (total != 0) {
		ini.WriteUUBlock(section, DSurface::Alternate->Lock(0, 0), total); // slot 23
		DSurface::Alternate->Unlock();                                    // slot 24
	}
	DSurface::Alternate->Unlock();
}

} // namespace

// gamemd 0x5FD2E0 OverlayClass::Read_INI(CCINIClass &) (?)
void OverlayClass::Read_INI(CCINIClass & ini)
{
	ini.Reset(); // 0x526B00
	if (ScenarioClass::NewINIFormat > 1) { // 0xA8ED7C
		// The scratch block: XSurface's constructor (0x5FE020), two bytes a
		// pixel, its Buffer (0x43AD00, 0x7D000 bytes), filled with 0
		// (0x7BBAB0, a direct call). Lock and Unlock are in line in the
		// original (the count and the address of pixel 0, 0).
		BSurface scratch(640, 400);
		scratch.XSurface::Fill(0);
		void * const block = scratch.Lock(0, 0);
		int length = ini.ReadUUBlock("OverlayPack", block,
			scratch.GetBytesPerPixel() * scratch.Height * scratch.Width); // 0x526FB0; 0x833484
		if (length > 0) {
			void * const data = scratch.Lock(0, 0);
			{
				BufferStraw packed(data, length); // in line
				LCWStraw unpack(1, 0x2000);       // 0x5523E0
				unpack.Straw::Get_From(&packed);  // 0x6C9890, a direct call
				for (int y = 0; y < 0x200; ++y) {
					for (int x = 0; x < 0x200; ++x) {
						CellStruct const position{static_cast<short>(x), static_cast<short>(y)};
						unsigned index = 0xFFFFFFFFu;
						unsigned char byte = 0;
						// The byte goes over the low byte of the -1 (a byte
						// 0xFF reads as no overlay, like a byte not read).
						if (unpack.LCWStraw::Get(&byte, 1) == 1) { // 0x552490
							index = 0xFFFFFF00u | byte;
						}
						if (index == 0xFFFFFFFFu) {
							continue;
						}
						index &= 0xFF;
						// The type list read at the index unchecked.
						if constexpr (Fixes::Enabled) {
							// FIX OverlayReadIndexBound: the executable reads
							// the type list past its count for a byte naming
							// no type; this places nothing.
							if (static_cast<int>(index) >= OverlayTypeClass::Array.Count) {
								continue;
							}
						}
						OverlayTypeClass * const type = OverlayTypeClass::ArrayItems[index]; // 0xA83D84
						if (type->GetImage() == nullptr && type->CellAnim == nullptr) { // slot 39, +0x29C
							continue;
						}
						if (SessionClass::Instance.GameMode != 0 && type->Crate) { // 0xA8B238, +0x2AA
							continue;
						}
						if (!MapClass::Instance.CoordinatesLegal(position)) { // 0x568300
							continue;
						}
						unsigned char const kept = MapClass::Instance.GetCellAt(position)->OverlayData; // 0x5657A0; +0x11E
						// operator new(0xB0) (0x7C8E17), then the constructor
						// (0x5FC380) when the block was had.
						new OverlayClass(type, position, -1);
						if (KeepsData(index)) {
							MapClass::Instance.GetCellAt(position)->OverlayData = kept;
						}
					}
				}
				// The straw (0x552450), the BufferStraw's Buffer (0x43AE50)
				// and its Straw part (0x6C9850) go.
			}
			scratch.Unlock();
		}
		// Unlocked and locked again (in line; the count stays).
		length = ini.ReadUUBlock("OverlayDataPack", block, scratch.Height * scratch.Width); // 0x833474
		if (length > 0) {
			void * const data = scratch.Lock(0, 0);
			{
				BufferStraw packed(data, length);
				LCWStraw unpack(1, 0x2000);
				unpack.Straw::Get_From(&packed);
				for (int y = 0; y < 0x200; ++y) {
					for (int x = 0; x < 0x200; ++x) {
						CellStruct const position{static_cast<short>(x), static_cast<short>(y)};
						unsigned char byte = 0;
						unpack.LCWStraw::Get(&byte, 1);
						if (MapClass::Instance.CoordinatesLegal(position)) {
							MapClass::Instance.GetCellAt(position)->OverlayData = byte; // +0x11E
						}
					}
				}
			}
			scratch.Unlock();
		}
		scratch.Unlock();
		// The surface's Buffer goes (0x43AE50).
	}
	AbstractClass::RemoveAllInactive(); // 0x725C70
}

// gamemd 0x5FD6A0 OverlayClass::Write_INI(CCINIClass &) (?)
void OverlayClass::Write_INI(CCINIClass & ini)
{
	ini.Clear("OVERLAY", nullptr);     // 0x5257C0; the name through the pointer at 0x7EF3A0
	ini.Clear("OverlayPack", nullptr); // 0x833484
	// DSurface::Alternate (0x887310) is read again at each use.
	int height = DSurface::Alternate->GetHeight(); // slot 32
	int width = DSurface::Alternate->GetWidth();   // slot 31
	BufferPipe overlaySink(DSurface::Alternate->Lock(0, 0), height * width); // slot 23; in line (0x43AD00)
	LCWPipe overlayPacker(0, 0x2000);                            // 0x551FF0
	overlayPacker.Pipe::Put_To(&overlaySink);                    // 0x631CC0, a direct call
	int total = PackCells(overlayPacker, false);
	WriteSection(ini, "OverlayPack", total);
	ini.Clear("OverlayDataPack", nullptr); // 0x833474
	height = DSurface::Alternate->GetHeight();
	width = DSurface::Alternate->GetWidth();
	BufferPipe dataSink(DSurface::Alternate->Lock(0, 0), height * width);
	LCWPipe dataPacker(0, 0x2000);
	dataPacker.Pipe::Put_To(&dataSink);
	total = PackCells(dataPacker, true);
	WriteSection(ini, "OverlayDataPack", total);
	// The packers (0x552060), the sinks' Buffers (0x43AE50) and their Pipe
	// parts (0x631C80) go, the second section's first.
}
