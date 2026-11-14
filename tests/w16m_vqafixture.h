#pragma once

// Not game code: the w16m VQA tests' fixtures. A VQA movie is built in
// memory as VQA::Open and VQA::ReadFrame read the format (a FORM / WVQA
// file: the VQHD header, info chunks, the FINF frame table, then each
// frame's chunks; chunk ids as characters, sizes big-endian, chunks padded
// to an even size), and played through a stream handler over those bytes,
// a clock the test moves and a memory handler that counts the blocks it
// hands out.

#include "movie/vqalibrary.h"

#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace W16m {

using ByteList = std::vector<unsigned char>;

// A chunk: its id and body.
struct Chunk
{
	std::string Id;
	ByteList Body;
};

// The bytes of a file being built.
struct Writer
{
	ByteList Data;

	void Raw(void const * bytes, std::size_t count)
	{
		auto const * from = static_cast<unsigned char const *>(bytes);
		Data.insert(Data.end(), from, from + count);
	}
	void Raw(ByteList const & bytes)
	{
		Data.insert(Data.end(), bytes.begin(), bytes.end());
	}
	void Id(std::string const & id)
	{
		Raw(id.data(), 4);
	}
	void U8(unsigned value)
	{
		Data.push_back(static_cast<unsigned char>(value));
	}
	void U16(unsigned value)
	{
		U8(value & 0xFF);
		U8((value >> 8) & 0xFF);
	}
	void U32(unsigned value)
	{
		U16(value & 0xFFFF);
		U16(value >> 16);
	}
	// A chunk header; the size is written by Close.
	std::size_t Open(std::string const & id)
	{
		Id(id);
		std::size_t const at = Data.size();
		U32(0);
		return at;
	}
	void Close(std::size_t at)
	{
		unsigned const size = static_cast<unsigned>(Data.size() - at - 4);
		Data[at] = static_cast<unsigned char>(size >> 24);
		Data[at + 1] = static_cast<unsigned char>(size >> 16);
		Data[at + 2] = static_cast<unsigned char>(size >> 8);
		Data[at + 3] = static_cast<unsigned char>(size);
		if ((size & 1) != 0) {
			U8(0);
		}
	}
	void Put(Chunk const & chunk)
	{
		std::size_t const at = Open(chunk.Id);
		Raw(chunk.Body);
		Close(at);
	}
};

// Little-endian bodies.
inline ByteList Words(std::vector<unsigned> const & values)
{
	Writer writer;
	for (unsigned const value : values) {
		writer.U16(value);
	}
	return writer.Data;
}
inline ByteList Dwords(std::vector<unsigned> const & values)
{
	Writer writer;
	for (unsigned const value : values) {
		writer.U32(value);
	}
	return writer.Data;
}

// A chunk of chunks (LINF, CINF, PINF, MFCI, MSCI, VQFR).
inline ByteList Nest(std::vector<Chunk> const & chunks)
{
	Writer writer;
	for (Chunk const & chunk : chunks) {
		writer.Put(chunk);
	}
	return writer.Data;
}

// LCW: `bytes` as literal runs (0x81 .. 0xBF) and the end command 0x80.
inline ByteList Literal(ByteList const & bytes)
{
	ByteList out;
	std::size_t at = 0;
	while (at < bytes.size()) {
		std::size_t const run = bytes.size() - at < 63 ? bytes.size() - at : 63;
		out.push_back(static_cast<unsigned char>(0x80 | run));
		out.insert(out.end(), bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + run));
		at += run;
	}
	out.push_back(0x80);
	return out;
}

struct Frame
{
	std::vector<Chunk> Before; // top-level chunks first (sound)
	std::vector<Chunk> Chunks; // the frame's chunks
	bool Key = false;
	bool Wrapped = true; // in a VQFR chunk; else at the top level (the last a VPT* chunk)
};

struct Movie
{
	unsigned Version = 2;
	unsigned Flags = 0;
	unsigned Width = 8;
	unsigned Height = 4;
	unsigned BlockWidth = 4;
	unsigned BlockHeight = 2;
	unsigned Rate = 15;
	unsigned Parts = 8;
	unsigned Colors = 256;
	unsigned MaxBlocks = 16;
	unsigned X = 0;
	unsigned Y = 0;
	unsigned MaxPointers = 0;
	unsigned AudioRate = 0;
	unsigned AudioChannels = 0;
	unsigned AudioBits = 0;
	unsigned AltRate = 0;
	unsigned AltChannels = 0;
	unsigned AltBits = 0;
	unsigned ColorMode = 0;
	unsigned MaxCodebook = 0;
	unsigned Preload = 0;
	std::vector<Chunk> Info; // between VQHD and FINF
	std::vector<Frame> Frames;
	std::vector<unsigned> Places; // each frame's place in the file (Build)

