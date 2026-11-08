#pragma once

#include <cstddef>

#pragma pack(push, 1)

// One field of a network packet (YRpp PacketClass.h, class FieldClass): a
// four-character id, a type code, the size and a heap copy of the value,
// linked into the packet's list. 16 bytes. The header words and the
// integer values travel big-endian; HostToNet / NetToHost swap them.
class FieldClass
{
public:
	// The type codes the constructors store (RA1's FieldClass types).
	enum : unsigned short
	{
		TYPE_CHAR = 1,
		TYPE_UNSIGNED_CHAR = 2,
		TYPE_SHORT = 3,
		TYPE_UNSIGNED_SHORT = 4,
		TYPE_LONG = 5,
		TYPE_UNSIGNED_LONG = 6,
		TYPE_STRING = 7,
		TYPE_CUSTOM = 20,
	};

	FieldClass() = default;

	// Each copies up to four characters of `id` (strncpy: no terminator
	// when the id is four long) and a heap copy of the value.
	FieldClass(char const * id, char data);
	FieldClass(char const * id, unsigned char data);
	FieldClass(char const * id, short data);
	FieldClass(char const * id, unsigned short data);
	FieldClass(char const * id, long data);
	FieldClass(char const * id, unsigned long data);
	// The string with its terminator; the size is a 16-bit count, so a
	// string of 65,535 characters or more is cut to (length + 1) mod 65536
	// bytes (quirk kept).
	FieldClass(char const * id, char const * data);
	// `length` bytes of anything.
	FieldClass(char const * id, void const * data, int length);

	// Frees the value. Nothing else: the list link is the packet's business.
	~FieldClass();

	// Swaps the value (for the four integer types) and then the two header
	// words into network order.
	void HostToNet();
	// The reverse, header words first: the type decides whether the value is
	// swapped, so it is read after its own swap.
	void NetToHost();

	char ID[4] = {};                 // +0x00
	unsigned short DataType = 0;     // +0x04
	unsigned short Size = 0;         // +0x06
	void * Data = nullptr;           // +0x08
	FieldClass * Next = nullptr;     // +0x0C

private:
	// The shared body of the constructors: the id, the type, `size` bytes
	// of `source` copied into a new block, no link.
	void Set(char const * id, unsigned short type, unsigned short size, void const * source);
};

#pragma pack(pop)

// The original is 0x10 bytes; pointers are wider here.
