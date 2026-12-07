// The cipher key read from an INI (wave 14a): the DER INTEGER helpers, the
// base64 blocks of INIClass::ReadUUBlock, GetPKey and the game's archive
// key. Expected values by hand from the disassembly, except the archive
// key's modulus, which comes from a small Python model (base64.b64decode of
// the key text, the 40 content bytes after "02 28" read big-endian: a
// 319-bit number); the base64 texts of the made-up keys come from Python's
// base64 module as well.
// VERIFIES 0x5C6960
// VERIFIES 0x5C6490
// VERIFIES 0x5C62B0
// VERIFIES 0x5C6370
// VERIFIES 0x632030
// VERIFIES 0x632000
// VERIFIES 0x526FB0
// VERIFIES 0x52A670
#include "runtime/fixes.h"
#include "file/ramfileclass.h"
#include "game/game.h"
#include "ini/iniclass.h"
#include "mix/mixfileclass.h"
#include "runtime/pkey.h"
#include "runtime/xmp.h"

#include <cstdio>
#include <cstring>
#include <new>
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

using Bytes = std::vector<unsigned char>;

unsigned int const * Words(unsigned char const * bytes)
{
	return reinterpret_cast<unsigned int const *>(bytes);
}

// A number of `count` dwords: `low` first, the rest 0.
bool Is(unsigned int const * number, int count, std::vector<unsigned int> const & low)
{
	for (int i = 0; i < count; ++i) {
		unsigned int const want = i < static_cast<int>(low.size()) ? low[static_cast<std::size_t>(i)] : 0;
		if (number[i] != want) {
			return false;
		}
	}
	return true;
}

void TestBits()
{
	unsigned int const zero[3] = {0, 0, 0};
	unsigned int const one[2] = {1, 0};
	unsigned int const top[2] = {0x80000000u, 0};
	unsigned int const mixed[3] = {5, 0x10, 0};
	unsigned int const high[3] = {0, 0, 7};
	Check("bits: zero", XMP::SignificantBits(zero, 3) == 0);
	Check("bits: one", XMP::SignificantBits(one, 2) == 1);
	Check("bits: the top bit", XMP::SignificantBits(top, 2) == 32);
	Check("bits: the second dword", XMP::SignificantBits(mixed, 3) == 37);
	Check("bits: only the precision is looked at", XMP::SignificantBits(high, 2) == 0);
	if constexpr (Fixes::Enabled) {
		// The executable reads the dwords below the number here (FIX
		// XMPSignificantBelow).
		Check("bits: no precision", XMP::SignificantBits(one, 0) == 0);
	}
}

void TestToBytes()
{
	unsigned char out[0x110];
	std::vector<unsigned int> number(0x40, 0);
	number[0] = 0x10001;
	Check("bytes: 65537", XMP::ToSignedBytes(out, number.data(), 0x40) == 3 && out[0] == 1 && out[1] == 0
		&& out[2] == 1);
	unsigned int const high[4] = {0x80, 0, 0, 0};
	Check("bytes: a 0 before a top bit", XMP::ToSignedBytes(out, high, 4) == 2 && out[0] == 0 && out[1] == 0x80);
	unsigned int const negative[1] = {0xFFFFFF80u};
	Check("bytes: negative", XMP::ToSignedBytes(out, negative, 1) == 1 && out[0] == 0x80);
	unsigned int const prefixed[2] = {0x0000FF7Fu, 0xFFFFFFFFu};
	Check("bytes: 0xFF before a clear top bit", XMP::ToSignedBytes(out, prefixed, 2) == 2 && out[0] == 0xFF
		&& out[1] == 0x7F);
	// The sign comes from dword 1, the bytes from bytes 0 and 1 only.
	unsigned int const quirk[2] = {0, 1};
	Check("bytes: the precision counts bytes", XMP::ToSignedBytes(out, quirk, 2) == 1 && out[0] == 0);
	unsigned int const nothing[1] = {0};
	Check("bytes: zero", XMP::ToSignedBytes(out, nothing, 1) == 1 && out[0] == 0);
}

