// The plain structures (src/core/basicstructures.cpp,
// src/runtime/structures.cpp, src/runtime/cellcoords.cpp) against the
// executable: coordinates, cells, points, rectangles, colours, directions,
// and the VectorClass instantiations for CoordStruct and Point2D.
//
// Layouts: CellStruct (2 shorts), Point2D (2 ints), CoordStruct (3 ints),
// RectangleStruct (4 ints), ColorStruct (3 bytes) and DirStruct (a word
// and its padding word) are the executable's in the 32-bit build; so is
// VectorClass (vtable, Items +0x04, Capacity +0x08, IsInitialized +0x0C,
// IsAllocated +0x0D) and DynamicVectorClass (Count +0x10,
// CapacityIncrement +0x14).
#include "match.h"

#include <algorithm>
#include <climits>
#include <new>

#include "core/basicstructures.h"
#include "runtime/cellcoords.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

using Match::Cdecl;
using Match::Fastcall;
using Match::Thiscall;

namespace {

CoordStruct Any_Coord(Match::Context & c)
{
	return CoordStruct(c.Random.AnyInt(), c.Random.AnyInt(), c.Random.AnyInt());
}

// Map coordinates: what the game measures (a few hundred cells of 256
// leptons, heights to a few thousand).
CoordStruct Map_Coord(Match::Context & c)
{
	return CoordStruct(c.Random.Range(-0x40000, 0x40000), c.Random.Range(-0x40000, 0x40000), c.Random.Range(-5000, 50000));
}

CellStruct Any_Cell(Match::Context & c)
{
	return CellStruct(c.Random.AnyShort(), c.Random.AnyShort());
}

Point2D Any_Point(Match::Context & c)
{
	return Point2D(c.Random.AnyInt(), c.Random.AnyInt());
}

DirStruct Any_Dir(Match::Context & c)
{
	DirStruct d;
	d.Raw = static_cast<unsigned short>(c.Random.AnyShort());
	d.Padding = static_cast<unsigned short>(c.Random.Chance(50) ? 0 : c.Random.Bits());
	return d;
}

ColorStruct Any_Color(Match::Context & c)
{
	ColorStruct color;
	unsigned const bits = c.Random.Bits();
	color.R = static_cast<unsigned char>(bits);
	color.G = static_cast<unsigned char>(bits >> 8);
	color.B = static_cast<unsigned char>(bits >> 16);
	if (c.Random.Chance(10))
		color.R = color.G = color.B = c.Random.Chance(50) ? 0 : 255;
	return color;
}

// A result slot filled with a pattern, so that what a function leaves
// alone shows as alike on both sides.
template<class T>
T Blank()
{
	T value;
	std::memset(static_cast<void *>(&value), 0xA5, sizeof value);
	return value;
}

} // namespace

// ---------------------------------------------------------------------------
// basicstructures.cpp

MATCH(0x413A30, "CoordStruct::Coord2Cell", 3000)
{
	CoordStruct const coord = c.Random.Chance(50) ? Map_Coord(c) : Any_Coord(c);
	c.Note("(%d, %d, %d)", coord.X, coord.Y, coord.Z);
	CellStruct theirs = Blank<CellStruct>(), ours = Blank<CellStruct>();
	if (!c.Theirs([&] { Thiscall<CellStruct *>(0x413A30, &coord, &theirs); }) || !c.Ours([&] { ours = Coord2Cell(coord); }))
		return;
	c.Expect("cell", theirs, ours);
}

