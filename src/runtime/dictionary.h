#pragma once

// The game's hashed dictionary (YRpp Dictionary.h; 0x38 bytes): TableSize
// buckets of linked nodes, a key's bucket its hash (HashFunction, a
// __fastcall) masked to TableBits bits. Only the layout and the lookups are
// declared; the insertion, removal and resizing code is not converted. The
// executable's own copies of KeyHash and FindValue for the owner-drawn
// dialogs' dictionary are instantiated in ui/ownerdrawtooltip.cpp.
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
