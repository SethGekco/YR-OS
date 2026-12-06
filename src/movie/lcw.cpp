#include "movie/lcw.h"

#include "runtime/fixes.h"

#include <cstdint>

// gamemd 0x7C81DB LCW_Uncompress(void const *, void *, int) (?)
int LCW_Uncompress(void const * source, void * dest, int size)
{
	unsigned char const * in = static_cast<unsigned char const *>(source);
	unsigned char * const start = static_cast<unsigned char *>(dest);
	unsigned char * out = start;
	// A first byte of 0 marks the relative form.
	bool const relative = in[0] == 0;
	if (relative) {
		++in;
	}
	auto word = [&in]() -> unsigned {
		unsigned const value = static_cast<unsigned>(in[0]) | (static_cast<unsigned>(in[1]) << 8);
		in += 2;
		return value;
	};
	for (;;) {
		// What is left, signed: the absolute form stops on 0 or a negative
		// count, the relative form only on 0 (its clamps are unsigned).
		std::intptr_t const leftSigned = static_cast<std::intptr_t>(size) - (out - start);
		if (leftSigned == 0 || (!relative && leftSigned < 0)) {
			break;
		}
		unsigned const left = static_cast<unsigned>(leftSigned);
		unsigned const command = *in++;
		if ((command & 0x80) == 0) {
			// Short copy from behind.
			unsigned count = (command >> 4) + 3;
			if (count > left) {
				count = left;
			}
			unsigned const offset = ((command & 0x0F) << 8) | *in++;
			unsigned char const * from = out - offset;
			while (count-- != 0) {
				*out++ = *from++;
			}
			continue;
		}
		if ((command & 0x40) == 0) {
			if (command == 0x80) {
				break;
			}
			// Literal bytes.
			unsigned count = command & 0x3F;
			if (count > left) {
				count = left;
			}
			while (count-- != 0) {
				*out++ = *in++;
			}
			continue;
		}
		unsigned count = (command & 0x3F) + 3;
		if (command == 0xFE) {
			// A run of one byte.
			count = word();
			unsigned char const value = *in++;
			if (count > left) {
				count = left;
			}
			while (count-- != 0) {
				*out++ = value;
			}
			continue;
		}
		if (command == 0xFF) {
			count = word();
		}
		unsigned const place = word();
		unsigned char const * from = relative ? out - place : start + place;
		if (count > left) {
			count = left;
		}
		while (count-- != 0) {
			*out++ = *from++;
		}
	}
	return static_cast<int>(out - start);
}

// gamemd 0x7C8110 LCW_Uncompress_Absolute(void const *, void *, int) (?)
int LCW_Uncompress_Absolute(void const * source, void * dest, int size)
{
	unsigned char const * in = static_cast<unsigned char const *>(source); // EBX / ESI
	unsigned char * const start = static_cast<unsigned char *>(dest);       // [ebp-4]
	unsigned char * out = start;                                              // EDI
	if constexpr (Fixes::Enabled) {
		// FIX LCWAbsoluteNegativeSize: the executable takes the count left
		// (the end, dest + size, less the place written) as unsigned, so a
		// negative size bounds no command and the end is never met; this
		// writes nothing then.
		if (size < 0) {
			return 0;
		}
	}
	for (;;) {
		// EAX = the end less the place written, 32 bits (`sub` / `je`).
		std::uint32_t const left = static_cast<std::uint32_t>(size) - static_cast<std::uint32_t>(out - start); // [ebp-8]
		if (left == 0) {
			break;
		}
		unsigned const command = *in++; // `lodsb`: AL only, EAX's high bits stay the count left's
		std::uint32_t high = left & 0xFFFF0000u;
		if constexpr (Fixes::Enabled) {
			// FIX LCWAbsoluteOffsetHigh: the executable loads a copy's offset
			// or place into AX of the count left, so with 64 KB or more left
			// the copy reads from 64 KB (or more) further back or on (before
			// the buffer or past what was written); this takes the offset or
			// place alone.
			high = 0;
		}
		if ((command & 0x80) == 0) {
			// A short copy from behind: (bits 4 .. 6) + 3 bytes.
			std::uint32_t count = (command >> 4) + 3u;
			if (count > left) { // `jbe`
				count = left;
			}
			std::uint32_t const offset = high | ((command & 0x0Fu) << 8) | *in++;
			unsigned char const * from = out - offset;
			while (count-- != 0) {
				*out++ = *from++; // `rep movsb`, byte by byte
			}
			continue;
		}
		if ((command & 0x40) == 0) {
			if (command == 0x80) {
				break;
			}
			std::uint32_t count = command & 0x3Fu;
			if (count > left) {
				count = left;
			}
			while (count-- != 0) {
				*out++ = *in++;
			}
			continue;
		}
		std::uint32_t count = (command & 0x3Fu) + 3u;
		auto const word = [&in]() -> std::uint32_t {
			std::uint32_t const value = static_cast<std::uint32_t>(in[0]) | (static_cast<std::uint32_t>(in[1]) << 8);
			in += 2;
			return value;
		};
		if (command == 0xFE) {
			count = word(); // `sub %eax, %eax` first: a whole word
			unsigned char const value = *in++;
			if (count > left) {
				count = left;
			}
			while (count-- != 0) {
				*out++ = value;
			}
			continue;
		}
		if (command == 0xFF) {
			count = word();
			high = 0; // `sub %eax, %eax` before the count's word
		}
		std::uint32_t const place = high | word();
		unsigned char const * from = start + place;
		if (count > left) {
			count = left;
		}
		while (count-- != 0) {
			*out++ = *from++;
		}
	}
	return static_cast<int>(out - start);
}

