// A delta sound decoder (audio/deltasound.h), wave 25a: hand-written
// assembly with no source, converted from the disassembly.

#include "audio/deltasound.h"

#include "runtime/fixes.h"

#include <cstring>

signed char const DeltaSound::TwoBitSteps[4] = {-2, -1, 0, 1}; // 0x7C5D92
signed char const DeltaSound::FourBitSteps[16] = {-9, -8, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 8}; // 0x7C5D96

namespace {

// The sample plus a step, held to 0 .. 0xFF: the byte add's carry with a
// negative step means no borrow (kept), without it the sample goes to 0;
// with a step of 0 or more a carry sends it to 0xFF.
unsigned char Stepped(unsigned char sample, signed char step)
{
	unsigned const sum = static_cast<unsigned>(sample) + static_cast<unsigned char>(step);
	bool const carry = sum > 0xFF;
	if (step < 0) {
		return carry ? static_cast<unsigned char>(sum) : 0;
	}
	return carry ? 0xFF : static_cast<unsigned char>(sum);
}

} // namespace

// gamemd 0x7C5BC0 DeltaSound::Decompress(void const *, void *, int) (?)
int DeltaSound::Decompress(void const * source, void * dest, int size)
{
	int read = 0; // [ebp-8]
	if (source == nullptr || dest == nullptr || size == 0) {
		return read;
	}
	unsigned char const * in = static_cast<unsigned char const *>(source); // ESI
	unsigned char * out = static_cast<unsigned char *>(dest);              // EDI
	int left = size;           // ECX, compared signed
	unsigned char sample = 0x80; // DL
	while (left > 0) {
		unsigned char const code = *in;
		unsigned const kind = code >> 6;   // AH after `shl $2, %eax`
		unsigned const low = code & 0x3Fu; // AL after `shr $2, %al`
		if constexpr (Fixes::Enabled) {
			// FIX DeltaSoundBound: the executable writes a code's samples
			// whole when fewer than they are left to make (up to 256 bytes
			// past `size`); this stops before such a code.
			int const made = kind == 0 ? 4 * static_cast<int>(low + 1)
				: kind == 1 ? 2 * static_cast<int>(low + 1)
				: kind == 2 && (low & 0x20u) != 0 ? 1
				: static_cast<int>(low + 1);
			if (made > left) {
				return read;
			}
		}
		++read;
		++in;
		if (kind == 2) {
			if ((low & 0x20u) != 0) {
				// `shl $3` / `sar $3`: the low five bits as a signed delta.
				int const delta = static_cast<signed char>(static_cast<unsigned char>(low << 3)) >> 3;
				sample = static_cast<unsigned char>(sample + delta);
				*out++ = sample;
				--left;
				continue;
			}
			unsigned const count = low + 1;
			// `rep movsw`, then the odd byte by `rep movsb`. Modelling:
			// copied a byte at a time, forward (the same unless the two
			// buffers overlap by one byte).
			for (unsigned i = 0; i < count; ++i) {
				out[i] = in[i];
			}
			in += count;
			out += count;
			read += static_cast<int>(count);
			left -= static_cast<int>(count);
			sample = out[-1];
			continue;
		}
		unsigned count = low + 1; // AL, `dec` / `jne`
		if (kind == 1) {
			do {
				unsigned char const codes = *in++;
				++read;
				unsigned char const first = Stepped(sample, FourBitSteps[codes & 0xFu]);
				unsigned char const second = Stepped(first, FourBitSteps[codes >> 4]);
				out[0] = first;
				out[1] = second;
				left -= 2;
				out += 2;
				sample = second;
			} while (--count != 0);
		} else if (kind == 0) {
			do {
				unsigned char const codes = *in++;
				++read;
				for (int k = 0; k < 4; ++k) {
					sample = Stepped(sample, TwoBitSteps[(codes >> (2 * k)) & 3u]);
					out[k] = sample; // gathered in EDX by `ror`, written as one dword
				}
				left -= 4;
				out += 4;
			} while (--count != 0);
		} else {
			std::memset(out, sample, count); // `rep stosb`
			out += count;
			left -= static_cast<int>(count);
		}
	}
	return read;
}
