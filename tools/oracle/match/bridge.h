// The object bridge of tools/oracle/match: our objects and the executable's
// images of them, field by field at the offsets the headers note
// (`// +0xNN`). bridge.py generates, for every such class, a
// Match::Fields::Visit that names its fields; the visitors here walk it to
// copy an object into an executable image and back, to fill it with
// random values, and to compare the two after both functions ran. Include
// bridges.gen.h (which includes this and bridge_visit.h), not this.
#pragma once

#include "match.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <typeindex>
#include <vector>

namespace Match::Fields {

struct Vtable
{
	unsigned Offset;
	unsigned Address;
};

// The executable's vtables for a class (rtti.py), specialized by the
// generated file for every class the RTTI names.
template<class T>
struct Exe_Vtables
{
	static constexpr bool Known = false;
	static constexpr Vtable List[1] = {{0, 0}};
};

// A class's first base (bridge.py, from the headers): a scene object
// joins the pools of every base its pointer converts to without moving
// (Scene::Pair_Bases), so a pointer argument of a base type
// (AbstractClass *, TechnoClass *) can name it.
template<class T>
struct First_Base
{
};

// One vtable of the executable's RTTI: the class's C++ name as GCC prints
// it, spaces left out ("DynamicVectorClass<HouseClass*>"), the vtable's
// offset in the object and its address.
struct Rtti_Row
{
	char const * Name;
	unsigned Offset;
	unsigned Address;
};

// A word no image or object lives at: what a pointer with no counterpart
// becomes on the other side, so that a dereference faults there.
constexpr unsigned Poison = 0xBAD0B000u;

// The pairs of objects (ours, the executable's image) a run built, and per
// type the ones a random pointer may name.
class World
{
public:
	void Pair(void const * ours, unsigned char * image, std::type_index type)
	{
		ToExe[ours] = image;
		ToOurs[reinterpret_cast<std::uintptr_t>(image)] = const_cast<void *>(ours);
		Names.emplace(reinterpret_cast<std::uintptr_t>(image), type.name()); // the first pairing's type
		std::vector<void *> & pool = Pools[type];
		if (std::find(pool.begin(), pool.end(), ours) == pool.end())
			pool.push_back(const_cast<void *>(ours));
	}
	unsigned Exe(void const * ours) const
	{
		if (!ours)
			return 0;
		auto const i = ToExe.find(ours);
		return i == ToExe.end() ? Poison : static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(i->second));
	}
	void * Ours(unsigned exe) const
	{
		if (!exe)
			return nullptr;
		auto const i = ToOurs.find(exe);
		return i == ToOurs.end() ? reinterpret_cast<void *>(static_cast<std::uintptr_t>(Poison)) : i->second;
	}
	// An executable address as a paired object's image (its type, as the
	// first pairing named it, and the offset into it), for a report; empty
	// for none within 64 KB.
	std::string Describe(unsigned exe) const
	{
		auto i = Names.upper_bound(exe);
		if (exe == 0 || exe == Poison || i == Names.begin())
			return {};
		--i;
		unsigned const offset = exe - static_cast<unsigned>(i->first);
		if (offset >= 0x10000)
			return {};
		char text[24] = "";
		if (offset)
			std::snprintf(text, sizeof text, " +0x%X", offset);
		return i->second + text;
	}
	// Every object a pointer to T may name (the scene's and the world's).
	template<class T>
	std::vector<T *> All() const
	{
		std::vector<T *> out;
		auto const i = Pools.find(std::type_index(typeid(T)));
		if (i != Pools.end())
			for (void * object : i->second)
				out.push_back(static_cast<T *>(object));
		return out;
	}
	template<class T>
	T * Pick(Generator & random) const
	{
		auto const i = Pools.find(std::type_index(typeid(T)));
		if (i == Pools.end() || i->second.empty())
			return nullptr;
		return static_cast<T *>(i->second[random.Range(0, static_cast<int>(i->second.size()) - 1)]);
	}
	World() = default;
	World(World const &) = delete;
	World & operator=(World const &) = delete;
	~World() { Release(); }
	// Scratch memory the images and our scene objects live in, kept for the
	// run, zeroed: an arena of its own (match.cpp Arena_Reserve), not our
	// heap, so a call that frees a scene object (the conversion deleting a
	// copy, the executable its image) or writes past one cannot break the
	// heap's own records (the host then hung in operator new, 12-07); a
	// write past the arena's end faults on its guard page.
	unsigned char * Allocate(std::size_t bytes)
	{
		std::size_t const size = (bytes + 15) & ~static_cast<std::size_t>(15);
		if (Regions.empty() || Regions.back().Used + size > Regions.back().Size) {
			std::size_t const want = size > Region_Size ? size : Region_Size;
			unsigned char * const base = Arena_Reserve(want);
			if (!base)
				return nullptr;
			Regions.push_back({base, want, 0});
		}
		Region & r = Regions.back();
		unsigned char * const block = r.Base + r.Used;
		r.Used += size;
		return block;
	}
	// Memory from the executable's own allocator (YRMemory::Allocate,
	// 0x7C8E17), zeroed: a vector's items the executable may free or
	// reallocate (Resize, Clear) must be its heap's. Never freed here.
	// Guarded: a call cut off inside the heap may have left it unusable;
	// null then.
	static unsigned char * Allocate_Exe(std::size_t bytes)
	{
		void * block = nullptr;
		if (!Guarded_Call([&] { block = Cdecl<void *>(0x7C8E17u, static_cast<unsigned>(bytes)); }))
			return nullptr;
		if (block)
			std::memset(block, 0, bytes);
		return static_cast<unsigned char *>(block);
	}
	// A big vector's copy (the map's 512 x 512 cells): one block per vector
	// of ours and size, made once and zeroed at each sync; a new block each
	// run, never freed, would leave a megabyte of the executable's heap
	// behind per run. No method under test frees the map's table.
	static unsigned char * Exe_Block(void const * items, std::size_t bytes)
	{
		static std::map<std::pair<void const *, std::size_t>, unsigned char *> blocks;
		unsigned char *& block = blocks[{items, bytes}];
		if (!block)
			block = Allocate_Exe(bytes);
		else
			std::memset(block, 0, bytes);
		return block;
	}
	void Clear()
	{
		ToExe.clear();
		ToOurs.clear();
		Names.clear();
		Pools.clear();
		Release();
	}

private:
	std::map<void const *, unsigned char *> ToExe;
	std::map<std::uintptr_t, void *> ToOurs;
	std::map<std::uintptr_t, std::string> Names;
	std::map<std::type_index, std::vector<void *>> Pools;
	struct Region
	{
		unsigned char * Base;
		std::size_t Size;
		std::size_t Used;
	};
	static constexpr std::size_t Region_Size = 8u << 20;
	std::vector<Region> Regions;
	void Release()
	{
		for (Region const & r : Regions)
			Arena_Free(r.Base);
		Regions.clear();
	}
};

