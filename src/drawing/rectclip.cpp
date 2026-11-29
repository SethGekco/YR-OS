// Two rectangle helpers (drawing/rectclip.h), wave 25a: hand-written
// assembly with no source, converted from the disassembly.

#include "drawing/rectclip.h"

#include <cstdint>

namespace {

// The 32-bit wrapping sum and difference the assembly makes.
int Add(int a, int b)
{
	return static_cast<int>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}

int Sub(int a, int b)
{
	return static_cast<int>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}

// A corner's outcode: bit 3 left of 0, bit 2 right of `width`, bit 1
// above 0, bit 0 below `height` (`shld` of the four signs, `xor $5`).
unsigned Outcode(int x, int y, int width, int height)
{
	unsigned code = 0;
	code = code << 1 | (x < 0 ? 1u : 0u);
	code = code << 1 | (Sub(Sub(x, width), 1) < 0 ? 1u : 0u);
	code = code << 1 | (y < 0 ? 1u : 0u);
	code = code << 1 | (Sub(Sub(y, height), 1) < 0 ? 1u : 0u);
	return code ^ 5u;
}

// One axis of Confine.
bool Confine_Axis(int * at, int size, int limit)
{
	int const negated = Sub(0, *at);                    // `neg`
	int const past = Sub(Sub(Add(*at, size), limit), 1); // at + size - limit - 1
	if ((negated & past) < 0) { // `test` / `jl`: at > 0 and at + size <= limit
		return false;
	}
	if (negated < 0) {
		*at = Sub(*at, Add(past, 1)); // limit - size
	} else {
		*at = 0;
	}
	return true;
}

} // namespace

// gamemd 0x7C5DB0 RectClip::Clip(int *, int *, int *, int *, int, int) (?)
int RectClip::Clip(int * x, int * y, int * w, int * h, int width, int height)
{
	unsigned const first = Outcode(*x, *y, width, height);                     // CL
	unsigned const second = Outcode(Add(*x, *w), Add(*y, *h), width, height); // DL
	if ((first & second) != 0) {
		return -1;
	}
	if ((first | second) == 0) {
		return 0;
	}
	if ((first & 8u) != 0) {
		*w = Add(*w, *x);
		*x = 0;
	}
	if ((first & 2u) != 0) {
		*h = Add(*h, *y);
		*y = 0;
	}
	if ((second & 4u) != 0) {
		*w = Sub(width, *x);
		if (width <= *x) { // `jle` after the `sub`
			return -1;
		}
	}
	if ((second & 1u) != 0) {
		*h = Sub(height, *y);
		if (height <= *y) {
			return -1;
		}
	}
	return 1;
}

// gamemd 0x7C5E7E RectClip::Confine(int *, int *, int, int, int, int) (?)
int RectClip::Confine(int * x, int * y, int w, int h, int width, int height)
{
	int moved = 0; // EAX
	if (Confine_Axis(x, w, width)) {
		moved = 1;
	}
	if (Confine_Axis(y, h, height)) {
		moved = 1;
	}
	return moved;
}
