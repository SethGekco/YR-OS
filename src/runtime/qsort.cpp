#include "runtime/qsort.h"

namespace {

// gamemd 0x7C8CEA CRT::swap(char *, char *, size_t)
// Exchanges two elements byte by byte; nothing happens for the same element.
void Swap(char * a, char * b, std::size_t width)
{
	if (a != b) {
		for (; width != 0; --width) {
			char const t = *a;
			*a++ = *b;
			*b++ = t;
		}
	}
}

// gamemd 0x7C8C9C CRT::shortsort(char *, char *, size_t, compare)
// Selection sort of the run lo..hi (inclusive): the largest remaining
// element is swapped to the end each pass. `compare(p, max) > 0` moves the
// maximum, so among equal keys the earliest stays the maximum.
void ShortSort(char * lo, char * hi, std::size_t width, int (*compare)(void const *, void const *))
{
	while (lo < hi) {
		char * max = lo;
		for (char * p = lo + width; p <= hi; p += width) {
			if (compare(p, max) > 0) {
				max = p;
			}
		}
		Swap(max, hi, width);
		hi -= width;
	}
}

} // namespace

// gamemd 0x7C8B48 CRT::qsort(void *, size_t, size_t, compare)
void CRT_qsort(void * base, std::size_t count, std::size_t width,
	int (*compare)(void const *, void const *))
{
	// 30 entries, as in the executable (two arrays of 30 dwords); enough
	// for any 32-bit array because the smaller partition is always pushed.
	char * lostk[30];
	char * histk[30];
	int stkptr = 0;

	if (count < 2 || width == 0) {
		return;
	}

	char * lo = static_cast<char *>(base);
	char * hi = lo + width * (count - 1);

recurse:
	std::size_t const size = static_cast<std::size_t>(hi - lo) / width + 1;

	if (size <= 8) {
		ShortSort(lo, hi, width, compare);
	} else {
		// The middle element becomes the pivot and is swapped to the front;
		// `loguy` walks up over elements <= pivot, `higuy` down over
		// elements >= pivot, swapping the pair that stops them.
		char * mid = lo + (size / 2) * width;
		Swap(mid, lo, width);

		char * loguy = lo;
		char * higuy = hi + width;
		for (;;) {
			do {
				loguy += width;
			} while (loguy <= hi && compare(loguy, lo) <= 0);

			do {
				higuy -= width;
			} while (higuy > lo && compare(higuy, lo) >= 0);

			if (higuy < loguy) {
				break;
			}
			Swap(loguy, higuy, width);
		}

		Swap(lo, higuy, width);

		// The larger of the two partitions goes on the stack, the smaller
		// is sorted next. A partition of one element is dropped.
		if ((higuy - lo) - 1 >= hi - loguy) {
			if (lo + width < higuy) {
				lostk[stkptr] = lo;
				histk[stkptr] = higuy - width;
				++stkptr;
			}
			if (loguy < hi) {
				lo = loguy;
				goto recurse;
			}
		} else {
			if (loguy < hi) {
				lostk[stkptr] = loguy;
				histk[stkptr] = hi;
				++stkptr;
			}
			if (lo + width < higuy) {
				hi = higuy - width;
				goto recurse;
			}
		}
	}

	--stkptr;
	if (stkptr >= 0) {
		lo = lostk[stkptr];
		hi = histk[stkptr];
		goto recurse;
	}
}