// A global at `address` the visitor `v` takes, up to `limit` (the next
// global the headers place): an array that runs past it (a buffer the
// conversion gives more room than the executable has, for its unbounded
// copies) is visited only for the elements that fit, the executable's.
template<class V, class F>
void Bounded(V & v, unsigned limit, unsigned address, char const * name, F & field)
{
	if constexpr (std::is_array_v<F>) {
		using E = std::remove_extent_t<F>;
		if (address + sizeof(F) > limit) {
			std::size_t const fit = limit > address ? (limit - address) / sizeof(E) : 0;
			for (std::size_t i = 0; i < fit && i < std::extent_v<F>; ++i)
				v(static_cast<unsigned>(address + i * sizeof(E)), name, field[i]);
			return;
		}
	}
	v(address, name, field);
}

// A reference global (`static T & Name; // 0xADDR`): visited through
// Bounded unless it names a part of an object global already visited at
// the same distance (ArrayItems: Array.Items), which a second visit would
// overwrite (a raw pointer over the translated one). bridge_visit.h.
template<class V, class F>
void Reference(V & v, unsigned limit, unsigned address, char const * name, F & field);

// The visitors (bridge_visit.h defines their calls, after the generated
// Visit functions are declared).
struct To_Exe
{
	unsigned char * Image;
	World & Pairs;
	template<class F> void operator()(unsigned offset, char const * name, F & field);
};
struct From_Exe
{
	unsigned char const * Image;
	World const & Pairs;
	template<class F> void operator()(unsigned offset, char const * name, F & field);
};
struct Randomize
{
	Generator & Random;
	World const & Pairs;
	int Percent = 100;      // each field's chance to be drawn
	template<class F> void operator()(unsigned offset, char const * name, F & field);
};
struct Compare
{
	unsigned char const * Image;
	World const & Pairs;
	Context & Into;
	std::string Prefix = {}; // the enclosing fields: "HouseClass::BorrowedTime > "
	// The offset of the vector's Items while its fields are compared: the
	// arrays are compared item by item, their addresses only for null.
	unsigned Items_Offset = ~0u;
	// The objects both sides made during the call (no scene object), ours
	// to the executable's, paired where a pointer field first names them.
	std::map<void const *, unsigned> Made = {};
	template<class F> void operator()(unsigned offset, char const * name, F & field);
	// Our pointer as the executable's: a scene object's image, or the
	// executable's object `theirs` when both made one during the call
	// (compared then, as a pair, under `name`).
	template<class P> unsigned Translate(P pointer, unsigned theirs, std::string const & name);
};
// The bytes past the last field: the image's least size.
struct Extent
{
	unsigned End = 0;
	template<class F> void operator()(unsigned offset, char const * name, F & field);
};

} // namespace Match::Fields
