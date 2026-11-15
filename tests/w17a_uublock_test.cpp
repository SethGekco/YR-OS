// The base64 straw and INIClass::WriteUUBlock (wave 17a), checked against
// the read side (ReadUUBlock, converted earlier). Expected values by hand
// (the base64 texts worked out from the alphabet: "Man" is "TWFu", "M" is
// "TQ==", "AB" is "QUI=").
// VERIFIES 0x42DF90
// VERIFIES 0x52AEA0
// VERIFIES 0x526E80
#include "ini/iniclass.h"
#include "runtime/base64straw.h"
#include "runtime/bufferstraw.h"

#include <cstdio>
#include <cstring>
#include <string>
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

// What `mode` makes of `text` read `chunk` bytes at a time.
std::string Through(int mode, std::string text, int chunk)
{
	BufferStraw source(text.data(), static_cast<int>(text.size()));
	Base64Straw coder(mode);
	coder.Get_From(&source);
	std::string out;
	char buffer[64];
	for (;;) {
		int const got = coder.Get(buffer, chunk);
		if (got <= 0) {
			break;
		}
		out.append(buffer, static_cast<std::size_t>(got));
	}
	return out;
}

std::string Value(INIClass & ini, char const * section, char const * key)
{
	char buffer[128] = {};
	ini.ReadString(section, key, "", buffer, sizeof buffer);
	return buffer;
}

void TestStraw()
{
	Check("encode: Man", Through(Base64Straw::Encode, "Man", 64) == "TWFu");
	Check("encode: a short last group padded", Through(Base64Straw::Encode, "M", 64) == "TQ==");
	Check("encode: a byte at a time", Through(Base64Straw::Encode, "ManMan", 1) == "TWFuTWFu");
	Check("decode: TWFu", Through(Base64Straw::Decode, "TWFu", 64) == "Man");
	Check("decode: two at a time", Through(Base64Straw::Decode, "TWFuTWFu", 2) == "ManMan");
	// Quirk: the two bytes of a short group are taken from the block's end
	// (the second byte and the unwritten third, still 0).
	std::string const cut = Through(Base64Straw::Decode, "QUI=", 64);
	Check("decode: a cut group hands out the block's last bytes", cut.size() == 2 && cut[0] == 'B' && cut[1] == '\0');
	{
		BufferStraw source(nullptr, 0);
		Base64Straw coder(Base64Straw::Encode);
		coder.Get_From(&source);
		char buffer[8];
		Check("nothing asked: 0", coder.Get(buffer, 0) == 0 && coder.Get(buffer, -3) == 0);
		Check("a dry source: 0", coder.Get(buffer, 8) == 0);
	}
	// The deleting destructor (0x52AEA0): only Straw's, which unchains.
	{
		BufferStraw source(nullptr, 0);
		auto * const coder = new Base64Straw(Base64Straw::Decode);
		coder->Get_From(&source);
		delete coder;
		Check("destroyed: the source unchained", source.ChainFrom == nullptr);
	}
}

void TestWrite()
{
	INIClass ini;
	ini.WriteString("Block", "9", "old");
	ini.WriteString("Other", "1", "kept");
	std::vector<unsigned char> bytes(100);
	for (std::size_t i = 0; i < bytes.size(); ++i) {
		bytes[i] = static_cast<unsigned char>(i * 37 + 11);
	}
	Check("write: true", ini.WriteUUBlock("Block", bytes.data(), static_cast<int>(bytes.size())));
	// 100 bytes are 136 characters: 70, then 66.
	Check("write: two lines", ini.GetKeyCount("Block") == 2 && Value(ini, "Block", "1").size() == 70
		&& Value(ini, "Block", "2").size() == 66);
	Check("write: the section cleared first", !ini.Exists("Block", "9") && Value(ini, "Other", "1") == "kept");
	std::vector<unsigned char> back(128, 0xEE);
	int const read = ini.ReadUUBlock("Block", back.data(), static_cast<int>(back.size()));
	Check("write: read back", read == 100 && std::memcmp(back.data(), bytes.data(), bytes.size()) == 0);

	unsigned char man[3] = {'M', 'a', 'n'};
	ini.WriteUUBlock("Short", man, 3);
	Check("write: one line", ini.GetKeyCount("Short") == 1 && Value(ini, "Short", "1") == "TWFu");

	Check("write: no section", !ini.WriteUUBlock(nullptr, man, 3));
	Check("write: no buffer", !ini.WriteUUBlock("None", nullptr, 3));
	ini.WriteString("Zero", "1", "x");
	Check("write: no length, nothing cleared", !ini.WriteUUBlock("Zero", man, 0) && Value(ini, "Zero", "1") == "x");
}

} // namespace

int main()
{
	TestStraw();
	TestWrite();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_uublock: all passed\n");
	return 0;
}
