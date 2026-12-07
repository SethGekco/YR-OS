#pragma once

#include "packet/fieldclass.h"

#pragma pack(push, 1)

// A network packet of fields (YRpp PacketClass.h): its size and id, and
// the fields as a list (each new one in front). The statistics packet is
// built from one; the wire form is the size and id (big-endian words),
// then each field's header (in network order) and value, padded to four
// bytes. 0x0C bytes in the executable.
class PacketClass
{
public:
	PacketClass() = default;

	// (?) A packet read from its wire form (0x625AF0): the size and id
	// (ntohs, WS2_32 ordinal 15), no fields; then while the size less the
	// four header bytes is not used up, a field made (operator new
	// 0x7C8E17 for it and for its value) of the next header (its eight
	// bytes as they are), its value (the header's size, ntohs, in bytes)
	// and the padding to four bytes skipped, turned back to host order
	// (FieldClass::NetToHost) and put in front of the list. The original
	// does not write Current (null here, its initializer). The buffer is
	// read as far as the size says, and the two allocations are used
	// unchecked (FIX PacketFieldNotMade). Named by behavior.
	explicit PacketClass(char const * buffer);

	// (?) Every field freed (FieldClass's destructor, then the block)
	// (0x625AB0). Named by behavior.
	~PacketClass();

	// YRpp's name. `field` put in front of the list (0x625AE0).
	void AddField(FieldClass * field);

	// (?) The packet's wire form in a new block (operator new 0x7C8E17;
	// the caller frees it), its length in `size` (0x625C00): four header
	// bytes and each field's eight header bytes, value and padding to four
	// bytes; the size and id written big-endian (htons, WS2_32 ordinal 9);
	// each field turned to network order (FieldClass::HostToNet), its
	// header and value copied, the padding zeroed, and turned back. The
	// value's length is read back from the swapped header. Named by
	// behavior.
	char * Create_Comms_Packet(int & size);

	// (?) The first field whose id is `id` (strncmp 0x7CA610 of four
	// characters), null for none (0x625D20). Named by behavior.
	FieldClass * Find_Field(char const * id);

	// (?) The first field of `id` (searched in line): found, its value's
	// first byte (0x625DB0), dword (0x625F60) or first `length` bytes
	// (0x625FB0: at most the field's size, which goes back into `length`)
	// copied into `data`. Whether one was found. Named by behavior.
	bool Get_Field(char const * id, unsigned char & data);
	bool Get_Field(char const * id, unsigned & data);
	bool Get_Field(char const * id, void * data, int & length);

	// (?) The same search for a signed byte (0x625D60), a short (0x625E00),
	// an unsigned short (0x625E50, the same code), a dword (0x625EA0) and a
	// string (0x625EF0: the field's value copied up to and with its
	// terminator, unbounded). No caller in the executable. Named by
	// behavior.
	bool Get_Field(char const * id, signed char & data);
	bool Get_Field(char const * id, short & data);
	bool Get_Field(char const * id, unsigned short & data);
	bool Get_Field(char const * id, int & data);
	bool Get_Field(char const * id, char * data);

	unsigned short Size = 0;     // +0x00  YRpp's name
	unsigned short ID = 0;       // +0x02  YRpp's name
	FieldClass * Head = nullptr; // +0x04  YRpp's name
	FieldClass * Current = nullptr; // +0x08  YRpp's name; nothing converted reads it
};

#pragma pack(pop)
