#pragma once

#include "runtime/fpu.h"

#include <cstddef>
#include <new>

// The game's hashed dictionary (YRpp Dictionary.h; 0x38 bytes): TableSize
// buckets of linked nodes, a key's bucket its hash (HashFunction, a
// __fastcall) masked to TableBits bits. The layout, the lookups, the
// insertion, the growth, the removal, the shrinking and the destructor are
// declared. The executable's own copies for the owner-drawn dialogs'
// dictionary are instantiated in ui/ownerdrawtooltip.cpp, those of the
// window procedure dictionaries in ui/ownerdrawcontrols.cpp.
template<class K, class V>
struct Dictionary
{
	// One entry: the key, the value, the next node of the bucket (+0x204
	// for an HWND and an OwnerDrawDialogElement).
	struct Node
	{
		K Key{};
		V Value;
		Node * Next = nullptr;
	};

	// No table (every field zero): what a test fills in.
	Dictionary() = default;

	// (?) An empty table of `size` buckets rounded down to a power of two
	// (TableBits: how many times `size` halves before it is 0, less one;
	// one bucket for a size of 0 or 1), the buckets zeroed (operator new),
	// `hash` as HashFunction, ShrinkThreshold 0.2, ExpandThreshold 0.8 and
	// MinTableSize `size`; Count and KeepSize clear, Log2Size 0 (the
	// halving's last value). Inline in the executable's start-up
	// constructors (0x600A50 and others). Named by behavior.
	Dictionary(unsigned size, unsigned (*hash)(K const & key)) :
		ShrinkThreshold(0.2), ExpandThreshold(0.8), MinTableSize(static_cast<int>(size))
	{
		unsigned halves = 0;
		unsigned rest = size;
		do {
			++halves;
			rest >>= 1;
		} while (rest != 0);
		Log2Size = rest;
		TableBits = halves - 1;
		TableSize = 1u << (TableBits & 31);
		Count = 0;
		KeepSize = false;
		Table = static_cast<Node **>(::operator new(static_cast<std::size_t>(TableSize) * sizeof(Node *))); // 0x7C8E17
		for (unsigned i = 0; i < TableSize; ++i) {
			Table[i] = nullptr;
		}
		HashFunction = hash;
	}

	// (?) Every node freed (delete: the key's and the value's destructors,
	// then 0x7C8B3D; the buckets in order, each chain from its head, its
	// Next read first, the bucket nulled after its chain; TableSize read
	// each round), Count 0, then the table halved (Shrink, inline; the
	// size first compared unsigned with MinTableSize, then KeepSize tested
	// before each halving) while TableSize is above MinTableSize and
	// KeepSize is clear, and the table freed (0x7C8B3D, also when null).
	// Inline in the exit routines of the global dictionaries (0x600750,
	// 0x600920, 0x600AF0, 0x612930) and of PCX (0x6B9530, there with the
	// out-of-line Shrink 0x6BAEF0), and wherever a local one goes out of
	// scope. Quirk kept: a table that is null while TableSize is not 0 is
	// read (the executable faults); a default-constructed dictionary (no
	// table, size 0) frees nothing. Named by behavior.
	~Dictionary()
	{
		for (unsigned i = 0; i < TableSize; ++i) { // jb
			Node * node = Table[i];
			while (node != nullptr) {
				Node * const next = node->Next;
				delete node; // 0x7C8B3D; Dialogs: the element's destructor inline
				node = next;
			}
			Table[i] = nullptr;
		}
		Count = 0;
		while (TableSize > static_cast<unsigned>(MinTableSize) && !KeepSize) { // jbe; test byte
			Shrink();
		}
		::operator delete(Table); // 0x7C8B3D
	}

	// Modelling: a dictionary owns its table and nodes, so C++ copies are
	// refused (no two objects free one table).
	Dictionary(Dictionary const &) = delete;
	Dictionary & operator=(Dictionary const &) = delete;

	// The bucket of `key`: HashFunction(key) & ((1 << TableBits) - 1) (shl
	// by cl: the count masked to five bits). YRpp's key_hash.
	unsigned KeyHash(K const & key) const
	{
		return HashFunction(key) & ((1u << (TableBits & 31)) - 1u);
	}

	// The value of `key`, null without one: none while Count is 0;
	// otherwise the bucket of KeyHash walked for the key. Inline in most
	// callers in the executable (some with a call to KeyHash).
	V * Find(K const & key)
	{
		if (Count == 0) {
			return nullptr;
		}
		for (Node * node = Table[KeyHash(key)]; node != nullptr; node = node->Next) {
			if (node->Key == key) {
				return &node->Value;
			}
		}
		return nullptr;
	}

	// (?) Find with the answer split: whether `key` has a value, its
	// address stored in `*value` when it has (`*value` is left alone
	// otherwise). Named by behavior.
	bool FindValue(K const & key, V ** value)
	{
		V * const found = Find(key);
		if (found == nullptr) {
			return false;
		}
		*value = found;
		return true;
	}

