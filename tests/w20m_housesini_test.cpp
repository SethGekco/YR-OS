// VERIFIES 0x5009B0
//
// Wave 20b, middle range: HouseClass::LoadFromINIList, the map's houses
// from [Houses]. Expected values by hand from the disassembly: one house a
// key, of the country its section's Country= names (a missing one country
// 0; an unknown name is made a country by ReadHouseType), PlainName the key's value cut to 19 characters (the
// read's 20-byte buffer); every house reads its section (Read_INI,
// verified elsewhere: PlayerControl=yes sets IsInPlayerControl); in a
// campaign (GameMode 0) the handicap is the scenario's Difficulty1 for a
// house a human controls, Difficulty2 otherwise (AssignHandicap keeps it in
// AIDifficulty; the constructor starts it at Difficulty2); without keys
// one house a country.
#include "w12a_typerules.h"

#include "convert/colorscheme.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstdlib>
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

HouseClass * House(int index)
{
	return index < HouseClass::ArrayCount ? HouseClass::ArrayItems[index] : nullptr;
}

void DeleteHouses()
{
	while (HouseClass::ArrayCount > 0) {
		delete HouseClass::ArrayItems[HouseClass::ArrayCount - 1];
	}
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::Observer = nullptr;
}

// The six colour schemes the rules always give (Read_INI reads the
// house's colour from its scheme unchecked): 16-bit palettes of zeros.
struct Schemes
{
	Schemes()
	{
		for (int i = 0; i < 6; ++i) {
			LightConvertClass * const convert = reinterpret_cast<LightConvertClass *>(Raw[i]);
			convert->BytesPerPixel = 2;
			convert->PaletteData = Words[i];
			Scheme[i].LightConvert = convert;
			// A name for each (INIClass::ReadColorString compares them
			// unchecked; the destructor frees it).
			Scheme[i].ID = static_cast<char *>(std::malloc(8));
			std::snprintf(Scheme[i].ID, 8, "Scheme%d", i);
		}
	}
	~Schemes()
	{
		for (ColorScheme & scheme : Scheme) {
			scheme.LightConvert = nullptr; // not the schemes' to delete
		}
	}
	alignas(LightConvertClass) unsigned char Raw[6][sizeof(LightConvertClass)] = {};
	unsigned short Words[6][8] = {};
	ColorScheme Scheme[6];
};

HouseTypeClass * Americans = nullptr; // country 0
HouseTypeClass * Russians = nullptr;  // country 1

void TestCampaign(ScenarioClass & scenario)
{
	SessionClass::Instance.GameMode = 0;
	scenario.Difficulty1 = 2;
	scenario.Difficulty2 = 0;
	CCINIClass ini;
	ini.WriteString("Houses", "0", "Reds");
	ini.WriteString("Houses", "1", "Blues");
	ini.WriteString("Houses", "2", "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
	ini.WriteString("Reds", "Country", "Russians");
	ini.WriteString("Reds", "PlayerControl", "yes");
	ini.WriteString("Blues", "Country", "Nobody");
	HouseClass::LoadFromINIList(&ini);
	Check("campaign: three houses", HouseClass::ArrayCount == 3);
	if (HouseClass::ArrayCount == 3) {
		HouseClass const & reds = *House(0);
		HouseClass const & blues = *House(1);
		HouseClass const & long_ = *House(2);
		// An unknown name makes a country of that name (ReadHouseType);
		// no Country= is country 0.
		Check("campaign: the countries", HouseTypeClass::ArrayCount == 3 && reds.Type == Russians
			&& blues.Type == HouseTypeClass::ArrayItems[2] && long_.Type == Americans);
		Check("campaign: the names", std::strcmp(reds.PlainName, "Reds") == 0 && std::strcmp(blues.PlainName, "Blues") == 0
			&& std::strcmp(long_.PlainName, "ABCDEFGHIJKLMNOPQRS") == 0);
		Check("campaign: the sections read", reds.IsInPlayerControl && !blues.IsInPlayerControl);
		Check("campaign: the handicaps", reds.AIDifficulty == 2 && blues.AIDifficulty == 0 && long_.AIDifficulty == 0);
	}
	DeleteHouses();

	// A human house (IsHumanPlayer) counts as the player's too.
	scenario.Difficulty1 = 1;
	scenario.Difficulty2 = 2;
	CCINIClass none;
	HouseClass * const human = new HouseClass(Russians);
	human->IsHumanPlayer = true;
	HouseClass * const other = new HouseClass(Americans);
	HouseClass::LoadFromINIList(&none);
	Check("campaign: the houses there read and handicapped", HouseClass::ArrayCount == 2 && human->AIDifficulty == 1
		&& other->AIDifficulty == 2);
	DeleteHouses();
}

void TestNoHouses(ScenarioClass & scenario)
{
	// No keys and no houses: one a country (the three of them now).
	SessionClass::Instance.GameMode = 3;
	scenario.Difficulty1 = 2;
	scenario.Difficulty2 = 1; // the constructor's AIDifficulty
	CCINIClass ini;
	ini.WriteString("Russians", "PlayerControl", "yes");
	HouseClass::LoadFromINIList(&ini);
	Check("no houses: one a country", HouseClass::ArrayCount == 3 && House(0)->Type == Americans
		&& House(1)->Type == Russians && House(2)->Type == HouseTypeClass::ArrayItems[2]);
	if (HouseClass::ArrayCount == 3) {
		Check("no houses: each read its section", House(1)->IsInPlayerControl && !House(0)->IsInPlayerControl);
		Check("no houses: no handicap outside a campaign", House(0)->AIDifficulty == 1 && House(1)->AIDifficulty == 1);
	}
	DeleteHouses();
	SessionClass::Instance.GameMode = 0;
}

} // namespace

int main()
{
	RulesToTheEnd();
	RulesClass & rules = *RulesClass::Instance;
	rules.TeamDelays.Clear();
	rules.TeamDelays.AddItem(100);
	rules.TeamDelays.AddItem(200);
	rules.TeamDelays.AddItem(300);
	rules.MaxIQLevels = 4;
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	// The countries are never destroyed (type classes stay in the
	// notification lists).
	Americans = new HouseTypeClass("Americans");
	Russians = new HouseTypeClass("Russians");

	static Schemes schemes;
	TestCampaign(scenario);
	TestNoHouses(scenario);

	delete[] HouseClass::ArrayItems;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCapacity = 0;
	HouseClass::ArrayAllocated = false;
	ScenarioClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
