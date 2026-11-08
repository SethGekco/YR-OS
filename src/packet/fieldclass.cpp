#include "packet/fieldclass.h"

#include "platform/byteorder.h"

#include <cstring>
#include <new>

void FieldClass::Set(char const * id, unsigned short type, unsigned short size, void const * source)
{
	// strncpy with a count of four: shorter ids are padded with zeros, a
	// four-character id gets no terminator.
	std::strncpy(ID, id, 4);
	DataType = type;
	Size = size;
	// The block comes from operator new; the original copies the value in
	// dwords then bytes (memcpy inlined) without testing for a null block.
	// Out of memory leaves Data null here.
	Data = ::operator new(size, std::nothrow);
	if (Data != nullptr) {
		std::memcpy(Data, source, size);
	}
	Next = nullptr;
}

// gamemd 0x4CB580 FieldClass::FieldClass(char*, CHAR)
FieldClass::FieldClass(char const * id, char data)
{
	Set(id, TYPE_CHAR, 1, &data);
}

// gamemd 0x4CB5E0 FieldClass::FieldClass(char*, BYTE)
FieldClass::FieldClass(char const * id, unsigned char data)
{
	Set(id, TYPE_UNSIGNED_CHAR, 1, &data);
}

// gamemd 0x4CB640 FieldClass::FieldClass(char*, SHORT)
FieldClass::FieldClass(char const * id, short data)
{
	Set(id, TYPE_SHORT, 2, &data);
}

// gamemd 0x4CB6A0 FieldClass::FieldClass(char*, WORD)
FieldClass::FieldClass(char const * id, unsigned short data)
{
	Set(id, TYPE_UNSIGNED_SHORT, 2, &data);
}

// gamemd 0x4CB700 FieldClass::FieldClass(char*, LONG)
FieldClass::FieldClass(char const * id, long data)
{
	// A 32-bit value in the executable; the low four bytes here.
	int const value = static_cast<int>(data);
	Set(id, TYPE_LONG, 4, &value);
}

// gamemd 0x4CB760 FieldClass::FieldClass(char*, DWORD)
FieldClass::FieldClass(char const * id, unsigned long data)
{
	unsigned const value = static_cast<unsigned>(data);
	Set(id, TYPE_UNSIGNED_LONG, 4, &value);
}

// gamemd 0x4CB7C0 FieldClass::FieldClass(char*, char*)
FieldClass::FieldClass(char const * id, char const * data)
{
	// strlen + 1 (the repne scasb idiom), kept as a 16-bit size; the block
	// and the copy use the same truncated count.
	unsigned short const size = static_cast<unsigned short>(std::strlen(data) + 1);
	Set(id, TYPE_STRING, size, data);
}

// gamemd 0x4CB830 FieldClass::FieldClass(char*, void*, int)
FieldClass::FieldClass(char const * id, void const * data, int length)
{
	// The length is taken as a 16-bit word.
	Set(id, TYPE_CUSTOM, static_cast<unsigned short>(length), data);
}

// gamemd 0x4CB890 FieldClass::~FieldClass()
FieldClass::~FieldClass()
{
	::operator delete(Data);
	Data = nullptr;
}

// gamemd 0x4CB8B0 FieldClass::HostToNet()
void FieldClass::HostToNet()
{
	switch (DataType) {
	case TYPE_SHORT:
	case TYPE_UNSIGNED_SHORT:
		*static_cast<unsigned short *>(Data) = Platform_SwapBytes16(*static_cast<unsigned short *>(Data));
		break;
	case TYPE_LONG:
	case TYPE_UNSIGNED_LONG:
		*static_cast<unsigned *>(Data) = Platform_SwapBytes32(*static_cast<unsigned *>(Data));
		break;
	default:
		break;
	}
	DataType = Platform_SwapBytes16(DataType);
	Size = Platform_SwapBytes16(Size);
}

// gamemd 0x4CB920 FieldClass::NetToHost()
void FieldClass::NetToHost()
{
	Size = Platform_SwapBytes16(Size);
	DataType = Platform_SwapBytes16(DataType);
	switch (DataType) {
	case TYPE_SHORT:
	case TYPE_UNSIGNED_SHORT:
		*static_cast<unsigned short *>(Data) = Platform_SwapBytes16(*static_cast<unsigned short *>(Data));
		break;
	case TYPE_LONG:
	case TYPE_UNSIGNED_LONG:
		*static_cast<unsigned *>(Data) = Platform_SwapBytes32(*static_cast<unsigned *>(Data));
		break;
	default:
		break;
	}
}
