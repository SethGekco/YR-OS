#include "graphics/readpcx.h"

#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "library/delta1.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"

#include <cstdint>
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
// cursor goes back to the start. Modelling: the executable's block is
// uninitialized stack (garbage C++ cannot reproduce); here it starts
// zeroed (a file shorter than the block leaves the rest of it as it was
// in both).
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
// (the pseudocode lost the stack). The unpacked bytes are written without
// bounds: a run past a three-plane line's end, or past the surface's last
// pixel of a picture unpacked at once, writes beyond the block (and a
// three-plane picture wider than its planes reads past its line); FIX
// PCXUnpackBound drops those bytes and reads them as 0. Modelling: with
// `buffer`, the executable builds the surface's Buffer from the address
// of its own temporary Buffer object (a stack address) instead of
// `buffer`, so the pixels go into its own stack frame; here they go to
// `buffer` as meant. No mod sees it: the game's callers (the MSPCXAnim
// constructors) pass no buffer.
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
		// The pixel block's size (the line by line path never passes it).
		long long const product = static_cast<long long>(bytesPerPixel) * height * width;
		unsigned const capacity = product > 0 ? static_cast<unsigned>(product) : 0u;
		in.Fill();
		unsigned const bytesPerLine = header.BytesPerLine;
		unsigned const columns = static_cast<unsigned>(width);
		unsigned const rowCount = static_cast<unsigned>(height);

		// LIBRARY Delta1 (Phobos 0.1): four planes (32 bits) as three.
		if (header.Planes == 3 || (Library::Points && Library::Delta1::Full_Colour_Planes(header.Planes))) {
			unsigned char * const line = static_cast<unsigned char *>(::operator new(lineBytes, std::nothrow));
			if (line == nullptr) {
				surface->Unlock();  // slot 24
				delete surface;     // slot 0
				return nullptr;     // the file stays open
			}
			// The line is written and read without bounds.
			auto put = [&](unsigned index, unsigned char value) {
				if constexpr (Fixes::Enabled) {
					// FIX PCXUnpackBound: the executable writes the unpacked
					// bytes without bounds (a damaged file's run past a
					// three-plane line's end, or past the last pixel of a
					// picture unpacked at once, writes past the block) and
					// reads a line past its end for a picture wider than its
					// planes; this drops the bytes past the end and reads
					// them as 0.
					if (index >= lineBytes) {
						return;
					}
				}
				line[index] = value;
			};
			auto at = [&](unsigned index) -> unsigned {
				if constexpr (Fixes::Enabled) {
					if (index >= lineBytes) { // FIX PCXUnpackBound
						return 0u;
					}
				}
				return line[index];
			};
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
							put(x, value);
							++x;
							--count;
						} while (count != 0);
					} else {
						put(x, byte);
						++x;
					}
				} while (x < lineBytes);
				for (unsigned column = 0; column < columns; ++column) {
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
						if constexpr (Fixes::Enabled) {
							if (index + k >= capacity) { // FIX PCXUnpackBound
								continue;
							}
						}
						pixels[index + k] = value; // past the block for a run past the end
					}
					index += count;
				} else {
					// A literal is never past the end: the loop stops there.
					pixels[index] = byte;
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

// gamemd 0x7B0B00 PCX_Pack_Line(int, unsigned char const *, unsigned char *) (?)
int PCX_Pack_Line(int count, unsigned char const * source, unsigned char * target)
{
	int out = 0;
	unsigned char run = 1;
	unsigned char current = *source;
	if (count >= 2) {
		for (int left = count - 1; left != 0; --left) {
			unsigned char const next = *++source;
			if (next == current) {
				++run;
				if (run == 0x2F) {
					// 47 of a kind: 0xEF (0xC0 | 0x2F) and the byte; the run
					// counts from 0 again (the byte goes on as the current one).
					target[out] = 0xEF;
					target[out + 1] = next;
					out += 2;
					run = 0;
				}
			} else {
				if (run != 0) {
					if (run == 1 && (current & 0xC0) != 0xC0) {
						target[out] = current;
						out += 1;
					} else {
						target[out] = static_cast<unsigned char>(run | 0xC0);
						target[out + 1] = current;
						out += 2;
					}
				}
				run = 1;
				current = next;
			}
		}
		if (run == 0) {
			return out;
		}
		if (run != 1) {
			target[out] = static_cast<unsigned char>(run | 0xC0);
			target[out + 1] = current;
			return out + 2;
		}
	}
	// One of a kind left: the byte alone unless it reads as a count.
	if ((current & 0xC0) == 0xC0) {
		target[out] = static_cast<unsigned char>(run | 0xC0);
		out += 1;
	}
	target[out] = current;
	return out + 1;
}

namespace {

// One component of a 16-bit pixel as a byte (inline in 0x7B05C0): the
// pixel shifted right as a word by `down` (the low five bits of the
// count; 16 or more leaves nothing), the low byte shifted left by `up`
// (as a byte: 8 or more leaves nothing).
unsigned char Component(std::uint16_t pixel, int down, int up)
{
	unsigned const d = static_cast<unsigned>(down) & 0x1F;
	unsigned const u = static_cast<unsigned>(up) & 0x1F;
	unsigned char const low = d >= 16 ? 0 : static_cast<unsigned char>(pixel >> d);
	return u >= 8 ? 0 : static_cast<unsigned char>(low << u);
}

// One byte written to the file (slot 12).
void Put(FileClass * file, unsigned char value)
{
	file->WriteBytes(&value, 1);
}

} // namespace

// gamemd 0x7B05C0 Write_PCX_File(FileClass *, Surface *, BytePalette *) (?)
int Write_PCX_File(FileClass * file, Surface * surface, BytePalette * palette)
{
	int const width = surface->GetWidth();   // slot 31
	int const height = surface->GetHeight(); // slot 32
	bool const wide = surface->GetBytesPerPixel() == 2; // slot 28
	// The header (0x80 bytes, zero but for these): ZSoft (10), version 5,
	// run-length encoded, 8 bits a plane; the window 0, 0 to width - 1,
	// height - 1 (words); the resolution and the screen size the width
	// and height; three planes for a 16-bit surface, else one; a line of
	// `width` bytes a plane; palette kind 1.
	unsigned char header[0x80] = {};
	auto const word = [&header](int offset, int value) {
		std::uint16_t const w = static_cast<std::uint16_t>(value);
		std::memcpy(header + offset, &w, 2);
	};
	header[0x00] = 10;
	header[0x01] = 5;
	header[0x02] = 1;
	header[0x03] = 8;
	word(0x08, width - 1);
	word(0x0A, height - 1);
	word(0x0C, width);
	word(0x0E, height);
	header[0x41] = wide ? 3 : 1;
	word(0x42, width);
	word(0x44, 1);
	word(0x46, width);
	word(0x48, height);
	bool opened = false;
	if (!file->HasHandle()) { // slot 6
		file->Open(FileAccessMode::Write); // slot 7 (2); the answer is not looked at
		opened = true;
	}
	file->WriteBytes(header, 0x80); // slot 12
	// The rows: the window's last line from the header, as a word, plus
	// one (the width and height are read again from the surface).
	int const rows = (static_cast<int>(static_cast<std::uint16_t>(height - 1)) & 0xFFFF) + 1;
	int const columns = static_cast<std::uint16_t>(width); // BytesPerLine (+0x42)
	if (wide) {
		// Each line split into red, green and blue planes of bytes
		// (Drawing's colour layout undone), packed one after another into
		// a block of ten times the width and written in one go.
		unsigned char * const red = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(surface->GetWidth())));   // 0x7C8E17
		unsigned char * const green = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(surface->GetWidth())));
		unsigned char * const blue = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(surface->GetWidth())));
		unsigned char * const packed = static_cast<unsigned char *>(::operator new(static_cast<std::size_t>(surface->GetWidth()) * 10));
		for (int y = 0; y < rows; ++y) {
			std::uint16_t const * line = static_cast<std::uint16_t const *>(surface->Lock(0, y)); // slot 23
			if (line == nullptr) {
				// Quirk kept: true, the four blocks kept (leaked) and the
				// file left open.
				return 1;
			}
			for (int x = 0; x < surface->GetWidth(); ++x) { // the width asked each time round
				std::uint16_t const pixel = *line++;
				red[x] = Component(pixel, Drawing::RedShiftLeft, Drawing::RedShiftRight);       // 0x8A0DD0, 0x8A0DD4
				green[x] = Component(pixel, Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A0DE0, 0x8A0DE4
				blue[x] = Component(pixel, Drawing::BlueShiftLeft, Drawing::BlueShiftRight);    // 0x8A0DD8, 0x8A0DDC
			}
			surface->Unlock(); // slot 24
			int length = PCX_Pack_Line(surface->GetWidth(), red, packed); // 0x7B0B00
			length += PCX_Pack_Line(surface->GetWidth(), green, packed + length);
			length += PCX_Pack_Line(surface->GetWidth(), blue, packed + length);
			file->WriteBytes(packed, length);
		}
		::operator delete(red); // 0x7C8B3D
		::operator delete(green);
		::operator delete(blue);
		::operator delete(packed);
	} else {
		// Each line's bytes packed straight to the file, a byte at a time
		// (PCX_Pack_Line's steps with the file as the target).
		for (int y = 0; y < rows; ++y) {
			unsigned char const * line = static_cast<unsigned char const *>(surface->Lock(0, y)); // slot 23
			bool skip = false;
			if constexpr (Fixes::Enabled) {
				// FIX PcxNullLine: the executable reads the line unchecked
				// (a fault for a line that cannot be locked); this skips
				// it (still unlocked).
				skip = line == nullptr;
			}
			if (!skip) {
				unsigned char run = 1;
				unsigned char current = *line;
				bool tail = true;
				if (columns > 1) {
					for (int left = columns - 1; left != 0; --left) {
						unsigned char const next = *++line;
						if (next == current) {
							++run;
							if (run == 0x2F) {
								Put(file, 0xEF); // the byte at 0x7F7930
								Put(file, next);
								run = 0;
							}
						} else {
							if (run != 0) {
								if (run != 1 || (current & 0xC0) == 0xC0) {
									Put(file, static_cast<unsigned char>(run | 0xC0));
								}
								Put(file, current);
							}
							run = 1;
							current = next;
						}
					}
					tail = run != 0;
				}
				if (tail) {
					if (run != 1 || (current & 0xC0) == 0xC0) {
						Put(file, static_cast<unsigned char>(run | 0xC0));
					}
					Put(file, current);
				}
			}
			surface->Unlock(); // slot 24
		}
	}
	// Quirk kept: the palette's mark (12) is written for three planes too.
	Put(file, 0x0C);
	if (surface->GetBytesPerPixel() == 1) {
		bool skip = false;
		if constexpr (Fixes::Enabled) {
			// FIX PcxNullPalette: the executable copies the 768 bytes from
			// a null palette unchecked (a fault); this writes no colours.
			skip = palette == nullptr;
		}
		if (!skip) {
			unsigned char colours[0x300];
			std::memcpy(colours, palette, 0x300); // 0x7CA090
			file->WriteBytes(colours, 0x300);
		}
	}
	if (opened) {
		file->Close(); // slot 13
	}
	return 0;
}
