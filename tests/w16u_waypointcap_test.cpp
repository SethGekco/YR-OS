// The two SetCapacity bodies of the waypoint vectors (wave 16b, upper
// range), called through the vtables as AddItem and the owners do.
// Expected values by hand from the disassembly of 0x764110 and 0x7642E0.
// The caller's-buffer cases check the deliberate change (the elements fill
// the buffer from its start; the original starts them four bytes in, after
// the array's count).
// VERIFIES 0x764110
// VERIFIES 0x7642E0
#include "map/waypointpathclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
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

WaypointClass const A{0x100, 0x200, 1};
WaypointClass const B{0x300, 0x400, 2};
WaypointClass const Zero{0, 0, 0};
WaypointClass const Junk{0x55, 0x66, 0x77};

template<class Vector>
bool Grows(Vector & vector)
{
	VectorClass<WaypointClass> & base = vector; // slot 2 through the vtable
	return base.SetCapacity(5, nullptr);
}

} // namespace

int main()
{
	// DynamicVectorClass<WaypointClass>: from nothing, every waypoint zero.
	DynamicVectorClass<WaypointClass> path;
	Check("dynamic: grows from nothing", Grows(path) && path.Items != nullptr && path.Capacity == 5
		&& path.IsAllocated && path.IsInitialized && path.Count == 0);
	bool zero = true;
	for (int i = 0; i < 5; ++i) {
		zero = zero && path.Items[i] == Zero;
	}
	Check("dynamic: the new block all zero", zero);
	path.AddItem(A);
	path.AddItem(B);
	for (int i = 2; i < 5; ++i) {
		path.Items[i] = Junk;
	}
	VectorClass<WaypointClass> & dynamic = path;
	Check("dynamic: to 8, the five copied, the rest zero", dynamic.SetCapacity(8, nullptr) && path.Capacity == 8
		&& path.Items[0] == A && path.Items[1] == B && path.Items[4] == Junk && path.Items[5] == Zero
		&& path.Items[7] == Zero && path.Count == 2 && path.IsAllocated);
	Check("dynamic: down to 1, the count cut", dynamic.SetCapacity(1, nullptr) && path.Capacity == 1
		&& path.Items[0] == A && path.Count == 1);
	// The caller's buffer (FIX WaypointBufferCookie; the executable's
	// array new puts its count first and overruns the buffer by four
	// bytes): built zero from its start, the old waypoints that fit copied
	// in, not owned.
	if constexpr (Fixes::Enabled) {
		WaypointClass buffer[3] = {Junk, Junk, Junk};
		Check("dynamic: a caller's buffer (FIX)", dynamic.SetCapacity(3, buffer) && path.Items == buffer && path.Capacity == 3
			&& !path.IsAllocated && buffer[0] == A && buffer[1] == Zero && buffer[2] == Zero && path.Count == 1);
		// AddItem grows it by the increment through the same body.
		path.AddItem(B);
		path.AddItem(B);
		path.AddItem(A);
		Check("dynamic: a caller's buffer does not grow (FIX)", path.Count == 3 && path.Capacity == 3);
	}
	path.Items = nullptr;
	path.Capacity = 0;
	path.Count = 0;
	Check("dynamic: AddItem grows an empty vector by 10", path.AddItem(B) && path.Capacity == 10 && path.IsAllocated
		&& path.Items[0] == B && path.Items[9] == Zero);
	Check("dynamic: capacity 0 clears", dynamic.SetCapacity(0, nullptr) && path.Items == nullptr && path.Capacity == 0
		&& path.Count == 0 && !path.IsAllocated);

	// VectorClass<WaypointClass>: the same without a count.
	VectorClass<WaypointClass> plain;
	Check("plain: grows from nothing", plain.SetCapacity(4, nullptr) && plain.Capacity == 4 && plain.IsAllocated
		&& plain.Items[0] == Zero && plain.Items[3] == Zero);
	plain.Items[0] = A;
	plain.Items[3] = B;
	Check("plain: down to 2", plain.SetCapacity(2, nullptr) && plain.Capacity == 2 && plain.Items[0] == A
		&& plain.Items[1] == Zero);
	if constexpr (Fixes::Enabled) {
		WaypointClass mine[4] = {Junk, Junk, Junk, Junk};
		Check("plain: a caller's buffer (FIX)", plain.SetCapacity(4, mine) && plain.Items == mine && !plain.IsAllocated
			&& mine[0] == A && mine[1] == Zero && mine[2] == Zero && mine[3] == Zero);
	} else {
		// The array new's count in the first word, the waypoints from four
		// bytes in (room for the four bytes past the four here).
		WaypointClass mine[5] = {Junk, Junk, Junk, Junk, Junk};
		unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(mine);
		int count = 0;
		bool const set = plain.SetCapacity(4, mine);
		std::memcpy(&count, bytes, 4);
		Check("plain: a caller's buffer, the count first", set && count == 4 && !plain.IsAllocated
			&& reinterpret_cast<unsigned char const *>(plain.Items) == bytes + 4
			&& plain.Items[0] == A && plain.Items[1] == Zero && plain.Items[3] == Zero);
	}
	Check("plain: capacity 0 clears", plain.SetCapacity(0, nullptr) && plain.Capacity == 0 && !plain.IsAllocated);
	plain.Items = nullptr;

	if (failures == 0) {
		std::printf("w16u_waypointcap_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