void TestEncode()
{
	unsigned char out[0x120];
	std::vector<unsigned int> number(0x40, 0);
	number[0] = 0x10001;
	Check("encode: 65537", XMP::EncodeInteger(out, number.data(), 0x40) == 5
		&& Bytes(out, out + 5) == Bytes{2, 3, 1, 0, 1});
	// 128 bytes: the long form with one length byte.
	std::vector<unsigned int> wide(0x80, 0);
	wide[0] = 0xAB;
	wide[0x1F] = 0x01000000u; // byte 0x7F
	Check("encode: 128 bytes", XMP::EncodeInteger(out, wide.data(), 0x80) == 0x83 && out[0] == 2 && out[1] == 0x81
		&& out[2] == 0x80 && out[3] == 1 && out[3 + 0x7F] == 0xAB);
	// 256 bytes: two length bytes.
	std::vector<unsigned int> wider(0x100, 0);
	wider[0x3F] = 0x01000000u; // byte 0xFF
	Check("encode: 256 bytes", XMP::EncodeInteger(out, wider.data(), 0x100) == 0x104 && out[1] == 0x82
		&& out[2] == 1 && out[3] == 0 && out[4] == 1 && out[4 + 0xFF] == 0);
	// And back over 0x40 dwords: exactly the room.
	std::vector<unsigned int> back(0x40, 0xEEEEEEEEu);
	XMP::DecodeInteger(back.data(), out, 0x40);
	Check("decode: 256 bytes", Is(back.data(), 0x3F, {}) && back[0x3F] == 0x01000000u);
}

void TestDecode()
{
	std::vector<unsigned int> number(0x40, 0xEEEEEEEEu);
	unsigned char const plain[] = {2, 3, 1, 0, 1};
	XMP::DecodeInteger(number.data(), plain, 0x40);
	Check("decode: 65537", Is(number.data(), 0x40, {0x10001}));
	unsigned int small[2] = {0, 0};
	unsigned char const negative[] = {2, 1, 0x80};
	XMP::DecodeInteger(small, negative, 2);
	Check("decode: sign-extended", small[0] == 0xFFFFFF80u && small[1] == 0xFFFFFFFFu);
	unsigned int one[1];
	auto decode = [&](Bytes const & der) {
		one[0] = 0xDEAD;
		XMP::DecodeInteger(one, der.data(), 1);
		return one[0];
	};
	Check("decode: one length byte", decode({2, 0x81, 2, 0x12, 0x34}) == 0x1234);
	Check("decode: two length bytes", decode({2, 0x82, 0, 2, 0x12, 0x34}) == 0x1234);
	Check("decode: 0x80 reads one length byte", decode({2, 0x80, 2, 0x12, 0x34}) == 0x1234);
	Check("decode: three length bytes are refused", decode({2, 0x83, 0, 0, 2, 0x12, 0x34}) == 0xDEAD);
	Check("decode: not an INTEGER", decode({3, 1, 5}) == 0xDEAD);
	Check("decode: too long", decode({2, 5, 1, 2, 3, 4, 5}) == 0xDEAD);
	Check("decode: exactly the room", decode({2, 4, 1, 2, 3, 4}) == 0x01020304u);
	// A length of 0: the byte after the length still gives the sign.
	Check("decode: no bytes", decode({2, 0, 0x85}) == 0xFFFFFFFFu && decode({2, 0, 0x05}) == 0);
}

void TestKey()
{
	alignas(PKey) unsigned char raw[sizeof(PKey)];
	std::memset(raw, 0x5A, sizeof(raw));
	PKey * const made = new (raw) PKey;
	Check("key: constructed clear", Is(Words(made->Modulus), 0x40, {}) && Is(Words(made->Exponent), 0x40, {})
		&& made->BitPrecision == 0);
	made->~PKey();

	PKey key;
	unsigned char const exponent[] = {2, 3, 1, 0, 1};
	unsigned char const modulus[] = {2, 5, 3, 0xB9, 0xC1, 0xAE, 0xBB};
	key.DecodeExponent(exponent);
	Check("key: the exponent", Is(Words(key.Exponent), 0x40, {0x10001}) && Is(Words(key.Modulus), 0x40, {})
		&& key.BitPrecision == 0);
	key.DecodeModulus(modulus);
	Check("key: the modulus", Is(Words(key.Modulus), 0x40, {0xB9C1AEBBu, 3}) && key.BitPrecision == 33
		&& Is(Words(key.Exponent), 0x40, {0x10001}));
	// A text that is not an INTEGER leaves the modulus, not the precision.
	unsigned char const other[] = {3, 1, 1};
	key.DecodeModulus(other);
	Check("key: a bad modulus", Is(Words(key.Modulus), 0x40, {0xB9C1AEBBu, 3}) && key.BitPrecision == 33);
}

// An INI read from `text` (the text must end with a newline).
void Load(INIClass & ini, std::string & text)
{
	RAMFileClass file(&text[0], static_cast<int>(text.size()));
	ini.Load(file, false);
}