MATCH(0x437160, "CoordStruct::operator-")
{
	CoordStruct const a = Any_Coord(c), b = Any_Coord(c);
	c.Note("(%d, %d, %d) - (%d, %d, %d)", a.X, a.Y, a.Z, b.X, b.Y, b.Z);
	CoordStruct theirs = Blank<CoordStruct>(), ours = Blank<CoordStruct>();
	if (!c.Theirs([&] { Thiscall<CoordStruct *>(0x437160, &a, &theirs, &b); }) || !c.Ours([&] { ours = a - b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x6CE240, "CoordStruct::operator+")
{
	CoordStruct const a = Any_Coord(c), b = Any_Coord(c);
	c.Note("(%d, %d, %d) + (%d, %d, %d)", a.X, a.Y, a.Z, b.X, b.Y, b.Z);
	CoordStruct theirs = Blank<CoordStruct>(), ours = Blank<CoordStruct>();
	if (!c.Theirs([&] { Thiscall<CoordStruct *>(0x6CE240, &a, &theirs, &b); }) || !c.Ours([&] { ours = a + b; }))
		return;
	c.Expect("result", theirs, ours);
}

// INT_MIN / -1 faults in the executable (idiv overflow): such a run is
// skipped.
MATCH(0x710700, "CoordStruct::operator/", 3000)
{
	CoordStruct const a = Any_Coord(c);
	int const divisor = c.Random.Chance(10) ? 0 : c.Random.AnyInt();
	c.Note("(%d, %d, %d) / %d", a.X, a.Y, a.Z, divisor);
	CoordStruct theirs = Blank<CoordStruct>(), ours = Blank<CoordStruct>();
	if (!c.Theirs([&] { Thiscall<CoordStruct *>(0x710700, &a, &theirs, divisor); }) || !c.Ours([&] { ours = a / divisor; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x459F60, "CoordStruct::operator==")
{
	CoordStruct const a = Any_Coord(c);
	CoordStruct b = a;
	switch (c.Random.Range(0, 3)) {
	case 0: b.X ^= 1 << c.Random.Range(0, 31); break;
	case 1: b.Y ^= 1 << c.Random.Range(0, 31); break;
	case 2: b.Z ^= 1 << c.Random.Range(0, 31); break;
	default: break;
	}
	c.Note("(%d, %d, %d) == (%d, %d, %d)", a.X, a.Y, a.Z, b.X, b.Y, b.Z);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x459F60, &a, &b); }) || !c.Ours([&] { ours = a == b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x437F10, "Point2D::operator+")
{
	Point2D const a = Any_Point(c), b = Any_Point(c);
	c.Note("(%d, %d) + (%d, %d)", a.X, a.Y, b.X, b.Y);
	Point2D theirs = Blank<Point2D>(), ours = Blank<Point2D>();
	if (!c.Theirs([&] { Thiscall<Point2D *>(0x437F10, &a, &theirs, &b); }) || !c.Ours([&] { ours = a + b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x4C1B50, "Point2D::Magnitude", 5000)
{
	Point2D const p = c.Random.Chance(60) ? Point2D(c.Random.Range(-100000, 100000), c.Random.Range(-100000, 100000))
										 : Any_Point(c);
	c.Note("(%d, %d)", p.X, p.Y);
	int theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<int>(0x4C1B50, &p); }) || !c.Ours([&] { ours = Magnitude(p); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x437F30, "RectangleStruct::TopLeft")
{
	RectangleStruct const r(c.Random.AnyInt(), c.Random.AnyInt(), c.Random.AnyInt(), c.Random.AnyInt());
	c.Note("{%d, %d, %d, %d}", r.X, r.Y, r.Width, r.Height);
	Point2D theirs = Blank<Point2D>(), ours = Blank<Point2D>();
	if (!c.Theirs([&] { Thiscall<Point2D *>(0x437F30, &r, &theirs); }) || !c.Ours([&] { ours = r.TopLeft(); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x45A130, "RectangleStruct::RectangleStruct(Point2D, int, int)")
{
	Point2D const p = Any_Point(c);
	int const w = c.Random.AnyInt(), h = c.Random.AnyInt();
	c.Note("(%d, %d), %d x %d", p.X, p.Y, w, h);
	RectangleStruct theirs = Blank<RectangleStruct>(), ours = Blank<RectangleStruct>();
	if (!c.Theirs([&] { Thiscall<RectangleStruct *>(0x45A130, &theirs, &p, w, h); })
		|| !c.Ours([&] { new (&ours) RectangleStruct(p, w, h); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x487EE0, "RectangleStruct::operator-(Point2D)")
{
	RectangleStruct const r(c.Random.AnyInt(), c.Random.AnyInt(), c.Random.AnyInt(), c.Random.AnyInt());
	Point2D const p = Any_Point(c);
	c.Note("{%d, %d, %d, %d} - (%d, %d)", r.X, r.Y, r.Width, r.Height, p.X, p.Y);
	RectangleStruct theirs = Blank<RectangleStruct>(), ours = Blank<RectangleStruct>();
	if (!c.Theirs([&] { Thiscall<RectangleStruct *>(0x487EE0, &r, &theirs, &p); }) || !c.Ours([&] { ours = r - p; }))
		return;
	c.Expect("result", theirs, ours);
}

// ---------------------------------------------------------------------------
// The VectorClass instantiations. The executable's vector is built in a
// buffer with its own vtable, its storage from its own operator new
// (0x7C8E17) so its delete (0x7C8B3D) may free it; ours is our class with
// storage from ours. Items are compared by content, storage by ownership.
// The deleting destructors (0x466080, 0x5D16C0, 0x5D1710) are not compared:
// what our destructor stores into the object is dead once its lifetime
// ends, and GCC drops those stores, so nothing of ours is left to compare.

namespace {

struct RawVector
{
	unsigned Vtable;     // +0x00
	void * Items;        // +0x04
	int Capacity;        // +0x08
	bool IsInitialized;  // +0x0C
	bool IsAllocated;    // +0x0D
	short Pad;           // +0x0E
	int Count;           // +0x10
	int CapacityIncrement; // +0x14
};

void * Their_New(std::size_t bytes) { return Cdecl<void *>(0x7C8E17, bytes); }
void Their_Delete(void * p) { Cdecl<void>(0x7C8B3D, p); }

template<class T>
T Any_Item(Match::Context & c);
template<>
CoordStruct Any_Item<CoordStruct>(Match::Context & c) { return c.Random.Chance(70) ? CoordStruct(c.Random.Range(0, 3), c.Random.Range(0, 3), c.Random.Range(0, 3)) : Any_Coord(c); }
template<>
Point2D Any_Item<Point2D>(Match::Context & c) { return c.Random.Chance(70) ? Point2D(c.Random.Range(0, 3), c.Random.Range(0, 3)) : Any_Point(c); }

// One vector on both sides: the same items, flags and counts. External
// storage (IsAllocated false) is one buffer per side with the same items.
template<class T, class V>
struct Pair
{
	RawVector Theirs{};
	V Ours;
	T External[2][40];

	Pair(Match::Context & c, unsigned vtable, int maxCapacity = 24)
	{
		int const capacity = c.Random.Chance(10) ? 0 : c.Random.Range(1, maxCapacity);
		bool const allocated = capacity > 0 && c.Random.Chance(70);
		Theirs.Vtable = vtable;
		Theirs.Capacity = capacity;
		Theirs.IsInitialized = c.Random.Chance(90);
		Theirs.IsAllocated = allocated;
		Theirs.Count = capacity ? c.Random.Range(0, capacity) : 0;
		Theirs.CapacityIncrement = c.Random.Chance(80) ? 10 : c.Random.Range(0, 3);
		T * mine = nullptr;
		T * theirs = nullptr;
		if (capacity > 0) {
			if (allocated) {
				theirs = static_cast<T *>(Their_New(sizeof(T) * capacity));
				mine = static_cast<T *>(::operator new(sizeof(T) * capacity));
			} else {
				theirs = External[0];
				mine = External[1];
			}
			for (int i = 0; i < capacity; ++i)
				theirs[i] = mine[i] = Any_Item<T>(c);
		}
		Theirs.Items = theirs;
		Ours.Items = mine;
		Ours.Capacity = capacity;
		Ours.IsInitialized = Theirs.IsInitialized;
		Ours.IsAllocated = allocated;
		Set_Count(Ours, Theirs.Count, Theirs.CapacityIncrement);
		c.Note("capacity %d, initialized %d, allocated %d, count %d", capacity, Theirs.IsInitialized, allocated, Theirs.Count);
	}

	static void Set_Count(VectorClass<T> &, int, int) {}
	static void Set_Count(DynamicVectorClass<T> & v, int count, int increment)
	{
		v.Count = count;
		v.CapacityIncrement = increment;
	}

	// The fields both sides should have alike, and the first `items` items
	// by content (all of them by default).
	void Compare(Match::Context & c, int items = -1)
	{
		c.Expect("Capacity", Theirs.Capacity, Ours.Capacity);
		c.Expect("IsInitialized", Theirs.IsInitialized, Ours.IsInitialized);
		c.Expect("IsAllocated", Theirs.IsAllocated, Ours.IsAllocated);
		c.Expect("Items is null", Theirs.Items == nullptr, Ours.Items == nullptr);
		if constexpr (std::is_same_v<V, DynamicVectorClass<T>>) {
			c.Expect("Count", Theirs.Count, Ours.Count);
			c.Expect("CapacityIncrement", Theirs.CapacityIncrement, Ours.CapacityIncrement);
		}
		if (items < 0)
			items = Theirs.Capacity;
		if (Theirs.Items && Ours.Items && Theirs.Capacity == Ours.Capacity && items > 0)
			c.Expect_Bytes("items", Theirs.Items, Ours.Items, sizeof(T) * items);
	}

	// Frees what is left, each side with its own heap; the vtable cleared
	// so that our destructor does not run twice.
	void Release()
	{
		if (Theirs.Items && Theirs.IsAllocated)
			Their_Delete(Theirs.Items);
		Theirs.Items = nullptr;
		if (Ours.Items && Ours.IsAllocated)
			::operator delete(Ours.Items);
		Ours.Items = nullptr;
		Ours.IsAllocated = false;
	}
};

template<class T>
void Get_Item(Match::Context & c, unsigned vtable, unsigned address)
{
	Pair<T, VectorClass<T>> v(c, vtable);
	if (v.Theirs.Capacity == 0) {
		v.Release();
		return;
	}
	// Unchecked: only an index inside the storage reads defined memory.
	int const index = c.Random.Range(0, v.Theirs.Capacity - 1);
	c.Note("index %d", index);
	T theirs = Blank<T>(), ours = Blank<T>();
	if (c.Theirs([&] { Thiscall<T *>(address, &v.Theirs, &theirs, index); }) && c.Ours([&] { ours = v.Ours.GetItem(index); }))
		c.Expect("item", theirs, ours);
	v.Release();
}

template<class T>
void Get_Item_Index(Match::Context & c, unsigned vtable, unsigned address)
{
	Pair<T, VectorClass<T>> v(c, vtable);
	if (v.Theirs.Capacity == 0) {
		v.Release();
		return;
	}
	// A pointer at one of the items: the executable divides the byte
	// distance unsigned, which equals the pointer difference only there.
	int const index = c.Random.Range(0, v.Theirs.Capacity - 1);
	c.Note("item %d", index);
	int theirs = 0, ours = 0;
	if (c.Theirs([&] { theirs = Thiscall<int>(address, &v.Theirs, static_cast<T const *>(v.Theirs.Items) + index); })
		&& c.Ours([&] { ours = v.Ours.GetItemIndex(v.Ours.Items + index); }))
		c.Expect("index", theirs, ours);
	v.Release();
}

template<class T, class V>
void Find_Item_Index(Match::Context & c, unsigned vtable, unsigned address)
{
	Pair<T, V> v(c, vtable);
	T const item = Any_Item<T>(c);
	int theirs = 0, ours = 0;
	if (c.Theirs([&] { theirs = Thiscall<int>(address, &v.Theirs, &item); }) && c.Ours([&] { ours = v.Ours.FindItemIndex(item); }))
		c.Expect("index", theirs, ours);
	v.Release();
}

template<class T>
void Equal(Match::Context & c, unsigned vtable, unsigned address)
{
	Pair<T, VectorClass<T>> a(c, vtable, 4), b(c, vtable, 4);
	bool theirs = false, ours = false;
	if (c.Theirs([&] { theirs = Thiscall<bool>(address, &a.Theirs, &b.Theirs); }) && c.Ours([&] { ours = a.Ours == b.Ours; }))
		c.Expect("result", theirs, ours);
	a.Release();
	b.Release();
}

template<class T, class V>
void Set_Capacity(Match::Context & c, unsigned vtable, unsigned address)
{
	Pair<T, V> v(c, vtable);
	int const capacity = c.Random.Chance(15) ? 0 : c.Random.Range(1, 30);
	bool const external = capacity > 0 && c.Random.Chance(30);
	T theirStore[30], ourStore[30];
	for (int i = 0; i < 30; ++i)
		theirStore[i] = ourStore[i] = Any_Item<T>(c);
	c.Note("SetCapacity(%d, %s)", capacity, external ? "a buffer" : "null");
	// A new block's items past the old ones are whatever the heap had:
	// only the kept ones are compared (a buffer's all, set alike).
	int const kept = external ? capacity : v.Theirs.Items ? std::min(capacity, v.Theirs.Capacity) : 0;
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(address, &v.Theirs, capacity, external ? theirStore : nullptr); })) {
		v.Release();
		return;
	}
	if (c.Ours([&] { ours = v.Ours.SetCapacity(capacity, external ? ourStore : nullptr); })) {
		c.Expect("result", theirs, ours);
		v.Compare(c, kept);
		c.Expect("storage is the buffer", v.Theirs.Items == theirStore, v.Ours.Items == ourStore);
	}
	v.Release();
}

template<class T, class V>
void Clear(Match::Context & c, unsigned vtable, unsigned address)
{
	Pair<T, V> v(c, vtable);
	if (!c.Theirs([&] { Thiscall<void>(address, &v.Theirs); })) {
		v.Release();
		return;
	}
	if (c.Ours([&] { v.Ours.Clear(); }))
		v.Compare(c);
	v.Release();
}

} // namespace

MATCH(0x465DE0, "VectorClass<CoordStruct>::GetItem") { Get_Item<CoordStruct>(c, 0x7E4638, 0x465DE0); }
MATCH(0x465E10, "VectorClass<CoordStruct>::operator==") { Equal<CoordStruct>(c, 0x7E4638, 0x465E10); }
MATCH(0x465E70, "VectorClass<CoordStruct>::SetCapacity") { Set_Capacity<CoordStruct, VectorClass<CoordStruct>>(c, 0x7E4638, 0x465E70); }
MATCH(0x465F50, "VectorClass<CoordStruct>::Clear") { Clear<CoordStruct, VectorClass<CoordStruct>>(c, 0x7E4638, 0x465F50); }
MATCH(0x465F80, "VectorClass<CoordStruct>::FindItemIndex") { Find_Item_Index<CoordStruct, VectorClass<CoordStruct>>(c, 0x7E4638, 0x465F80); }
MATCH(0x465FD0, "VectorClass<CoordStruct>::GetItemIndex") { Get_Item_Index<CoordStruct>(c, 0x7E4638, 0x465FD0); }

MATCH(0x5D05A0, "DynamicVectorClass<Point2D>::Clear") { Clear<Point2D, DynamicVectorClass<Point2D>>(c, 0x7EEB54, 0x5D05A0); }
MATCH(0x5D05D0, "VectorClass<Point2D>::GetItemIndex (the DynamicVectorClass copy)") { Get_Item_Index<Point2D>(c, 0x7EEB54, 0x5D05D0); }
MATCH(0x5D05F0, "VectorClass<Point2D>::GetItem") { Get_Item<Point2D>(c, 0x7EEB74, 0x5D05F0); }
MATCH(0x5D07F0, "VectorClass<Point2D>::operator==") { Equal<Point2D>(c, 0x7EEB74, 0x5D07F0); }
MATCH(0x5D0850, "VectorClass<Point2D>::SetCapacity") { Set_Capacity<Point2D, VectorClass<Point2D>>(c, 0x7EEB74, 0x5D0850); }
MATCH(0x5D0920, "VectorClass<Point2D>::Clear") { Clear<Point2D, VectorClass<Point2D>>(c, 0x7EEB74, 0x5D0920); }
MATCH(0x5D0950, "VectorClass<Point2D>::FindItemIndex") { Find_Item_Index<Point2D, VectorClass<Point2D>>(c, 0x7EEB74, 0x5D0950); }
MATCH(0x5D09A0, "VectorClass<Point2D>::GetItemIndex") { Get_Item_Index<Point2D>(c, 0x7EEB74, 0x5D09A0); }
MATCH(0x5D09C0, "DynamicVectorClass<Point2D>::SetCapacity") { Set_Capacity<Point2D, DynamicVectorClass<Point2D>>(c, 0x7EEB54, 0x5D09C0); }
MATCH(0x5D0AA0, "DynamicVectorClass<Point2D>::FindItemIndex") { Find_Item_Index<Point2D, DynamicVectorClass<Point2D>>(c, 0x7EEB54, 0x5D0AA0); }

// ---------------------------------------------------------------------------
// structures.cpp

MATCH(0x42D510, "CellStruct::operator+")
{
	CellStruct const a = Any_Cell(c), b = Any_Cell(c);
	c.Note("(%d, %d) + (%d, %d)", a.X, a.Y, b.X, b.Y);
	CellStruct theirs = Blank<CellStruct>(), ours = Blank<CellStruct>();
	if (!c.Theirs([&] { Thiscall<CellStruct *>(0x42D510, &a, &theirs, &b); }) || !c.Ours([&] { ours = a + b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x588C60, "CellStruct::operator-")
{
	CellStruct const a = Any_Cell(c), b = Any_Cell(c);
	c.Note("(%d, %d) - (%d, %d)", a.X, a.Y, b.X, b.Y);
	CellStruct theirs = Blank<CellStruct>(), ours = Blank<CellStruct>();
	if (!c.Theirs([&] { Thiscall<CellStruct *>(0x588C60, &a, &theirs, &b); }) || !c.Ours([&] { ours = a - b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x588C40, "CellStruct::operator+=")
{
	CellStruct const a = Any_Cell(c), b = Any_Cell(c);
	c.Note("(%d, %d) += (%d, %d)", a.X, a.Y, b.X, b.Y);
	CellStruct theirs = a, ours = a;
	void * theirReturn = nullptr;
	void * ourReturn = nullptr;
	if (!c.Theirs([&] { theirReturn = Thiscall<void *>(0x588C40, &theirs, &b); }) || !c.Ours([&] { ourReturn = &(ours += b); }))
		return;
	c.Expect("result", theirs, ours);
	c.Expect("returns this", theirReturn == &theirs, ourReturn == &ours);
}

namespace {

// Two cells equal about half the time.
void Two_Cells(Match::Context & c, CellStruct & a, CellStruct & b)
{
	a = Any_Cell(c);
	b = a;
	if (c.Random.Chance(25))
		b.X = static_cast<short>(b.X ^ (1 << c.Random.Range(0, 15)));
	if (c.Random.Chance(25))
		b.Y = static_cast<short>(b.Y ^ (1 << c.Random.Range(0, 15)));
}

} // namespace

MATCH(0x50E470, "CellStruct::operator==")
{
	CellStruct a, b;
	Two_Cells(c, a, b);
	c.Note("(%d, %d) == (%d, %d)", a.X, a.Y, b.X, b.Y);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x50E470, &a, &b); }) || !c.Ours([&] { ours = a == b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x5AC370, "CellStruct::operator!=")
{
	CellStruct a, b;
	Two_Cells(c, a, b);
	c.Note("(%d, %d) != (%d, %d)", a.X, a.Y, b.X, b.Y);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x5AC370, &a, &b); }) || !c.Ours([&] { ours = a != b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x487F20, "Point2D::operator-")
{
	Point2D const a = Any_Point(c), b = Any_Point(c);
	c.Note("(%d, %d) - (%d, %d)", a.X, a.Y, b.X, b.Y);
	Point2D theirs = Blank<Point2D>(), ours = Blank<Point2D>();
	if (!c.Theirs([&] { Thiscall<Point2D *>(0x487F20, &a, &theirs, &b); }) || !c.Ours([&] { ours = a - b; }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x517310, "SameXY")
{
	CoordStruct const a = Any_Coord(c);
	CoordStruct b = a;
	if (c.Random.Chance(30))
		b.X ^= 1 << c.Random.Range(0, 31);
	if (c.Random.Chance(30))
		b.Y ^= 1 << c.Random.Range(0, 31);
	if (c.Random.Chance(50))
		b.Z = c.Random.AnyInt();
	c.Note("(%d, %d, %d), (%d, %d, %d)", a.X, a.Y, a.Z, b.X, b.Y, b.Z);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x517310, &a, &b); }) || !c.Ours([&] { ours = SameXY(a, b); }))
		return;
	c.Expect("result", theirs, ours);
}

// The result's padding word: the executable stores the whole dword of a
// stack slot whose high half is the high half of the `from` argument's
// address, which no conversion has; only the direction word is compared.
MATCH(0x4265B0, "Direction_Between", 5000)
{
	CoordStruct const from = c.Random.Chance(70) ? Map_Coord(c) : Any_Coord(c);
	CoordStruct to = c.Random.Chance(70) ? Map_Coord(c) : Any_Coord(c);
	if (c.Random.Chance(10)) {
		to.X = from.X;
		to.Y = from.Y;
	}
	c.Note("(%d, %d, %d) to (%d, %d, %d)", from.X, from.Y, from.Z, to.X, to.Y, to.Z);
	DirStruct theirs = Blank<DirStruct>(), ours = Blank<DirStruct>();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x4265B0, &theirs, &from, &to); })
		|| !c.Ours([&] { Direction_Between(&ours, from, to); }))
		return;
	c.Expect("Raw", theirs.Raw, ours.Raw);
}

// The result's padding word is the high half of the argument's address in
// the executable (a stack slot stored whole): only Raw is compared.
MATCH(0x5B2930, "DirStruct::operator+")
{
	DirStruct const a = Any_Dir(c), b = Any_Dir(c);
	c.Note("%u + %u", a.Raw, b.Raw);
	DirStruct theirs = Blank<DirStruct>(), ours = Blank<DirStruct>();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x5B2930, &a, &theirs, &b); }) || !c.Ours([&] { Dir_Sum(&ours, a, b); }))
		return;
	c.Expect("Raw", theirs.Raw, ours.Raw);
}

MATCH(0x5B2950, "DirStruct::operator-")
{
	DirStruct const a = Any_Dir(c), b = Any_Dir(c);
	c.Note("%u - %u", a.Raw, b.Raw);
	DirStruct theirs = Blank<DirStruct>(), ours = Blank<DirStruct>();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x5B2950, &a, &theirs, &b); }) || !c.Ours([&] { Dir_Difference(&ours, a, b); }))
		return;
	c.Expect("Raw", theirs.Raw, ours.Raw);
}

// Division by 0 faults in the executable: skipped.
MATCH(0x5B2970, "DirStruct::operator/")
{
	DirStruct const a = Any_Dir(c);
	int const divisor = c.Random.AnyInt();
	c.Note("%u / %d", a.Raw, divisor);
	DirStruct theirs = Blank<DirStruct>(), ours = Blank<DirStruct>();
	if (!c.Theirs([&] { Thiscall<DirStruct *>(0x5B2970, &a, &theirs, divisor); }) || !c.Ours([&] { Dir_Quotient(&ours, a, divisor); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x5B2990, "DirStruct::Within", 3000)
{
	DirStruct const a = Any_Dir(c), b = Any_Dir(c), tolerance = Any_Dir(c);
	c.Note("%u, %u within %u", a.Raw, b.Raw, tolerance.Raw);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x5B2990, &a, &b, &tolerance); }) || !c.Ours([&] { ours = Dir_Within(a, b, tolerance); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x5B29C0, "DirStruct::Step_Toward", 3000)
{
	DirStruct const a = Any_Dir(c), target = Any_Dir(c), step = Any_Dir(c);
	c.Note("%u toward %u by %u", a.Raw, target.Raw, step.Raw);
	DirStruct theirs = a, ours = a;
	bool theirResult = false, ourResult = false;
	if (!c.Theirs([&] { theirResult = Thiscall<bool>(0x5B29C0, &theirs, &target, &step); })
		|| !c.Ours([&] { ourResult = Dir_Step_Toward(ours, target, step); }))
		return;
	c.Expect("result", theirResult, ourResult);
	c.Expect("direction", theirs, ours);
}

MATCH(0x50E430, "ColorStruct::ColorStruct(r, g, b)")
{
	ColorStruct const color = Any_Color(c);
	c.Note("%u, %u, %u", color.R, color.G, color.B);
	unsigned char theirs[4], ours[4];
	std::memset(theirs, 0xA5, 4);
	std::memset(ours, 0xA5, 4);
	if (!c.Theirs([&] { Thiscall<void>(0x50E430, theirs, color.R, color.G, color.B); })
		|| !c.Ours([&] { Set_Color(*reinterpret_cast<ColorStruct *>(ours), color.R, color.G, color.B); }))
		return;
	c.Expect_Bytes("colour", theirs, ours, 4);
}

MATCH(0x517360, "ColorStruct::Blend", 3000)
{
	ColorStruct const color = Any_Color(c), other = Any_Color(c);
	int const ratio = c.Random.Chance(70) ? c.Random.Range(0, 256) : c.Random.AnyInt();
	c.Note("(%u, %u, %u) toward (%u, %u, %u) by %d", color.R, color.G, color.B, other.R, other.G, other.B, ratio);
	ColorStruct theirs = color, ours = color;
	if (!c.Theirs([&] { Thiscall<void>(0x517360, &theirs, ratio, &other); })
		|| !c.Ours([&] { Blend_Color(ours, static_cast<unsigned>(ratio), other); }))
		return;
	c.Expect("colour", theirs, ours);
}

MATCH(0x5173F0, "ColorStruct::DistanceSquared", 3000)
{
	ColorStruct const a = Any_Color(c), b = Any_Color(c);
	c.Note("(%u, %u, %u), (%u, %u, %u)", a.R, a.G, a.B, b.R, b.G, b.B);
	int theirs = 0, ours = 0;
	if (!c.Theirs([&] { theirs = Thiscall<int>(0x5173F0, &a, &b); }) || !c.Ours([&] { ours = Color_Distance_Squared(a, b); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x517560, "ColorStruct::operator==")
{
	ColorStruct const a = Any_Color(c);
	ColorStruct b = a;
	if (c.Random.Chance(50))
		reinterpret_cast<unsigned char *>(&b)[c.Random.Range(0, 2)] ^= static_cast<unsigned char>(1 << c.Random.Range(0, 7));
	c.Note("(%u, %u, %u), (%u, %u, %u)", a.R, a.G, a.B, b.R, b.G, b.B);
	bool theirs = false, ours = false;
	if (!c.Theirs([&] { theirs = Thiscall<bool>(0x517560, &a, &b); }) || !c.Ours([&] { ours = Same_Color(a, b); }))
		return;
	c.Expect("result", theirs, ours);
}

// ColorStruct::Save and Load (0x6614F0, 0x661510) take an IStream: not
// compared here (a COM object).

// ---------------------------------------------------------------------------
// cellcoords.cpp

MATCH(0x642740, "CoordStruct::CoordStruct(CellStruct, int)")
{
	CellStruct const cell = Any_Cell(c);
	int const z = c.Random.AnyInt();
	c.Note("(%d, %d), %d", cell.X, cell.Y, z);
	CoordStruct theirs = Blank<CoordStruct>(), ours = Blank<CoordStruct>();
	if (!c.Theirs([&] { Thiscall<void *>(0x642740, &theirs, &cell, z); }) || !c.Ours([&] { CellToCoords(&ours, cell, z); }))
		return;
	c.Expect("result", theirs, ours);
}

MATCH(0x75F540, "LerpCoords", 5000)
{
	CoordStruct const from = c.Random.Chance(70) ? Map_Coord(c) : Any_Coord(c);
	CoordStruct const to = c.Random.Chance(70) ? Map_Coord(c) : Any_Coord(c);
	float t;
	switch (c.Random.Range(0, 3)) {
	case 0: t = static_cast<float>(c.Random.Uniform(0.0, 1.0)); break;
	case 1: t = static_cast<float>(c.Random.Range(0, 64)) / 64.0f; break;
	case 2: t = static_cast<float>(c.Random.Uniform(-2.0, 3.0)); break;
	default:
		do
			t = c.Random.AnyFloat();
		while (t != t);
		break;
	}
	c.Note("(%d, %d, %d) to (%d, %d, %d) at %.9g", from.X, from.Y, from.Z, to.X, to.Y, to.Z, static_cast<double>(t));
	CoordStruct theirs = Blank<CoordStruct>(), ours = Blank<CoordStruct>();
	if (!c.Theirs([&] { Fastcall<CoordStruct *>(0x75F540, &theirs, &from, &to, t); })
		|| !c.Ours([&] { LerpCoords(&ours, &from, &to, t); }))
		return;
	c.Expect("result", theirs, ours);
}
