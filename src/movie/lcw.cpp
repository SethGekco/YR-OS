#include "movie/lcw.h"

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
