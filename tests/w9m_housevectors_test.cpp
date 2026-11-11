// The vector members the executable has for HouseClass's AngerStruct and
// ScoutStruct (src/house/housevectors.cpp). Expected values by hand from
// the pseudocode.
#include "house/houseclass.h"

#include <cstdint>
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

HouseClass * Fake(int n)
{
	return reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1000 * n));
}

} // namespace

int main()
{
	// AngerStruct.
	{
		VectorClass<AngerStruct> plain;
		// VERIFIES 0x50EEE0
		Check("anger: room for three, built as zeroes", plain.SetCapacity(3, nullptr) && plain.Capacity == 3
			&& plain.IsAllocated && plain.Items[2].House == nullptr && plain.Items[2].AngerLevel == 0);
		plain.Items[0] = AngerStruct{Fake(1), 40};
		plain.Items[1] = AngerStruct{Fake(2), 50};
		Check("anger: grown, the items kept, the new ones zero", plain.SetCapacity(5, nullptr) && plain.Capacity == 5
			&& plain.Items[0].AngerLevel == 40 && plain.Items[1].House == Fake(2) && plain.Items[4].House == nullptr
			&& plain.Items[4].AngerLevel == 0);
		AngerStruct buffer[2] = {{Fake(9), 9}, {Fake(9), 9}};
		Check("anger: a caller's buffer is built over, then takes the items", plain.SetCapacity(2, buffer)
			&& plain.Items == buffer && !plain.IsAllocated && buffer[0].AngerLevel == 40 && buffer[1].AngerLevel == 50);
		Check("anger: zero clears", plain.SetCapacity(0, nullptr) && plain.Capacity == 0);
		plain.SetCapacity(3, nullptr);
		plain.Items[1] = AngerStruct{Fake(2), 50};
		// VERIFIES 0x50E5B0
		AngerStruct const got = plain.GetItem(1);
		Check("anger: GetItem copies both fields", got.House == Fake(2) && got.AngerLevel == 50);
		// VERIFIES 0x50F000
		Check("anger: found by both fields", plain.FindItemIndex(AngerStruct{Fake(2), 50}) == 1
			&& plain.FindItemIndex(AngerStruct{Fake(2), 51}) == -1 && plain.FindItemIndex(AngerStruct{Fake(3), 50}) == -1);
		plain.IsInitialized = false;
		Check("anger: an uninitialized vector answers 0", plain.FindItemIndex(AngerStruct{Fake(3), 50}) == 0);
		plain.IsInitialized = true;
		// VERIFIES 0x50EE80
		VectorClass<AngerStruct> twin;
		twin.SetCapacity(3, nullptr);
		twin.Items[1] = AngerStruct{Fake(2), 50};
		Check("anger: equal vectors", plain == twin);
		twin.Items[1].AngerLevel = 49;
		Check("anger: a different level", !(plain == twin));
		twin.Items[1] = AngerStruct{Fake(3), 50};
		Check("anger: a different house", !(plain == twin));

		DynamicVectorClass<AngerStruct> list;
		// VERIFIES 0x50F070
		Check("anger list: grows by its step through AddItem", list.AddItem(AngerStruct{Fake(1), 7}) && list.Capacity == 10
			&& list.Count == 1 && list.Items[9].House == nullptr && list.Items[9].AngerLevel == 0);
		list.Count = 6;
		Check("anger list: shrinking cuts the count", list.SetCapacity(4, nullptr) && list.Count == 4 && list.Items[0].AngerLevel == 7);
		// VERIFIES 0x50F170
		list.Items[3] = AngerStruct{Fake(5), 1};
		Check("anger list: found among the counted items", list.FindItemIndex(AngerStruct{Fake(5), 1}) == 3);
		list.Count = 3;
		Check("anger list: not beyond the count", list.FindItemIndex(AngerStruct{Fake(5), 1}) == -1);
	}
	// ScoutStruct.
	{
		VectorClass<ScoutStruct> plain;
		// VERIFIES 0x50F210
		Check("scout: room for three, built as zeroes", plain.SetCapacity(3, nullptr) && plain.Capacity == 3
			&& plain.Items[2].House == nullptr && !plain.Items[2].IsPreferred);
		plain.Items[0] = ScoutStruct{Fake(1), true};
		Check("scout: grown, the items kept", plain.SetCapacity(4, nullptr) && plain.Items[0].House == Fake(1)
			&& plain.Items[0].IsPreferred && plain.Items[3].House == nullptr && !plain.Items[3].IsPreferred);
		// VERIFIES 0x50E620
		ScoutStruct const got = plain.GetItem(0);
		Check("scout: GetItem copies the house and the flag", got.House == Fake(1) && got.IsPreferred);
		// VERIFIES 0x50F330
		Check("scout: found by house and flag", plain.FindItemIndex(ScoutStruct{Fake(1), true}) == 0
			&& plain.FindItemIndex(ScoutStruct{Fake(1), false}) == -1);
		// VERIFIES 0x50F1B0
		VectorClass<ScoutStruct> twin;
		twin.SetCapacity(4, nullptr);
		twin.Items[0] = ScoutStruct{Fake(1), true};
		Check("scout: equal vectors", plain == twin);
		twin.Items[0].IsPreferred = false;
		Check("scout: a different flag", !(plain == twin));

		DynamicVectorClass<ScoutStruct> list;
		// VERIFIES 0x50F3A0
		Check("scout list: grows by its step", list.AddItem(ScoutStruct{Fake(2), true}) && list.Capacity == 10
			&& list.Items[9].House == nullptr && !list.Items[9].IsPreferred);
		ScoutStruct buffer[2] = {{Fake(9), true}, {Fake(9), true}};
		list.Count = 5;
		Check("scout list: a caller's buffer, the count cut", list.SetCapacity(2, buffer) && list.Items == buffer
			&& list.Count == 2 && buffer[0].House == Fake(2) && buffer[1].House == nullptr && !buffer[1].IsPreferred);
		// VERIFIES 0x50F4A0
		Check("scout list: found among the counted items", list.FindItemIndex(ScoutStruct{Fake(2), true}) == 0
			&& list.FindItemIndex(ScoutStruct{Fake(2), false}) == -1);
	}
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
