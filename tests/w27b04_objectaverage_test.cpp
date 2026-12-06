// ObjectClass::AverageLocation (0x5F6790). Expected values by hand from the
// disassembly: a __fastcall (the result in ECX, the vector in EDX); the
// Location fields (+0x9C, +0xA0, +0xA4) of Items[Count - 1] down to
// Items[0] summed (no slot asked), each sum divided by Count with idiv
// (toward zero), written to the result, which is answered. Count is +0x10
// (not the capacity); an empty vector divides by zero (not run).
#include "fakes.h"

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

// An object whose slots answer other than its fields.
class Odd : public FakeObject
{
public:
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		++Asked;
		*result = CoordStruct{1000000, 1000000, 1000000};
		return result;
	}
	int GetZ() const override
	{
		++Asked;
		return 1000000;
	}
	mutable int Asked = 0;
};

} // namespace

int main()
{
	// VERIFIES 0x5F6790
	Odd a;
	Odd b;
	Odd c;
	Odd past;
	a.Location = CoordStruct{100, -7, 0};
	b.Location = CoordStruct{201, 0, 5};
	c.Location = CoordStruct{0, 0, -6};
	past.Location = CoordStruct{900000, 900000, 900000};
	ObjectClass * items[4] = {&a, &b, &c, &past};
	DynamicVectorClass<ObjectClass *> objects;
	objects.Items = items;
	objects.Capacity = 4;
	objects.IsAllocated = false;
	objects.Count = 3;

	CoordStruct result{-1, -1, -1};
	CoordStruct * const answer = ObjectClass::AverageLocation(&result, objects);
	// (301, -7, -1) over 3: 100, -2, 0 (toward zero, not -3 and -1).
	Check("the result answered", answer == &result);
	Check("the fields' sums over Count, toward zero", result.X == 100 && result.Y == -2 && result.Z == 0);
	Check("no slot asked", a.Asked == 0 && b.Asked == 0 && c.Asked == 0 && past.Asked == 0);

	objects.Count = 1;
	ObjectClass::AverageLocation(&result, objects);
	Check("one object: its Location", result.X == 100 && result.Y == -7 && result.Z == 0);

	objects.Count = 2;
	c.Location = CoordStruct{-3, -3, -3};
	items[1] = &c;
	ObjectClass::AverageLocation(&result, objects);
	// (97, -10, -3) over 2: 48, -5, -1.
	Check("two objects: -3 / 2 is -1", result.X == 48 && result.Y == -5 && result.Z == -1);

	objects.Items = nullptr;
	objects.Capacity = 0;
	objects.Count = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
