// The packet's field search and the five Get_Field overloads no caller in
// the executable reaches (wave 25b, the code between the functions): the
// first field of an id (strncmp of four characters), a signed byte, a
// short and an unsigned short (the same code), a dword and a string
// (copied with its terminator), each also for an id that is not there
// (nothing written, false). Expected values by hand from the pseudocode.
#include "packet/fieldclass.h"
#include "packet/packetclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestFind()
{
	PacketClass packet;
	FieldClass * const name = new FieldClass("NAME", "abc");
	FieldClass * const name2 = new FieldClass("NAMX", "zz");
	packet.AddField(name);
	packet.AddField(name2);
	// VERIFIES 0x625D20
	Check("find: four characters", packet.Find_Field("NAMEZ") == name);
	Check("find: the first in the list", packet.Find_Field("NAMX") == name2);
	Check("find: none", packet.Find_Field("NONE") == nullptr);
}

void TestTyped()
{
	PacketClass packet;
	packet.AddField(new FieldClass("SB", static_cast<char>(-3)));
	packet.AddField(new FieldClass("SH", static_cast<short>(-2)));
	packet.AddField(new FieldClass("US", static_cast<unsigned short>(0xFFFE)));
	packet.AddField(new FieldClass("DW", static_cast<long>(0x01020304)));
	packet.AddField(new FieldClass("ST", "hello"));

	// VERIFIES 0x625D60
	signed char sb = 0;
	Check("signed byte: found", packet.Get_Field("SB", sb) && sb == -3);
	sb = 9;
	Check("signed byte: none", !packet.Get_Field("XX", sb) && sb == 9);

	// VERIFIES 0x625E00
	short sh = 0;
	Check("short: found", packet.Get_Field("SH", sh) && sh == -2);
	sh = 5;
	Check("short: none", !packet.Get_Field("XX", sh) && sh == 5);

	// VERIFIES 0x625E50
	unsigned short us = 0;
	Check("unsigned short: found", packet.Get_Field("US", us) && us == 0xFFFE);
	us = 5;
	Check("unsigned short: none", !packet.Get_Field("XX", us) && us == 5);

	// VERIFIES 0x625EA0
	int dw = 0;
	Check("dword: found", packet.Get_Field("DW", dw) && dw == 0x01020304);
	dw = 7;
	Check("dword: none", !packet.Get_Field("XX", dw) && dw == 7);

	// VERIFIES 0x625EF0
	char text[16];
	std::memset(text, 'x', sizeof(text));
	Check("string: found", packet.Get_Field("ST", text) && std::strcmp(text, "hello") == 0 && text[6] == 'x');
	std::memset(text, 'x', sizeof(text));
	Check("string: none", !packet.Get_Field("XX", text) && text[0] == 'x');
}

} // namespace

int main()
{
	TestFind();
	TestTyped();
	if (failures == 0) {
		std::printf("w25u_a_packet: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
