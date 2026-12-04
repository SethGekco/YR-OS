#pragma once

#include "runtime/qsort.h"

#include <new>

// Westwood's sorted lookup table: an array of (int id, T data) pairs that is
// appended to unsorted and sorted lazily, with the CRT qsort, the first time
// something is looked up; lookups are binary searches, and the last node
// found is remembered ("archive") so repeated asks for the same id are free.
// Names from YRpp IndexClass.h; the key is always an int in the executable.
//
// The INI reader keeps two instantiations, IndexClass<INISection *> for the
// sections of a file and IndexClass<INIEntry *> for the keys of a section,
// and the executable has one copy of each method per instantiation; both
// addresses are given at each method.
template<class T>
class IndexClass
{
public:
	struct NodeElement
	{
		int ID;
		T Data;
	};

	IndexClass();
	~IndexClass();

	IndexClass(IndexClass const &) = delete;
	IndexClass & operator=(IndexClass const &) = delete;

	// Appends a pair, growing the table (by its own size, or to 10) when
	// full. False only when the allocation fails.
	bool Add_Index(int id, T const & data);

	// Removes the pair with `id` (the first one the binary search meets)
	// and closes the gap. False when absent.
	bool Remove_Index(int id);

	// Whether a pair with `id` exists; remembers it as the archive.
	bool Is_Present(int id);

	// The data of the pair with `id`, or a static zero T when absent.
	T const & operator[](int id);

	// Frees the table and forgets everything. Inlined wherever the
	// executable needs it (0x5256F0, 0x52AB80); the instantiation over
	// VoxelCacheStruct * has a function of its own, 0x5F9B60
	// (types/objecttypeload.cpp).
	void Clear();

	// Grows the table by `amount` pairs, copying the old ones. False for a
	// negative amount or a failed allocation.
	bool Increase_Table_Size(int amount);

	int Count() const { return IndexCount; }

	// The table sorted (the CRT qsort by id) unless it is sorted already,
	// the archive forgotten: Search_For_Node's first step, which
	// Game::Clear_All_Objects (0x534450) holds in line for TargetIndex
	// before it deletes the first pair's object. Not a function of the
	// executable.
	void Sort_Table();

	NodeElement * IndexTable;  // +0x00
	int IndexCount;            // +0x04
	int IndexSize;             // +0x08
	bool IsSorted;             // +0x0C
	NodeElement * Archive;     // +0x10  the pair found last, or null

private:
	bool Is_Archive_Same(int id) const;

	// Sorts the table when needed and binary-searches it for `id`.
	NodeElement * Search_For_Node(int id);

	// The bare binary search of a sorted table (the executable has it as a
	// separate function as well as inlined into the callers above).
	static NodeElement * Search_Sorted(NodeElement * table, int count, int id);

	// qsort's comparator (the INI's are 0x52B6A0 and 0x52B720): the ids
	// compared, -1, 0 or 1.
	static int Compare(void const * left, void const * right);
};

// gamemd 0x52B080 IndexClass<T>::IndexClass()
// gamemd 0x49EA10 IndexClass<INIClass::INISection *>::IndexClass()
template<class T>
IndexClass<T>::IndexClass()
	: IndexTable(nullptr)
	, IndexCount(0)
	, IndexSize(0)
	, IsSorted(false)
	, Archive(nullptr)
{
}

template<class T>
IndexClass<T>::~IndexClass()
{
	Clear();
}

template<class T>
void IndexClass<T>::Clear()
{
	::operator delete(IndexTable);
	IndexTable = nullptr;
	IndexCount = 0;
	IndexSize = 0;
	IsSorted = false;
	Archive = nullptr;
}

// gamemd 0x52B570 IndexClass<T>::Increase_Table_Size(int)
// (The voxel shadow cache's copy, TechnoClass::DrawVoxelShadow's table.)
// gamemd 0x710750 IndexClass<T>::Increase_Table_Size(int)
// (The hot keys' copy, CommandClass::Hotkeys; Game::Load_Keyboard_Settings
// grows the table with it.)
// gamemd 0x538B80 IndexClass<T>::Increase_Table_Size(int)
template<class T>
bool IndexClass<T>::Increase_Table_Size(int amount)
{
	if (amount < 0) {
		return false;
	}
	// Raw storage of (IndexSize + amount) pairs; the pairs are copied as two
	// dwords each and nothing is constructed.
	NodeElement * table = static_cast<NodeElement *>(
		::operator new(static_cast<std::size_t>(IndexSize + amount) * sizeof(NodeElement), std::nothrow));
	if (table == nullptr) {
		return false;
	}
	for (int i = 0; i < IndexCount; ++i) {
		table[i] = IndexTable[i];
	}
	::operator delete(IndexTable);
	IndexTable = table;
	IndexSize += amount;
	Archive = nullptr;
	return true;
}

