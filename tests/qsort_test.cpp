// VERIFIES 0x7C8B48 (CRT::qsort), VERIFIES 0x7C8C9C (CRT::shortsort) and
// VERIFIES 0x7C8CEA (CRT::swap). The expected orders of equal keys come from
// a Python model of the pseudocode (scratch w2b_qsort_model.py): elements
// are (key, tag) pairs compared on the key only, and the tag order after the
// sort is what the algorithm decides.
#include "runtime/qsort.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Pair
{
	int Key;
	char Tag;
};

int ComparePairs(void const * left, void const * right)
{
	int const a = static_cast<Pair const *>(left)->Key;
	int const b = static_cast<Pair const *>(right)->Key;
	return a == b ? 0 : (a < b ? -1 : 1);
}

// Sorts `pairs` and returns the tags in order as a string.
char const * Tags(Pair * pairs, int count)
{
	static char text[64];
	CRT_qsort(pairs, static_cast<std::size_t>(count), sizeof(Pair), ComparePairs);
	for (int i = 0; i < count; ++i) {
		text[i] = pairs[i].Tag;
	}
	text[count] = '\0';
	return text;
}

} // namespace

int main()
{
	// Twelve elements with duplicates: the quicksort path (more than eight).
	Pair dups12[] = {{3, 'a'}, {1, 'b'}, {3, 'c'}, {2, 'd'}, {1, 'e'}, {3, 'f'}, {2, 'g'}, {1, 'h'}, {3, 'i'}, {2, 'j'}, {1, 'k'}, {3, 'l'}};
	Check("twelve with duplicates", std::strcmp(Tags(dups12, 12), "bkehdgjifcla") == 0);

	// Nine: one partition step, then short sorts.
	Pair dups9[] = {{5, 'a'}, {5, 'b'}, {1, 'c'}, {5, 'd'}, {2, 'e'}, {5, 'f'}, {1, 'g'}, {5, 'h'}, {2, 'i'}};
	Check("nine with duplicates", std::strcmp(Tags(dups9, 9), "gceifbhad") == 0);

	// Five: the short sort alone.
	Pair short5[] = {{2, 'a'}, {1, 'b'}, {2, 'c'}, {1, 'd'}, {2, 'e'}};
	Check("short sort", std::strcmp(Tags(short5, 5), "bdcea") == 0);

	// Two equal keys swap places.
	Pair pair[] = {{7, 'a'}, {7, 'b'}};
	Check("two equal keys", std::strcmp(Tags(pair, 2), "ba") == 0);

	// Twenty elements over four keys.
	Pair collide20[20];
	for (int i = 0; i < 20; ++i) {
		collide20[i] = Pair{i % 4, static_cast<char>('a' + i)};
	}
	Check("twenty over four keys", std::strcmp(Tags(collide20, 20), "qameinrbfjcgkoshdptl") == 0);

	// Distinct keys end up sorted.
	Pair desc[15];
	for (int i = 0; i < 15; ++i) {
		desc[i] = Pair{15 - i, 'x'};
	}
	Tags(desc, 15);
	bool sorted = true;
	for (int i = 0; i < 15; ++i) {
		sorted = sorted && desc[i].Key == i + 1;
	}
	Check("descending input sorted", sorted);

	// Nothing happens for fewer than two elements or a zero width.
	Pair one[] = {{9, 'z'}};
	CRT_qsort(one, 1, sizeof(Pair), ComparePairs);
	Check("one element untouched", one[0].Key == 9 && one[0].Tag == 'z');
	Pair two[] = {{2, 'a'}, {1, 'b'}};
	CRT_qsort(two, 2, 0, ComparePairs);
	Check("zero width untouched", two[0].Key == 2);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
