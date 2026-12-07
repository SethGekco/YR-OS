// The houses of a multiplayer game made from the lobby (ScenarioClass::
// AssignHouses) (wave 20a). Expected values worked out by hand from the
// pseudocode and the disassembly: the players get their houses in the order
// of their colours (lowest first; a colour of -1 restarts the search, so
// the next untaken player wins), the colour scheme is the player colour's
// (the table at 0x83ED14: 3, 11, 21, 29, 13, 25, 17, 15, 5), the handicap 1
// for a human; computer players take the session's AI slots in order up to
// AIPlayers, skipping -1 and -3, one difficulty easier with CompEasyBonus
// and more than one player; Neutral and Special come last, coloured
// LightGrey. AssignHandicap restarts TeamDelayTimer with the difficulty's
// TeamDelays entry plus 175 per house index, which shows the difficulty.
// VERIFIES 0x687F10
#include "w12a_typerules.h"

#include "convert/colorscheme.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "lighting/lightconvertclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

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

bool Text(WideChar const * text, char const * expected)
{
	int i = 0;
	for (; expected[i] != 0; ++i) {
		if (text[i] != static_cast<WideChar>(expected[i])) {
			return false;
		}
	}
	return text[i] == 0;
}

void SetName(NodeNameType & node, char const * name)
{
	int i = 0;
	for (; name[i] != 0 && i < 20; ++i) {
		node.Name[i] = static_cast<WideChar>(name[i]);
	}
	if (i < 20) {
		node.Name[i] = 0;
	}
}

