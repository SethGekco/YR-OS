// The network packet of fields (wave 19a, network pass): fields added in
// front, the wire form (the size and id big-endian, each field's header
// and value in network order padded to four bytes, the fields back in host
// order afterwards), a packet read back from it (the fields in reverse,
// back in host order; a header-only packet), the fields found by their
// four-character ids (a byte, a dword, bytes up to a length; not found),
// and the destructor. Expected values by hand from the disassembly.
// VERIFIES 0x625AE0
// VERIFIES 0x625C00
// VERIFIES 0x625AF0
// VERIFIES 0x625DB0
// VERIFIES 0x625F60
// VERIFIES 0x625FB0
// VERIFIES 0x625AB0
#include "packet/fieldclass.h"
#include "packet/packetclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Bytes = std::vector<unsigned char>;

void TestWire()
{
	PacketClass packet;
	packet.ID = 0x1234;
	packet.AddField(new FieldClass("NAME", "ab"));
	packet.AddField(new FieldClass("CNT", static_cast<unsigned long>(0x01020304)));
	FieldClass * const flag = new FieldClass("FLG", static_cast<unsigned char>(7));
	packet.AddField(flag);
	Check("add: in front", packet.Head == flag && std::strncmp(flag->Next->ID, "CNT", 4) == 0
		&& std::strncmp(flag->Next->Next->ID, "NAME", 4) == 0 && flag->Next->Next->Next == nullptr);

	int size = -1;
	char * const wire = packet.Create_Comms_Packet(size);
	Check("wire: the size", size == 40);
	Bytes const expected{
		0x00, 0x28, 0x12, 0x34,
		'F', 'L', 'G', 0, 0x00, 0x02, 0x00, 0x01, 7, 0, 0, 0,
		'C', 'N', 'T', 0, 0x00, 0x06, 0x00, 0x04, 0x01, 0x02, 0x03, 0x04,
		'N', 'A', 'M', 'E', 0x00, 0x07, 0x00, 0x03, 'a', 'b', 0, 0,
	};
	Check("wire: the bytes", size == 40 && Bytes(wire, wire + 40) == expected);
	FieldClass const * const count = flag->Next;
	unsigned value = 0;
	std::memcpy(&value, count->Data, 4);
	Check("wire: the fields back in host order", count->DataType == FieldClass::TYPE_UNSIGNED_LONG && count->Size == 4
		&& value == 0x01020304 && flag->DataType == FieldClass::TYPE_UNSIGNED_CHAR && flag->Size == 1);

	// Read back: the fields in reverse.
	PacketClass read(wire);
	Check("read: the header", read.Size == 40 && read.ID == 0x1234);
	Check("read: the fields in reverse", read.Head != nullptr && std::strncmp(read.Head->ID, "NAME", 4) == 0
		&& std::strncmp(read.Head->Next->ID, "CNT", 4) == 0 && std::strncmp(read.Head->Next->Next->ID, "FLG", 4) == 0
		&& read.Head->Next->Next->Next == nullptr);
	Check("read: host order", read.Head->DataType == FieldClass::TYPE_STRING && read.Head->Size == 3);
	unsigned char byte = 0;
	Check("get: a byte", read.Get_Field("FLG", byte) && byte == 7);
	unsigned dword = 0;
	Check("get: a dword", read.Get_Field("CNT", dword) && dword == 0x01020304);
	char text[8] = {'x', 'x', 'x', 'x', 'x', 'x', 'x', 'x'};
	int length = 2;
	Check("get: two bytes of three", read.Get_Field("NAME", text, length) && length == 3 && text[0] == 'a'
		&& text[1] == 'b' && text[2] == 'x');
	length = 10;
	Check("get: all three", read.Get_Field("NAME", text, length) && length == 3 && text[2] == 0 && text[3] == 'x');
	// FIX PacketFieldNegativeLength: the executable copies a negative
	// length as a huge unsigned count.
	if constexpr (Fixes::Enabled) {
		text[0] = 'x';
		length = -1;
		Check("get: a negative length copies nothing", read.Get_Field("NAME", text, length) && length == 3 && text[0] == 'x');
	}
	byte = 9;
	length = 4;
	Check("get: not found", !read.Get_Field("XYZ", byte) && byte == 9 && !read.Get_Field("NAM", text, length)
		&& length == 4 && read.Find_Field("CNT") == read.Head->Next);
	::operator delete(wire);

	// A header-only packet: no fields.
	unsigned char const empty[4] = {0x00, 0x04, 0x00, 0x09};
	PacketClass none(reinterpret_cast<char const *>(empty));
	Check("read: header only", none.Size == 4 && none.ID == 9 && none.Head == nullptr);

	// An empty packet's wire form: the header alone.
	PacketClass bare;
	bare.ID = 0xBEEF;
	char * const header = bare.Create_Comms_Packet(size);
	Check("wire: no fields", size == 4 && Bytes(header, header + 4) == Bytes{0x00, 0x04, 0xBE, 0xEF});
	::operator delete(header);
}

} // namespace

int main()
{
	TestWire();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
