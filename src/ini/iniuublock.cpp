#include "ini/iniclass.h"

#include "runtime/base64pipe.h"
#include "runtime/base64straw.h"
#include "runtime/bufferpipe.h"
#include "runtime/bufferstraw.h"
#include "runtime/pkey.h"
#include "runtime/xmp.h"
#include "text/strtrim.h"

#include <cstdio>
#include <cstring>

// gamemd 0x526FB0 INIClass::ReadUUBlock(const char *, void *, size_t)
int INIClass::ReadUUBlock(char const * section, void * buffer, int length)
{
	if (section == nullptr) {
		return 0;
	}
	Base64Pipe decoder(Base64Pipe::Decode);
	BufferPipe out(buffer, length);
	decoder.Put_To(&out); // 0x631CC0, a direct call
	int total = 0;
	// The entry count and the key names are inlined lookups: the same as
	// GetKeyCount and GetKeyName (0x526810 and the list walk).
	int const count = GetKeyCount(section);
	char line[0x80];
	for (int index = 0; index < count; ++index) {
		char const * const key = GetKeyName(section, index);
		int size = 0;
		if (key != nullptr) {
			// A key without an entry gives "=" (0x818A0C, the base64 pad
			// text); it cannot happen for a key just read from the list.
			char const * value = "=";
			INIEntry * const entry = GetEntry(section, key);
			if (entry != nullptr && entry->Value != nullptr) {
				value = entry->Value;
			}
			std::strncpy(line, value, sizeof(line)); // 0x7C91D0
			line[sizeof(line) - 1] = '\0';
			strtrim(line);
			size = static_cast<int>(std::strlen(line));
		}
		// Without a key the line is passed with a length of 0, which
		// reaches the BufferPipe and writes nothing.
		total += decoder.Put(line, size); // 0x42DDB0, a direct call
	}
	int const flushed = decoder.Flush(); // slot 1
	return total + flushed;
	// The BufferPipe dies first: its Pipe destructor detaches the decoder.
}

// gamemd 0x526E80 INIClass::WriteUUBlock(const char* const, void*, size_t)
bool INIClass::WriteUUBlock(char const * section, void * buffer, int length)
{
	if (section == nullptr || buffer == nullptr || length <= 0) {
		return false;
	}
	Clear(section, nullptr); // 0x5257C0
	BufferStraw source(buffer, length);
	Base64Straw coder(Base64Straw::Encode);
	coder.Straw::Get_From(&source); // 0x6C9890, a direct call
	char line[72];
	char key[32];
	int number = 1;
	int got = coder.Base64Straw::Get(line, 70); // 0x42DF90, a direct call
	line[got] = '\0';
	while (got != 0) {
		std::sprintf(key, "%d", number); // 0x7C8EF4; 0x817F6C
		WriteString(section, key, line);  // 0x528660
		++number;
		got = coder.Base64Straw::Get(line, 70);
		line[got] = '\0';
	}
	return true;
	// The coder unchains (0x6C9850), then the source's Buffer (0x43AE50)
	// and Straw part (0x6C9850) go.
}

// gamemd 0x52A670 INIClass::GetPKey(bool) (?)
PKey INIClass::GetPKey(bool fast)
{
	PKey key;
	// Modelling: the executable leaves the buffer uninitialized: without a
	// [PrivateKey] block (and not `fast`) the exponent decodes whatever the
	// stack held (garbage C++ cannot reproduce). Here it starts as zeros,
	// which decode to nothing (the tag is not 2).
	unsigned char text[0x200] = {};
	if (fast) {
		unsigned int exponent[0x40];
		SetNumber(exponent, 0x10001, 0x40);
		XMP::EncodeInteger(text, exponent, 0x40);
	} else {
		ReadUUBlock("PrivateKey", text, sizeof(text));
	}
	key.DecodeExponent(text);
	ReadUUBlock("PublicKey", text, sizeof(text));
	key.DecodeModulus(text);
	return key;
}
