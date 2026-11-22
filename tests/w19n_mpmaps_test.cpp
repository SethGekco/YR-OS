// The game modes' map checks and makers (wave 19a, network pass): which
// of the session's maps a mode may be played on (the random map when the
// mode allows computer players; a map without the tournament flag not in
// a WOL tournament game; otherwise when the map lists the mode's filter,
// "standard" for a map listing none) and the first such; the six makers'
// slot 1 (a mode made with the six arguments). Expected values by hand
// from the disassembly.
// VERIFIES 0x5D6370
// VERIFIES 0x5D63E0
// VERIFIES 0x5D8170
// VERIFIES 0x5D81B0
// VERIFIES 0x5D81F0
// VERIFIES 0x5D8230
// VERIFIES 0x5D8270
// VERIFIES 0x5D82B0
#include "mpgamemode/mpgamemodeclass.h"
#include "session/multimission.h"
#include "session/sessionclass.h"
#include "session/wol.h"

#include <cstdio>
#include <cstring>
#include <typeinfo>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

MultiMission * Map(char const * file, bool tournament, char const * mode)
{
	auto * const mission = new MultiMission;
	std::strcpy(mission->FileName, file);
	mission->TournamentMap = tournament;
	if (mode != nullptr) {
		mission->Modes.AddItem(Wstring(mode));
	}
	return mission;
}

void Tournament(bool on)
{
	SessionClass::Instance.GameMode = on ? 4 : 0;
	WOL::GameTournament = on ? 1 : 0;
}

void TestMaps()
{
	DynamicVectorClass<MultiMission *> & missions = SessionClass::Instance.MultiMission;
	MultiMission * const random = Map("RANDMAP.SED", false, nullptr);    // case ignored
	MultiMission * const other = Map("other.map", false, "megawealth");
	MultiMission * const standard = Map("standard.map", false, nullptr); // no modes: "standard"
	MultiMission * const listed = Map("listed.map", true, "battle");

	MPBattleClass mode;
	mode.MapFilter = "standard";
	mode.AIAllowed = false;
	Tournament(false);
	Check("map: the random map without computer players", !mode.Is_Valid_Map(random));
	mode.AIAllowed = true;
	Check("map: the random map with them", mode.Is_Valid_Map(random));
	Check("map: another mode's", !mode.Is_Valid_Map(other));
	Check("map: none listed, standard", mode.Is_Valid_Map(standard));
	Check("map: listed elsewhere", !mode.Is_Valid_Map(listed));
	mode.MapFilter = "battle";
	Check("map: listed", mode.Is_Valid_Map(listed));
	Check("map: none listed, not standard", !mode.Is_Valid_Map(standard));

	// A WOL tournament: only maps with the flag (the random map asks the
	// mode all the same).
	Tournament(true);
	Check("tournament: the flag", mode.Is_Valid_Map(listed));
	mode.MapFilter = "standard";
	Check("tournament: no flag", !mode.Is_Valid_Map(standard));
	Check("tournament: the random map", mode.Is_Valid_Map(random));
	// A WOL game that is no tournament.
	WOL::GameTournament = 0;
	Check("WOL game: no flag needed", mode.Is_Valid_Map(standard));

	// The first valid map.
	Tournament(false);
	missions.AddItem(other);
	missions.AddItem(standard);
	missions.AddItem(random);
	Check("first: the standard map", mode.FirstValidMapIndex() == 1);
	mode.MapFilter = "megawealth";
	Check("first: the first", mode.FirstValidMapIndex() == 0);
	mode.MapFilter = "battle";
	Check("first: the random map", mode.FirstValidMapIndex() == 2);
	mode.AIAllowed = false;
	Check("first: none", mode.FirstValidMapIndex() == -1);
	Tournament(true);
	mode.MapFilter = "standard";
	Check("first: none in a tournament", mode.FirstValidMapIndex() == -1);
	missions.AddItem(listed);
	mode.MapFilter = "battle";
	Check("first: the tournament map", mode.FirstValidMapIndex() == 3);
	Tournament(false);
	missions.Count = 0;
	Check("first: no maps", mode.FirstValidMapIndex() == -1);
	missions.Clear();
	delete random;
	delete other;
	delete standard;
	delete listed;
}

template<class Mode>
bool Made(char const * what)
{
	MPGameModeClass::Initializer<Mode> maker;
	WideWstring name(u"name");
	WideWstring tip(u"tip");
	Wstring file("w19n_none.ini");
	Wstring filter("filter");
	MPGameModeClass * const mode = maker.Allocate(&name, &tip, &file, &filter, true, 4);
	bool const ok = mode != nullptr && typeid(*mode) == typeid(Mode) && mode->UIName == u"name"
		&& mode->CSFTooltip == u"tip" && mode->INIFilename == "w19n_none.ini" && mode->MapFilter == "filter"
		&& mode->AIAllowed && mode->MPModeIndex == 4;
	if (!ok) {
		std::printf("maker: %s\n", what);
	}
	delete mode;
	return ok;
}

void TestMakers()
{
	Check("maker: battle", Made<MPBattleClass>("battle"));
	Check("maker: land rush", Made<MPManBattleClass>("land rush"));
	Check("maker: siege", Made<MPSiegeClass>("siege"));
	Check("maker: unholy alliance", Made<MPUnholyAllianceClass>("unholy alliance"));
	Check("maker: free for all", Made<MPFreeForAllClass>("free for all"));
	MPGameModeClass::Initializer<MPCooperativeClass> cooperative;
	WideWstring name(u"name");
	Wstring file("w19n_none.ini");
	// Made since wave 23a converted its last slots (its file does not
	// exist: no campaigns).
	MPGameModeClass * const coop = cooperative.Allocate(&name, &name, &file, &file, false, 6);
	Check("maker: cooperative", dynamic_cast<MPCooperativeClass *>(coop) != nullptr && coop->MPModeIndex == 6
		&& !coop->AIAllowed);
	delete coop;
}

} // namespace

int main()
{
	TestMaps();
	TestMakers();
	SessionClass::Instance.GameMode = 0;
	WOL::GameTournament = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
