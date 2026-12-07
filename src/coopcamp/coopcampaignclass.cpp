#include "coopcamp/coopcampaignclass.h"

#include "housetype/housetypeclass.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "text/convert.h"

#include <cstring>

namespace {

// The executable copies the narrowed name unbounded (strcpy in line) into
// the 20-byte field, a longer name running on over the house, colour and
// the next fields (FIX CoopNameBound and CoopNameBoundConstruct in the
// callers cut it).
void CopyName(char (&field)[0x14], WideChar const * text, bool bounded)
{
	if (text == nullptr) {
		field[0] = '\0';
		return;
	}
	char const * const narrow = WideToCharRing(text); // 0x7350C0
	if (bounded) {
		std::strncpy(field, narrow, sizeof(field) - 1);
		field[sizeof(field) - 1] = '\0';
		return;
	}
	std::strcpy(field, narrow); // unbounded
}

} // namespace

// gamemd 0x49B610 CoopCampaignClass::CoopCampaignClass() (?)
CoopCampaignClass::CoopCampaignClass()
{
	// Every field at its initializer: both names empty, the sides and
	// colours -2, no map list, MapIndex and CampaignIndex -1, the scores
	// and +0x68 zero, not set.
}

// gamemd 0x49B660 CoopCampaignClass::CoopCampaignClass(WideChar const *, WideChar const *) (?)
CoopCampaignClass::CoopCampaignClass(WideChar const * player1, WideChar const * player2)
{
	// The names first (as SetPlayerNames), then the same fields as the
	// plain constructor.
	// FIX CoopNameBoundConstruct: the executable strcpy's each narrowed
	// name unbounded into its 20-byte field (a longer name runs on over the
	// next fields); this cuts it to 19 characters.
	CopyName(Player1Name, player1, Fixes::Enabled);
	CopyName(Player2Name, player2, Fixes::Enabled);
}

// gamemd 0x49B720 CoopCampaignClass::~CoopCampaignClass() (?)
CoopCampaignClass::~CoopCampaignClass()
{
	if (Maps != nullptr) {
		for (int i = 0; i < MapCount; ++i) {
			delete[] Maps[i]; // 0x7C8B3D
		}
		delete[] Maps;
	}
}

// gamemd 0x49B760 CoopCampaignClass::SetPlayerNames(WideChar const *, WideChar const *) (?)
void CoopCampaignClass::SetPlayerNames(WideChar const * player1, WideChar const * player2)
{
	// FIX CoopNameBound: the executable strcpy's each narrowed name
	// unbounded into its 20-byte field (a longer name runs on over the
	// house, colour and the next fields); this cuts it to 19 characters.
	CopyName(Player1Name, player1, Fixes::Enabled); // +0x00
	CopyName(Player2Name, player2, Fixes::Enabled); // +0x1C
}

// gamemd 0x49BC80 CoopCampaignClass::GetCampaignIndex(int &) const (?)
bool CoopCampaignClass::GetCampaignIndex(int & result) const
{
	if (!IsSet) { // +0x6C
		return false;
	}
	result = CampaignIndex; // +0x44
	return true;
}

// gamemd 0x49BCA0 CoopCampaignClass::GetMapCount(int &) const (?)
bool CoopCampaignClass::GetMapCount(int & result) const
{
	if (!IsSet) {
		return false;
	}
	result = MapCount; // +0x40
	return true;
}

// gamemd 0x49BCC0 CoopCampaignClass::GetMapIndex(int &) const (?)
bool CoopCampaignClass::GetMapIndex(int & result) const
{
	if (!IsSet) {
		return false;
	}
	result = MapIndex; // +0x38
	return true;
}

// gamemd 0x49D070 CoopCampaignClass::GetMapName(char * &, int) const (?)
bool CoopCampaignClass::GetMapName(char *& result, int index) const
{
	result = nullptr;
	if (index == -1) {
		index = MapIndex;
	}
	if (index < 0 || index >= MapCount) {
		index = -1;
	}
	if (!IsSet) {
		return false;
	}
	if (index != -1) {
		result = Maps[index]; // +0x3C
	}
	return result != nullptr;
}

