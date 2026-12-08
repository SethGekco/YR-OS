// The visitors of bridge.h and the method driver, defined after the
// generated Visit functions are declared (bridges.gen.h includes this last),
// so that their unqualified Visit calls find them.
#pragma once

#include "bridge.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <functional>
#include <cstdint>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

namespace Match::Fields {

template<class T>
unsigned Exe_Size(T & object); // below

template<class V, class F>
concept Visitable = requires(V & v, F & f) { Visit(v, f, 0u); };

// DynamicVectorClass and its kin: kept as the prototype has them (their
// Items are arrays whose length only the object knows).
template<class F>
concept Container = requires(F & f) {
	f.Items;
	f.Capacity;
	f.IsAllocated;
};

template<class T>
constexpr bool Bridged = std::is_class_v<T> && requires { sizeof(T); } && Visitable<To_Exe, T>;

// A pointer to T is passed to the other side as it is when T is data both
// sides lay out alike (no vtable, nothing bridged); a bridged object's
// pointer is translated; anything else becomes Poison.
enum class Pointer_Kind { Translate, Raw, Opaque };
template<class T>
concept Complete = requires { sizeof(T); };

template<class T>
constexpr Pointer_Kind Pointer_Kind_Of()
{
	using U = std::remove_cv_t<T>;
	if constexpr (!std::is_void_v<U> && !Complete<U>)
		return Pointer_Kind::Opaque; // only declared where the case is built
	else if constexpr (std::is_void_v<U> || std::is_arithmetic_v<U> || std::is_enum_v<U> || std::is_pointer_v<U>)
		return Pointer_Kind::Raw;
	else if constexpr (std::is_class_v<U> && Bridged<U>)
		return Pointer_Kind::Translate;
	else if constexpr (std::is_class_v<U> && std::is_trivially_copyable_v<U> && !std::is_polymorphic_v<U>)
		return Pointer_Kind::Raw;
	else
		return Pointer_Kind::Opaque;
}

// GCC's name for T as __PRETTY_FUNCTION__ prints it, spaces left out and
// char16_t (WideChar) spelled as the executable's wide character, which
// VC6 names unsigned short: the key of Exe_Rtti.
template<class T>
std::string Type_Name()
{
	std::string const pretty = __PRETTY_FUNCTION__;
	std::size_t const at = pretty.find("[with T = ");
	std::string out;
	if (at == std::string::npos)
		return out;
	int depth = 0;
	for (std::size_t i = at + 10; i < pretty.size(); ++i) {
		char const ch = pretty[i];
		if (ch == '<')
			++depth;
		else if (ch == '>')
			--depth;
		else if (depth == 0 && (ch == ';' || ch == ']'))
			break;
		if (ch != ' ')
			out += ch;
	}
	for (std::size_t k; (k = out.find("char16_t")) != std::string::npos;)
		out.replace(k, 8, "shortunsignedint");
	return out;
}

// A name with every scope dropped ("A::B<C::D*>" -> "B<D*>"): classes the
// conversion nests where the executable does not, or the other way.
inline std::string Unqualified(std::string const & name)
{
	std::string out;
	std::size_t word = 0; // where the current identifier began in `out`
	for (std::size_t i = 0; i < name.size(); ++i) {
		if (name.compare(i, 2, "::") == 0) {
			out.erase(word);
			++i;
			continue;
		}
		char const ch = name[i];
		bool const ident = std::isalnum(static_cast<unsigned char>(ch)) || ch == '_';
		if (!ident)
			word = out.size() + 1;
		out += ch;
	}
	return out;
}

// The polymorphic classes a field held whose name the RTTI lacks (their
// images get no vtable); cases_layout.cpp reports them at the end.
inline std::set<std::string> & Vtable_Misses()
{
	static std::set<std::string> misses;
	return misses;
}

// The executable's vtables for an object of class F at `at` in an image:
// the generated list when the headers name the class as the RTTI does,
// else (a template's instance: DynamicVectorClass<HouseClass *>) the RTTI
// rows whose name is GCC's for F. Nothing for a class with no vtable.
template<class F>
void Write_Vtables(unsigned char * at)
{
	if constexpr (Exe_Vtables<F>::Known) {
		for (Vtable const & vt : Exe_Vtables<F>::List)
			std::memcpy(at + vt.Offset, &vt.Address, 4);
	} else if constexpr (std::is_polymorphic_v<F>) {
		static std::vector<Vtable> const list = [] {
			std::vector<Vtable> rows;
			std::string const name = Type_Name<F>();
			for (Rtti_Row const & r : Exe_Rtti)
				if (name == r.Name)
					rows.push_back({r.Offset, r.Address});
			if (rows.empty()) {
				// Then by the names without scopes, when only one class
				// answers to it.
				std::string const bare = Unqualified(name);
				std::string found;
				bool clash = false;
				for (Rtti_Row const & r : Exe_Rtti)
					if (Unqualified(r.Name) == bare) {
						clash = clash || (!found.empty() && found != r.Name);
						found = r.Name;
						rows.push_back({r.Offset, r.Address});
					}
				if (clash)
					rows.clear();
			}
			if (rows.empty())
				Vtable_Misses().insert(name);
			return rows;
		}();
		for (Vtable const & vt : list)
			std::memcpy(at + vt.Offset, &vt.Address, 4);
	} else {
		(void)at;
	}
}

template<class P>
unsigned Pointer_To_Exe(World const & pairs, P pointer)
{
	using T = std::remove_pointer_t<P>;
	if (!pointer)
		return 0;
	if constexpr (Pointer_Kind_Of<T>() == Pointer_Kind::Translate)
		return pairs.Exe(pointer);
	else if constexpr (Pointer_Kind_Of<T>() == Pointer_Kind::Raw)
		return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
	else
		return Poison;
}

template<class P>
P Pointer_From_Exe(World const & pairs, unsigned value)
{
	using T = std::remove_pointer_t<P>;
	if (!value)
		return nullptr;
	if constexpr (Pointer_Kind_Of<T>() == Pointer_Kind::Translate)
		return static_cast<P>(pairs.Ours(value));
	else
		return reinterpret_cast<P>(static_cast<std::uintptr_t>(value));
}

template<class F>
void To_Exe::operator()(unsigned offset, char const * name, F & field)
{
	if constexpr (std::is_class_v<F> && !Complete<F>) {
		(void)offset;
		(void)name; // only declared where the bridge is built
	} else
	if constexpr (std::is_pointer_v<F>) {
		unsigned const value = Pointer_To_Exe(Pairs, field);
		std::memcpy(Image + offset, &value, 4);
	} else if constexpr (std::is_arithmetic_v<F> || std::is_enum_v<F>) {
		std::memcpy(Image + offset, &field, sizeof field);
	} else if constexpr (std::is_array_v<F>) {
		for (std::size_t i = 0; i < std::extent_v<F>; ++i)
			(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
	} else if constexpr (Visitable<To_Exe, F>) {
		Write_Vtables<F>(Image + offset); // an object the field holds
		Visit(*this, field, offset);
		if constexpr (Container<F>) {
			// Items (+0x04 in every vector), Capacity long, go over as a
			// copy in the executable's heap (which it may free): pointers
			// to bridged objects translated, plain items as they are.
			using E = std::remove_cv_t<std::remove_pointer_t<decltype(field.Items)>>;
			constexpr bool Plain = !std::is_pointer_v<E> && std::is_trivially_copyable_v<E>
				&& !(std::is_class_v<E> && Visitable<To_Exe, E>);
			if constexpr (std::is_pointer_v<E> || Plain) {
				if (field.Items && field.Capacity > 0 && field.Capacity < 0x100000) {
					unsigned char * copy = World::Allocate_Exe(sizeof(E) * field.Capacity);
					if (!copy) {
						unsigned const none = 0; // no heap: the executable faults on the vector, skipped
						std::memcpy(Image + offset + 4, &none, 4);
					} else {
						for (int i = 0; i < field.Capacity; ++i) {
							if constexpr (std::is_pointer_v<E>) {
								unsigned const value = Pointer_To_Exe(Pairs, field.Items[i]);
								std::memcpy(copy + 4 * i, &value, 4);
							} else {
								std::memcpy(copy + sizeof(E) * i, &field.Items[i], sizeof(E));
							}
						}
						unsigned const address = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(copy));
						std::memcpy(Image + offset + 4, &address, 4);
					}
				}
			}
		}
	} else if constexpr (std::is_trivially_copyable_v<F>) {
		std::memcpy(Image + offset, &field, sizeof field);
	}
}

template<class F>
void From_Exe::operator()(unsigned offset, char const * name, F & field)
{
	if constexpr (std::is_class_v<F> && !Complete<F>) {
		(void)offset;
		(void)name; // only declared where the bridge is built
	} else
	if constexpr (std::is_pointer_v<F>) {
		unsigned value;
		std::memcpy(&value, Image + offset, 4);
		field = Pointer_From_Exe<F>(Pairs, value);
	} else if constexpr (std::is_arithmetic_v<F> || std::is_enum_v<F>) {
		std::memcpy(&field, Image + offset, sizeof field);
	} else if constexpr (std::is_array_v<F>) {
		for (std::size_t i = 0; i < std::extent_v<F>; ++i)
			(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
	} else if constexpr (Visitable<From_Exe, F>) {
		Visit(*this, field, offset);
	} else if constexpr (std::is_trivially_copyable_v<F>) {
		std::memcpy(&field, Image + offset, sizeof field);
	}
}

template<class F>
F Random_Scalar(Generator & random)
{
	if constexpr (std::is_same_v<F, bool>) {
		return random.Chance(50);
	} else if constexpr (std::is_enum_v<F>) {
		using U = std::underlying_type_t<F>;
		return static_cast<F>(random.Chance(80) ? static_cast<U>(random.Range(-1, 40)) : static_cast<U>(random.AnyInt()));
	} else if constexpr (std::is_floating_point_v<F>) {
		switch (random.Range(0, 9)) {
		case 0: return F(0);
		case 1: return F(random.Range(-2, 2));
		case 2:
		case 3: return static_cast<F>(random.Uniform(-1.0, 1.0));
		default: return static_cast<F>(random.Uniform(-1000.0, 1000.0));
		}
	} else if constexpr (sizeof(F) == 1) {
		return static_cast<F>(random.Chance(70) ? random.Range(0, 20) : random.Range(0, 255));
	} else if constexpr (sizeof(F) == 2) {
		return static_cast<F>(random.Chance(60) ? random.Range(-2, 300) : random.AnyShort());
	} else {
		switch (random.Range(0, 3)) {
		case 0:
		case 1: return static_cast<F>(random.Range(-2, 300));
		case 2: return static_cast<F>(random.Range(-100000, 100000));
		default: return static_cast<F>(random.AnyInt());
		}
	}
}

template<class F>
void Randomize::operator()(unsigned offset, char const * name, F & field)
{
	if constexpr (std::is_class_v<F> && !Complete<F>) {
		(void)offset;
		(void)name; // only declared where the bridge is built
	} else
	if constexpr (std::is_pointer_v<F>) {
		using T = std::remove_cv_t<std::remove_pointer_t<F>>;
		if constexpr (Pointer_Kind_Of<T>() == Pointer_Kind::Translate) {
			if (Random.Chance(Percent))
				field = Random.Chance(30) ? nullptr : Pairs.Pick<T>(Random);
		}
	} else if constexpr (std::is_arithmetic_v<F> || std::is_enum_v<F>) {
		if (Random.Chance(Percent))
			field = Random_Scalar<F>(Random);
	} else if constexpr (std::is_array_v<F>) {
		for (std::size_t i = 0; i < std::extent_v<F>; ++i)
			(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
	} else if constexpr (Container<F>) {
		// kept
	} else if constexpr (Visitable<Randomize, F>) {
		Visit(*this, field, offset);
	}
}

template<class P>
unsigned Compare::Translate(P pointer, unsigned theirs, std::string const & name)
{
	unsigned ours = Pointer_To_Exe(Pairs, pointer);
	using T = std::remove_cv_t<std::remove_pointer_t<P>>;
	if constexpr (Pointer_Kind_Of<T>() == Pointer_Kind::Translate) {
		if (ours == Poison && pointer) {
			auto const made = Made.find(pointer);
			if (made != Made.end()) {
				ours = made->second;
			} else if (theirs && theirs != Poison
				&& Pairs.Ours(theirs) == reinterpret_cast<void *>(static_cast<std::uintptr_t>(Poison))
				&& Readable(theirs, Exe_Size(*const_cast<T *>(pointer)))) {
				// An object each side made during the call (a
				// WaypointPathClass made on demand, a starting unit's
				// record): compared as a pair, its fields against the
				// executable's.
				Made.emplace(pointer, theirs);
				ours = theirs;
				std::string const saved = Prefix;
				unsigned char const * const image = Image;
				unsigned const items = Items_Offset;
				Prefix += name + " (made by the call) > ";
				Image = reinterpret_cast<unsigned char const *>(static_cast<std::uintptr_t>(theirs));
				Items_Offset = ~0u;
				Visit(*this, *const_cast<T *>(pointer), 0u);
				Items_Offset = items;
				Image = image;
				Prefix = saved;
			}
		}
	}
	return ours;
}

// A text both sides point at, read up to its terminator (4096 characters
// at most), page by page as far as both are readable: the same text at
// two addresses (our constant and the executable's) is no difference.
template<class C>
bool Same_Text(C const * ours, unsigned theirs)
{
	unsigned const mine = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(ours));
	for (unsigned i = 0; i < 4096; ++i) {
		unsigned const a = theirs + i * sizeof(C), b = mine + i * sizeof(C);
		if ((i == 0 || (a & 0xFFF) < sizeof(C)) && !Readable(a, sizeof(C)))
			return false;
		if ((i == 0 || (b & 0xFFF) < sizeof(C)) && !Readable(b, sizeof(C)))
			return false;
		C x, y;
		std::memcpy(&x, reinterpret_cast<void const *>(static_cast<std::uintptr_t>(a)), sizeof x);
		std::memcpy(&y, reinterpret_cast<void const *>(static_cast<std::uintptr_t>(b)), sizeof y);
		if (x != y)
			return false;
		if (x == 0)
			return true;
	}
	return false;
}

template<class F>
void Compare::operator()(unsigned offset, char const * name, F & field)
{
	if constexpr (std::is_class_v<F> && !Complete<F>) {
		(void)offset;
		(void)name; // only declared where the bridge is built
	} else
	if constexpr (std::is_pointer_v<F> && std::is_pointer_v<std::remove_pointer_t<F>>) {
		// An array of pointers (a vector's Items): the executable's is a
		// translated copy, compared item by item by the vector below.
		unsigned theirs;
		std::memcpy(&theirs, Image + offset, 4);
		if ((theirs == 0) != (field == nullptr))
			Into.Differ((Prefix + name).c_str(), theirs ? "an array" : "null", field ? "an array" : "null");
	} else if constexpr (std::is_pointer_v<F>) {
		unsigned theirs;
		std::memcpy(&theirs, Image + offset, 4);
		if (offset == Items_Offset) {
			// a vector's items: compared item by item below
			if ((theirs == 0) != (field == nullptr))
				Into.Differ((Prefix + name).c_str(), theirs ? "an array" : "null", field ? "an array" : "null");
			return;
		}
		unsigned const ours = Translate(field, theirs, name);
		using C = std::remove_cv_t<std::remove_pointer_t<F>>;
		if constexpr (std::is_same_v<C, char> || std::is_same_v<C, char16_t> || std::is_same_v<C, wchar_t>) {
			if (theirs != ours && field && theirs && Same_Text(field, theirs))
				return;
		}
		if (theirs != ours) {
			char a[32], b[32];
			std::snprintf(a, sizeof a, "0x%08x", theirs);
			std::snprintf(b, sizeof b, "0x%08x (as the executable's)", ours);
			Into.Differ((Prefix + name).c_str(), a, b);
		}
	} else if constexpr (std::is_same_v<F, bool>) {
		// by truth: the executable tests a bool's byte for zero, and may
		// store any byte in one (SetTurretWeapon's IsChargeTurret takes
		// the turret's low byte), where the conversion stores 1
		unsigned char theirs, ours;
		std::memcpy(&theirs, Image + offset, 1);
		std::memcpy(&ours, &field, 1);
		if ((theirs != 0) != (ours != 0))
			Into.Differ((Prefix + name).c_str(), Context::Show(theirs != 0), Context::Show(ours != 0));
	} else if constexpr (std::is_arithmetic_v<F> || std::is_enum_v<F>) {
		F theirs;
		std::memcpy(&theirs, Image + offset, sizeof theirs);
		if (std::memcmp(&theirs, &field, sizeof field) != 0)
			Into.Differ((Prefix + name).c_str(), Context::Show(theirs), Context::Show(field));
	} else if constexpr (std::is_array_v<F>) {
		for (std::size_t i = 0; i < std::extent_v<F>; ++i)
			(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
	} else if constexpr (Visitable<Compare, F>) {
		std::string const saved = Prefix;
		Prefix += std::string(name) + " > ";
		unsigned const items = Items_Offset;
		if constexpr (Container<F>)
			Items_Offset = offset + 4;
		Visit(*this, field, offset);
		Items_Offset = items;
		Prefix = saved;
		if constexpr (Container<F>) {
			using E = std::remove_cv_t<std::remove_pointer_t<decltype(field.Items)>>;
			unsigned array;
			int capacity; // the executable's (+0x08 in every vector)
			std::memcpy(&array, Image + offset + 4, 4);
			std::memcpy(&capacity, Image + offset + 8, 4);
			int n = std::min(capacity, field.Capacity);
			if constexpr (requires { field.Count; }) {
				int count; // +0x10: what a DynamicVectorClass holds
				std::memcpy(&count, Image + offset + 0x10, 4);
				n = std::min({n, count, field.Count});
			}
			unsigned char const * const theirs_items = reinterpret_cast<unsigned char const *>(static_cast<std::uintptr_t>(array));
			if (!array || !field.Items || n <= 0 || n >= 0x100000 || !Readable(array, static_cast<unsigned>(n * sizeof(E)))) {
				// nothing to compare
			} else if constexpr (std::is_pointer_v<E>) {
				for (int i = 0; i < n; ++i) {
					unsigned theirs;
					std::memcpy(&theirs, theirs_items + 4 * i, 4);
					unsigned const ours = Translate(field.Items[i], theirs, std::string(name) + " item " + std::to_string(i));
					if (theirs != ours) {
						// the executable holding our own object's address read
						// our array, not the copy the sync gave it
						bool const raw = theirs == static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(field.Items[i]));
						char where[80];
						std::snprintf(where, sizeof where, " (array 0x%08x, ours 0x%08x)", array,
							static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(field.Items)));
						Into.Differ((Prefix + name).c_str(),
							"item " + std::to_string(i) + " " + Context::Show(theirs) + (raw ? " = our own object" : "") + where,
							"item " + std::to_string(i) + " " + Context::Show(ours));
						break;
					}
				}
			} else if constexpr (std::is_trivially_copyable_v<E>) {
				for (int i = 0; i < n; ++i) {
					if (std::memcmp(theirs_items + sizeof(E) * i, &field.Items[i], sizeof(E)) != 0) {
						Into.Differ((Prefix + name).c_str(),
							"item " + std::to_string(i) + " " + Context::Hex(theirs_items + sizeof(E) * i, sizeof(E)),
							"item " + std::to_string(i) + " " + Context::Hex(&field.Items[i], sizeof(E)));
						break;
					}
				}
			}
		}
	} else if constexpr (std::is_trivially_copyable_v<F>) {
		if (std::memcmp(Image + offset, &field, sizeof field) != 0)
			Into.Differ((Prefix + name).c_str(), Context::Hex(Image + offset, sizeof field), Context::Hex(&field, sizeof field));
	}
}

template<class F>
void Extent::operator()(unsigned offset, char const * name, F & field)
{
	if constexpr (std::is_class_v<F> && !Complete<F>) {
		(void)offset;
		(void)name; // only declared where the bridge is built
	} else
	if constexpr (std::is_array_v<F>) {
		for (std::size_t i = 0; i < std::extent_v<F>; ++i)
			(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
	} else if constexpr (std::is_class_v<F> && Visitable<Extent, F>) {
		Visit(*this, field, offset);
	} else {
		unsigned const size = std::is_pointer_v<F> ? 4u : static_cast<unsigned>(sizeof field);
		if (offset + size > End)
			End = offset + size;
	}
}

// Points the copies at each other: a pointer field naming a prototype is
// made to name that prototype's copy in the scene.
struct Rebase
{
	std::map<void const *, void *> const & Copies;
	template<class F>
	void operator()(unsigned offset, char const * name, F & field)
	{
		if constexpr (std::is_pointer_v<F>) {
			using T = std::remove_cv_t<std::remove_pointer_t<F>>;
			if constexpr (Pointer_Kind_Of<T>() == Pointer_Kind::Translate) {
				auto const i = Copies.find(static_cast<void const *>(field));
				if (i != Copies.end())
					field = static_cast<F>(i->second);
			}
		} else if constexpr (std::is_array_v<F>) {
			for (std::size_t i = 0; i < std::extent_v<F>; ++i)
				(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
		} else if constexpr (std::is_class_v<F> && !Container<F> && Visitable<Rebase, F>) {
			Visit(*this, field, offset);
		}
	}
};

// The executable's size of an object: its Size() (an AbstractClass's
// answers the executable's), else the end of its last field.
template<class T>
unsigned Exe_Size(T & object)
{
	if constexpr (requires { object.Size(); }) {
		int const size = object.Size();
		if (size > 0)
			return static_cast<unsigned>(size);
	}
	Extent extent;
	Visit(extent, object, 0u);
	return extent.End;
}

// The bytes a global's visited fields cover in the executable, and where
// ours are: one range per run of fields contiguous on both sides. The
// layout case checks no two globals' ranges share a byte; Reference tells
// an alias by them.
struct Placed
{
	unsigned Address;
	unsigned Size;
	char const * Name;
	std::uintptr_t Ours;
};
struct Collect
{
	std::vector<Placed> & Out;
	int Depth = 0;
	char const * Root = nullptr;
	void Add(unsigned address, unsigned size, void const * ours)
	{
		std::uintptr_t const at = reinterpret_cast<std::uintptr_t>(ours);
		if (!Out.empty() && Out.back().Name == Root && Out.back().Address + Out.back().Size == address
			&& Out.back().Ours + Out.back().Size == at)
			Out.back().Size += size;
		else
			Out.push_back({address, size, Root, at});
	}
	template<class F>
	void operator()(unsigned address, char const * name, F & field)
	{
		if (Depth == 0)
			Root = name;
		if constexpr (std::is_class_v<F> && !Complete<F>) {
			(void)field;
		} else if constexpr (std::is_pointer_v<F> || std::is_arithmetic_v<F> || std::is_enum_v<F>) {
			Add(address, static_cast<unsigned>(sizeof(F)), &field);
		} else if constexpr (std::is_array_v<F>) {
			using E = std::remove_all_extents_t<F>;
			if constexpr (std::is_class_v<E> && Visitable<Collect, E>) {
				for (std::size_t i = 0; i < std::extent_v<F>; ++i)
					(*this)(static_cast<unsigned>(address + i * sizeof field[0]), name, field[i]);
			} else {
				Add(address, static_cast<unsigned>(sizeof(F)), &field);
			}
		} else if constexpr (Visitable<Collect, F>) {
			++Depth;
			Visit(*this, field, address);
			--Depth;
		} else {
			Add(address, static_cast<unsigned>(sizeof(F)), &field);
		}
	}
};

// The vectors among the globals (at any depth), their counts and items,
// put back when a run ends: a method that makes or deletes an object adds
// it to, or takes it from, the game's arrays (BuildingClass::Array ...),
// and the next run, and the next case, would find it there, ours only
// (the executable's get our arrays again at every Fill).
struct Keep_Vectors
{
	std::vector<std::function<void()>> & Restores;
	template<class F>
	void operator()(unsigned offset, char const * name, F & field)
	{
		if constexpr (std::is_class_v<F> && !Complete<F>) {
			(void)offset;
			(void)name;
		} else if constexpr (std::is_array_v<F>) {
			using E = std::remove_all_extents_t<F>;
			if constexpr (std::is_class_v<E> && Visitable<Keep_Vectors, E>)
				for (std::size_t i = 0; i < std::extent_v<F>; ++i)
					(*this)(static_cast<unsigned>(offset + i * sizeof field[0]), name, field[i]);
		} else if constexpr (Container<F>) {
			using E = std::remove_cv_t<std::remove_pointer_t<decltype(field.Items)>>;
			if constexpr (std::is_trivially_copyable_v<E>) {
				int count = field.Capacity;
				if constexpr (requires { field.Count; })
					count = field.Count;
				if (!field.Items || count < 0 || count >= 0x100000 || count > field.Capacity)
					return;
				std::vector<unsigned char> copy(sizeof(E) * static_cast<std::size_t>(count));
				if (count > 0)
					std::memcpy(copy.data(), static_cast<void const *>(field.Items), copy.size());
				Restores.push_back([&field, copy = std::move(copy), count] {
					if (!field.Items || field.Capacity < count)
						return; // shrunk below what it held: left as it is
					if (count > 0)
						std::memcpy(static_cast<void *>(const_cast<E *>(field.Items)), copy.data(), copy.size());
					if constexpr (requires { field.Count; })
						field.Count = count;
				});
			}
		} else if constexpr (Visitable<Keep_Vectors, F>) {
			Visit(*this, field, offset);
		}
	}
};

// The object globals' ranges, by address (their storage is static: once).
inline std::vector<Placed> const & Object_Ranges()
{
	static std::vector<Placed> const all = [] {
		std::vector<Placed> out;
		Collect collect{out};
		Visit_Object_Globals(collect);
		std::stable_sort(out.begin(), out.end(), [](Placed const & a, Placed const & b) { return a.Address < b.Address; });
		return out;
	}();
	return all;
}

template<class V, class F>
void Reference(V & v, unsigned limit, unsigned address, char const * name, F & field)
{
	std::uintptr_t const ours = reinterpret_cast<std::uintptr_t>(&field);
	unsigned const size = static_cast<unsigned>(sizeof(F));
	for (Placed const & r : Object_Ranges()) {
		if (r.Address > address)
			break;
		if (address + size <= r.Address + r.Size && ours - r.Ours == address - r.Address)
			return; // a part of that object, visited with it
	}
	Bounded(v, limit, address, name, field);
}

} // namespace Match::Fields

namespace Match {

// Keeps a random value in the range the code takes (a CRCEngine's staging
// index 0 to 3); specialized in cases_objects.cpp, declared in
// prototypes.h. Runs on every scene object after its fields are drawn and
// on every struct argument.
template<class T>
void Sanitize(T &)
{
}

// One object built the conversion's way, made once; each run copies it.
// Defined (specialized) in cases_objects.cpp for every class a generated
// case needs.
template<class T>
T * Prototype();

// A pair: our object (a byte copy of the prototype, never destroyed) and
// the executable's image of it, with the executable's vtables.
template<class T>
struct Pair
{
	T * Ours = nullptr;
	unsigned char * Image = nullptr;
	unsigned Size = 0;
};

// The objects of one run: per type, copies of its prototype paired with
// images, then filled; every pointer field may name one of them.
class Scene
{
public:
	explicit Scene(Context & c) : Into(c)
	{
		// the global vectors as they are, put back when the scene ends
		// (Restores run last to first: this one last)
		Fields::Keep_Vectors keep{Restores};
		Fields::Visit_Globals(keep);
	}
	Scene(Scene const &) = delete;
	Scene & operator=(Scene const &) = delete;
	~Scene()
	{
		for (auto i = Restores.rbegin(); i != Restores.rend(); ++i)
			(*i)();
	}

	template<class T, class... Bases>
	Pair<T> Add()
	{
		Pair<T> pair;
		T * prototype = Prototype<T>();
		if (!prototype)
			return pair;
		unsigned char * storage = Pairs.Allocate(sizeof(T) + 16);
		std::memcpy(storage, static_cast<void const *>(prototype), sizeof(T));
		pair.Ours = reinterpret_cast<T *>(storage);
		pair.Size = Fields::Exe_Size(*pair.Ours);
		pair.Image = Pairs.Allocate(pair.Size + 0x400);
		Fields::Write_Vtables<T>(pair.Image);
		Pairs.Pair(pair.Ours, pair.Image, std::type_index(typeid(T)));
		(Pairs.Pair(pair.Ours, pair.Image, std::type_index(typeid(Bases))), ...);
		Copies.emplace(static_cast<void const *>(prototype), static_cast<void *>(pair.Ours));
		std::string const label = "scene object " + std::to_string(Checks.size()) + " (" + Fields::Type_Name<T>() + ") > ";
		Checks.push_back([this, pair, label] {
			Fields::Compare compare{pair.Image, Pairs, Into, label};
			Fields::Visit(compare, *pair.Ours, 0u);
		});
		Fills.push_back([this, pair]() mutable {
			Fields::Rebase rebase{Copies};
			Fields::Visit(rebase, *pair.Ours, 0u);
			if (Percent > 0) {
				Fields::Randomize r{Into.Random, Pairs, Percent};
				Fields::Visit(r, *pair.Ours, 0u);
			}
			Sanitize<T>(*pair.Ours);
			Fields::To_Exe t{pair.Image, Pairs};
			Fields::Visit(t, *pair.Ours, 0u);
		});
		return pair;
	}
	// An object of ours that lives on (a type its class's array holds): an
	// image its fields are copied into at Fill, never drawn at random, and
	// compared afterwards. The globals sync then names the image wherever
	// a global (the array) names the object.
	template<class T, class... Bases>
	Pair<T> Adopt(T * object)
	{
		Pair<T> pair;
		if (!object)
			return pair;
		pair.Ours = object;
		pair.Size = Fields::Exe_Size(*object);
		pair.Image = Pairs.Allocate(pair.Size + 0x400);
		Fields::Write_Vtables<T>(pair.Image);
		Pairs.Pair(object, pair.Image, std::type_index(typeid(T)));
		(Pairs.Pair(object, pair.Image, std::type_index(typeid(Bases))), ...);
		std::string const label = "world object " + std::to_string(Checks.size()) + " (" + Fields::Type_Name<T>() + ") > ";
		Checks.push_back([this, pair, label] {
			Fields::Compare compare{pair.Image, Pairs, Into, label};
			Fields::Visit(compare, *pair.Ours, 0u);
		});
		Fills.push_back([this, pair] {
			Fields::To_Exe t{pair.Image, Pairs};
			Fields::Visit(t, *pair.Ours, 0u);
		});
		return pair;
	}
	// A copy of T's prototype made our `global` (RulesClass::Instance) for
	// the run; the globals sync names its image to the executable. Our
	// pointer is put back when the scene ends.
	template<class T>
	void Install(T *& global)
	{
		Pair<T> const pair = Add<T>();
		if (!pair.Ours)
			return;
		T * const saved = global;
		global = pair.Ours;
		Restores.push_back([&global, saved] { global = saved; });
	}
	// Our `global` pointed at one of the scene's objects of type T (any of
	// them, the one a method runs on included) for the run, or at a new
	// copy of T's prototype when the scene has none; put back when the
	// scene ends.
	template<class T>
	void Point(T *& global)
	{
		T * const pick = Pairs.Pick<T>(Into.Random);
		if (!pick) {
			Install(global);
			return;
		}
		T * const saved = global;
		global = pick;
		Restores.push_back([&global, saved] { global = saved; });
	}
	// Randomizes (each field with this chance) and copies every object into
	// its image; after every Add. Then our globals go into the executable's
	// memory (Visit_Globals: every global a header places), so both run on
	// the same state.
	void Fill(int percent)
	{
		Percent = percent;
		for (auto & f : Fills)
			f();
		if (Globals) {
			Fields::To_Exe g{nullptr, Pairs};
			Fields::Visit_Globals(g);
		}
	}
	bool Globals = true;
	template<class T>
	void Check(Pair<T> const & pair, char const * what)
	{
		(void)what;
		Fields::Compare compare{pair.Image, Pairs, Into};
		Fields::Visit(compare, *pair.Ours, 0u);
	}
	// Every object of the scene but the first (the one the method ran on,
	// Check'ed by itself), each named by its place in the scene.
	void Check_Others()
	{
		for (std::size_t i = 1; i < Checks.size(); ++i)
			Checks[i]();
	}
	// Every placed global afterwards.
	void Check_Globals()
	{
		if (!Globals)
			return;
		Fields::Compare compare{nullptr, Pairs, Into};
		Fields::Visit_Globals(compare);
	}

	Context & Into;
	Fields::World Pairs;

private:
	int Percent = 0;
	std::vector<std::function<void()>> Fills;
	std::vector<std::function<void()>> Restores;
	std::vector<std::function<void()>> Checks;
	std::map<void const *, void *> Copies; // prototype -> its first copy
};

// The world every method case runs in (cases_objects.cpp): the singletons
// (Rules, Scenario) installed in the scene.
void Install_World(Scene & s);

// Picks one of a set of overloads by its parameter types:
// Overload<int>::Of(&HouseClass::Foo).
template<class... A>
struct Overload
{
	template<class R, class C>
	static constexpr auto Of(R (C::*p)(A...)) { return p; }
	template<class R, class C>
	static constexpr auto Of(R (C::*p)(A...) const) { return p; }
	template<class R>
	static constexpr auto Of(R (*p)(A...)) { return p; }
};

template<class M>
struct Method_Traits
{
	static constexpr bool Member = false;
};
template<class R, class C, class... A>
struct Method_Traits<R (C::*)(A...)>
{
	static constexpr bool Member = true;
	using Return = R;
	using Class = C;
	using Arguments = std::tuple<A...>;
};
template<class R, class C, class... A>
struct Method_Traits<R (C::*)(A...) const> : Method_Traits<R (C::*)(A...)>
{
};

// One argument of a method: made for our call and translated for the
// executable's; an object or struct the method may write is compared after.
template<class A, class Enable = void>
struct Argument
{
	static constexpr bool Supported = false;
};

template<class A>
struct Argument<A, std::enable_if_t<std::is_arithmetic_v<A> || std::is_enum_v<A>>>
{
	static constexpr bool Supported = true;
	A Value{};
	void Make(Scene & s) { Value = Fields::Random_Scalar<A>(s.Into.Random); }
	A Ours() { return Value; }
	A Exe() { return Value; }
	void Check(Scene &) {}
	std::string Text() const { return Context::Show(Value); }
};

// A pointer or reference to a bridged object: one of the scene's (null for
// a pointer now and then).
template<class A>
struct Argument<A, std::enable_if_t<(std::is_pointer_v<A> || std::is_reference_v<A>)
	&& Fields::Bridged<std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>>>>
{
	using T = std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>;
	static constexpr bool Supported = true;
	T * Value = nullptr;
	bool Usable = true;
	void Make(Scene & s)
	{
		Value = (std::is_pointer_v<A> && s.Into.Random.Chance(15)) ? nullptr : s.Pairs.Pick<T>(s.Into.Random);
		Usable = std::is_pointer_v<A> || Value != nullptr;
	}
	A Ours()
	{
		if constexpr (std::is_pointer_v<A>)
			return Value;
		else
			return *Value;
	}
	unsigned Exe() { return s_Exe; }
	void Translate(Scene & s) { s_Exe = s.Pairs.Exe(Value); }
	void Check(Scene &) {}
	std::string Text() const
	{
		char text[48];
		std::snprintf(text, sizeof text, "%s %p", typeid(T).name(), static_cast<void *>(Value));
		return text;
	}
	unsigned s_Exe = 0;
};

// A pointer or reference to plain data (a struct both sides lay out alike,
// or a bridged struct): a random value; the executable gets its own copy.
template<class A>
struct Argument<A, std::enable_if_t<(std::is_pointer_v<A> || std::is_reference_v<A>)
	&& !Fields::Bridged<std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>>
	&& std::is_class_v<std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>>
	&& std::is_trivially_copyable_v<std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>>>>
{
	using T = std::remove_cv_t<std::remove_pointer_t<std::remove_reference_t<A>>>;
	static constexpr bool Supported = true;
	static constexpr bool Writable = !std::is_const_v<std::remove_pointer_t<std::remove_reference_t<A>>>;
	T Value{};
	T Copy{};
	bool Usable = true;
	void Make(Scene & s)
	{
		s.Into.Random.Fill(&Value, sizeof Value);
		// Small values most of the time: coordinates, cells, counts.
		if (s.Into.Random.Chance(75) && sizeof(T) % 4 == 0)
			for (std::size_t i = 0; i < sizeof(T) / 4; ++i) {
				int const small = s.Into.Random.Range(-300, 300);
				std::memcpy(reinterpret_cast<unsigned char *>(&Value) + 4 * i, &small, 4);
			}
		Sanitize<T>(Value);
		Copy = Value;
	}
	A Ours()
	{
		if constexpr (std::is_pointer_v<A>)
			return &Value;
		else
			return Value;
	}
	unsigned Exe() { return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&Copy)); }
	void Translate(Scene &) {}
	void Check(Scene & s)
	{
		if constexpr (Writable)
			if (std::memcmp(&Copy, &Value, sizeof Value) != 0)
				s.Into.Differ("the struct argument afterwards", Context::Hex(&Copy, sizeof Copy), Context::Hex(&Value, sizeof Value));
	}
	std::string Text() const { return Context::Hex(&Value, sizeof Value); }
};

// A struct by value both sides lay out alike (CellStruct, CoordStruct).
template<class A>
struct Argument<A, std::enable_if_t<std::is_class_v<A> && std::is_trivially_copyable_v<A> && !Fields::Bridged<A>>>
{
	static constexpr bool Supported = true;
	A Value{};
	void Make(Scene & s)
	{
		s.Into.Random.Fill(&Value, sizeof Value);
		if (s.Into.Random.Chance(75) && sizeof(A) % 2 == 0)
			for (std::size_t i = 0; i < sizeof(A) / 2; ++i) {
				short const small = static_cast<short>(s.Into.Random.Range(-300, 300));
				std::memcpy(reinterpret_cast<unsigned char *>(&Value) + 2 * i, &small, 2);
			}
	}
	A Ours() { return Value; }
	A Exe() { return Value; }
	void Check(Scene &) {}
	std::string Text() const { return Context::Hex(&Value, sizeof Value); }
};

template<class X>
concept Has_Translate = requires(X & x, Scene & s) { x.Translate(s); };
template<class X>
concept Has_Usable = requires(X & x) { x.Usable; };

// Runs a method of class C on an object pair of the scene's first class
// (Concrete, a C), with the same arguments on both sides; compares the
// answer, the object and every bridged object of the scene afterwards.
// Runs from 0 to a quarter of the count keep the prototypes' values; the
// rest randomize each field with a chance that grows with the run.
// `thisOffset`: where in the object the executable's `this` points.
template<class X>
concept Number_Argument = requires { X::Value; }
	&& (std::is_arithmetic_v<decltype(X::Value)> || std::is_enum_v<decltype(X::Value)>);

// "131..16768 * 0..3": per argument a range its value is drawn from, or
// `*` (or nothing) to draw it freely.
inline std::vector<std::pair<long long, long long>> Argument_Ranges(char const * text)
{
	std::vector<std::pair<long long, long long>> out;
	while (text && *text) {
		while (*text == ' ')
			++text;
		if (!*text)
			break;
		long long low = 0, high = -1;
		if (*text != '*') {
			char * end = nullptr;
			low = std::strtoll(text, &end, 0);
			high = low;
			if (end && end[0] == '.' && end[1] == '.')
				high = std::strtoll(end + 2, &end, 0);
			text = end;
		} else {
			++text;
		}
		out.emplace_back(low, high); // high < low: free
		while (*text && *text != ' ')
			++text;
	}
	return out;
}

// `direct` (methods.py writes it): our method called by its qualified name
// (`o->Class::Name(...)`), so a virtual one runs as the executable's
// function at `address` does, not as the concrete object's override; null:
// through the member pointer.
template<class Concrete, class... Others, class M, class D = std::nullptr_t>
void Run_Method(Context & c, unsigned address, M method, int runs, unsigned thisOffset = 0,
	char const * ranges = nullptr, D direct = nullptr)
{
	using Traits = Method_Traits<M>;
	if constexpr (!Traits::Member) {
		(void)address;
		(void)method;
		(void)runs;
		c.Not_Run("a static member function (no `this`)");
	} else {
		using R = typename Traits::Return;
		using Args = typename Traits::Arguments;
		constexpr std::size_t N = std::tuple_size_v<Args>;
		auto supported = []<std::size_t... I>(std::index_sequence<I...>) {
			return (Argument<std::tuple_element_t<I, Args>>::Supported && ...);
		}(std::make_index_sequence<N>{});
		if constexpr (!(std::is_void_v<R> || std::is_arithmetic_v<R> || std::is_enum_v<R> || std::is_pointer_v<R>
			|| std::is_reference_v<R> || (std::is_class_v<R> && std::is_trivially_copyable_v<R>))) {
			c.Not_Run("a return type the driver does not take");
			return;
		}
		if (!supported) {
			c.Not_Run("a parameter type the driver does not take");
			return;
		}
		Scene s(c);
		Pair<Concrete> self = s.Add<Concrete, typename Traits::Class>();
		Pair<Concrete> other = s.Add<Concrete, typename Traits::Class>();
		(void)other;
		(s.template Add<Others>(), ...);
		Install_World(s);
		if (!self.Ours) {
			c.Not_Run("no prototype");
			return;
		}
		int const percent = c.Run < runs / 4 ? 0 : 2 + (c.Run * 37) % 30;
		s.Fill(percent);
		auto args = [&]<std::size_t... I>(std::index_sequence<I...>) {
			return std::tuple<Argument<std::tuple_element_t<I, Args>>...>{};
		}(std::make_index_sequence<N>{});
		bool usable = true;
		std::apply([&](auto &... a) {
			((a.Make(s)), ...);
			// The ranges objects/skip.txt gives (`args`): a number argument
			// outside its range is drawn again inside it.
			if (ranges) {
				auto const limits = Argument_Ranges(ranges);
				std::size_t i = 0;
				(([&] {
					using X = std::remove_reference_t<decltype(a)>;
					if constexpr (Number_Argument<X>) {
						if (i < limits.size() && limits[i].first <= limits[i].second) {
							long long const value = static_cast<long long>(a.Value);
							if (value < limits[i].first || value > limits[i].second)
								a.Value = static_cast<decltype(X::Value)>(limits[i].first + static_cast<long long>(
									s.Into.Random.Next() % static_cast<std::uint64_t>(limits[i].second - limits[i].first + 1)));
						}
					}
					++i;
				}()), ...);
				(void)i; // read only for a number argument
			}
			(([&] {
				if constexpr (Has_Translate<std::remove_reference_t<decltype(a)>>)
					a.Translate(s);
				if constexpr (Has_Usable<std::remove_reference_t<decltype(a)>>)
					usable = usable && a.Usable;
			}()), ...);
			std::string note = "fields randomized " + std::to_string(percent) + "%";
			((note += "; " + a.Text()), ...);
			c.Note("%s", note.c_str());
		}, args);
		if (!usable)
			return;

		typename Traits::Class * const ours = self.Ours;
		auto invoke = [&](auto &&... x) -> decltype(auto) {
			if constexpr (std::is_same_v<D, std::nullptr_t>)
				return (ours->*method)(static_cast<decltype(x) &&>(x)...);
			else
				return direct(ours, static_cast<decltype(x) &&>(x)...);
		};
		// The executable's `this`: the object, or the part of it the
		// executable's function belongs to (objects/skip.txt `+0xN`).
		unsigned char * const image = self.Image + thisOffset;
		if constexpr (std::is_void_v<R>) {
			if (!c.Theirs([&] { std::apply([&](auto &... a) { Thiscall<void>(address, image, a.Exe()...); }, args); }))
				return;
			if (!c.Ours([&] { std::apply([&](auto &... a) { invoke(a.Ours()...); }, args); }))
				return;
		} else if constexpr (std::is_arithmetic_v<R> || std::is_enum_v<R>) {
			R theirs{}, mine{};
			if (!c.Theirs([&] { std::apply([&](auto &... a) { theirs = Thiscall<R>(address, image, a.Exe()...); }, args); }))
				return;
			if (!c.Ours([&] { std::apply([&](auto &... a) { mine = invoke(a.Ours()...); }, args); }))
				return;
			if constexpr (std::is_same_v<R, bool>)
				c.Expect("the answer", static_cast<bool>(theirs), static_cast<bool>(mine));
			else
				c.Expect("the answer", theirs, mine);
		} else if constexpr (std::is_pointer_v<R> || std::is_reference_v<R>) {
			using P = std::conditional_t<std::is_pointer_v<R>, R, std::remove_reference_t<R> *>;
			unsigned theirs = 0;
			P mine = nullptr;
			if (!c.Theirs([&] { std::apply([&](auto &... a) { theirs = Thiscall<unsigned>(address, image, a.Exe()...); }, args); }))
				return;
			if (!c.Ours([&] {
				std::apply([&](auto &... a) {
					if constexpr (std::is_pointer_v<R>)
						mine = invoke(a.Ours()...);
					else
						mine = &invoke(a.Ours()...);
				}, args);
			}))
				return;
			using T = std::remove_cv_t<std::remove_pointer_t<P>>;
			if constexpr (Fields::Pointer_Kind_Of<T>() == Fields::Pointer_Kind::Translate) {
				// an object each side made (CreateObject) is compared as a pair
				Fields::Compare made{nullptr, s.Pairs, c};
				c.Expect("the answer (as the executable's pointer)", theirs, made.Translate(mine, theirs, "the answer"));
			} else {
				// Into each side's own memory: only whether there is one.
				c.Expect("the answer is null", theirs == 0, mine == nullptr);
			}
		} else {
			// A struct by value: the executable returns it through a hidden
			// pointer, the first stack argument after `this`.
			R theirs{}, mine{};
			if (!c.Theirs([&] { std::apply([&](auto &... a) { Thiscall<void *>(address, image, &theirs, a.Exe()...); }, args); }))
				return;
			if (!c.Ours([&] { std::apply([&](auto &... a) { mine = invoke(a.Ours()...); }, args); }))
				return;
			c.Expect_Bytes("the answer", &theirs, &mine, sizeof(R));
		}
		std::apply([&](auto &... a) { (a.Check(s), ...); }, args);
		s.Check(self, "the object");
		s.Check_Others();
		s.Check_Globals();
	}
}

} // namespace Match
