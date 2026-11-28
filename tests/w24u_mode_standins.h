// A game mode, which the game always has (its modes are made at start-up
// from MPModes.ini), for tests that reach code reading the first mode
// unchecked (SessionOptionsClass::Read 0x697F10, FIX SessionOptionsNoMode)
// (wave 24u). Included, it lends one before main runs, in both builds, when
// the list is empty. Its slots answer the simplest values.
#pragma once

#include "mpgamemode/mpgamemodeclass.h"

namespace W24uMode {

struct Mode : MPGameModeClass
{
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	int RandomAICountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
};

inline bool Lend_Mode()
{
	if (MPGameModeClass::ModeList()->Count == 0) {
		static Mode mode;
		MPGameModeClass::ModeList()->AddItem(&mode);
	}
	return true;
}

} // namespace W24uMode

// Internal linkage, so each test that includes this runs it before main (an
// inline variable nothing reads need not be initialized at all).
namespace {
[[maybe_unused]] bool const W24uModeLent = W24uMode::Lend_Mode();
} // namespace
