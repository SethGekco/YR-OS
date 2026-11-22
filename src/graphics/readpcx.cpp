#include "graphics/readpcx.h"

#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "runtime/pending.h"

#include <cstring>
#include <new>

namespace {

// The PCX file header (128 bytes, read into a stack block). Names from
// the PCX format; only the fields the reader looks at matter.
struct PCXHeader
{
	unsigned char Manufacturer;  // +0x00 10 for ZSoft
	unsigned char Version;       // +0x01
	unsigned char Encoding;      // +0x02
	unsigned char BitsPerPixel;  // +0x03
	unsigned short XMin;         // +0x04
	unsigned short YMin;         // +0x06
	unsigned short XMax;         // +0x08
	unsigned short YMax;         // +0x0A
	unsigned short HDpi;         // +0x0C
	unsigned short VDpi;         // +0x0E
	unsigned char Palette16[48]; // +0x10
	unsigned char Reserved;      // +0x40
	unsigned char Planes;        // +0x41
	unsigned short BytesPerLine; // +0x42
	unsigned char Rest[60];      // +0x44
};
static_assert(sizeof(PCXHeader) == 0x80, "the PCX header is 128 bytes");

// The read-ahead: a byte is taken and the cursor moved on; when the cursor
// reaches the block's end the next 2,048 bytes are read (slot 9) and the
// cursor goes back to the start. The original's block is uninitialized
// stack; here it starts zeroed (a file shorter than the block leaves the
// rest of it as it was in both).
struct ReadAhead
{
	explicit ReadAhead(FileClass * file) : File(file), At(Block) { std::memset(Block, 0, sizeof(Block)); }

	void Fill() { File->ReadBytes(Block, sizeof(Block)); }

	void Advance()
	{
		++At;
		if (At >= Block + sizeof(Block)) {
			Fill();
			At = Block;
		}
	}

	unsigned char Take()
	{
		unsigned char const byte = *At;
		Advance();
		return byte;
	}

	FileClass * File;
	unsigned char Block[0x800];
	unsigned char * At;
};

bool IsRun(unsigned char byte)
{
	return (byte & 0xC0) == 0xC0;
}

// A 16-bit pixel of the three components in the drawing code's format:
// each shifted right then left by its pair of counts (sar / shl; the
// counts are taken modulo 32 as the x86 does).
unsigned short Pack(unsigned red, unsigned green, unsigned blue)
{
	unsigned const r = (red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31);
	unsigned const g = (green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31);
	unsigned const b = (blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31);
	return static_cast<unsigned short>(b | g | r);
}

} // namespace