// gamemd 0x551E50 LCW_Comp(void const *, void *, int) (?)
int LCW_Comp(void const * source, void * dest, int length)
{
	unsigned char const * const in = static_cast<unsigned char const *>(source);
	unsigned char * const out = static_cast<unsigned char *>(dest);
	if constexpr (Fixes::Enabled) {
		// FIX LcwCompShortSource: the executable packs one byte past the
		// source for a single byte (and two for none, the first copied as
		// a literal before any test); this gives no byte the end mark
		// alone and one byte its literal and the end mark.
		if (length < 1) {
			out[0] = 0x80;
			return 1;
		}
		if (length < 2) {
			out[0] = 0x81;
			out[1] = in[0];
			out[2] = 0x80;
			return 3;
		}
	}
	unsigned const end = static_cast<unsigned>(length);
	unsigned o = 0;        // the next output byte
	unsigned literal = 0;  // the literal command being extended
	bool extending = true; // the last command was that literal
	out[o++] = 0x81;
	out[o++] = in[0];
	unsigned s = 1;
	unsigned bestPlace = 0;
	do {
		unsigned search = 0; // the whole source so far, from its start
		unsigned best = 1;
		for (;;) {
			unsigned char const value = in[s];
			// A long run: the byte 0x40 ahead compared.
			// FIX LcwCompRunLookahead: the executable compares the byte
			// 0x40 ahead even past the source's end (a read past it; such
			// a run cannot reach 0x41 bytes, so the answer is the same);
			// this compares only within the source.
			if ((!Fixes::Enabled || s + 0x40 < end) && in[s + 0x40] == value) {
				unsigned stop = s;
				while (stop < end && in[stop] == value) {
					++stop;
				}
				// Quirk kept: a run reaching the end stops a byte short.
				if (stop == end) {
					--stop;
				}
				unsigned const run = stop - s;
				if (run >= 0x41) {
					extending = false;
					out[o++] = 0xFE;
					out[o++] = static_cast<unsigned char>(run);
					out[o++] = static_cast<unsigned char>(run >> 8);
					out[o++] = value;
					s = stop;
					continue;
				}
			}
			// The earlier places holding this byte, each a match.
			while (search < s) {
				unsigned place = search;
				while (place < s && in[place] != value) {
					++place;
				}
				if (place == s) {
					break;
				}
				search = place + 1;
				// Only a match that can be as long as the best is measured.
				if (in[s + best - 1] != in[place + best - 1]) {
					continue;
				}
				unsigned matched = 0;
				while (s + matched < end && in[s + matched] == in[place + matched]) {
					++matched;
				}
				if (matched >= best) {
					best = matched;
					bestPlace = place;
				}
			}
			break;
		}

		if (best <= 2) {
			if (!extending) {
				literal = o;
				out[o++] = 0x80;
			}
			if (out[literal] == 0xBF) {
				literal = o;
				out[o++] = 0x80;
			}
			++out[literal];
			out[o++] = in[s++];
			extending = true;
			continue;
		}
		unsigned const back = s - bestPlace;
		if (best <= 10 && back <= 0xFFF) {
			out[o++] = static_cast<unsigned char>(((best - 3) << 4) + (back >> 8));
			out[o++] = static_cast<unsigned char>(back);
		} else {
			if (best <= 0x40) {
				out[o++] = static_cast<unsigned char>((best - 3) | 0xC0);
			} else {
				out[o++] = 0xFF;
				out[o++] = static_cast<unsigned char>(best);
				out[o++] = static_cast<unsigned char>(best >> 8);
			}
			out[o++] = static_cast<unsigned char>(bestPlace);
			out[o++] = static_cast<unsigned char>(bestPlace >> 8);
		}
		s += best;
		extending = false;
	} while (s < end);
	out[o++] = 0x80;
	return static_cast<int>(o);
}