// A lobby player: no random picks (the initial values not -2).
void SetPlayer(NodeNameType & node, char const * name, int country, int color, int start, int team, bool observer)
{
	node = NodeNameType{};
	SetName(node, name);
	node.Country = country;
	node.InitialCountry = -1;
	node.Color = color;
	node.InitialColor = -1;
	node.StartPoint = start;
	node.InitialStartPoint = -1;
	node.Team = team;
	node.InitialTeam = -1;
	node.SpectatorFlag = observer ? 0xFFFFFFFFu : 0u;
	node.HouseIndex = -7;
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

int const LightGrey = 9; // the scheme named LightGrey with 0x35 shades

HouseTypeClass * Americans = nullptr; // country 0
HouseTypeClass * Russians = nullptr;  // country 1

// The lobby of three, two computer players asked for, five slots used.
void TestLanGame(ScenarioClass & scenario)
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3; // a LAN game
	session.Config.Money = 10000;
	session.Config.AIPlayers = 2;
	AISlotsStruct & slots = session.Config.AISlots;
	slots = AISlotsStruct{};
	int const countries[8] = {-1, 1, -3, 0, 1, -1, -1, -1};
	int const colors[8] = {0, 2, 0, 7, 3, 0, 0, 0};
	int const starts[8] = {0, 3, 0, 4, 5, 0, 0, 0};
	int const allies[8] = {0, -1, 0, 0, 1, 0, 0, 0};
	int const difficulties[8] = {0, 2, 0, 1, 2, 0, 0, 0};
	for (int i = 0; i < 8; ++i) {
		slots.Countries[i] = countries[i];
		slots.Colors[i] = colors[i];
		slots.Starts[i] = starts[i];
		slots.Allies[i] = allies[i];
		slots.Difficulties[i] = difficulties[i];
	}
	scenario.TeamsPresent = false;

	// Alice, the player at this computer (node 0); Bob, an observer whose
	// country is still -3; Carol, whose name fills all 20 characters (the
	// address bytes after it are not part of it).
	NodeNameType alice;
	NodeNameType bob;
	NodeNameType carol;
	SetPlayer(alice, "Alice", 0, 4, 2, 1, false);
	SetPlayer(bob, "Bob", -3, 1, 5, -1, true);
	SetPlayer(carol, "ABCDEFGHIJKLMNOPQRST", 1, 6, -1, 2, false);
	carol.InitialStartPoint = -2; // a random start: GetStartPoint answers -2
	carol.Address[0] = 'X';
	carol.Address[1] = 0;
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&alice);
	NodeNameType::Array.AddItem(&bob);
	NodeNameType::Array.AddItem(&carol);

	ScenarioClass::AssignHouses();

	Check("lan: seven houses", HouseClass::ArrayCount == 7);
	Check("lan: Bob's country -3 made 0", bob.Country == 0 && bob.InitialCountry == -1);
	// Colours 1 (Bob), 4 (Alice), 6 (Carol): that order.
	HouseClass * const hb = House(0);
	HouseClass * const ha = House(1);
	HouseClass * const hc = House(2);
	if (hb == nullptr || ha == nullptr || hc == nullptr) {
		Check("lan: the human houses", false);
		return;
	}
	Check("lan: the houses' indices noted in the nodes", bob.HouseIndex == 0 && alice.HouseIndex == 1
		&& carol.HouseIndex == 2);
	Check("lan: the countries", hb->Type == Americans && ha->Type == Americans && hc->Type == Russians);
	Check("lan: human, the plain name", ha->IsHumanPlayer && hb->IsHumanPlayer && hc->IsHumanPlayer
		&& std::strcmp(ha->PlainName, "<human player>") == 0 && std::strcmp(hc->PlainName, "<human player>") == 0);
	Check("lan: the shown names", Text(ha->UIName, "Alice") && Text(hb->UIName, "Bob")
		&& Text(hc->UIName, "ABCDEFGHIJKLMNOPQRST"));
	Check("lan: the money", ha->Balance == 10000 && ha->StartingCredits == 10000 && hc->Balance == 10000);
	Check("lan: the colour schemes 11, 13, 17", hb->ColorSchemeIndex == 11 && ha->ColorSchemeIndex == 13
		&& hc->ColorSchemeIndex == 17);
	Check("lan: the start points (Carol's random -2)", hb->StartPoint == 5 && ha->StartPoint == 2 && hc->StartPoint == -2);
	Check("lan: the teams", hb->Team == -1 && ha->Team == 1 && hc->Team == 2);
	Check("lan: the game's tech level", ha->TechLevel == 7 && hb->TechLevel == 7 && hc->TechLevel == 7);
	// Handicap 1: TeamDelays[1] = 200, plus 175 per index.
	Check("lan: handicap 1", ha->AIDifficulty == 1 && ha->TeamDelayTimer.TimeLeft == 200 + 175
		&& hb->TeamDelayTimer.TimeLeft == 200 && hc->TeamDelayTimer.TimeLeft == 200 + 350);
	Check("lan: node 0 is the player here", HouseClass::CurrentPlayer == ha && ha->IsInPlayerControl
		&& !hb->IsInPlayerControl && !hc->IsInPlayerControl);
	Check("lan: the observer", HouseClass::Observer == hb);

	// Slot 1 (Russians, colour 2) and slot 3 (Americans, colour 7); slot 4
	// is past the two asked for.
	HouseClass * const h1 = House(3);
	HouseClass * const h3 = House(4);
	if (h1 == nullptr || h3 == nullptr) {
		Check("lan: the computer houses", false);
		return;
	}
	Check("lan: the computer countries", h1->Type == Russians && h3->Type == Americans);
	Check("lan: computers", !h1->IsHumanPlayer && !h3->IsHumanPlayer && std::strcmp(h1->PlainName, "Computer") == 0
		&& Text(h1->UIName, "CPU Player") && Text(h3->UIName, "CPU Player"));
	Check("lan: the computers' colour schemes 21, 15", h1->ColorSchemeIndex == 21 && h3->ColorSchemeIndex == 15);
	Check("lan: the computers' starts and teams", h1->StartPoint == 3 && h3->StartPoint == 4 && h1->Team == -1
		&& h3->Team == 0);
	Check("lan: a team present (slot 3's 0)", scenario.TeamsPresent);
	Check("lan: the computers' money and tech level", h1->Balance == 10000 && h1->TechLevel == 7 && h3->TechLevel == 7);
	Check("lan: the most IQ (not a campaign)", h1->IQLevel2 == 4 && h3->IQLevel2 == 4);
	// Difficulties 2 and 1, one easier each (three players, the bonus on).
	Check("lan: the computers one easier", h1->AIDifficulty == 1 && h1->TeamDelayTimer.TimeLeft == 200 + 3 * 175
		&& h3->AIDifficulty == 0 && h3->TeamDelayTimer.TimeLeft == 100 + 4 * 175);

	HouseClass * const neutral = House(5);
	HouseClass * const special = House(6);
	Check("lan: Neutral and Special last, LightGrey", neutral != nullptr && special != nullptr
		&& std::strcmp(neutral->Type->ID, "Neutral") == 0 && std::strcmp(special->Type->ID, "Special") == 0
		&& neutral->ColorSchemeIndex == LightGrey && special->ColorSchemeIndex == LightGrey
		&& !neutral->IsHumanPlayer);
	DeleteHouses();
}

// An internet game: the players' names are their plain names; a colour of
// -1 restarts the search for the lowest.
void TestInternetGame()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.Config.AIPlayers = 0;
	NodeNameType dan;
	NodeNameType eve;
	NodeNameType fay;
	SetPlayer(dan, "Dan", 0, 3, 0, -1, false);
	SetPlayer(eve, "Eve", 1, -1, 1, -1, false);
	SetPlayer(fay, "Fay", 0, 2, 2, -1, false);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&dan);
	NodeNameType::Array.AddItem(&eve);
	NodeNameType::Array.AddItem(&fay);
	HouseClass * const stale = reinterpret_cast<HouseClass *>(0x1234);
	HouseClass::Observer = stale;

	ScenarioClass::AssignHouses();

	// Round 1: Dan (3), Eve's -1 is lower, then Fay wins as -1 restarts the
	// search. Round 2: Dan, then Eve (-1 < 3). Round 3: Dan.
	Check("internet: five houses", HouseClass::ArrayCount == 5);
	Check("internet: the order Fay, Eve, Dan", fay.HouseIndex == 0 && eve.HouseIndex == 1 && dan.HouseIndex == 2);
	HouseClass * const hf = House(0);
	HouseClass * const he = House(1);
	HouseClass * const hd = House(2);
	if (hf == nullptr || he == nullptr || hd == nullptr) {
		Check("internet: the houses", false);
		return;
	}
	Check("internet: the plain names are the players'", std::strcmp(hf->PlainName, "Fay") == 0
		&& std::strcmp(he->PlainName, "Eve") == 0 && std::strcmp(hd->PlainName, "Dan") == 0);
	Check("internet: shown names", Text(hd->UIName, "Dan"));
	// Colour -1 maps to -1, which SetColorFromScheme makes 5.
	Check("internet: colour schemes 21, 5, 29", hf->ColorSchemeIndex == 21 && he->ColorSchemeIndex == 5
		&& hd->ColorSchemeIndex == 29);
	Check("internet: node 0 (Dan) is the player here", HouseClass::CurrentPlayer == hd && hd->IsInPlayerControl);
	Check("internet: no observer (the old one forgotten)", HouseClass::Observer == nullptr);
	DeleteHouses();
}