// gamemd 0x49D9F0 CoopCampaignClass::FindHouseIndex(char const *) (?)
int CoopCampaignClass::FindHouseIndex(char const * name)
{
	if constexpr (Fixes::Enabled) {
		// FIX CoopFindHouseNullName: the executable compares a null name
		// with "<random>" (a fault); this answers none (-1).
		if (name == nullptr) {
			return -1;
		}
	}
	if (Platform_Stricmp(name, "<random>") == 0) { // 0x7C8D20; 0x81C008
		return -2;
	}
	for (int i = 0; i < HouseTypeClass::Array.Count; ++i) { // 0xA83CA8
		HouseTypeClass const * const house = HouseTypeClass::Array.Items[i]; // 0xA83C9C
		if (Platform_Stricmp(house->Name, name) == 0) { // +0x64
			return i;
		}
		if (Platform_Stricmp(house->ID, name) == 0) { // +0x24
			return i;
		}
	}
	return -1;
}

// gamemd 0x49B430 CoopCampaignClass::HexDigit(int) (?)
char CoopCampaignClass::HexDigit(int value)
{
	if (value >= 0 && value < 16) {
		return static_cast<char>(value < 10 ? value + '0' : value + '7');
	}
	// The executable clears the low byte of whatever EAX held.
	return '\0';
}

// gamemd 0x49B450 CoopCampaignClass::HexValue(char) (?)
int CoopCampaignClass::HexValue(char digit)
{
	if (digit < ':' && digit > '/') { // signed byte compares
		return digit - '0';
	}
	if (digit < 'g' && digit > '`') {
		return digit - 0x57;
	}
	if (digit < 'G' && digit > '@') {
		return digit - 0x37;
	}
	return 0;
}

// gamemd 0x49D0C0 CoopCampaignClass::GetPlayer1Choices(int *, int *) const (?)
bool CoopCampaignClass::GetPlayer1Choices(int * house, int * color) const
{
	if (!IsSet) { // +0x6C
		return false;
	}
	*house = Player1House; // +0x14
	*color = Player1Color; // +0x18
	return true;
}

// gamemd 0x49D0F0 CoopCampaignClass::GetPlayer2Choices(int *, int *) const (?)
bool CoopCampaignClass::GetPlayer2Choices(int * house, int * color) const
{
	if (!IsSet) {
		return false;
	}
	*house = Player2House; // +0x30
	*color = Player2Color; // +0x34
	return true;
}

#include "coopcamp/coopcampaignini.h"
#include "scenario/scenarioclass.h"

// gamemd 0x49CAF0 CoopCampaignClass::SetCampaign(int) (?)
bool CoopCampaignClass::SetCampaign(int index)
{
	CoopCampaignINIClass & campaigns = CoopCampaignINIClass::Instance; // 0x89F518
	if (!campaigns.Loaded) { // +0x60
		campaigns.Load(); // 0x49DB00
	}
	if (index < 0 || index >= campaigns.Count) { // +0x5C
		return false;
	}
	CoopCampaignINIClass::Entry const & entry = campaigns.Entries[index]; // +0x58
	IsSet = true;   // +0x6C
	MapIndex = -1;  // +0x38
	for (int & score : Scores) { // +0x48 .. +0x64
		score = 0;
	}
	Unknown68 = 0;  // +0x68
	if (CampaignIndex != index) { // +0x44
		if (Maps != nullptr) {
			for (int i = 0; i < MapCount; ++i) {
				delete[] Maps[i]; // 0x7C8B3D, each one there
			}
			delete[] Maps;
		}
		Maps = nullptr;
		MapCount = 0;
		// The map count is the entry's signed byte; for a negative one the
		// executable asks operator new for count * 4 bytes in 32 bits
		// (at least 4 GB less 512), which no heap gives: no list, no maps.
		int const count = static_cast<signed char>(entry.MapCount);
		Maps = count < 0 ? nullptr : new char *[static_cast<std::size_t>(count)]; // 0x7C8E17
		for (int i = 0; i < count; ++i) {
			// One of the map's three names at random, from the scenario's
			// generator.
			int const pick = ScenarioClass::Instance->Random.RandomRanged(0, 2); // 0xA8B230, +0x218; 0x65C7E0
			Maps[i] = new char[0x104];
			std::strncpy(Maps[i], entry.Maps[i][pick], 0x103); // 0x7C91D0
			// The last byte is left as it was in the executable; every name
			// is shorter (0x104 bytes with its end).
			Maps[i][0x103] = '\0';
		}
		MapCount = count; // +0x40
		MapIndex = 0;
	}
	// Quirk kept: setting the campaign that is set leaves MapIndex at -1.
	CampaignIndex = index;
	return true;
}
