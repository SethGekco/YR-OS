// VERIFIES 0x61EF70 (UI::GetKeyboardKeyString)
//
// The name of a key word as the keyboard layout gives it (wave 19a,
// foundation pass): empty with bit 0x800; Alt+, Ctrl+, Shift+ in that
// order for bits 0x400, 0x200, 0x100, then the low byte's key, widened.
// The layout is the test's: MapVirtualKeyA answers a scan code per virtual
// key and GetKeyNameTextA a name per scan code. Expected values by hand
// from the disassembly (the key word each ask is given: scan << 16 |
// 0x2000001; the 32-byte name buffer not cleared between asks).
#include "platform/keyboard.h"
#include "ui/ui.h"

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

std::vector<unsigned> mapped;    // the virtual keys asked, with their type
std::vector<long> named;         // the key words asked
std::vector<int> sizes;          // the buffer sizes given
bool silentKey = false;          // the key (scan 0x30) has no name: nothing written
bool longName = false;           // scan 0x1E answers a name of 40 bytes, cut by the shim

unsigned Map(unsigned code, unsigned mapType)
{
	mapped.push_back(code | (mapType << 16));
	switch (code) {
	case 0x12:
		return 0x38;
	case 0x11:
		return 0x1D;
	case 0x10:
		return 0x2A;
	case 'A':
		return 0x1E;
	case 'B':
		return 0x30;
	case 0xE9:
		return 0x7F;
	default:
		return 0;
	}
}

int Name(long keyWord, char * buffer, int size)
{
	named.push_back(keyWord);
	sizes.push_back(size);
	char const * text = nullptr;
	switch ((keyWord >> 16) & 0xFF) {
	case 0x38:
		text = "Alt";
		break;
	case 0x1D:
		text = "Ctrl";
		break;
	case 0x2A:
		text = "Shift";
		break;
	case 0x1E:
		text = longName ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcd" : "A";
		break;
	case 0x30:
		if (silentKey) {
			return 0;
		}
		text = "B";
		break;
	case 0x7F:
		text = "\xE9t\xE9"; // bytes above 0x7F widen as they are
		break;
	default:
		return 0;
	}
	// The handler writes the whole name; the shim ends it at the last byte.
	std::size_t const length = std::strlen(text);
	std::memcpy(buffer, text, length < static_cast<std::size_t>(size) ? length + 1 : static_cast<std::size_t>(size));
	return static_cast<int>(length);
}

std::u16string Of(unsigned short key, WideChar fill = u'#')
{
	WideChar buffer[160];
	for (WideChar & unit : buffer) {
		unit = fill;
	}
	mapped.clear();
	named.clear();
	sizes.clear();
	UI::GetKeyboardKeyString(key, buffer);
	return std::u16string(buffer);
}

} // namespace

int main()
{
	Platform::Keyboard_MapVirtualKeyHandler = Map;
	Platform::Keyboard_GetKeyNameTextHandler = Name;

	// The plain key: one map (type 0), one name, 32 bytes, word 0x21E0001.
	Check("plain: text", Of('A') == u"A");
	Check("plain: one map of the key", mapped == std::vector<unsigned>{'A'});
	Check("plain: one name, scan in bits 16-23, bits 0 and 25", named == std::vector<long>{0x21E0001});
	Check("plain: a buffer of 32", sizes == std::vector<int>{32});

	// Every modifier: Alt, Ctrl, Shift in that order, each with "+".
	Check("all: text", Of(0x700 | 'A') == u"Alt+Ctrl+Shift+A");
	Check("all: maps in order", mapped == (std::vector<unsigned>{0x12, 0x11, 0x10, 'A'}));
	Check("all: words in order", named == (std::vector<long>{0x2380001, 0x21D0001, 0x22A0001, 0x21E0001}));

	Check("ctrl only", Of(0x200 | 'B') == u"Ctrl+B");
	Check("alt only", Of(0x400 | 'B') == u"Alt+B");
	Check("shift only", Of(0x100 | 'B') == u"Shift+B");
	Check("alt and shift", Of(0x500 | 'A') == u"Alt+Shift+A");

	// Bit 0x800: the buffer emptied, nothing asked.
	Check("0x800: empty", Of(0x800 | 0x700 | 'A') == u"");
	Check("0x800: no map", mapped.empty());
	Check("0x800: no name", named.empty());

	// Bits above 0x800 are not looked at; only the low byte is the key.
	Check("0x1000 ignored", Of(0x1000 | 0x200 | 'A') == u"Ctrl+A");
	Check("0x1000: the map gets the low byte", !mapped.empty() && mapped.back() == 'A');

	// Quirk: a name the layout does not give repeats the one before.
	silentKey = true;
	Check("silent key after Shift: Shift again", Of(0x100 | 'B') == u"Shift+Shift");
	Check("silent key after Ctrl and Shift", Of(0x300 | 'B') == u"Ctrl+Shift+Shift");
	Check("silent key alone: empty (first ask)", Of('B') == u"");
	silentKey = false;

	// A key with no scan code (map answers 0) and no name.
	Check("unknown key alone", Of(0x55) == u"");
	Check("unknown key: word with scan 0", named == std::vector<long>{0x2000001});
	Check("unknown key after Alt", Of(0x400 | 0x55) == u"Alt+Alt");

	// The name is cut at 31 bytes by the 32-byte buffer.
	longName = true;
	Check("long name cut at 31", Of('A') == u"ABCDEFGHIJKLMNOPQRSTUVWXYZ01234");
	Check("long names with every modifier", Of(0x700 | 'A') == u"Alt+Ctrl+Shift+ABCDEFGHIJKLMNOPQRSTUVWXYZ01234");
	longName = false;

	// Bytes above 0x7F widen as they are (%hs, no code page).
	std::u16string const accented = Of(0xE9);
	Check("high bytes widened", accented.size() == 3 && accented[0] == 0xE9 && accented[1] == u't' && accented[2] == 0xE9);

	// Without a layout (no handlers): empty names, so "Alt+" alone. On
	// Windows the real calls answer through the keyboard layout.
	Platform::Keyboard_MapVirtualKeyHandler = nullptr;
	Platform::Keyboard_GetKeyNameTextHandler = nullptr;
#ifndef _WIN32
	Check("no layout: plain", Of('A') == u"");
	Check("no layout: modifiers", Of(0x600 | 'A') == u"++");
#endif

	if (failures == 0) {
		std::printf("w19a_keystring: all checks passed\n");
	}
	return failures == 0 ? 0 : 1;
}
