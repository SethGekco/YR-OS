// Wave 22b (middle range): HouseClass::Write_INI_List (0x501160), the
// counterpart of LoadFromINIList: [Houses] emptied, then "0", "1", ... set
// to the houses' PlainNames in HouseClass::Array order, then every house's
// own section (Write_INI, 0x501210, wave 21b). Expected values by hand
// from the disassembly. Four houses of indices 0 .. 3 are lent to
// HouseClass's array (as in w21m_housewriteini_test).
// VERIFIES 0x501160
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

struct Four
{
	Four()
	{
		char const * const names[4] = {"Americans", "Russians", "W22MABCDEFGHIJKLMNOP", "Iraqis"};
		char const * const countries[4] = {"W22MUSA", "W22MRUS", "W22MAFR", "W22MIRQ"};
		for (int i = 0; i < 4; ++i) {
			std::strcpy(Country[i].ID, countries[i]);
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			House[i].TechLevel = 10 + i;
			std::strcpy(House[i].PlainName, names[i]);
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
	}
	~Four()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[4];
	HouseClass House[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

std::string Read(CCINIClass & ini, char const * section, char const * key)
{
	char buffer[256] = {};
	ini.ReadString(section, key, "<none>", buffer, sizeof(buffer));
	return buffer;
}

std::vector<std::string> Keys(CCINIClass & ini, char const * section)
{
	std::vector<std::string> keys;
	int const count = ini.GetKeyCount(section);
	for (int i = 0; i < count; ++i) {
		keys.push_back(ini.GetKeyName(section, i));
	}
	return keys;
}

void TestList()
{
	Four four;
	CCINIClass ini;
	ini.WriteString("Houses", "7", "Stale");
	ini.WriteString("Houses", "Other", "Stale");
	ini.WriteString("Kept", "Key", "kept");
	HouseClass::Write_INI_List(ini);
	Check("list: the old keys cleared, four in order", Keys(ini, "Houses") == std::vector<std::string>{"0", "1", "2", "3"});
	Check("list: the names", Read(ini, "Houses", "0") == "Americans" && Read(ini, "Houses", "1") == "Russians"
		&& Read(ini, "Houses", "2") == "W22MABCDEFGHIJKLMNOP" && Read(ini, "Houses", "3") == "Iraqis");
	Check("list: another section untouched", Read(ini, "Kept", "Key") == "kept");
	Check("list: every house's section", Read(ini, "Americans", "Country") == "W22MUSA"
		&& Read(ini, "Russians", "TechLevel") == "11" && Read(ini, "W22MABCDEFGHIJKLMNOP", "Country") == "W22MAFR"
		&& Read(ini, "Iraqis", "TechLevel") == "13");

	// No house: [Houses] is emptied and stays without keys.
	HouseClass::ArrayCount = 0;
	CCINIClass none;
	none.WriteString("Houses", "0", "Stale");
	HouseClass::Write_INI_List(none);
	Check("none: [Houses] emptied", Keys(none, "Houses").empty() && Read(none, "Americans", "Country") == "<none>");
	HouseClass::ArrayCount = 4;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce themselves to the rules
	static World theWorld;
	static ColorScheme scheme;
	scheme.ID = static_cast<char *>(std::malloc(16));
	std::strcpy(scheme.ID, "W22MGold");
	TestList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