	ByteList Build()
	{
		Writer writer;
		std::size_t const form = writer.Open("FORM");
		writer.Id("WVQA");
		Writer header;
		header.U16(Version);
		header.U16(Flags);
		header.U16(static_cast<unsigned>(Frames.size()));
		header.U16(Width);
		header.U16(Height);
		header.U8(BlockWidth);
		header.U8(BlockHeight);
		header.U8(Rate);
		header.U8(Parts);
		header.U16(Colors);
		header.U16(MaxBlocks);
		header.U16(X);
		header.U16(Y);
		header.U16(MaxPointers);
		header.U16(AudioRate);
		header.U8(AudioChannels);
		header.U8(AudioBits);
		header.U16(AltRate);
		header.U8(AltChannels);
		header.U8(AltBits);
		header.U8(ColorMode);
		header.U8(0);
		header.U32(MaxCodebook);
		header.U32(Preload);
		writer.Put(Chunk{"VQHD", header.Data});
		for (Chunk const & chunk : Info) {
			writer.Put(chunk);
		}
		std::size_t const table = writer.Open("FINF");
		for (std::size_t i = 0; i < Frames.size(); ++i) {
			writer.U32(0);
		}
		writer.Close(table);
		Places.clear();
		for (Frame const & frame : Frames) {
			unsigned const place = static_cast<unsigned>(writer.Data.size());
			Places.push_back(place);
			unsigned const entry = (place >> 1) | (frame.Key ? 0x40000000u : 0u);
			std::size_t const at = table + 4 + Places.size() * 4 - 4;
			std::memcpy(writer.Data.data() + at, &entry, 4);
			for (Chunk const & chunk : frame.Before) {
				writer.Put(chunk);
			}
			if (frame.Wrapped) {
				writer.Put(Chunk{"VQFR", Nest(frame.Chunks)});
			} else {
				for (Chunk const & chunk : frame.Chunks) {
					writer.Put(chunk);
				}
			}
		}
		writer.Close(form);
		return writer.Data;
	}
};

// The 8-bit 4x2 codebook entries the tests use: entry k is the 8 bytes
// 0x10 * k + 1 .. 0x10 * k + 8 (rows of four).
inline ByteList Codebook(int entries)
{
	ByteList bytes;
	for (int k = 0; k < entries; ++k) {
		for (int i = 1; i <= 8; ++i) {
			bytes.push_back(static_cast<unsigned char>(0x10 * k + i));
		}
	}
	return bytes;
}

// A palette: entry bytes i & 0x3F.
inline ByteList Palette()
{
	ByteList bytes(0x300);
	for (int i = 0; i < 0x300; ++i) {
		bytes[static_cast<std::size_t>(i)] = static_cast<unsigned char>(i & 0x3F);
	}
	return bytes;
}

// Block pointers: the low bytes, then the high bytes.
inline ByteList Pointers(ByteList const & low, ByteList const & high)
{
	ByteList bytes = low;
	bytes.insert(bytes.end(), high.begin(), high.end());
	return bytes;
}

// The plain movie: an 8x4 picture in four 4x2 blocks, `count` frames at 15
// a second, the first a key frame with a codebook of four entries and the
// palette; frame f's blocks are entries f % 4, (f + 1) % 4, (f + 2) % 4
// and a solid block of colour 0x30 + f.
inline Movie Plain(int count)
{
	Movie movie;
	for (int f = 0; f < count; ++f) {
		Frame frame;
		if (f == 0) {
			frame.Key = true;
			frame.Chunks.push_back(Chunk{"CBF0", Codebook(4)});
			frame.Chunks.push_back(Chunk{"CPL0", Palette()});
		}
		ByteList const low = {static_cast<unsigned char>(f % 4), static_cast<unsigned char>((f + 1) % 4),
			static_cast<unsigned char>((f + 2) % 4), static_cast<unsigned char>(0x30 + f)};
		frame.Chunks.push_back(Chunk{"VPT0", Pointers(low, {0, 0, 0, 0xFF})});
		movie.Frames.push_back(frame);
	}
	return movie;
}

// The picture plain frame `f` draws into an 8x4 buffer (by hand: block
// (row r, column c) covers lines 2r and 2r + 1 at x 4c .. 4c + 3; an
// entry's first four bytes are its upper row).
inline ByteList PlainPicture(int f)
{
	ByteList picture(32);
	int const entries[3] = {f % 4, (f + 1) % 4, (f + 2) % 4};
	for (int block = 0; block < 4; ++block) {
		int const row = block / 2;
		int const column = block % 2;
		for (int line = 0; line < 2; ++line) {
			for (int x = 0; x < 4; ++x) {
				unsigned char value;
				if (block == 3) {
					value = static_cast<unsigned char>(0x30 + f);
				} else {
					value = static_cast<unsigned char>(0x10 * entries[block] + 1 + line * 4 + x);
				}
				picture[static_cast<std::size_t>((row * 2 + line) * 8 + column * 4 + x)] = value;
			}
		}
	}
	return picture;
}