namespace {

// The body of both copies of the game's decoder (0x551C60, a __fastcall
// with a third argument it never reads, and 0x552640, a __cdecl of two):
// their code is the same instruction for instruction.
int UncompBody(void const * source, int sourceLength, void * dest, int room)
{
	unsigned char const * const in = static_cast<unsigned char const *>(source);
	unsigned char * const out = static_cast<unsigned char *>(dest);
	// FIX LcwDamagedStream: the executable trusts the stream (its third
	// argument is never read): a command reads past the stream, writes
	// past the room or copies from outside it as it says. This stops the
	// decoder there, answering the bytes written so far, and drops the
	// fill's stores outside the room.
	constexpr bool Guarded = Fixes::Enabled;
	long const inEnd = sourceLength;
	long const roomEnd = room;
	long const align = static_cast<long>(reinterpret_cast<std::uintptr_t>(dest) & 3);
	long at = 0;
	long pos = 0;
	auto word = [&]() -> long {
		long const value = static_cast<long>(in[at]) | (static_cast<long>(in[at + 1]) << 8);
		at += 2;
		return value;
	};
	auto store = [&](long where, unsigned char value) {
		if (!Guarded || (where >= 0 && where < roomEnd)) {
			out[where] = value;
		}
	};
	for (;;) {
		if (Guarded && at >= inEnd) {
			break;
		}
		unsigned const command = in[at++];
		if ((command & 0x80) == 0) {
			// Relative: (bits 4 .. 6) + 3 bytes from 12 bits back.
			if (Guarded && at >= inEnd) {
				break;
			}
			long const back = (static_cast<long>(command & 0x0F) << 8) | in[at++];
			long const count = static_cast<long>(command >> 4) + 3;
			if (Guarded && (back > pos || pos + count > roomEnd)) {
				break;
			}
			for (long i = 0; i < count; ++i, ++pos) {
				out[pos] = out[pos - back];
			}
			continue;
		}
		if ((command & 0x40) == 0) {
			if (command == 0x80) {
				break;
			}
			long const count = command & 0x3F;
			if (Guarded && (at + count > inEnd || pos + count > roomEnd)) {
				break;
			}
			for (long i = 0; i < count; ++i) {
				out[pos++] = in[at++];
			}
			continue;
		}
		if (command == 0xFE) {
			if (Guarded && at + 3 > inEnd) {
				break;
			}
			long const count = word();
			unsigned char const value = in[at++];
			if (Guarded && pos + count > roomEnd) {
				break;
			}
			// To the next 4-byte address, eight bytes at a time, the rest;
			// see the declaration.
			long const head = 4 - ((align + pos) & 3);
			for (long i = 0; i < head; ++i) {
				store(pos + i, value);
			}
			long const rest = count - head;
			long const tail = ((rest % 4) + 4) % 4;
			long const middleStart = pos + head;
			long const middleEnd = middleStart + (rest - tail);
			for (long block = middleStart; block < middleEnd; block += 8) {
				for (long i = 0; i < 8; ++i) {
					store(block + i, value);
				}
			}
			for (long i = 0; i < tail; ++i) {
				store(middleEnd + i, value);
			}
			pos += count;
			continue;
		}
		long count = 0;
		if (command == 0xFF) {
			if (Guarded && at + 4 > inEnd) {
				break;
			}
			count = word();
		} else {
			if (Guarded && at + 2 > inEnd) {
				break;
			}
			count = static_cast<long>(command & 0x3F) + 3;
		}
		long const from = word();
		if (Guarded && (from + count > roomEnd || pos + count > roomEnd)) {
			break;
		}
		for (long i = 0; i < count; ++i) {
			out[pos++] = out[from + i];
		}
	}
	return static_cast<int>(pos);
}

} // namespace

// gamemd 0x551C60 LCW_Uncomp(void const *, void *, unsigned long) (?)
int LCW_Uncomp(void const * source, int sourceLength, void * dest, int room)
{
	return UncompBody(source, sourceLength, dest, room);
}

// gamemd 0x552640 LCW_Uncomp_Cdecl(void const *, void *) (?)
int LCW_Uncomp_Cdecl(void const * source, int sourceLength, void * dest, int room)
{
	return UncompBody(source, sourceLength, dest, room);
}
