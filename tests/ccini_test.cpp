// VERIFIES 0x529160 (CCINIClass::ReadStringtableEntry). No string table is
// loaded, so every label resolves to StringTable's fatal-error text; the
// copying, truncation and lookup paths are what is checked. Expected
// values worked out by hand from the pseudocode.
#include "ini/cciniclass.h"

#include "text/stringtable.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Length(WideChar const * text)
{
	int n = 0;
	while (text[n] != 0) {
		++n;
	}
	return n;
}

bool SameUnits(WideChar const * a, WideChar const * b, int count)
{
	for (int i = 0; i < count; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
	}
	return true;
}

} // namespace

int main()
{
	CCINIClass ini;
	Check("a CCINIClass is an INIClass", !ini.Digested && ini.GetSection("UI") == nullptr);
	ini.WriteString("UI", "Label", "  GUI:Hello  ");

	WideChar const * fatal = StringTable::FatalText;
	int const fatalLength = Length(fatal);
	Check("fatal text fits the buffer", fatalLength > 4 && fatalLength < 60);

	WideChar buffer[64];
	for (WideChar & unit : buffer) {
		unit = 0x5555;
	}
	int length = ini.ReadStringtableEntry("UI", "Label", buffer, 64);
	Check("whole text", length == fatalLength && SameUnits(buffer, fatal, fatalLength) && buffer[fatalLength] == 0);
	Check("zero padded to the size", buffer[63] == 0 && buffer[fatalLength + 1] == 0);

	for (WideChar & unit : buffer) {
		unit = 0x5555;
	}
	length = ini.ReadStringtableEntry("UI", "Label", buffer, 5);
	Check("truncated to size - 1", length == 4 && SameUnits(buffer, fatal, 4) && buffer[4] == 0 && buffer[5] == 0x5555);

	Check("missing key reads the empty label", ini.ReadStringtableEntry("UI", "Nope", buffer, 64) == fatalLength);
	Check("missing section reads the empty label", ini.ReadStringtableEntry("Nope", "Label", buffer, 64) == fatalLength);
	Check("null names read the empty label", ini.ReadStringtableEntry(nullptr, "Label", buffer, 64) == fatalLength
		&& ini.ReadStringtableEntry("UI", nullptr, buffer, 64) == fatalLength);
	Check("the section cache follows the lookups", ini.CurrentSection == nullptr && ini.CurrentSectionName == nullptr);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