void TestReadUUBlock()
{
	std::string text = "[Blob]\n2=aGVs\n1=bG8=\n[Spaced]\n1=  TW Fu  \n[Long]\n1=" + std::string(130, 'A') + "\n\n";
	INIClass ini;
	Load(ini, text);
	unsigned char buffer[0x200];
	std::memset(buffer, 0xEE, sizeof(buffer));
	// File order, not the key names.
	Check("uu: two lines", ini.ReadUUBlock("Blob", buffer, sizeof(buffer)) == 5
		&& std::memcmp(buffer, "hello", 5) == 0 && buffer[5] == 0xEE);
	std::memset(buffer, 0xEE, sizeof(buffer));
	Check("uu: the length limits", ini.ReadUUBlock("Blob", buffer, 3) == 3 && std::memcmp(buffer, "hel", 3) == 0
		&& buffer[3] == 0xEE);
	// Trimmed, but the space inside is a character of the first block of
	// four ("TW F": T, W and F, two bytes); "u" alone is flushed (one byte,
	// u's six bits at the top).
	Check("uu: a skipped character shifts the blocks", ini.ReadUUBlock("Spaced", buffer, sizeof(buffer)) == 3
		&& buffer[0] == 'M' && buffer[1] == 'a' && buffer[2] == 0xB8);
	// 127 of the 130 characters: 31 groups of three bytes, then three
	// characters flushed for two more.
	std::memset(buffer, 0xEE, sizeof(buffer));
	int const long_ = ini.ReadUUBlock("Long", buffer, sizeof(buffer));
	Check("uu: a line cut at 127", long_ == 95 && buffer[0] == 0 && buffer[94] == 0 && buffer[95] == 0xEE);
	std::memset(buffer, 0xEE, sizeof(buffer));
	Check("uu: no section", ini.ReadUUBlock("Missing", buffer, sizeof(buffer)) == 0 && buffer[0] == 0xEE);
	Check("uu: a null section", ini.ReadUUBlock(nullptr, buffer, sizeof(buffer)) == 0 && buffer[0] == 0xEE);
}

std::vector<unsigned int> const GameModulus = {0xAA437F15u, 0xD1FB4F3Du, 0xF8B0C1E6u, 0xABDD0E6Au, 0x6682B04Au,
	0xE8AA54FAu, 0x51713FA2u, 0x565160D6u, 0x6D39FCE4u, 0x51BCDA08u};

void TestGetPKey()
{
	{
		std::string text = "[PublicKey]\n1=AihRvNoIbTn85FZRYNZRcT+i6KpU+maCsEqr3Q5q+LDB5tH7Tz2qQ38V\n\n";
		INIClass ini;
		Load(ini, text);
		PKey const key = ini.GetPKey(true);
		Check("get: the game's key", Is(Words(key.Exponent), 0x40, {0x10001}) && Is(Words(key.Modulus), 0x40, GameModulus)
			&& key.BitPrecision == 318);
	}
	{
		std::string text = "[PrivateKey]\n1=AgED\n[PublicKey]\n1=AgUDucGuuw==\n\n";
		INIClass ini;
		Load(ini, text);
		PKey const slow = ini.GetPKey(false);
		Check("get: the private exponent", Is(Words(slow.Exponent), 0x40, {3})
			&& Is(Words(slow.Modulus), 0x40, {0xB9C1AEBBu, 3}) && slow.BitPrecision == 33);
		PKey const fast = ini.GetPKey(true);
		Check("get: fast", Is(Words(fast.Exponent), 0x40, {0x10001}) && Is(Words(fast.Modulus), 0x40, {0xB9C1AEBBu, 3}));
	}
	{
		// No [PublicKey]: the buffer still holds the exponent's text.
		std::string text = "[Other]\n1=AgED\n\n";
		INIClass ini;
		Load(ini, text);
		PKey const fast = ini.GetPKey(true);
		Check("get: the modulus left over", Is(Words(fast.Modulus), 0x40, {0x10001}) && fast.BitPrecision == 16);
		PKey const slow = ini.GetPKey(false);
		Check("get: nothing at all", Is(Words(slow.Modulus), 0x40, {}) && Is(Words(slow.Exponent), 0x40, {})
			&& slow.BitPrecision == -1);
	}
}

void TestArchiveKey()
{
	Check("archive: clear at start", Is(Words(MixFileClass::ArchiveKey.Modulus), 0x40, {})
		&& MixFileClass::ArchiveKey.BitPrecision == 0);
	Game::InitEncryptionKeys();
	PKey const & key = MixFileClass::ArchiveKey;
	Check("archive: filled", Is(Words(key.Exponent), 0x40, {0x10001}) && Is(Words(key.Modulus), 0x40, GameModulus)
		&& key.BitPrecision == 318 && key.PlainBlockSize() == 39 && key.CryptBlockSize() == 40);
}

} // namespace

int main()
{
	TestBits();
	TestToBytes();
	TestEncode();
	TestDecode();
	TestKey();
	TestReadUUBlock();
	TestGetPKey();
	TestArchiveKey();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
