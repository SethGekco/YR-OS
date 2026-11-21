// The vectors of Wstring (wave 20a, MultiMission's game modes): their own
// storage functions, which build every item of a new block (array new,
// Wstring::Wstring) and destroy them with it (delete[], ~Wstring).
// Expected values by hand from the disassembly: SetCapacity keeps
// min(old, new) items, assigned over; a caller's block is constructed in
// place and never freed; DynamicVectorClass's cuts Count to the new
// Capacity; capacity 0 is Clear; AddItem grows by the increment 10.
// VERIFIES 0x69D7C0
// VERIFIES 0x69D4B0
// VERIFIES 0x69D520
// VERIFIES 0x69CB00
// VERIFIES 0x69C500
// VERIFIES 0x69C9C0
// VERIFIES 0x69CBC0
#include "runtime/wstring.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A null string (Wstring's buffer null; PeekBuffer answers "" for it).
bool IsNull(Wstring const & text)
{
	return text == static_cast<char const *>(nullptr);
}

// A caller's block of `N` Wstrings, filled with a pattern first so that a
// constructed item (a null buffer) shows.
template<int N>
struct Block
{
	alignas(Wstring) unsigned char Bytes[sizeof(Wstring) * N];
	Block() { std::memset(Bytes, 0xCD, sizeof(Bytes)); }
	Wstring * Items() { return reinterpret_cast<Wstring *>(Bytes); }
	void Destroy()
	{
		for (int i = 0; i < N; ++i) {
			Items()[i].~Wstring();
		}
	}
};

void TestVector()
{
	{
		// 0x69D7C0: a block of 3 built, owned.
		VectorClass<Wstring> v(3, nullptr);
		Check("ctor: capacity 3, owned", v.Capacity == 3 && v.IsAllocated && v.IsInitialized && v.Items != nullptr);
		Check("ctor: items built (null strings)", IsNull(v.Items[0]) && IsNull(v.Items[2]));
		v.Items[0] = "alpha";
		v.Items[1] = "beta";
		v.Items[2] = "gamma";
		// 0x69C9C0: grown, the three assigned over.
		Wstring * const before = v.Items;
		Check("grow: true", v.SetCapacity(5, nullptr));
		Check("grow: new block, owned", v.Items != before && v.Capacity == 5 && v.IsAllocated);
		Check("grow: items kept", v.Items[0] == "alpha" && v.Items[1] == "beta" && v.Items[2] == "gamma");
		Check("grow: the new items null", IsNull(v.Items[3]) && IsNull(v.Items[4]));
		// Shrunk: min(5, 2) kept.
		Check("shrink: true", v.SetCapacity(2, nullptr));
		Check("shrink: two kept", v.Capacity == 2 && v.Items[0] == "alpha" && v.Items[1] == "beta");
		// A caller's block: built in place, not owned.
		Block<4> block;
		Check("caller's block: true", v.SetCapacity(4, block.Items()));
		Check("caller's block: used, not owned", v.Items == block.Items() && v.Capacity == 4 && !v.IsAllocated);
		Check("caller's block: two assigned, two built", v.Items[0] == "alpha" && v.Items[1] == "beta"
			&& IsNull(v.Items[2]) && IsNull(v.Items[3]));
		// 0x69CB00 through capacity 0: a block not owned is left (Items
		// kept, Capacity 0).
		Check("capacity 0: true", v.SetCapacity(0, nullptr));
		Check("capacity 0 is Clear: not owned, Capacity 0", v.Capacity == 0 && !v.IsAllocated && v.Items == block.Items());
		Check("clear: the caller's items alive", block.Items()[0] == "alpha");
		// Owned again, then Clear frees it.
		Check("own again", v.SetCapacity(2, nullptr) && v.IsAllocated && v.Items != block.Items());
		Check("own again: nothing kept from capacity 0", IsNull(v.Items[0]));
		v.Clear();
		Check("clear: Items null, Capacity 0, not owned", v.Items == nullptr && v.Capacity == 0 && !v.IsAllocated);
		block.Destroy();
	}
	{
		// 0x69D4B0: a block the vector does not own outlives it.
		Block<2> block;
		{
			VectorClass<Wstring> v(2, block.Items());
			Check("ctor with a block: used, built, not owned", v.Items == block.Items() && !v.IsAllocated
				&& IsNull(v.Items[1]));
			v.Items[1] = "kept";
		}
		Check("dtor: the caller's block untouched", block.Items()[1] == "kept");
		block.Destroy();
	}
	{
		// Capacity 0: no block.
		VectorClass<Wstring> v;
		Check("ctor 0: no block", v.Items == nullptr && v.Capacity == 0 && !v.IsAllocated);
	}
}

void TestDynamicVector()
{
	{
		DynamicVectorClass<Wstring> d;
		char name[8];
		for (int i = 0; i < 12; ++i) {
			std::snprintf(name, sizeof(name), "m%d", i);
			d.AddItem(Wstring(name));
		}
		Check("add 12: Count 12, Capacity 20 (two growths of 10)", d.Count == 12 && d.Capacity == 20 && d.IsAllocated);
		Check("add 12: first, tenth and last", d.Items[0] == "m0" && d.Items[9] == "m9" && d.Items[11] == "m11");
		Check("add 12: past Count built", IsNull(d.Items[12]) && IsNull(d.Items[19]));
		// 0x69CBC0: shrunk, Count cut to the Capacity.
		Check("shrink: true", d.SetCapacity(5, nullptr));
		Check("shrink: Count cut to 5", d.Count == 5 && d.Capacity == 5 && d.Items[4] == "m4");
		// Grown: Count kept.
		Check("grow: true", d.SetCapacity(8, nullptr) && d.Count == 5 && d.Capacity == 8 && d.Items[0] == "m0");
		// A caller's block.
		Block<6> block;
		Check("caller's block", d.SetCapacity(6, block.Items()) && d.Items == block.Items() && !d.IsAllocated
			&& d.Count == 5 && d.Items[4] == "m4" && IsNull(d.Items[5]));
		// Capacity 0: 0x69C500, Count 0 first; the block is not freed.
		Check("capacity 0: true", d.SetCapacity(0, nullptr));
		Check("capacity 0 is Clear", d.Count == 0 && d.Capacity == 0 && !d.IsAllocated);
		Check("clear: the caller's items alive", block.Items()[2] == "m2");
		d.AddItem(Wstring("again"));
		Check("add after clear: a block of 10 owned", d.Count == 1 && d.Capacity == 10 && d.IsAllocated && d.Items[0] == "again");
		d.Clear();
		Check("clear: empty", d.Count == 0 && d.Items == nullptr && d.Capacity == 0 && !d.IsAllocated);
		block.Destroy();
	}
	{
		// 0x69D520: the heap vector with its owned items deleted (each item
		// destroyed with the block; nothing to see but that it returns).
		DynamicVectorClass<Wstring> * const d = new DynamicVectorClass<Wstring>();
		d->AddItem(Wstring("one"));
		d->AddItem(Wstring("two"));
		Check("heap vector: two items", d->Count == 2 && d->Items[1] == "two");
		delete d;
		// A not owned block survives the destructor.
		Block<3> block;
		{
			DynamicVectorClass<Wstring> e(3, block.Items());
			e.AddItem(Wstring("in block"));
			Check("dynamic with a block", e.Items == block.Items() && e.Count == 1 && !e.IsAllocated);
		}
		Check("dtor: the caller's block untouched", block.Items()[0] == "in block");
		block.Destroy();
	}
}

} // namespace

int main()
{
	TestVector();
	TestDynamicVector();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