// LCW: `count` bytes of `value` (fill commands 0xFE, a 16-bit count and
// the byte) and the end command 0x80.
inline ByteList FillLCW(unsigned count, unsigned char value)
{
	ByteList out;
	while (count != 0) {
		unsigned const run = count < 0xFFFF ? count : 0xFFFF;
		out.push_back(0xFE);
		out.push_back(static_cast<unsigned char>(run & 0xFF));
		out.push_back(static_cast<unsigned char>(run >> 8));
		out.push_back(value);
		count -= run;
	}
	out.push_back(0x80);
	return out;
}

// A blank movie of any size: 4x2 blocks, `count` frames at 15 a second, the
// first a key frame with a codebook of one entry (Codebook(1)) and the
// palette; every frame's blocks are entry 0, the pointers LCW-filled
// (VPTZ). `colorMode` is the header's byte 0x20 (not used for drawing).
inline Movie Blank(unsigned width, unsigned height, int count, unsigned colorMode = 0)
{
	Movie movie;
	movie.Width = width;
	movie.Height = height;
	movie.Parts = 8;
	movie.ColorMode = colorMode;
	unsigned const blocks = (width / 4) * (height / 2);
	movie.MaxBlocks = 1;
	for (int f = 0; f < count; ++f) {
		Frame frame;
		if (f == 0) {
			frame.Key = true;
			frame.Chunks.push_back(Chunk{"CBF0", Codebook(1)});
			frame.Chunks.push_back(Chunk{"CPL0", Palette()});
		}
		frame.Chunks.push_back(Chunk{"VPTZ", FillLCW(blocks * 2, 0)});
		movie.Frames.push_back(frame);
	}
	return movie;
}

// A movie's bytes to a file in the working directory.
inline bool WriteMovie(char const * name, ByteList const & bytes)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		return false;
	}
	bool const ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
	std::fclose(file);
	return ok;
}

// --- The stream, the clock, the memory -----------------------------------------

struct StreamState
{
	ByteList File;
	long Place = 0;
	bool IsOpen = false;
	bool FailOpen = false;
	std::string Name;
	int Reads = 0;
};

inline StreamState Stream;

inline int StreamHandler(VQAHandle *, int command, void * buffer, int size)
{
	long const length = static_cast<long>(Stream.File.size());
	switch (command) {
	case 3:
		if (Stream.FailOpen) {
			return 1;
		}
		Stream.Name = static_cast<char const *>(buffer);
		Stream.Place = 0;
		Stream.IsOpen = true;
		return 0;
	case 4:
		Stream.IsOpen = false;
		return 0;
	case 5:
		++Stream.Reads;
		if (size < 0 || Stream.Place + size > length) {
			return 1;
		}
		std::memcpy(buffer, Stream.File.data() + Stream.Place, static_cast<std::size_t>(size));
		Stream.Place += size;
		return 0;
	case 7:
	case 8: {
		long const origin = static_cast<long>(reinterpret_cast<std::intptr_t>(buffer)) == 0 ? 0 : Stream.Place;
		long const place = origin + size;
		if (place < 0 || place > length) {
			return 1;
		}
		Stream.Place = place;
		return 0;
	}
	case 9:
		*static_cast<int *>(buffer) = static_cast<int>(length);
		return 0;
	default:
		return 0;
	}
}

inline unsigned Ticks = 0;
inline unsigned TickStep = 0; // added after each reading

inline unsigned Clock(VQAHandle *)
{
	unsigned const now = Ticks;
	Ticks += TickStep;
	return now;
}

inline int LiveBlocks = 0;

inline void * Memory(VQAHandle *, int command, void * block, int size)
{
	switch (command) {
	case 2:
		++LiveBlocks;
		return std::malloc(static_cast<std::size_t>(size));
	case 3:
		if (block != nullptr) {
			--LiveBlocks;
		}
		std::free(block);
		return nullptr;
	case 4:
	case 5:
		return block;
	case 6:
		*static_cast<int *>(block) = -1;
		return nullptr;
	default:
		return nullptr;
	}
}

// The configuration the tests open movies with: the library's defaults,
// then the handlers above, a 60-tick clock, no sound and three frame
// buffers.
inline VQAConfig Config()
{
	VQAConfig config;
	VQA::DefaultConfig(&config);
	config.StreamHandler = &StreamHandler;
	config.MemoryHandler = &Memory;
	config.Timer = &Clock;
	config.TimerRate = 60;
	config.OptionFlags &= ~1u;
	config.Unknown48 = 3;
	return config;
}

// A movie's bytes become the stream's; the clock and counts start over.
inline void Use(ByteList bytes)
{
	Stream = StreamState{};
	Stream.File = std::move(bytes);
	Ticks = 0;
	TickStep = 0;
}

} // namespace W16m
