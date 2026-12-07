// The network packet of fields (wave 19a, network pass).
#include "packet/packetclass.h"

#include "platform/byteorder.h"
#include "runtime/fixes.h"

#include <cstring>
#include <new>

namespace {

// The padding after a value of `length` bytes up to four.
unsigned Padding(unsigned length)
{
	return (0u - (length & 3)) & 3;
}

// A field's eight header bytes: the id, the type and the size, as they
// are (the original copies two dwords).
unsigned const HeaderBytes = 8;

} // namespace

// gamemd 0x625AF0 PacketClass::PacketClass(char *) (?)
PacketClass::PacketClass(char const * buffer)
{
	unsigned char const * in = reinterpret_cast<unsigned char const *>(buffer);
	unsigned short word = 0;
	std::memcpy(&word, in, 2);
	Size = Platform_SwapBytes16(word); // ntohs, 0x7C8974
	std::memcpy(&word, in + 2, 2);
	ID = Platform_SwapBytes16(word);
	in += 4;
	Head = nullptr;
	int left = static_cast<int>(Size) - 4;
	while (left > 0) {
		// operator new (0x7C8E17) answers null when it fails; the
		// executable stores and copies through the answer unchecked.
		FieldClass * const field = new (std::nothrow) FieldClass; // operator new(0x10)
		if constexpr (Fixes::Enabled) {
			// FIX PacketFieldNotMade: the executable writes the header
			// through a field, and copies the value into a block, that
			// operator new could not make (null: a fault); this ends the
			// packet's fields there.
			if (field == nullptr) {
				return;
			}
		}
		std::memcpy(field->ID, in, 4);
		std::memcpy(&field->DataType, in + 4, 2);
		std::memcpy(&field->Size, in + 6, 2);
		in += HeaderBytes;
		unsigned const length = Platform_SwapBytes16(field->Size);
		field->Data = ::operator new(length, std::nothrow);
		if constexpr (Fixes::Enabled) {
			if (field->Data == nullptr) { // FIX PacketFieldNotMade
				delete field;
				return;
			}
		}
		std::memcpy(field->Data, in, length);
		unsigned const pad = Padding(Platform_SwapBytes16(field->Size));
		in += length + pad;
		left += -8 - static_cast<int>(pad) - static_cast<int>(length);
		field->NetToHost(); // 0x4CB920
		field->Next = Head;
		Head = field;
	}
}

// gamemd 0x625AB0 PacketClass::~PacketClass() (?)
PacketClass::~PacketClass()
{
	FieldClass * field = Head;
	while (field != nullptr) {
		FieldClass * const next = field->Next;
		delete field; // 0x4CB890, then 0x7C8B3D
		field = next;
	}
}

// gamemd 0x625AE0 PacketClass::AddField(FieldClass *)
void PacketClass::AddField(FieldClass * field)
{
	field->Next = Head;
	Head = field;
}

// gamemd 0x625C00 PacketClass::Create_Comms_Packet(int &) (?)
char * PacketClass::Create_Comms_Packet(int & size)
{
	size = 4;
	for (FieldClass const * field = Head; field != nullptr; field = field->Next) {
		size += 8;
		unsigned const total = static_cast<unsigned>(size) + field->Size;
		size = static_cast<int>(total + Padding(total));
	}
	char * const buffer = static_cast<char *>(::operator new(static_cast<unsigned>(size))); // 0x7C8E17
	unsigned char * out = reinterpret_cast<unsigned char *>(buffer);
	unsigned short word = Platform_SwapBytes16(static_cast<unsigned short>(size)); // htons, 0x7C8968
	std::memcpy(out, &word, 2);
	word = Platform_SwapBytes16(ID);
	std::memcpy(out + 2, &word, 2);
	out += 4;
	for (FieldClass * field = Head; field != nullptr; field = field->Next) {
		field->HostToNet(); // 0x4CB8B0
		std::memcpy(out, field->ID, 4);
		std::memcpy(out + 4, &field->DataType, 2);
		std::memcpy(out + 6, &field->Size, 2);
		out += HeaderBytes;
		unsigned const length = Platform_SwapBytes16(field->Size); // ntohs
		std::memcpy(out, field->Data, length);
		out += length;
		unsigned const pad = Padding(Platform_SwapBytes16(field->Size));
		std::memset(out, 0, pad);
		out += pad;
		field->NetToHost(); // 0x4CB920
	}
	return buffer;
}

// gamemd 0x625D20 PacketClass::Find_Field(char const *) (?)
FieldClass * PacketClass::Find_Field(char const * id)
{
	for (FieldClass * field = Head; field != nullptr; field = field->Next) {
		if (std::strncmp(id, field->ID, 4) == 0) { // 0x7CA610
			return field;
		}
	}
	return nullptr;
}

// gamemd 0x625D60 PacketClass::Get_Field(char *, char &) (?)
// (?) no caller in the executable.
bool PacketClass::Get_Field(char const * id, signed char & data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		data = *static_cast<signed char const *>(field->Data);
	}
	return field != nullptr;
}

// gamemd 0x625DB0 PacketClass::Get_Field(char *, unsigned char &) (?)
bool PacketClass::Get_Field(char const * id, unsigned char & data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		data = *static_cast<unsigned char const *>(field->Data);
	}
	return field != nullptr;
}

// gamemd 0x625E00 PacketClass::Get_Field(char *, short &) (?)
// (?) no caller in the executable.
bool PacketClass::Get_Field(char const * id, short & data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		std::memcpy(&data, field->Data, 2);
	}
	return field != nullptr;
}

// gamemd 0x625E50 PacketClass::Get_Field(char *, unsigned short &) (?)
// (?) no caller in the executable; the same code as the short's.
bool PacketClass::Get_Field(char const * id, unsigned short & data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		std::memcpy(&data, field->Data, 2);
	}
	return field != nullptr;
}

// gamemd 0x625EA0 PacketClass::Get_Field(char *, long &) (?)
// (?) no caller in the executable.
bool PacketClass::Get_Field(char const * id, int & data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		std::memcpy(&data, field->Data, 4);
	}
	return field != nullptr;
}

// gamemd 0x625EF0 PacketClass::Get_Field(char *, char *) (?)
// (?) no caller in the executable.
bool PacketClass::Get_Field(char const * id, char * data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		// The value with its terminator (repne scasb, then rep movs), as
		// long as it is: no bound.
		char const * const text = static_cast<char const *>(field->Data);
		std::memcpy(data, text, std::strlen(text) + 1);
	}
	return field != nullptr;
}

// gamemd 0x625F60 PacketClass::Get_Field(char *, unsigned long &) (?)
bool PacketClass::Get_Field(char const * id, unsigned & data)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		std::memcpy(&data, field->Data, 4);
	}
	return field != nullptr;
}

// gamemd 0x625FB0 PacketClass::Get_Field(char *, void *, int &) (?)
bool PacketClass::Get_Field(char const * id, void * data, int & length)
{
	FieldClass const * const field = Find_Field(id); // in line
	if (field != nullptr) {
		int count = length;
		if (static_cast<int>(field->Size) < count) { // signed
			count = field->Size;
		}
		// FIX PacketFieldNegativeLength: the executable copies a negative
		// length as that many bytes unsigned (a crash); this copies nothing.
		if (!Fixes::Enabled || count > 0) {
			std::memcpy(data, field->Data, static_cast<unsigned>(count));
		}
		length = field->Size;
	}
	return field != nullptr;
}
