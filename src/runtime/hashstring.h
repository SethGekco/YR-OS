#pragma once

// A text key of a hash table (the RTTI name HashString, the key of
// HashObject<HashString, SchemeNode *>, whose elements are 260 bytes: this
// text and a pointer): 0x100 bytes holding a NUL-ended string. The
// functions are the lower range's 0x4F4C20 to 0x4F4CE0; all names but the
// class's are by behavior.
struct HashString
{
	// An empty key: only the first byte is written.
	// gamemd 0x4F4C20 HashString::HashString() (?)
	HashString() { Text[0] = '\0'; }

	// The key for `text`: copied (strcpy) and then upper-cased (the C
	// runtime's _strupr, the ASCII fold here).
	explicit HashString(char const * text);

	// A copy of another key's text (strcpy).
	HashString(HashString const & other);

	// The same copy for an existing key.
	HashString & operator=(HashString const & other);

	// Whether the text is empty (its first byte is NUL).
	bool IsEmpty() const;

	// Whether both texts are the same, byte for byte (the inlined strcmp;
	// no case fold: the keys were upper-cased when made).
	bool operator==(HashString const & other) const;
	// (?) Whether the texts differ (the inlined strcmp's answer not 0; the
	// executable answers it in AL, the upper bytes of EAX left from the
	// comparison). Named by behavior; nothing in the executable calls it.
	bool operator!=(HashString const & other) const;

	char Text[0x100]; // +0x00
};

static_assert(sizeof(HashString) == 0x100);