// gamemd 0x52B0A0 IndexClass<T>::Add_Index(int const &, T const &)
// (The hot keys' copy, Game::Init_Commands.)
// gamemd 0x5387D0 IndexClass<T>::Add_Index(int const &, T const &)
template<class T>
bool IndexClass<T>::Add_Index(int id, T const & data)
{
	if (IndexCount + 1 > IndexSize) {
		// Doubles the table, or starts it at 10 pairs. The growth is
		// inlined in the executable; a negative size fails the same way.
		if (!Increase_Table_Size(IndexSize == 0 ? 10 : IndexSize)) {
			return false;
		}
	}
	IndexTable[IndexCount].ID = id;
	IndexTable[IndexCount].Data = data;
	IsSorted = false;
	++IndexCount;
	return true;
}

// gamemd 0x52B2B0 IndexClass<T>::Remove_Index(int const &)
// gamemd 0x5388A0 IndexClass<T>::Remove_Index(int const &)
// (0x52B2B0 is the IndexClass<INISection *> copy; the INIEntry copy is
// inlined into its callers 0x5257C0 and 0x528660. 0x5388A0 is the copy of
// the keyboard's index of commands by key (0x87F680, filled and trimmed by
// 0x532150), with the sort and the search inlined; its qsort comparator,
// 0x48BC20, compares as Compare does.)
template<class T>
bool IndexClass<T>::Remove_Index(int id)
{
	if (IndexCount == 0) {
		return false;
	}
	NodeElement * node = Search_For_Node(id);
	if (node == nullptr) {
		return false;
	}
	int const index = static_cast<int>(node - IndexTable);
	// The executable also bails out when the index is -1, which a found
	// node can never give.
	if (index == -1) {
		return false;
	}
	for (int i = index + 1; i < IndexCount; ++i) {
		IndexTable[i - 1] = IndexTable[i];
	}
	--IndexCount;
	IndexTable[IndexCount].ID = 0;
	IndexTable[IndexCount].Data = T();
	Archive = nullptr;
	return true;
}

// gamemd 0x52B4D0 IndexClass<T>::Is_Archive_Same(int const &) const
// gamemd 0x52B600 IndexClass<T>::Is_Archive_Same(int const &) const
// gamemd 0x55F6C0 IndexClass<T>::Is_Archive_Same(int const &) const
// gamemd 0x746EA0 IndexClass<T>::Is_Archive_Same(int const &) const
// (0x55F6C0: the keyboard's command index's copy, CommandClass::Hotkeys,
// which Game::KeyboardProcess calls. 0x746EA0: the voxel caches' copy
// (ObjectTypeClass +0x258, +0x280), which UnitClass's drawing code calls.)
template<class T>
bool IndexClass<T>::Is_Archive_Same(int id) const
{
	return Archive != nullptr && Archive->ID == id;
}

// gamemd 0x52B170 IndexClass<T>::Is_Present(int const &)
// gamemd 0x52B390 IndexClass<T>::Is_Present(int const &)
// gamemd 0x538980 IndexClass<T>::Is_Present(int const &)
// (0x538980: the keyboard's command index's copy, the archive test, sort
// and search inlined.)
template<class T>
bool IndexClass<T>::Is_Present(int id)
{
	if (IndexCount == 0) {
		return false;
	}
	if (Is_Archive_Same(id)) {
		return true;
	}
	NodeElement * node = Search_For_Node(id);
	if (node != nullptr) {
		Archive = node;
		return true;
	}
	return false;
}

// gamemd 0x52B210 IndexClass<T>::operator[](int const &)
// gamemd 0x52B430 IndexClass<T>::operator[](int const &)
template<class T>
T const & IndexClass<T>::operator[](int id)
{
	// One static zero per instantiation (0xB78830 for entries, 0xB7882C for
	// sections in the executable). Nothing is added for a missing id.
	static T const nothing{};
	if (IndexCount != 0) {
		if (Is_Archive_Same(id)) {
			return Archive->Data;
		}
		NodeElement * node = Search_For_Node(id);
		if (node != nullptr) {
			Archive = node;
			return node->Data;
		}
	}
	return nothing;
}

