#include "mpgamemode/mpscore.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "platform/wprintf.h"
#include "runtime/debuglog.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"

#include <cstdarg>
#include <cstddef>

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\MPScore.cpp"; // 0x82FE24

// swprintf (0x7CA564), cut at 127 characters.
void Format(WideChar * out, WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 128, format, args);
	va_end(args);
}

} // namespace

// gamemd 0x5C9700 MPScore globals initializer (?)
int MPScore::unknown_ABF958[8] = {};
int MPScore::unknown_ABF9F4 = 0;
int MPScore::unknown_ABF9F8 = 0;

// gamemd 0x5C97B0 MPScore::Format_Time(wchar_t *, int) (?)
void MPScore::Format_Time(WideChar * buffer, int seconds)
{
	if (buffer == nullptr) {
		return;
	}
	if (seconds / 3600 > 99) {
		seconds = 359999; // 0x57E3F
	}
	int const hours = seconds / 3600;
	seconds -= hours * 3600;
	int const minutes = seconds / 60;
	seconds -= minutes * 60;
	WideChar const * const format = StringTable::LoadString("TXT_TIME_FORMAT_HOURS", nullptr, SourceFile, 0xD9); // 0x734E60, 0x81B2EC
	Format(buffer, format, hours, minutes, seconds);
}

// gamemd 0x5C98A0 MPScore::Fill_Score_Table() (?)
void MPScore::Fill_Score_Table()
{
	SessionClass & session = SessionClass::Instance;
	int const houses = HouseClass::ArrayCount; // 0xA80238, read once
	session.ScoreCount = 0; // 0xA8D580
	for (int i = 0; i < houses; ++i) {
		HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
		if (house == nullptr || house->Type->MultiplayPassive || house == HouseClass::Observer) { // +0x34 +0x1A6; 0xAC1198
			continue;
		}
		// Deliberate: the executable has no bound here and writes a ninth
		// line past the eight-line table (0xA8D1FC); houses past the eighth
		// are left out instead.
		if (session.ScoreCount >= 8) {
			continue;
		}
		int const line = session.ScoreCount++;
		CampaignScoreType & score = session.Scores[line]; // 0xA8D1FC + 0x70 each
		score.Survived = 0; // +0x2C
		// wcscpy (0x7CA489): a 20-character name's terminator lands in
		// Color, written next.
		int c = 0;
		for (; c < 20 && house->UIName[c] != 0; ++c) { // +0x1602A
			score.Name[c] = house->UIName[c];
		}
		if (c < 20) {
			score.Name[c] = 0;
		}
		score.Lost[0] = 0;
		score.Kills[0] = 0;
		score.Built[0] = 0;
		score.Score[0] = 0;
		score.Color = house->ColorSchemeIndex; // +0x16054
		if (!house->Defeated) { // +0x1F5
			++score.Survived;
			session.ScoreSurvivor = line; // 0xA8D584
		}
		int kills = 0;
		for (int k = 0; k < 20; ++k) {
			kills += house->KilledUnitsOfHouses[k]; // +0x53E4
		}
		for (int k = 0; k < 20; ++k) {
			kills += house->KilledBuildingsOfHouses[k]; // +0x5438
		}
		score.Kills[0] = kills;
		score.Lost[0] = house->TotalKilledBuildings + house->TotalKilledUnits; // +0x5488, +0x5434
		score.Built[0] = house->FactoryProducedBuildingTypes.GetTotal() + house->FactoryProducedUnitTypes.GetTotal() // 0x49FB60
			+ house->FactoryProducedInfantryTypes.GetTotal() + house->FactoryProducedAircraftTypes.GetTotal();
		if (house->PointTotal > 0) { // +0x54E8
			score.Score[0] += house->PointTotal;
		}
		if (!house->Defeated) {
			int const points = score.Score[0];
			int const half = points / 2;
			score.Score[0] = ScenarioClass::Instance->Random.RandomRanged(half, points) + half + points; // 0x65C7E0; +0x218
		}
		// The name goes to "%hs" as the executable passes it (its first
		// byte, a wide name read as narrow).
		Debug::Log("%hs: %s\n Scheme: %d\n Lost = %d\n Kills = %d\n Built = %d\n Score = %d\n", // 0x82FE40
			reinterpret_cast<char const *>(score.Name), score.Survived > 0 ? "Winner" : "Loser", // 0x81B424, 0x81B41C
			score.Color, score.Lost[0], score.Kills[0], score.Built[0], score.Score[0]);
	}
}