// A campaign game with one player and one computer: no IQ set, no easier
// difficulty (one player).
void TestCampaign()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.Config.AIPlayers = 1;
	AISlotsStruct & slots = session.Config.AISlots;
	slots = AISlotsStruct{};
	for (int i = 0; i < 8; ++i) {
		slots.Countries[i] = -1;
	}
	slots.Countries[2] = 1;
	slots.Colors[2] = 0;
	slots.Difficulties[2] = 2;
	slots.Allies[2] = -1;
	NodeNameType solo;
	SetPlayer(solo, "Solo", 0, 0, 0, -1, false);
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&solo);

	ScenarioClass::AssignHouses();

	Check("campaign: four houses", HouseClass::ArrayCount == 4);
	HouseClass * const human = House(0);
	HouseClass * const computer = House(1);
	if (human == nullptr || computer == nullptr) {
		Check("campaign: the houses", false);
		return;
	}
	Check("campaign: the plain name", std::strcmp(human->PlainName, "<human player>") == 0);
	Check("campaign: colour 0 is scheme 3", human->ColorSchemeIndex == 3 && computer->ColorSchemeIndex == 3);
	Check("campaign: the computer's IQ left as made", computer->IQLevel2 == 0);
	Check("campaign: one player, no easier difficulty", computer->AIDifficulty == 2
		&& computer->TeamDelayTimer.TimeLeft == 300 + 175);
	DeleteHouses();
	NodeNameType::Array.Clear();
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
	rules.CompEasyBonus = true;
	ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	int const techLevel = Unsorted::TechLevel;
	Unsorted::TechLevel = 7;

	// The countries are never destroyed (type classes stay in the
	// notification lists).
	HouseTypeClass * const americans = new HouseTypeClass("Americans");
	HouseTypeClass * const russians = new HouseTypeClass("Russians");
	new HouseTypeClass("Neutral");
	new HouseTypeClass("Special");
	Americans = americans;
	Russians = russians;

	// Forty schemes (SetColorFromScheme keeps an index it finds a scheme
	// at); the tenth is LightGrey. Each has a LightConvert with a palette:
	// the executable reads them unchecked (FIX HouseColorSchemeNull).
	alignas(LightConvertClass) static unsigned char raw[40][sizeof(LightConvertClass)] = {};
	static unsigned short words[40][4] = {};
	// Every one named, as every scheme of the game is (the executable hands
	// each listed name to _stricmp).
	for (int i = 0; i < 40; ++i) {
		ColorScheme * const scheme = new ColorScheme();
		if (i != LightGrey) {
			scheme->ID = static_cast<char *>(std::malloc(12));
			std::snprintf(scheme->ID, 12, "Scheme%d", i);
		}
		LightConvertClass * const convert = reinterpret_cast<LightConvertClass *>(raw[i]);
		convert->BytesPerPixel = 2;
		convert->PaletteData = words[i];
		scheme->LightConvert = convert;
	}
	ColorScheme * const grey = ColorScheme::Array.Items[LightGrey];
	grey->ID = static_cast<char *>(std::malloc(10));
	std::strcpy(grey->ID, "LightGrey");
	grey->ShadeCount = 0x35;

	// The string table: TXT_COMPUTER only.
	static CSFLabel labels[1] = {};
	std::strcpy(labels[0].Name, "TXT_COMPUTER");
	labels[0].NumValues = 1;
	labels[0].FirstValueIndex = 0;
	static WideChar computer[] = u"CPU Player";
	static WideChar * values[1] = {computer};
	static char * extras[1] = {nullptr};
	StringTable::Labels = labels;
	StringTable::LabelCount = 1;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;

	TestLanGame(scenario);
	TestInternetGame();
	TestCampaign();

	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	while (ColorScheme::Array.Count > 0) {
		ColorScheme * const scheme = ColorScheme::Array.Items[ColorScheme::Array.Count - 1];
		scheme->LightConvert = nullptr; // not the scheme's to delete
		delete scheme;
	}
	delete[] HouseClass::ArrayItems;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCapacity = 0;
	HouseClass::ArrayAllocated = false;
	Unsorted::TechLevel = techLevel;
	ScenarioClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