// gamemd 0x630310 Read_PCX_File(CCFileClass *, void *, void *, int)
// A __fastcall (`file` in ECX, `palette` in EDX). From the disassembly
// (the pseudocode lost the stack). The original writes the unpacked bytes
// without bounds: a run past a line's end, or past the surface's last
// pixel, wrote beyond the block (and a three-plane picture wider than its
// planes read past its line); here those bytes are dropped (and read as
// 0). With `buffer`, the original builds the surface's Buffer from the
// address of its own temporary Buffer object (a stack address) instead of
// `buffer`, so the pixels went into its own stack frame; here they go to
// `buffer` as meant. The game's callers (the MSPCXAnim constructors) pass
// no buffer.
Surface * Read_PCX_File(CCFileClass * file, void * palette, void * buffer, int size)
{
	if (!file->Exists(false)) { // slot 5
		return nullptr;
	}
	file->Open(FileAccessMode::Read); // slot 7
	PCXHeader header;
	std::memset(&header, 0, sizeof(header));
	file->ReadBytes(&header, sizeof(header)); // slot 9
	if (header.Manufacturer != 10 && header.Version != 5 && header.BitsPerPixel != 8) {
		return nullptr; // the file stays open
	}

	int const width = static_cast<int>(header.XMax) - static_cast<int>(header.XMin) + 1;
	int height = static_cast<int>(header.YMax) - static_cast<int>(header.YMin) + 1;
	unsigned const lineBytes = static_cast<unsigned>(header.BytesPerLine) * header.Planes;
	int const bytesPerPixel = header.Planes != 1 ? 2 : 1;

	Surface * surface = nullptr;
	if (buffer != nullptr) {
		// The rows that fit, less one (an unsigned division).
		int const rows = static_cast<int>(static_cast<unsigned>(size) / static_cast<unsigned>(width)) - 1;
		if (rows < height) {
			height = rows;
		}
		surface = new (std::nothrow) BSurface(width, height, bytesPerPixel, buffer); // 0x20 bytes
	} else {
		surface = new (std::nothrow) BSurface(width, height, bytesPerPixel, nullptr);
	}
	if (surface == nullptr) {
		return nullptr; // the file stays open
	}

	ReadAhead in(file);
	unsigned char * const pixels = static_cast<unsigned char *>(surface->Lock(0, 0)); // slot 23
	if (pixels != nullptr) {
		// The pixel block's size, for the bounds the original lacks.
		long long const product = static_cast<long long>(bytesPerPixel) * height * width;
		unsigned const capacity = product > 0 ? static_cast<unsigned>(product) : 0u;
		in.Fill();
		unsigned const bytesPerLine = header.BytesPerLine;
		unsigned const columns = static_cast<unsigned>(width);
		unsigned const rowCount = static_cast<unsigned>(height);

		if (header.Planes == 3) {
			unsigned char * const line = static_cast<unsigned char *>(::operator new(lineBytes, std::nothrow));
			if (line == nullptr) {
				surface->Unlock();  // slot 24
				delete surface;     // slot 0
				return nullptr;     // the file stays open
			}
			unsigned written = 0; // bytes of 16-bit pixels written
			for (unsigned row = rowCount; row != 0; --row) {
				unsigned x = 0;
				do {
					unsigned char const byte = in.Take();
					if (IsRun(byte)) {
						unsigned char const value = in.Take();
						// A count of 0 runs 256 times (the byte counter wraps).
						unsigned char count = static_cast<unsigned char>(byte & 0x3F);
						do {
							if (x < lineBytes) {
								line[x] = value;
							}
							++x;
							--count;
						} while (count != 0);
					} else {
						if (x < lineBytes) {
							line[x] = byte;
						}
						++x;
					}
				} while (x < lineBytes);
				for (unsigned column = 0; column < columns; ++column) {
					auto at = [&](unsigned index) -> unsigned { return index < lineBytes ? line[index] : 0u; };
					unsigned short const pixel = Pack(at(column), at(bytesPerLine + column), at(2 * bytesPerLine + column));
					if (written + 2 <= capacity) {
						std::memcpy(pixels + written, &pixel, 2);
					}
					written += 2;
				}
			}
			::operator delete(line); // 0x7C8B3D
			surface->Unlock();
		} else if (bytesPerLine == columns) {
			// The whole picture at once.
			unsigned const total = rowCount * columns;
			unsigned index = 0;
			while (index < total) {
				unsigned char const byte = in.Take();
				if (IsRun(byte)) {
					unsigned const count = byte & 0x3Fu;
					unsigned char const value = in.Take();
					for (unsigned k = 0; k < count; ++k) {
						if (index + k < capacity) {
							pixels[index + k] = value;
						}
					}
					index += count;
				} else {
					if (index < capacity) {
						pixels[index] = byte;
					}
					++index;
				}
			}
			surface->Unlock();
		} else {
			// Line by line: the bytes past the width are dropped. A literal
			// byte past the width does not count toward the line (quirk
			// kept: the line then goes on until a run carries it past its
			// end).
			unsigned x = 0;
			unsigned char last = 0;
			unsigned char * rowStart = pixels;
			for (unsigned row = rowCount; row != 0; --row) {
				x = 0;
				if (bytesPerLine != 0) {
					do {
						unsigned char const byte = in.Take();
						last = byte;
						if (IsRun(byte)) {
							unsigned const count = byte & 0x3Fu;
							last = static_cast<unsigned char>(count);
							unsigned char const value = in.Take();
							for (unsigned k = 0; k < count; ++k) {
								if (x + k < columns) {
									std::size_t const offset = static_cast<std::size_t>(rowStart - pixels) + x + k;
									if (offset < capacity) {
										rowStart[x + k] = value;
									}
								}
							}
							x += count;
						} else if (x < columns) {
							std::size_t const offset = static_cast<std::size_t>(rowStart - pixels) + x;
							if (offset < capacity) {
								rowStart[x] = byte;
							}
							++x;
						}
					} while (x < bytesPerLine);
				}
				rowStart += columns;
			}
			// The original then looks one byte further when the last line
			// ended at the width, and skips a run's value byte; neither is
			// kept, but either may read the next block from the file.
			if (x == columns) {
				last = in.Take();
			}
			if (IsRun(last)) {
				in.Advance();
			}
			surface->Unlock();
		}
	}

	if (palette != nullptr && header.Planes == 1) {
		file->Seek(-0x300, FileSeekMode::End); // slot 10
		file->ReadBytes(palette, 0x300);
	}
	file->Close(); // slot 13
	return surface;
}

// pending 0x7B05C0 Write_PCX_File(CCFileClass *, Surface *, BytePalette *) (?)
int Write_PCX_File(CCFileClass * file, Surface * surface, BytePalette * palette)
{
	return Pending::Call<int>(0x7B05C0, file, surface, palette);
}