	// (?) A new node (operator new; the value default-constructed) holding
	// `key` and a copy of `value` (V's operator=), put at the head of its
	// bucket; Count one more. When Count / TableSize (as doubles) reaches
	// ExpandThreshold the table grows (Expand, inlined). True. Duplicate
	// keys are not looked for: the newer node is found first. Named by
	// behavior.
	bool Insert(K const & key, V const & value)
	{
		Node * const node = new Node; // 0x7C8E17; the original writes through a failed allocation
		node->Key = key;
		node->Value = value;
		node->Next = nullptr;
		Node *& bucket = Table[KeyHash(node->Key)];
		if (bucket != nullptr) {
			node->Next = bucket;
		}
		bucket = node;
		++Count;
		if (ExpandThreshold <= static_cast<double>(Count) / static_cast<double>(static_cast<int>(TableSize))) {
			Expand();
		}
		return true;
	}

	// (?) `key` taken out: false at once while Count is 0 or when its
	// bucket is empty. Otherwise the chain is walked from its head; the
	// node holding `key` (the first, as Find sees it) is unlinked, its value
	// copied into `*value` and the node freed (the key's destructor), Count
	// one less: true; false when no node holds it. Either way the table then
	// halves (Shrink) when the load before the removal, (Count - 1) /
	// TableSize as a float (x87: chopped to double, then to float), is at
	// most ShrinkThreshold, TableSize is above MinTableSize and KeepSize is
	// clear. Quirk kept: a key that is not there can shrink the table too.
	// Named by behavior.
	bool Remove(K const & key, V * value)
	{
		if (Count == 0) {
			return false;
		}
		float const load = FPU::Chop_To_Float(FPU::Chop_Divide(static_cast<double>(Count - 1), static_cast<double>(TableSize)));
		Node *& bucket = Table[KeyHash(key)];
		Node * node = bucket;
		if (node == nullptr) {
			return false;
		}
		bool removed = false;
		if (node->Key == key) {
			*value = node->Value; // rep movsd over the value
			bucket = node->Next;
			delete node; // the key's destructor, then 0x7C8B3D
			--Count;
			removed = true;
		} else {
			Node * previous = node;
			for (node = node->Next; node != nullptr; previous = node, node = node->Next) {
				if (node->Key == key) {
					*value = node->Value;
					previous->Next = node->Next;
					--Count;
					delete node;
					removed = true;
					break;
				}
			}
		}
		if (static_cast<double>(load) <= ShrinkThreshold && TableSize > static_cast<unsigned>(MinTableSize)
			&& !KeepSize) { // fcomp against the double; cmp byte 1
			Shrink();
		}
		return removed;
	}

	// (?) The table halves (TableBits one less), the new one zeroed, every
	// node moved to the head of its new bucket (the old buckets in order,
	// each chain from its head) and the old table freed. Inline (twice) in
	// Remove. Named by behavior.
	void Shrink()
	{
		unsigned const oldSize = TableSize;
		Node ** const old = Table;
		TableSize = oldSize >> 1;
		--TableBits;
		Table = static_cast<Node **>(::operator new(static_cast<std::size_t>(TableSize) * sizeof(Node *))); // 0x7C8E17
		for (unsigned i = 0; i < TableSize; ++i) {
			Table[i] = nullptr;
		}
		for (int i = 0; i < static_cast<int>(oldSize); ++i) {
			Node * node = old[i];
			while (node != nullptr) {
				Node *& bucket = Table[KeyHash(node->Key)];
				Node * const next = node->Next;
				node->Next = bucket;
				bucket = node;
				node = next;
			}
		}
		::operator delete(old); // 0x7C8B3D
	}

	// (?) Nothing while KeepSize is set; else the table doubles (TableBits
	// one more), the new one zeroed, every node moved to the head of its
	// new bucket (the old buckets in order, each chain from its head, so a
	// chain that stays together is reversed) and the old table freed.
	// Named by behavior.
	void Expand()
	{
		if (KeepSize) { // cmp byte 1
			return;
		}
		unsigned const oldSize = TableSize;
		Node ** const old = Table;
		TableSize = oldSize * 2;
		++TableBits;
		Table = static_cast<Node **>(::operator new(static_cast<std::size_t>(TableSize) * sizeof(Node *))); // 0x7C8E17
		for (unsigned i = 0; i < TableSize; ++i) {
			Table[i] = nullptr;
		}
		for (int i = 0; i < static_cast<int>(oldSize); ++i) {
			Node * node = old[i];
			while (node != nullptr) {
				Node *& bucket = Table[KeyHash(node->Key)];
				Node * const next = node->Next;
				node->Next = bucket;
				bucket = node;
				node = next;
			}
		}
		::operator delete(old); // 0x7C8B3D
	}

	Node ** Table = nullptr;                       // +0x00
	unsigned Count = 0;                            // +0x04
	unsigned TableSize = 0;                        // +0x08
	unsigned TableBits = 0;                        // +0x0C
	unsigned Log2Size = 0;                         // +0x10
	bool KeepSize = false;                         // +0x14
	unsigned (*HashFunction)(K const & key) = nullptr; // +0x18
	double ShrinkThreshold = 0.0;                  // +0x20
	double ExpandThreshold = 0.0;                  // +0x28
	int MinTableSize = 0;                          // +0x30
};
