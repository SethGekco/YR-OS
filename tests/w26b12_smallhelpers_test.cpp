// Three small helpers no caller reaches (wave 26, w26b12): the Windows
// version's name (OSVersionClass::Name, with its second Ghidra entry), a
// placement key's name (WindowPlacement::Key_Name) and the page toucher
// (Touch_Pages). Expected values by hand from the disassembly.
// VERIFIES 0x776F40
// VERIFIES 0x776F70
// VERIFIES 0x776D40
// VERIFIES 0x777160
#include "platform/osversion.h"
#include "runtime/touchpages.h"
#include "ui/windowplacement.h"

#include <cstdio>
#include <cstdlib>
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

struct NameCase
{
	bool Win9x;
	bool WinNT;
	unsigned Major;
	unsigned Minor;
	char const * Pack;
	char const * Expected;
};

void TestNames()
{
	NameCase const cases[] = {
		{true, false, 4, 0, "A", "Windows 95 A"},
		{true, false, 4, 10, "B", "Windows 98 B"},
		{true, false, 4, 90, "", "Windows 98 "},
		{true, false, 5, 0, "C", "Windows 98 C"},
		{false, true, 5, 1, "Service Pack 3", "Windows NT 4 Service Pack 3"},
		{false, true, 4, 0, "", "Windows NT 4 "},
		{false, true, 10, 0, "x", "Windows NT 4 x"},
	};
	for (NameCase const & c : cases) {
		OSVersionClass os;
		os.IsWin9x = c.Win9x;
		os.IsWinNT = c.WinNT;
		os.Major = c.Major;
		os.Minor = c.Minor;
		std::strcpy(os.ServicePack, c.Pack);
		char const * const name = os.Name();
		char what[96];
		std::snprintf(what, sizeof(what), "name: %s", c.Expected);
		Check(what, name == OSVersionClass::NameBuffer && std::string(name) == c.Expected);
	}
	// A version none of the names fits (95/98 at 4.5): the last name kept
	// and the pack appended again.
	OSVersionClass os;
	os.IsWin9x = true;
	os.IsWinNT = false;
	os.Major = 4;
	os.Minor = 5;
	std::strcpy(os.ServicePack, "z");
	Check("name: nothing fits, appended", std::string(os.Name()) == "Windows NT 4 xz");
	Check("name: again", std::string(os.Name()) == "Windows NT 4 xzz");
	// Neither family: the same.
	os.IsWin9x = false;
	Check("name: no family", std::string(os.Name()) == "Windows NT 4 xzzz");
	OSVersionClass::NameBuffer[0] = '\0';
}

void TestKeys()
{
	Check("key: prefix", std::string(WindowPlacement::Key_Name("LV", 3)) == "LV3");
	Check("key: the buffer answered", WindowPlacement::Key_Name("TV", -12) == WindowPlacement::KeyBuffer
		&& std::string(WindowPlacement::KeyBuffer) == "TV-12");
	Check("key: no prefix", std::string(WindowPlacement::Key_Name(nullptr, 1000)) == "1000");
}

void TestPages()
{
	int const size = 0x20000;
#ifdef _WIN32
	signed char * const block = static_cast<signed char *>(_aligned_malloc(size, 0x1000));
#else
	signed char * const block = static_cast<signed char *>(std::aligned_alloc(0x1000, size));
#endif
	std::memset(block, 0, size);
	for (int page = 0; page < 0x20; ++page) {
		block[page * 0x1000] = static_cast<signed char>(page);
		block[page * 0x1000 + 0x20] = static_cast<signed char>(100 + page);
	}
	block[0x11000] = -128;
	Check("pages: one page past 0x10000", Touch_Pages(block, 0x11000) == 16 + 0);
	Check("pages: three pages", Touch_Pages(block, 0x13000) == 16 + 0 + (-128) + 1 + 18 + 2);
	Check("pages: a part page is dropped", Touch_Pages(block, 0x13FFF) == 16 + 0 + (-128) + 1 + 18 + 2);
	Check("pages: 0x10000 or less, none", Touch_Pages(block, 0x10000) == 0 && Touch_Pages(block, 0x10FFF) == 0
		&& Touch_Pages(block, 0) == 0 && Touch_Pages(block, -5) == 0);
	// From 0x10 into a page: the start is 0x20 in (the offset added twice)
	// and the size is cut by 0x10.
	Check("pages: unaligned start", Touch_Pages(block + 0x10, 0x13010) == (116 + 100) + (117 + 101) + (118 + 102));
	Check("pages: unaligned, size within the offset", Touch_Pages(block + 0x10, 0x10) == 0);
#ifdef _WIN32
	_aligned_free(block);
#else
	std::free(block);
#endif
}

} // namespace

int main()
{
	TestNames();
	TestKeys();
	TestPages();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
