// VERIFIES 0x734640
// VERIFIES 0x734670
// VERIFIES 0x734640 (StringTable::GetLanguage) and 0x734670
// (GetLanguageName) against the language table read out of the executable
// (0x845678). Expected values by hand from the pseudocode.
#include "text/stringtable.h"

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

} // namespace

int main()
{
	Check("US row", StringTable::GetLanguage(0) == &StringTable::Languages[0]
		&& std::strcmp(StringTable::Languages[0].Name, "US") == 0 && std::strcmp(StringTable::Languages[0].Code, "us") == 0
		&& std::strcmp(StringTable::Languages[0].Letter, "e") == 0);
	Check("Chinese row", StringTable::GetLanguage(9) == &StringTable::Languages[9]
		&& std::strcmp(StringTable::Languages[9].Name, "Chinese") == 0 && std::strcmp(StringTable::Languages[9].Code, "ch") == 0);
	Check("sentinel is not found", StringTable::GetLanguage(10) == nullptr);
	Check("unknown ids", StringTable::GetLanguage(11) == nullptr && StringTable::GetLanguage(-1) == nullptr);
	Check("names", std::strcmp(StringTable::GetLanguageName(2), "German") == 0
		&& std::strcmp(StringTable::GetLanguageName(7), "Jabberwockie") == 0);
	Check("unknown name", std::strcmp(StringTable::GetLanguageName(10), "unknown") == 0
		&& std::strcmp(StringTable::GetLanguageName(42), "unknown") == 0);
	Check("German letter", std::strcmp(StringTable::GetLanguage(2)->Letter, "g") == 0
		&& std::strcmp(StringTable::GetLanguage(7)->Letter, "e") == 0);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
