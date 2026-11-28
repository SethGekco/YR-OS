// The co-op campaign record (CoopCampaignClass, coopcamp.cpp in the
// executable): its constructors, destructor, player names, getters, map
// names, house lookup and hex digits (wave 17b lower). Expected values by
// hand from the disassembly.
// VERIFIES 0x49B610
// VERIFIES 0x49B660
// VERIFIES 0x49B720
// VERIFIES 0x49B760
// VERIFIES 0x49BC80
// VERIFIES 0x49BCA0
// VERIFIES 0x49BCC0
// VERIFIES 0x49D070
// VERIFIES 0x49D9F0
// VERIFIES 0x49B430
#include "w12a_typerules.h"

#include "coopcamp/coopcampaignclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstddef>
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

bool Fresh(CoopCampaignClass const & coop)
{
	bool scores = true;
	for (int score : coop.Scores) {
		scores = scores && score == 0;
	}
	return coop.Player1House == -2 && coop.Player1Color == -2 && coop.Player2House == -2 && coop.Player2Color == -2
		&& coop.MapIndex == -1 && coop.Maps == nullptr && coop.MapCount == 0 && coop.CampaignIndex == -1 && scores
		&& coop.Unknown68 == 0 && !coop.IsSet;
}

char * Name(char const * text)
{
	char * const made = new char[0x104];
	std::strncpy(made, text, 0x103);
	made[0x103] = '\0';
	return made;
}

void TestRecord()
{
	CoopCampaignClass plain;
	Check("plain: empty names", plain.Player1Name[0] == '\0' && plain.Player2Name[0] == '\0');
	Check("plain: the start state", Fresh(plain));
	Check("layout: the fields before the list at their offsets", offsetof(CoopCampaignClass, Player2Name) == 0x1C
		&& offsetof(CoopCampaignClass, MapIndex) == 0x38);

	CoopCampaignClass named(u"Alice", nullptr);
	Check("named: the first name narrowed, the second empty", std::strcmp(named.Player1Name, "Alice") == 0
		&& named.Player2Name[0] == '\0' && Fresh(named));

	named.SetPlayerNames(nullptr, u"Bob");
	Check("names: null empties the first, the second set", named.Player1Name[0] == '\0'
		&& std::strcmp(named.Player2Name, "Bob") == 0);
	// A name longer than the field is cut to 19 characters under FIX
	// CoopNameBound (the executable's strcpy runs on over the next fields).
	if constexpr (Fixes::Enabled) {
		named.SetPlayerNames(u"ABCDEFGHIJKLMNOPQRSTUVWXYZ", u"x");
		Check("names: cut to the field", std::strcmp(named.Player1Name, "ABCDEFGHIJKLMNOPQRS") == 0
			&& named.Player1House == -2 && std::strcmp(named.Player2Name, "x") == 0);
	}

	// Getters: nothing until a campaign is set.
	int value = 77;
	Check("getters: unset, false and untouched", !plain.GetCampaignIndex(value) && !plain.GetMapCount(value)
		&& !plain.GetMapIndex(value) && value == 77);
	CoopCampaignClass * const coop = new CoopCampaignClass();
	coop->IsSet = true;
	coop->CampaignIndex = 4;
	coop->MapCount = 3;
	coop->MapIndex = 1;
	coop->Maps = new char *[3];
	coop->Maps[0] = Name("coop1a.map");
	coop->Maps[1] = Name("coop1b.map");
	coop->Maps[2] = nullptr;
	Check("getters: campaign", coop->GetCampaignIndex(value) && value == 4);
	Check("getters: count", coop->GetMapCount(value) && value == 3);
	Check("getters: index", coop->GetMapIndex(value) && value == 1);

	char * map = reinterpret_cast<char *>(1);
	Check("map: -1 is the current one", coop->GetMapName(map, -1) && map != nullptr && std::strcmp(map, "coop1b.map") == 0);
	Check("map: by index", coop->GetMapName(map, 0) && std::strcmp(map, "coop1a.map") == 0);
	Check("map: a null entry, false", !coop->GetMapName(map, 2) && map == nullptr);
	Check("map: outside, false and null", !coop->GetMapName(map, 3) && map == nullptr);
	map = reinterpret_cast<char *>(1);
	Check("map: below, false and null", !coop->GetMapName(map, -5) && map == nullptr);
	coop->MapIndex = 7;
	Check("map: a current index outside, false", !coop->GetMapName(map, -1) && map == nullptr);
	coop->IsSet = false;
	map = reinterpret_cast<char *>(1);
	Check("map: unset, false and null", !coop->GetMapName(map, 0) && map == nullptr);
	delete coop; // the names and the list freed (checked under the sanitizers' eyes only)
}

void TestHouses()
{
	RulesToTheEnd(); // a house type announces its death to the rules
	HouseTypeClass * const first = new HouseTypeClass();
	HouseTypeClass * const second = new HouseTypeClass();
	std::strcpy(first->ID, "Americans");
	std::strcpy(first->Name, "America");
	std::strcpy(second->ID, "Russians");
	std::strcpy(second->Name, "Americans");
	int const before = HouseTypeClass::Array.Count;
	HouseTypeClass::Array.AddItem(first);
	HouseTypeClass::Array.AddItem(second);

	Check("house: random", CoopCampaignClass::FindHouseIndex("<RANDOM>") == -2);
	Check("house: by name first", CoopCampaignClass::FindHouseIndex("america") == before);
	// The first type's ID matches "Americans" but the loop asks each type
	// for its Name, then its ID: the first type's ID is met first.
	Check("house: the first type's id before the second's name", CoopCampaignClass::FindHouseIndex("AMERICANS") == before);
	Check("house: by id", CoopCampaignClass::FindHouseIndex("russians") == before + 1);
	Check("house: none", CoopCampaignClass::FindHouseIndex("Narnia") == -1);
	if constexpr (Fixes::Enabled) {
		Check("house: null, none (fix)", CoopCampaignClass::FindHouseIndex(nullptr) == -1);
	}

	delete second; // each leaves Array
	delete first;
	Check("house: the list back", HouseTypeClass::Array.Count == before);
}

void TestHex()
{
	Check("hex: 0", CoopCampaignClass::HexDigit(0) == '0');
	Check("hex: 9", CoopCampaignClass::HexDigit(9) == '9');
	Check("hex: 10", CoopCampaignClass::HexDigit(10) == 'A');
	Check("hex: 15", CoopCampaignClass::HexDigit(15) == 'F');
	Check("hex: 16, nothing", CoopCampaignClass::HexDigit(16) == '\0');
	Check("hex: -1, nothing", CoopCampaignClass::HexDigit(-1) == '\0');
}

} // namespace

int main()
{
	TestRecord();
	TestHouses();
	TestHex();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
