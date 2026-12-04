// The storage's sum and difference into a separate result (wave 25b, the
// code between the functions; no call in the executable reaches them):
// 0x6C96E0 (other + this) and 0x6C9780 (this - other), each made on the
// x87 and stored as a float, both chopped (round toward zero), into a
// zeroed local first and then copied to the result. Expected values by
// hand: 1 + 1.5 * 2^-24 lies between two floats and chops to 1 (round to
// nearest would give the next float up); 1 - 2^-26 chops to the float
// below 1 (round to nearest would give 1).
// VERIFIES 0x6C96E0
// VERIFIES 0x6C9780
#include "runtime/storageclass.h"

#include <cmath>
#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

StorageClass Of(float a, float b, float c, float d)
{
	StorageClass storage;
	storage.Tiberiums[0] = a;
	storage.Tiberiums[1] = b;
	storage.Tiberiums[2] = c;
	storage.Tiberiums[3] = d;
	return storage;
}

void TestSum()
{
	StorageClass const self = Of(1.5f, 2.25f, -3.0f, 1.0f);
	StorageClass const other = Of(0.5f, 1.0f, 10.0f, std::ldexp(1.5f, -24));
	StorageClass result = Of(9.0f, 9.0f, 9.0f, 9.0f);
	StorageClass * const answer = self.Sum(&result, &other);
	Check("sum: answers the result", answer == &result);
	Check("sum: element by element", result.Tiberiums[0] == 2.0f && result.Tiberiums[1] == 3.25f
		&& result.Tiberiums[2] == 7.0f);
	Check("sum: chopped toward zero", result.Tiberiums[3] == 1.0f);
	Check("sum: this unchanged", self.Tiberiums[0] == 1.5f && self.Tiberiums[3] == 1.0f);
	// The result may be this itself (the local is filled first).
	StorageClass same = Of(1.0f, 2.0f, 3.0f, 4.0f);
	same.Sum(&same, &same);
	Check("sum: into this", same.Tiberiums[0] == 2.0f && same.Tiberiums[3] == 8.0f);
}

void TestDifference()
{
	StorageClass const self = Of(1.5f, 2.25f, -3.0f, 1.0f);
	StorageClass const other = Of(0.5f, 1.0f, 10.0f, std::ldexp(1.0f, -26));
	StorageClass result;
	StorageClass * const answer = self.Difference(&result, &other);
	Check("difference: answers the result", answer == &result);
	Check("difference: this less other", result.Tiberiums[0] == 1.0f && result.Tiberiums[1] == 1.25f
		&& result.Tiberiums[2] == -13.0f);
	Check("difference: chopped toward zero", result.Tiberiums[3] == std::nextafter(1.0f, 0.0f));
	Check("difference: this unchanged", self.Tiberiums[0] == 1.5f && self.Tiberiums[3] == 1.0f);
	// A negative difference chops toward zero too: -1 - 2^-26 gives -1.
	StorageClass const minusOne = Of(-1.0f, 0.0f, 0.0f, 0.0f);
	StorageClass const tiny = Of(std::ldexp(1.0f, -26), 0.0f, 0.0f, 0.0f);
	minusOne.Difference(&result, &tiny);
	Check("difference: a negative value chops up", result.Tiberiums[0] == -1.0f && result.Tiberiums[1] == 0.0f);
}

} // namespace

int main()
{
	TestSum();
	TestDifference();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_storage: all checks passed\n");
	return 0;
}
