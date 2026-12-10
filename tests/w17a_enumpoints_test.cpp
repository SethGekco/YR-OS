// The enumerator of a house's connection points (wave 17a):
// HouseClass::EnumConnectionPoints and EnumConnectionPointsClass. Expected
// values by hand from the disassembly. The house is made with the loading
// constructor (HouseClass()), as the house save test does.
// VERIFIES 0x5024F0
// VERIFIES 0x4A0C20
// VERIFIES 0x4A0920
// VERIFIES 0x4A0990
// VERIFIES 0x4A09B0
// VERIFIES 0x4A0A50
// VERIFIES 0x4A0AF0
// VERIFIES 0x4A0B10
// VERIFIES 0x4A0B20
#include "house/enumconnectionpointsclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "platform/storage.h"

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

struct Point : IConnectionPoint
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return static_cast<unsigned long>(++References); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return static_cast<unsigned long>(--References); }
	long OPENYR_SYSTEM_CALL GetConnectionInterface(ClassID *) override { return 0; }
	int References = 1;
};

ClassID const EnumId{0xB196B285, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};

} // namespace

int main()
{
	static HouseClass & house = *new HouseClass(); // never destroyed
	Point a;
	Point b;
	Point c;
	house.WaypointPath.AddItem(&a);
	house.WaypointPath.AddItem(&b);
	house.WaypointPath.AddItem(&c);
	int const objects = LocomotionClass::LocomotorCount;

	Check("enum: E_POINTER without out", house.EnumConnectionPoints(nullptr) == static_cast<long>(0x80004003u));
	IEnumConnectionPoints * points = nullptr;
	Check("enum: made", house.EnumConnectionPoints(&points) == 0 && points != nullptr);
	auto * const made = static_cast<EnumConnectionPointsClass *>(points);
	Check("enum: one reference, every point held", made->RefCount == 1 && made->Index == 0 && made->Points.Count == 3
		&& a.References == 2 && b.References == 2 && c.References == 2);
	Check("enum: the object count", LocomotionClass::LocomotorCount == objects + 1);
	Check("enum: a copy of the list", made->Points.Items != house.WaypointPath.Items && made->Points.Items[2] == &c);

	// QueryInterface.
	void * asked = &a;
	Check("qi: E_POINTER", points->QueryInterface(EnumId, nullptr) == static_cast<long>(0x80004003u));
	Check("qi: IEnumConnectionPoints", points->QueryInterface(EnumId, &asked) == 0 && asked == points && made->RefCount == 2);
	Check("qi: IUnknown", points->QueryInterface(Platform::UnknownId, &asked) == 0 && asked == points && made->RefCount == 3);
	Check("qi: another", points->QueryInterface(Platform::StreamId, &asked) == static_cast<long>(0x80004002u)
		&& asked == nullptr && made->RefCount == 3);
	points->Release();
	points->Release();

	// Next.
	IConnectionPoint * got[4] = {};
	unsigned long fetched = 99;
	Check("next: E_POINTER without the array", points->Next(1, nullptr, &fetched) == static_cast<long>(0x80004003u));
	Check("next: E_POINTER for two without fetched", points->Next(2, got, nullptr) == static_cast<long>(0x80004003u));
	Check("next: one without fetched", points->Next(1, got, nullptr) == 0 && got[0] == &a && made->Index == 1
		&& a.References == 3);
	Check("next: two", points->Next(2, got, &fetched) == 0 && fetched == 2 && got[0] == &b && got[1] == &c
		&& made->Index == 3);
	Check("next: none left: E_FAIL", points->Next(2, got, &fetched) == static_cast<long>(0x80004005u) && fetched == 0);
	Check("reset", points->Reset() == 0 && made->Index == 0);
	Check("skip", points->Skip(2) == 0 && made->Index == 2);
	Check("next: fewer than asked: S_OK", points->Next(3, got, &fetched) == 0 && fetched == 1 && got[0] == &c);
	Check("skip: past the end, unchecked", points->Skip(5) == 0 && made->Index == 8);
	Check("next: past the end", points->Next(1, got, nullptr) == static_cast<long>(0x80004005u));
	a.Release();
	b.Release();
	c.Release();
	c.Release();

	// Clone.
	points->Reset();
	points->Skip(1);
	Check("clone: E_POINTER", points->Clone(nullptr) == static_cast<long>(0x80004003u));
	IEnumConnectionPoints * twin = nullptr;
	Check("clone: made", points->Clone(&twin) == 0 && twin != nullptr && twin != points);
	auto * const copy = static_cast<EnumConnectionPointsClass *>(twin);
	Check("clone: the position, a reference, every point held again", copy->Index == 1 && copy->RefCount == 1
		&& a.References == 3 && b.References == 3 && c.References == 3);

	// Release: the last reference lets go of the points.
	Check("release: one left", twin->Release() == 0 && a.References == 2 && c.References == 2);
	Check("release: the first", points->Release() == 0 && a.References == 1 && b.References == 1 && c.References == 1);
	Check("release: the object count back", LocomotionClass::LocomotorCount == objects);

	// No points: an empty enumerator.
	house.WaypointPath.Clear();
	IEnumConnectionPoints * empty = nullptr;
	Check("empty: made", house.EnumConnectionPoints(&empty) == 0 && static_cast<EnumConnectionPointsClass *>(empty)->Points.Count == 0);
	Check("empty: next fails", empty->Next(1, got, nullptr) == static_cast<long>(0x80004005u));
	empty->Release();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_enumpoints: all passed\n");
	return 0;
}
