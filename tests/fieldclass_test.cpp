// VERIFIES 0x4CB580, VERIFIES 0x4CB5E0, VERIFIES 0x4CB640, VERIFIES 0x4CB6A0,
// VERIFIES 0x4CB700, VERIFIES 0x4CB760, VERIFIES 0x4CB7C0, VERIFIES 0x4CB830
// (the FieldClass constructors), VERIFIES 0x4CB890 (~FieldClass),
// VERIFIES 0x4CB8B0 (HostToNet) and VERIFIES 0x4CB920 (NetToHost). Expected
// bytes worked out by hand from the pseudocode: the type codes it stores,
// strncpy's padding, strlen + 1 for strings, and the htons/htonl swaps.
#include "packet/fieldclass.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Bytes(void const * data, unsigned short size, char const * expected)
{
	return data != nullptr && std::memcmp(data, expected, size) == 0;
}

} // namespace

int main()
{
	{
		FieldClass field("NAME", static_cast<char>(-3));
		Check("char: id without terminator", std::memcmp(field.ID, "NAME", 4) == 0);
		Check("char: type 1, size 1, value, no link", field.DataType == 1 && field.Size == 1
			&& Bytes(field.Data, 1, "\xFD") && field.Next == nullptr);
	}
	{
		FieldClass field("ab", static_cast<unsigned char>(0x80));
		Check("byte: short id padded with zeros", std::memcmp(field.ID, "ab\0\0", 4) == 0);
		Check("byte: type 2", field.DataType == 2 && field.Size == 1 && Bytes(field.Data, 1, "\x80"));
	}
	{
		FieldClass field("SHRT", static_cast<short>(0x1234));
		Check("short: type 3, size 2, little-endian value", field.DataType == 3 && field.Size == 2
			&& Bytes(field.Data, 2, "\x34\x12"));
	}
	{
		FieldClass field("WORD", static_cast<unsigned short>(0xBEEF));
		Check("word: type 4", field.DataType == 4 && field.Size == 2 && Bytes(field.Data, 2, "\xEF\xBE"));
	}
	{
		FieldClass field("LONG", static_cast<long>(-2));
		Check("long: type 5, size 4", field.DataType == 5 && field.Size == 4 && Bytes(field.Data, 4, "\xFE\xFF\xFF\xFF"));
	}
	{
		FieldClass field("DWRD", static_cast<unsigned long>(0x01020304));
		Check("dword: type 6", field.DataType == 6 && field.Size == 4 && Bytes(field.Data, 4, "\x04\x03\x02\x01"));
	}
	{
		FieldClass field("STR", "hello");
		Check("string: type 7, strlen + 1, with terminator", field.DataType == 7 && field.Size == 6
			&& Bytes(field.Data, 6, "hello\0"));
		FieldClass empty("E", "");
		Check("empty string is one byte", empty.Size == 1 && Bytes(empty.Data, 1, ""));
		// A string of 65,535 characters has strlen + 1 = 65,536, which the
		// 16-bit size holds as 0.
		std::string const huge(65535, 'x');
		FieldClass wrapped("W", huge.c_str());
		Check("quirk: size wraps to a word", wrapped.DataType == 7 && wrapped.Size == 0);
	}
	{
		char const blob[] = {1, 2, 3, 4, 5, 6, 7};
		FieldClass field("BLOB", blob, 7);
		Check("custom: type 20 with the given length", field.DataType == 20 && field.Size == 7
			&& Bytes(field.Data, 7, "\x01\x02\x03\x04\x05\x06\x07"));
		FieldClass big("BIG", blob, 0x10003);
		Check("custom: length taken as a word", big.Size == 3 && Bytes(big.Data, 3, "\x01\x02\x03"));
	}

	// HostToNet / NetToHost
	{
		FieldClass field("W", static_cast<unsigned short>(0x1234));
		field.HostToNet();
		Check("word to net: value and header swapped", Bytes(field.Data, 2, "\x12\x34")
			&& field.DataType == 0x0400 && field.Size == 0x0200);
		field.NetToHost();
		Check("word back to host", Bytes(field.Data, 2, "\x34\x12") && field.DataType == 4 && field.Size == 2);
	}
	{
		FieldClass field("L", static_cast<long>(0x01020304));
		field.HostToNet();
		Check("long to net", Bytes(field.Data, 4, "\x01\x02\x03\x04") && field.DataType == 0x0500 && field.Size == 0x0400);
		field.NetToHost();
		Check("long back to host", Bytes(field.Data, 4, "\x04\x03\x02\x01") && field.DataType == 5 && field.Size == 4);
	}
	{
		FieldClass field("S", static_cast<short>(-2));
		field.HostToNet();
		Check("short to net", Bytes(field.Data, 2, "\xFF\xFE") && field.DataType == 0x0300);
		FieldClass dword("D", static_cast<unsigned long>(0xAABBCCDD));
		dword.HostToNet();
		Check("dword to net", Bytes(dword.Data, 4, "\xAA\xBB\xCC\xDD") && dword.DataType == 0x0600);
		dword.NetToHost();
		Check("dword back", Bytes(dword.Data, 4, "\xDD\xCC\xBB\xAA") && dword.DataType == 6);
	}
	{
		FieldClass field("T", "ab");
		field.HostToNet();
		Check("string to net: only the header swaps", Bytes(field.Data, 3, "ab\0") && field.DataType == 0x0700 && field.Size == 0x0300);
		field.NetToHost();
		Check("string back", field.DataType == 7 && field.Size == 3 && Bytes(field.Data, 3, "ab\0"));
		FieldClass byte("B", static_cast<unsigned char>(9));
		byte.HostToNet();
		Check("byte to net: value untouched", Bytes(byte.Data, 1, "\x09") && byte.DataType == 0x0200 && byte.Size == 0x0100);
	}
	// NetToHost swaps the header before looking at the type: a header
	// already in host order is taken as type 0x0300 (no value swap).
	{
		FieldClass field("X", static_cast<short>(0x0102));
		field.NetToHost();
		Check("net to host on a host-order header", field.DataType == 0x0300 && field.Size == 0x0200
			&& Bytes(field.Data, 2, "\x02\x01"));
	}

	// The destructor frees the value and nulls it.
	{
		FieldClass * field = new FieldClass("D", static_cast<char>(1));
		field->~FieldClass();
		Check("destructor nulls Data", field->Data == nullptr);
		::operator delete(field);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