template<class T>
void IndexClass<T>::Sort_Table()
{
	if (!IsSorted) {
		CRT_qsort(IndexTable, static_cast<std::size_t>(IndexCount), sizeof(NodeElement), Compare);
		Archive = nullptr;
		IsSorted = true;
	}
}

// gamemd 0x52B4F0 IndexClass<T>::Search_For_Node(int const &)
// gamemd 0x52B620 IndexClass<T>::Search_For_Node(int const &)
// gamemd 0x41C590 IndexClass<T>::Search_For_Node(int const &)
// gamemd 0x7107E0 IndexClass<T>::Search_For_Node(int const &)
// gamemd 0x55F6E0 IndexClass<T>::Search_For_Node(int const &)
// (0x41C590 is TargetIndex's copy, with its own qsort comparator 0x41C610,
// the same comparison as the others'; 0x7107E0 the voxel caches' copy,
// IndexClass<VoxelCacheStruct *>, with the binary search inlined and the
// comparator 0x710860, again the same comparison; 0x55F6E0 the keyboard's
// command index's, CommandClass::Hotkeys, with the binary search inlined
// and the comparator 0x48BC20.)
template<class T>
typename IndexClass<T>::NodeElement * IndexClass<T>::Search_For_Node(int id)
{
	if (IndexCount == 0) {
		return nullptr;
	}
	if (!IsSorted) {
		// The CRT qsort decides where pairs with equal ids (hash
		// collisions) end up, and so which one the search below finds.
		CRT_qsort(IndexTable, static_cast<std::size_t>(IndexCount), sizeof(NodeElement), Compare);
		Archive = nullptr;
		IsSorted = true;
	}
	return Search_Sorted(IndexTable, IndexCount, id);
}

// gamemd 0x52B6D0 IndexClass<T>::Search_For_Node(int const &) (?) sorted part
// gamemd 0x52B750 IndexClass<T>::Search_For_Node(int const &) (?) sorted part
// gamemd 0x523440 IndexClass<T>::Search_For_Node(int const &) (?) sorted part
// gamemd 0x710890 IndexClass<T>::Search_For_Node(int const &) (?) sorted part
// (a third copy of the same search in another translation unit; __fastcall:
// the table in ECX, the count in EDX, a pointer to the id on the stack)
// A binary search that stops at the first equal id it lands on (not
// necessarily the lowest one among equals). Signed comparison of the ids.
template<class T>
typename IndexClass<T>::NodeElement * IndexClass<T>::Search_Sorted(NodeElement * table, int count, int id)
{
	NodeElement * base = table;
	int n = count;
	while (n > 0) {
		int const half = n / 2;
		NodeElement * node = base + half;
		if (node->ID <= id) {
			if (node->ID == id) {
				return node;
			}
			base = node + 1;
			n = n - 1 - half;
		} else {
			n = half;
		}
	}
	return nullptr;
}

// gamemd 0x41C610 IndexClass<T>::Compare(void const *, void const *) (?)
// gamemd 0x48BC20 IndexClass<T>::Compare(void const *, void const *) (?)
// gamemd 0x4D2ED0 IndexClass<T>::Compare(void const *, void const *) (?)
// gamemd 0x52B6A0 IndexClass<T>::Compare(void const *, void const *) (?)
// gamemd 0x52B720 IndexClass<T>::Compare(void const *, void const *) (?)
// gamemd 0x5AD9C0 IndexClass<T>::Compare(void const *, void const *) (?)
// gamemd 0x710860 IndexClass<T>::Compare(void const *, void const *) (?)
// The qsort comparators of the copies (TargetIndex's 0x41C610, the hot
// keys' 0x48BC20, the fogged objects' 0x4D2ED0, the INI's entry index
// 0x52B6A0 and section index 0x52B720, the generator's region index
// 0x5AD9C0, the voxel caches' 0x710860, the same instructions):
// 0 for equal ids, else -1 below and 1 above (setge, dec, and -2, inc).
template<class T>
int IndexClass<T>::Compare(void const * left, void const * right)
{
	int const a = static_cast<NodeElement const *>(left)->ID;
	int const b = static_cast<NodeElement const *>(right)->ID;
	if (a == b) {
		return 0;
	}
	return a < b ? -1 : 1;
}
