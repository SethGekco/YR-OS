// Wave 21b (middle range): HouseClass's scenario section writer
// (house/houseini), the counterpart of Read_INI (0x5010E0, wave 16b).
//
// Expected values by hand from the disassembly. Four houses of indices
// 0 .. 3 are lent to HouseClass's array (as in w16m_houseini_test); their
// countries carry IDs; three colour schemes (indices 0 .. 2) give the
// Color key its name. The writers (0x528660, 0x5275C0, 0x4759D0, 0x529560,
// 0x474B20, 0x4752E0) and the base plan's writer (0x42ED60) are real.
// VERIFIES 0x501210
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "base/baseclass.h"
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

unsigned Bit(int index) { return 1u << index; }

struct Four
{
	Four()
	{
		char const * const names[4] = {"Americans", "Russians", "Africans", "Iraqis"};
		char const * const countries[4] = {"W21MUSA", "W21MRUS", "W21MAFR", "W21MIRQ"};
		for (int i = 0; i < 4; ++i) {
			std::strcpy(Country[i].ID, countries[i]);
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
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

void TestWrite()
{
	Four four;
	HouseClass & russians = four.House[1];
	russians.TechLevel = 7;
	russians.StartingCredits = 12399; // 123: the hundreds, cut
	russians.IQLevel = 3;
	russians.StartingEdge = 2;
	russians.IsInPlayerControl = true;
	russians.ColorSchemeIndex = 2;
	// Bit 5 has no house: dropped; bit 1 is the house itself.
	russians.AltAllies = Bit(0) | Bit(1) | Bit(3) | Bit(5);
	std::strcpy(russians.UINameString, "W21M Union");
	russians.Base.PercentBuilt = 40;
	russians.Base.BaseNodes.AddItem(BaseNodeClass(-1, CellStruct{4, 5}));

	CCINIClass ini;
	ini.WriteString("Russians", "Stale", "1");
	ini.WriteString("Russians", "Credits", "99");
	ini.WriteString("Other", "Key", "kept");
	russians.Write_INI(ini);

	Check("write: the old keys cleared first", Read(ini, "Russians", "Stale") == "<none>");
	Check("write: another section untouched", Read(ini, "Other", "Key") == "kept");
	std::vector<std::string> const order = {"Country", "TechLevel", "Credits", "IQ", "Edge", "PlayerControl", "Color",
		"Allies", "UIName", "PercentBuilt", "NodeCount", "000"};
	Check("write: the keys in order", Keys(ini, "Russians") == order);
	Check("write: country", Read(ini, "Russians", "Country") == "W21MRUS");
	Check("write: tech level", Read(ini, "Russians", "TechLevel") == "7");
	Check("write: credits in hundreds", Read(ini, "Russians", "Credits") == "123");
	Check("write: IQ", Read(ini, "Russians", "IQ") == "3");
	Check("write: edge", Read(ini, "Russians", "Edge") == "South");
	Check("write: player control", Read(ini, "Russians", "PlayerControl") == "yes");
	Check("write: colour", Read(ini, "Russians", "Color") == "W21MTeal");
	Check("write: allies, only houses that exist", Read(ini, "Russians", "Allies") == "Americans,Russians,Iraqis");
	Check("write: UI name", Read(ini, "Russians", "UIName") == "W21M Union");
	Check("write: the base plan", Read(ini, "Russians", "PercentBuilt") == "40" && Read(ini, "Russians", "NodeCount") == "1"
		&& Read(ini, "Russians", "000") == "-1,4,5");
	Check("write: the house untouched", russians.AltAllies == (Bit(0) | Bit(1) | Bit(3) | Bit(5))
		&& russians.StartingCredits == 12399);

	// No allies, no UI name, no player control, an edge without a name,
	// negative credits (cut toward zero).
	HouseClass & africans = four.House[2];
	africans.StartingCredits = -250;
	africans.StartingEdge = 5;
	africans.ColorSchemeIndex = 0;
	africans.AltAllies = Bit(5);
	CCINIClass second;
	africans.Write_INI(second);
	std::vector<std::string> const fewer = {"Country", "TechLevel", "Credits", "IQ", "PlayerControl", "Color",
		"PercentBuilt", "NodeCount"};
	Check("plain: the keys", Keys(second, "Africans") == fewer);
	Check("plain: the values", Read(second, "Africans", "Country") == "W21MAFR" && Read(second, "Africans", "TechLevel") == "1"
		&& Read(second, "Africans", "Credits") == "-2" && Read(second, "Africans", "IQ") == "0"
		&& Read(second, "Africans", "PlayerControl") == "no" && Read(second, "Africans", "Color") == "W21MGold"
		&& Read(second, "Africans", "NodeCount") == "0");

	// The index is taken modulo 32: a house of index 33 shares bit 1.
	four.House[3].ArrayIndex = 33;
	HouseClass & americans = four.House[0];
	americans.AltAllies = Bit(1);
	std::strcpy(americans.PlainName, "W21MABCDEFGHIJKLMNOP"); // 20 characters: the whole name is the section
	CCINIClass third;
	americans.Write_INI(third);
	Check("modulo 32: both houses of bit 1", Read(third, "W21MABCDEFGHIJKLMNOP", "Allies") == "Russians,Iraqis");
	Check("long name: the section", Read(third, "W21MABCDEFGHIJKLMNOP", "Country") == "W21MUSA");
	four.House[3].ArrayIndex = 3;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the type destructors announce themselves to the rules
	static World theWorld;
	static ColorScheme schemes[3];
	char const * const names[3] = {"W21MGold", "W21MBlack", "W21MTeal"};
	for (int i = 0; i < 3; ++i) {
		schemes[i].ID = static_cast<char *>(std::malloc(16));
		std::strcpy(schemes[i].ID, names[i]);
	}
	Check("three schemes, indices 0 .. 2", ColorScheme::Array.Count == 3 && ColorScheme::Array.Items[2] == &schemes[2]);
	TestWrite();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
