// The house's logic for one frame (HouseClass::Update, wave 18a,
// foundation pass) on the wave 10a world (16 x 16 cells, MapRect 0, 0, 4,
// 11, the scenario's generator seeded 1234, frame 100). Two houses of one
// country: "house" (ArrayIndex 1, a computer house) and "player"
// (ArrayIndex 0, HouseClass::CurrentPlayer). Quiet() puts a house in a
// state where nothing of Update shows: every timer Update waits on
// running for 1,000 frames, the blackout timers stopped, defeated (no
// defeat check), production state 3 (none), one building. Each case then
// sets what it looks at. The unconverted callees are pending seams with
// recording handlers; the outside AI is a probe; the infantry and aircraft
// picks, the think and the team suggestion (converted, wave 18b) are seen
// by their draws, the
// building pick (converted, wave 18b) by the building it chooses. Expected values by hand
// from the disassembly; the generator cases compare with copies of the
// generators drawn the same way. Not covered here: the tags' event 8 (a
// tag needs its trigger), the superweapons' cameos, the AI's new teams
// themselves (the list comes back empty) and the tech tree's buildings.
// VERIFIES 0x4F8440
#include "w10a_world.h"
#include "w15a_ownedfont.h"

#include "bitfont/bitfont.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/mainloop.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "team/teamtypeclass.h"
#include "text/stringtable.h"
#include "types/tiberiumclass.h"
#include "ui/textlabelclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

HouseTypeClass * Country = nullptr;
HouseClass * house = nullptr;
HouseClass * player = nullptr;

void Running(CDTimerClass & timer, int frames = 1000)
{
	timer.StartTime = Unsorted::CurrentFrame;
	timer.TimeLeft = frames;
}

void Stopped(CDTimerClass & timer)
{
	timer.StartTime = -1;
	timer.TimeLeft = 0;
}

bool Is(CDTimerClass const & timer, int start, int left)
{
	return timer.StartTime == start && timer.TimeLeft == left;
}

void Quiet(HouseClass & h)
{
	h.IsHumanPlayer = false;
	h.IsInPlayerControl = false;
	h.Defeated = true;
	h.IsWinner = h.IsLoser = h.IsGameOver = false;
	h.RecheckPower = h.RecheckRadar = h.RecheckTechTree = false;
	h.Repairing = h.IsToLook = h.IsBuiltSomething = false;
	h.AutoBaseBuilding = h.Production = h.AutocreateAllowed = false;
	h.IQLevel2 = 0;
	h.AllowWinBlocks = 0;
	h.PowerOutput = h.PowerDrain = 0;
	h.OwnedBuildings = 1;
	h.Balance = 1000;
	h.TotalStorage = 0;
	h.NumShipyards = h.NumConYards = h.NumWarFactories = h.NumBarracks = 0;
	h.AIState_1E4 = 3;
	h.AIDifficulty = 1;
	h.ProducingBuildingTypeIndex = -1;
	h.ProducingUnitTypeIndex = 0; // the vehicle pick (converted) then answers at once
	h.ProducingInfantryTypeIndex = -1;
	h.ProducingAircraftTypeIndex = -1;
	h.AIGeneral = nullptr;
	h.OurFlagCoords = CellStruct{0, 0};
	h.OurFlagCarrier = nullptr;
	Stopped(h.PowerBlackoutTimer);
	Stopped(h.RadarBlackoutTimer);
	Running(h.BorrowedTime);
	Running(h.TeamDelayTimer);
	Running(h.AITimer);
	Running(h.TriggerDelayTimer);
	Running(h.SpeakMaxedDelayTimer);
	Running(h.SpeakPowerDelayTimer);
	Running(h.RepairTimer);
}

void Campaign()
{
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPGameMode = nullptr;
	SessionClass::Instance.Config.ShortGame = false;
	Unsorted::CurrentFrame = 100;
}

// A game mode whose slots 1 and 2 answer as told.
struct Mode : MPGameModeClass
{
	Mode(bool first, bool second) : First(first), Second(second) {}
	bool vt_entry_04() override { return First; }
	bool vt_entry_08() override { return Second; }
	int FirstValidMapIndex() override { return 0; }
	void PopulateTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void DrawTeamDropdown(void *, DynamicVectorClass<MPTeam *> *, MPTeam *) override {}
	void PopulateTeamDropdownForPlayer(void *, int) override {}
	int RandomHumanCountryIndex() override { return 0; }
	bool StartingPositionsToHouseBaseCells(char) override { return false; }
	bool StartingPositionsToHouseBaseCells2(bool) override { return false; }
	bool AllyTeams() override { return false; }
	void CreateMPTeams(DynamicVectorClass<MPTeam *> *) override {}
	bool SpawnBaseUnits(HouseClass *, unsigned) override { return false; }
	bool GenerateStartingUnits(HouseClass *, int &) override { return false; }
	bool First;
	bool Second;
};

// ---- the blackout timers, the anger, the outside AI, the auto base ------

void TestRecheck()
{
	// The radar blackout's last frame (started at 90 for 11: 1 left).
	Campaign();
	Quiet(*house);
	house->PowerOutput = 7;
	house->RadarBlackoutTimer.StartTime = 90;
	house->RadarBlackoutTimer.TimeLeft = 11;
	house->Update();
	Check("recheck: the radar timer stopped at 0 now", Is(house->RadarBlackoutTimer, 100, 0));
	Check("recheck: the radar rechecked (UpdateSpySat clears the flag)", !house->RecheckRadar);
	Check("recheck: the power not counted again", house->PowerOutput == 7);

	// The power blackout's: the power counted again (no buildings: 0).
	Quiet(*house);
	house->PowerOutput = 7;
	house->PowerBlackoutTimer.StartTime = 90;
	house->PowerBlackoutTimer.TimeLeft = 11;
	house->Update();
	Check("recheck: the power timer stopped at 0 now", Is(house->PowerBlackoutTimer, 100, 0));
	Check("recheck: the power counted again", house->PowerOutput == 0 && !house->RecheckPower && !house->RecheckRadar);

	// Two frames left: nothing.
	Quiet(*house);
	house->PowerOutput = 7;
	house->PowerBlackoutTimer.StartTime = 90;
	house->PowerBlackoutTimer.TimeLeft = 12;
	house->Update();
	Check("recheck: two frames left, nothing", Is(house->PowerBlackoutTimer, 90, 12) && house->PowerOutput == 7);
	Stopped(house->PowerBlackoutTimer);
}

void TestAnger()
{
	Campaign();
	Quiet(*house);
	house->AngerNodes.AddItem(AngerStruct{player, 5});
	house->AngerNodes.AddItem(AngerStruct{house, 1});
	house->AngerNodes.AddItem(AngerStruct{nullptr, 0});
	house->Update();
	Check("anger: frame 100, cooled by one, not below 1", house->AngerNodes.Items[0].AngerLevel == 4
		&& house->AngerNodes.Items[1].AngerLevel == 1 && house->AngerNodes.Items[2].AngerLevel == 0);
	Unsorted::CurrentFrame = 101;
	Running(house->TeamDelayTimer);
	house->Update();
	Check("anger: frame 101, kept", house->AngerNodes.Items[0].AngerLevel == 4);
	Unsorted::CurrentFrame = -300;
	Quiet(*house);
	house->Update();
	Check("anger: frame -300 (a signed remainder of 0)", house->AngerNodes.Items[0].AngerLevel == 3);
	Unsorted::CurrentFrame = 100;
	house->AngerNodes.Clear();
}

struct OutsideAI : IAIHouse
{
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const &, void ** out) override
	{
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	void OPENYR_SYSTEM_CALL Link_House(void *) const override { ++Links; }
	void OPENYR_SYSTEM_CALL AI(int * result) override
	{
		++Calls;
		Zeroed = *result == 0;
	}
	int Calls = 0;
	mutable int Links = 0;
	bool Zeroed = false;
};

void TestOutsideAI()
{
	Campaign();
	Quiet(*house);
	OutsideAI ai;
	house->AIGeneral = &ai;
	house->Update();
	Check("outside AI: its AI slot, with a zeroed int", ai.Calls == 1 && ai.Zeroed && ai.Links == 0);
	house->AIGeneral = nullptr;
}

void TestAutoBase()
{
	Campaign();
	Quiet(*house);
	house->IQLevel2 = 5; // the rules' IQProduction (5)
	house->Update();
	Check("auto base: a computer house at the production IQ", house->AutoBaseBuilding && house->Production
		&& house->AutocreateAllowed);
	Quiet(*house);
	house->IQLevel2 = 4;
	house->Update();
	Check("auto base: below it, nothing", !house->AutoBaseBuilding && !house->Production && !house->AutocreateAllowed);
	Quiet(*house);
	house->AutoBaseBuilding = true;
	house->Update();
	Check("auto base: already building, the rest set", house->Production && house->AutocreateAllowed);
	Quiet(*house);
	house->IQLevel2 = 5;
	house->IsInPlayerControl = true; // a human's in a campaign
	house->Update();
	Check("auto base: not for a human", !house->AutoBaseBuilding && !house->Production);
}

// ---- the end of the game ---------------------------------------------------

void Verdict()
{
	Game::PlayerWon = false;
	Game::PlayerLost = false;
}

// Update `who` with IsWinner (or IsLoser) set and BorrowedTime run out;
// answers 'w', 'l' or '-'.
char Ended(HouseClass & who, bool winner)
{
	Quiet(who);
	Verdict();
	Stopped(who.BorrowedTime);
	(winner ? who.IsWinner : who.IsLoser) = true;
	who.Update();
	char const answer = Game::PlayerWon ? (Game::PlayerLost ? '2' : 'w') : (Game::PlayerLost ? 'l' : '-');
	Verdict();
	return answer;
}

void TestEndGame()
{
	Campaign();
	Check("win: campaign, a computer house: the player lost", Ended(*house, true) == 'l' && !house->IsWinner);
	Quiet(*house);
	Stopped(house->BorrowedTime);
	house->IsWinner = true;
	house->IsInPlayerControl = true;
	house->Update();
	Check("win: campaign, the human's house: won", Game::PlayerWon && !Game::PlayerLost && !house->IsWinner);
	Verdict();

	// AllowWinBlocks holds a campaign's win; BorrowedTime running holds any.
	Quiet(*house);
	Stopped(house->BorrowedTime);
	house->IsWinner = true;
	house->AllowWinBlocks = 1;
	house->Update();
	Check("win: campaign, blocked", !Game::PlayerWon && !Game::PlayerLost && house->IsWinner);
	Quiet(*house);
	house->IsWinner = true;
	house->Update();
	Check("win: time left, nothing", !Game::PlayerWon && !Game::PlayerLost && house->IsWinner);

	// Multiplayer.
	SessionClass::Instance.GameMode = 3;
	Check("win: multiplayer, the player's house", Ended(*player, true) == 'w');
	Check("win: multiplayer, another house without a mode: lost", Ended(*house, true) == 'l');
	Mode both(true, true);
	Mode firstOnly(true, false);
	SessionClass::Instance.MPGameMode = &both;
	Quiet(*house);
	Verdict();
	Stopped(house->BorrowedTime);
	house->IsWinner = true;
	house->IsHumanPlayer = true;
	house->Update();
	Check("win: mode 3, both slots, a human's house: won", Game::PlayerWon && !Game::PlayerLost);
	Check("win: mode 3, both slots, a computer house: lost", Ended(*house, true) == 'l');
	SessionClass::Instance.MPGameMode = &firstOnly;
	Quiet(*house);
	Verdict();
	Stopped(house->BorrowedTime);
	house->IsWinner = true;
	house->IsHumanPlayer = true;
	house->AllowWinBlocks = 1; // read in a campaign only
	house->Update();
	Check("win: slot 2 says no: lost", Game::PlayerLost && !Game::PlayerWon && !house->IsWinner);
	SessionClass::Instance.GameMode = 5; // skirmish: not mode 3 or 4
	SessionClass::Instance.MPGameMode = &both;
	Quiet(*house);
	Verdict();
	Stopped(house->BorrowedTime);
	house->IsWinner = true;
	house->IsHumanPlayer = true;
	house->Update();
	Check("win: skirmish, a human's house that is not the player's: lost", Game::PlayerLost && !Game::PlayerWon);
	Verdict();

	// The loser's flag is not cleared.
	Campaign();
	Quiet(*house);
	Stopped(house->BorrowedTime);
	house->IsLoser = true;
	house->IsInPlayerControl = true;
	house->Update();
	Check("lose: campaign, the human's house: lost, the flag kept", Game::PlayerLost && !Game::PlayerWon
		&& house->IsLoser);
	Verdict();
	Check("lose: campaign, a computer house: won", Ended(*house, false) == 'w');
	SessionClass::Instance.GameMode = 3;
	Check("lose: multiplayer, the player's house: lost", Ended(*player, false) == 'l');
	Check("lose: multiplayer, another house: won", Ended(*house, false) == 'w');

	// Game over: the flag cleared (DestroyAll finds nothing here).
	Campaign();
	Quiet(*house);
	Stopped(house->BorrowedTime);
	house->IsGameOver = true;
	house->Update();
	Check("game over: cleared", !house->IsGameOver && !Game::PlayerWon && !Game::PlayerLost);
	Quiet(*house);
	house->IsGameOver = true;
	house->Update();
	Check("game over: time left, kept", house->IsGameOver);
	house->IsGameOver = false;
}

void TestPowerClamp()
{
	Campaign();
	Quiet(*house);
	house->PowerOutput = -5;
	house->PowerDrain = 3;
	house->Update();
	Check("power: a negative output to 0", house->PowerOutput == 0 && house->PowerDrain == 3);
	house->PowerOutput = 4;
	house->PowerDrain = -1;
	house->Update();
	Check("power: a negative drain to 0", house->PowerOutput == 4 && house->PowerDrain == 0);
}

// ---- the random burn ---------------------------------------------------------

// Whether two generators give the same next draws.
bool SameGenerator(Randomizer a, Randomizer b)
{
	for (int i = 0; i < 4; ++i) {
		if (a.Random() != b.Random()) {
			return false;
		}
	}
	return true;
}

// A seed whose first 0 .. 2 draw is (zero) or is not (!zero) 0.
unsigned SeedDrawing(bool zero)
{
	for (unsigned seed = 1;; ++seed) {
		Randomizer probe(seed);
		if ((probe.RandomRanged(0, 2) == 0) == zero) {
			return seed;
		}
	}
}

// Update the player in game mode `mode` with the game-wide generator
// seeded `seed`; whether the scenario's generator moved one 0 .. 2 draw
// and the game-wide one exactly `globalDraws` (1: one 0 .. 2; 2: a 0 .. 1
// pick and one 0 .. 2).
struct Burn
{
	bool ScenarioMoved;
	bool ScenarioKept;
	bool GlobalAsExpected;
};

Burn Burned(unsigned seed, int globalDraws)
{
	Quiet(*player);
	Randomizer::Global = Randomizer(seed);
	Randomizer expected(seed);
	if (globalDraws == 2) {
		expected.RandomRanged(0, 1);
	}
	if (globalDraws >= 1) {
		expected.RandomRanged(0, 2);
	}
	Randomizer const scenarioBefore = ScenarioClass::Instance->Random;
	Randomizer scenarioMoved = scenarioBefore;
	scenarioMoved.RandomRanged(0, 2);
	player->Update();
	Burn burn;
	burn.ScenarioMoved = SameGenerator(ScenarioClass::Instance->Random, scenarioMoved);
	burn.ScenarioKept = SameGenerator(ScenarioClass::Instance->Random, scenarioBefore);
	burn.GlobalAsExpected = SameGenerator(Randomizer::Global, expected);
	ScenarioClass::Instance->Random = Randomizer(1234u);
	return burn;
}

void TestRandomBurn()
{
	Campaign();
	SessionClass::Instance.GameMode = 3;
	Mode noFirst(false, false);
	SessionClass::Instance.MPGameMode = &noFirst;
	unsigned const zero = SeedDrawing(true);
	unsigned const other = SeedDrawing(false);
	// Corner 1: (Width 4) x 512 + 0x160D = cell (13, 15).
	CellClass & corner = world.At(13, 15);
	int const savedCounter = corner.ShroudCounter;
	corner.ShroudCounter = 1;
	corner.AltFlags = 0;
	HouseClass::BurnCornerPicked = true;
	HouseClass::BurnCorner = 1;

	Burn burn = Burned(zero, 1);
	Check("burn: the corner shrouded once, the scenario's generator kept", burn.ScenarioKept && burn.GlobalAsExpected);
	corner.ShroudCounter = 0;
	burn = Burned(zero, 1);
	Check("burn: the corner revealed, one draw burnt", burn.ScenarioMoved && burn.GlobalAsExpected);
	corner.ShroudCounter = 1;
	corner.AltFlags = static_cast<unsigned>(AltCellFlag::Mapped);
	burn = Burned(zero, 1);
	Check("burn: the corner mapped, one draw burnt", burn.ScenarioMoved && burn.GlobalAsExpected);
	corner.AltFlags = static_cast<unsigned>(AltCellFlag::NoFog);
	burn = Burned(zero, 1);
	Check("burn: the corner fog-free, one draw burnt", burn.ScenarioMoved && burn.GlobalAsExpected);
	burn = Burned(other, 1);
	Check("burn: the game-wide draw not 0, nothing burnt", burn.ScenarioKept && burn.GlobalAsExpected);

	// Corner 0: (Height 11 + Width 4) x 512 + 11 - 0x1DF3 = 24, cell (24, 0),
	// which the world does not have.
	HouseClass::BurnCorner = 0;
	burn = Burned(zero, 1);
	Check("burn: corner 0, no cell there", burn.ScenarioKept && burn.GlobalAsExpected);

	// The first time the corner is picked by the game-wide generator.
	HouseClass::BurnCornerPicked = false;
	burn = Burned(zero, 2);
	Randomizer pick(zero);
	int const picked = pick.RandomRanged(0, 1);
	Check("burn: the corner picked once", HouseClass::BurnCornerPicked && HouseClass::BurnCorner == picked
		&& burn.GlobalAsExpected);

	// Not for another house, a mode whose slot 1 says yes, a skirmish.
	HouseClass::BurnCornerPicked = true;
	HouseClass::BurnCorner = 1;
	corner.AltFlags = 0;
	corner.ShroudCounter = 0;
	Randomizer::Global = Randomizer(zero);
	Quiet(*house);
	house->Update();
	Check("burn: another house, nothing drawn", SameGenerator(Randomizer::Global, Randomizer(zero)));
	Mode yesFirst(true, false);
	SessionClass::Instance.MPGameMode = &yesFirst;
	burn = Burned(zero, 0);
	Check("burn: slot 1 says yes, nothing", burn.ScenarioKept && burn.GlobalAsExpected);
	SessionClass::Instance.MPGameMode = &noFirst;
	SessionClass::Instance.GameMode = 5;
	burn = Burned(zero, 0);
	Check("burn: a skirmish, nothing", burn.ScenarioKept && burn.GlobalAsExpected);
	SessionClass::Instance.GameMode = 4;
	burn = Burned(zero, 1);
	Check("burn: mode 4 too", burn.ScenarioMoved && burn.GlobalAsExpected);

	corner.ShroudCounter = savedCounter;
	corner.AltFlags = 0;
	Campaign();
}

// ---- the flag's home cell ------------------------------------------------------

// An object of the techno kind (the flag only) that records its scatter
// and damage and goes into limbo after `LimboAfter` hits (never at 0).
class FlagSitter : public FakeObject
{
public:
	FlagSitter()
	{
		AbstractFlags = static_cast<unsigned char>(AbstractFlags | static_cast<unsigned char>(AbstractFlag::Techno));
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatterRight = coords.X == 0 && coords.Y == 0 && coords.Z == 0 && ignoreMission && ignoreDestination;
	}
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		++Hits;
		HitRight = HitRight && *damage == Health && distance == 0 && warhead == RulesClass::Instance->C4Warhead
			&& attacker == nullptr && ignoreDefenses && !preventPassengerEscape && attackingHouse == nullptr;
		if (LimboAfter != 0 && Hits >= LimboAfter) {
			InLimbo = true;
		}
		return DamageState::Unaffected;
	}
	int Scatters = 0;
	bool ScatterRight = false;
	int Hits = 0;
	bool HitRight = true;
	int LimboAfter = 0;
};

void TestFlagCell()
{
	Campaign();
	static unsigned char warhead[16];
	WarheadTypeClass * const savedWarhead = world.Rules.C4Warhead;
	world.Rules.C4Warhead = reinterpret_cast<WarheadTypeClass *>(warhead); // compared only
	CellClass & cell = world.At(5, 5);

	FlagSitter sitter;
	sitter.Health = 40;
	sitter.InLimbo = false;
	sitter.LimboAfter = 2;
	cell.FirstObject = &sitter;
	Unsorted::CurrentFrame = 105;
	Quiet(*house);
	house->OurFlagCoords = CellStruct{5, 5};
	house->Update();
	Check("flag: scattered from the zero place", sitter.Scatters == 1 && sitter.ScatterRight);
	Check("flag: its health as C4 damage until gone", sitter.Hits == 2 && sitter.HitRight);

	FlagSitter stubborn;
	stubborn.Health = 10;
	stubborn.InLimbo = false;
	cell.FirstObject = &stubborn;
	Quiet(*house);
	house->OurFlagCoords = CellStruct{5, 5};
	house->Update();
	Check("flag: five tries at most", stubborn.Scatters == 1 && stubborn.Hits == 5 && stubborn.HitRight);

	FlagSitter left;
	left.InLimbo = false;
	cell.FirstObject = &left;
	Unsorted::CurrentFrame = 106;
	Quiet(*house);
	house->OurFlagCoords = CellStruct{5, 5};
	house->Update();
	Check("flag: frame 106, nothing", left.Scatters == 0 && left.Hits == 0);
	Unsorted::CurrentFrame = 105;
	Quiet(*house);
	house->Update();
	Check("flag: no home cell, nothing", left.Scatters == 0 && left.Hits == 0);

	cell.FirstObject = nullptr;
	world.Rules.C4Warhead = savedWarhead;
	Campaign();
}

// ---- the AI's teams and think timer ------------------------------------------

void TestTeams()
{
	Campaign();
	// TeamTypeClass::SuggestedTeams (converted by the upper range, wave
	// 18b) is seen by its first draw: a 1 .. 100 roll of the scenario's
	// generator against RatioAITriggerTeam; with no teams and no AI
	// triggers it suggests none.
	Quiet(*house);
	Stopped(house->TeamDelayTimer);
	house->AIDifficulty = 1;
	Randomizer suggested = ScenarioClass::Instance->Random;
	suggested.RandomRanged(1, 100);
	house->Update();
	Check("teams: asked for, the timer at the difficulty's delay",
		SameGenerator(suggested, ScenarioClass::Instance->Random)
		&& Is(house->TeamDelayTimer, 100, 900));
	Quiet(*house);
	Stopped(house->TeamDelayTimer);
	house->IsInPlayerControl = true;
	Randomizer untouched = ScenarioClass::Instance->Random;
	house->Update();
	Check("teams: not for a human", SameGenerator(untouched, ScenarioClass::Instance->Random)
		&& Is(house->TeamDelayTimer, -1, 0));
	Quiet(*house);
	Stopped(house->TeamDelayTimer);
	Country->MultiplayPassive = true;
	untouched = ScenarioClass::Instance->Random;
	house->Update();
	Check("teams: not for a passive country", SameGenerator(untouched, ScenarioClass::Instance->Random));
	Country->MultiplayPassive = false;

	// The think (converted, wave 18b; w18m_houseaithink_test covers it):
	// in a campaign it answers a random 1 .. 7 of the scenario's generator
	// plus 105, and a house attacked at frame 0 (LATime) is in AIMode 3.
	Quiet(*house);
	Stopped(house->AITimer);
	house->AIMode = 0;
	house->LATime = 0;
	Randomizer replay = ScenarioClass::Instance->Random;
	int const answer = replay.RandomRanged(1, 7) + 105;
	house->Update();
	Check("think: the timer at its answer", Is(house->AITimer, 100, answer) && house->AIMode == 3
		&& SameGenerator(replay, ScenarioClass::Instance->Random));
	Quiet(*house);
	Stopped(house->AITimer);
	house->AIMode = 0;
	house->IsInPlayerControl = true;
	Randomizer const before = ScenarioClass::Instance->Random;
	house->Update();
	Check("think: not for a human", Is(house->AITimer, -1, 0) && house->AIMode == 0
		&& SameGenerator(before, ScenarioClass::Instance->Random));
}

// ---- the player's upkeep -------------------------------------------------------

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 4] = {
	4, 0, 0, 0,
	3, 0, 0, 0,
};
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

void Load_Strings()
{
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::Values = new WideChar *[1];
	StringTable::ExtraValues = new char *[1];
	std::strcpy(StringTable::Labels[0].Name, "TXT_LOW_POWER");
	StringTable::Labels[0].NumValues = 1;
	StringTable::Labels[0].FirstValueIndex = 0;
	char16_t const text[] = u"low power";
	StringTable::Values[0] = new WideChar[sizeof text / sizeof text[0]];
	for (std::size_t c = 0; c < sizeof text / sizeof text[0]; ++c) {
		StringTable::Values[0][c] = text[c];
	}
	StringTable::ExtraValues[0] = nullptr;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;
}

int Lines()
{
	int count = 0;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		++count;
	}
	return count;
}

bool FirstLineIs(char16_t const * text)
{
	LinkClass * const label = MessageListClass::Instance.MessageList;
	if (label == nullptr) {
		return false;
	}
	WideChar const * line = static_cast<TextLabelClass *>(label)->Text;
	for (int i = 0;; ++i) {
		if (line[i] != text[i]) {
			return false;
		}
		if (text[i] == 0) {
			return true;
		}
	}
}

void Fresh_List()
{
	MessageListClass::Instance.Init(10, 20, 6, 40, 0, 5, 6, 1, 4, 8, 1000);
}

void TestSellMode()
{
	Campaign();
	DisplayClass & map = DisplayClass::Instance;
	map.CurrentBuildingType = nullptr;
	Quiet(*player);
	player->OwnedBuildings = 0;
	map.SellMode = true;
	map.RepairMode = false;
	player->Update();
	Check("sell mode: no buildings, left", !map.SellMode);
	Quiet(*player);
	map.SellMode = true;
	player->Update();
	Check("sell mode: a building, kept", map.SellMode);
	Quiet(*house);
	house->OwnedBuildings = 0;
	house->Update();
	Check("sell mode: another house's count, kept", map.SellMode);
	map.SellMode = false;
}

void TestMoney()
{
	Campaign();
	GameOptionsClass::Instance.GameSpeed = 3; // SpeakDelay 2.0 x 900 = 1800, x 8 / 4 = 3600
	TabClass & tab = TabClass::Instance;
	Stopped(tab.InsufficientFundsBlinkTimer);

	Quiet(*player);
	Stopped(player->SpeakMaxedDelayTimer);
	player->Balance = 50;
	player->NumConYards = 1;
	player->Update();
	Check("money: low with a yard, the credits blink", Is(tab.InsufficientFundsBlinkTimer, 100, 7));
	Check("money: the wait at SpeakDelay frames at the speed", Is(player->SpeakMaxedDelayTimer, 100, 3600));

	Stopped(tab.InsufficientFundsBlinkTimer);
	Quiet(*player);
	Stopped(player->SpeakMaxedDelayTimer);
	player->Balance = 100;
	player->NumBarracks = 1;
	player->Update();
	Check("money: 100 is enough", Is(tab.InsufficientFundsBlinkTimer, -1, 0) && Is(player->SpeakMaxedDelayTimer, -1, 0));
	Quiet(*player);
	Stopped(player->SpeakMaxedDelayTimer);
	player->Balance = 50;
	player->Update();
	Check("money: no factory, nothing", Is(tab.InsufficientFundsBlinkTimer, -1, 0));
	Quiet(*house);
	Stopped(house->SpeakMaxedDelayTimer);
	house->Balance = 50;
	house->NumShipyards = 1;
	house->Update();
	Check("money: another house, nothing", Is(tab.InsufficientFundsBlinkTimer, -1, 0)
		&& Is(house->SpeakMaxedDelayTimer, -1, 0));

	// The silos: storage less what is held under 30, storage above 50.
	static TiberiumClass * const ore = new TiberiumClass; // kept
	ore->Value = 25;
	TiberiumClass * ores[1] = {ore};
	LentArray<TiberiumClass *> lentOres(TiberiumClass::Array, ores, 1);
	Quiet(*player);
	Stopped(player->SpeakMaxedDelayTimer);
	player->OwnedTiberium.AddAmount(75.0f, 0);
	player->TotalStorage = 100;
	player->Update();
	Check("silos: 25 left of 100, the wait started, no blink", Is(player->SpeakMaxedDelayTimer, 100, 3600)
		&& Is(tab.InsufficientFundsBlinkTimer, -1, 0));
	Quiet(*player);
	Stopped(player->SpeakMaxedDelayTimer);
	player->TotalStorage = 105;
	player->Update();
	Check("silos: 30 left, nothing", Is(player->SpeakMaxedDelayTimer, -1, 0));
	Quiet(*player);
	Stopped(player->SpeakMaxedDelayTimer);
	player->TotalStorage = 50;
	player->Update();
	Check("silos: a storage of 50, nothing", Is(player->SpeakMaxedDelayTimer, -1, 0));
	player->OwnedTiberium = StorageClass{};
	player->TotalStorage = 0;
}

void TestLowPower()
{
	Campaign();
	GameOptionsClass::Instance.GameSpeed = 3;
	static BuildingTypeClass * const yards[3] = {new BuildingTypeClass, new BuildingTypeClass, new BuildingTypeClass}; // kept
	for (int i = 0; i < 3; ++i) {
		yards[i]->ArrayIndex = 10 + i;
		world.Rules.BuildConst.AddItem(yards[i]);
	}
	player->ActiveBuildingTypes.Increment(12); // the third side's yard
	Fresh_List();
	HouseClass::LowPowerSpoken = 0;

	Quiet(*player);
	player->PowerOutput = 50;
	player->PowerDrain = 100;
	player->Update();
	Check("low power: said once", Lines() == 1 && FirstLineIs(u"low power") && HouseClass::LowPowerSpoken == 1);
	Check("low power: the speech wait", Is(player->SpeakPowerDelayTimer, 100, 3600));
	Quiet(*player);
	player->PowerOutput = 50;
	player->PowerDrain = 100;
	player->Update();
	Check("low power: not said again, the wait started again", Lines() == 1 && Is(player->SpeakPowerDelayTimer, 100, 3600));

	// Enough power clears the flag; no output at all is low too.
	Quiet(*player);
	player->PowerOutput = 100;
	player->PowerDrain = 100;
	player->Update();
	Check("low power: enough, the flag cleared", HouseClass::LowPowerSpoken == 0 && Is(player->SpeakPowerDelayTimer, 100, 1000));
	Fresh_List();
	Quiet(*player);
	player->PowerDrain = 10;
	player->Update();
	Check("low power: no output", Lines() == 1 && HouseClass::LowPowerSpoken == 1);

	// No construction yard active: nothing, the flag kept.
	player->ActiveBuildingTypes.Decrement(12);
	Fresh_List();
	Quiet(*player);
	player->PowerOutput = 50;
	player->PowerDrain = 100;
	player->Update();
	Check("low power: no yard, nothing, the flag kept", Lines() == 0 && HouseClass::LowPowerSpoken == 1
		&& Is(player->SpeakPowerDelayTimer, 100, 1000));
	HouseClass::LowPowerSpoken = 0;
	// A list of one yard: the other two entries count none.
	world.Rules.BuildConst.Count = 1;
	player->ActiveBuildingTypes.Increment(10);
	Quiet(*player);
	player->PowerOutput = 50;
	player->PowerDrain = 100;
	player->Update();
	Check("low power: the first side's yard", Lines() == 1 && HouseClass::LowPowerSpoken == 1);
	player->ActiveBuildingTypes.Decrement(10);
	world.Rules.BuildConst.Clear();
	HouseClass::LowPowerSpoken = 0;
	Fresh_List();
}

// ---- the flag carrier, the trigger timer ----------------------------------------

class Carrier : public FakeObject
{
public:
	explicit Carrier(AbstractType kind) : FakeObject(kind) {}
	bool Mark(MarkType mark) override
	{
		Marks.push_back(static_cast<int>(mark));
		return true;
	}
	std::vector<int> Marks;
};

void TestCarrierAndTriggers()
{
	Campaign();
	Carrier vehicle(AbstractType::Unit);
	Carrier soldier(AbstractType::Infantry);
	Quiet(*house);
	house->OurFlagCarrier = &vehicle;
	house->Update();
	Check("carrier: a vehicle redrawn", vehicle.Marks == std::vector<int>{static_cast<int>(MarkType::Change)});
	Quiet(*house);
	house->OurFlagCarrier = &soldier;
	house->Update();
	Check("carrier: anything else not", soldier.Marks.empty());

	Quiet(*house);
	Stopped(house->TriggerDelayTimer);
	house->Update();
	Check("trigger timer: run out, 90 frames again", Is(house->TriggerDelayTimer, 100, 90));
	Quiet(*house);
	house->TriggerDelayTimer.StartTime = 50;
	house->IsBuiltSomething = true;
	house->Update();
	Check("trigger timer: something built, restarted", Is(house->TriggerDelayTimer, 100, 90) && !house->IsBuiltSomething);
	Quiet(*house);
	house->TriggerDelayTimer.StartTime = 50;
	house->Update();
	Check("trigger timer: running, kept", Is(house->TriggerDelayTimer, 50, 1000));
}

// ---- defeat -------------------------------------------------------------------------

// Update the house in a game of mode 3, not defeated, no buildings unless
// told; whether it accepted defeat (AcceptDefeat, converted in wave 18b:
// the house is defeated after the frame and, its country taking part,
// MapIsClear is set; w18m_housedefeat_test covers the rest).
bool Beaten(int buildings = 0)
{
	Quiet(*house);
	house->Defeated = false;
	house->MapIsClear = false;
	house->OwnedBuildings = buildings;
	house->Update();
	return house->Defeated && house->MapIsClear;
}

void TestDefeat()
{
	Campaign();
	// The houses: the human player and a computer rival, not allied, keep
	// the game going whoever else gives up (AcceptDefeat returns before
	// the end of the game).
	static HouseClass * const rival = new HouseClass; // kept
	rival->Type = Country;
	rival->ArrayIndex = 2;
	static HouseClass * houses[3] = {};
	houses[0] = player;
	houses[1] = house;
	houses[2] = rival;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	player->IsHumanPlayer = true;
	bool const playerDefeated = player->Defeated;
	player->Defeated = false;
	player->IsWinner = player->IsLoser = player->IsGameOver = false;
	HouseClass::Observer = house; // no message
	SessionClass::Instance.SawCompletion = false;
	SessionClass::Instance.GameMode = 3;
	// The executable reads BuildRefinery's third entry whatever the list's
	// Count (through null for a list without storage: a fault), so its
	// storage holds three refineries throughout, listed (Count 3) only
	// where the case says so.
	static BuildingTypeClass * const refineries[3] = {new BuildingTypeClass, new BuildingTypeClass, new BuildingTypeClass}; // kept
	for (int i = 0; i < 3; ++i) {
		refineries[i]->ArrayIndex = 20 + i;
		world.Rules.BuildRefinery.AddItem(refineries[i]);
	}
	world.Rules.BuildRefinery.Count = 0;
	Check("defeat: nothing left", Beaten());
	Check("defeat: a building left", !Beaten(1));
	house->ActiveInfantryTypes.Increment(4);
	Check("defeat: a soldier left", !Beaten());
	house->ActiveInfantryTypes.Decrement(4);
	house->ActiveAircraftTypes.Increment(0);
	Check("defeat: an aircraft left", !Beaten());
	house->ActiveAircraftTypes.Decrement(0);

	// The third BuildRefinery counts while active.
	world.Rules.BuildRefinery.Count = 3;
	house->ActiveBuildingTypes.Increment(22);
	Check("defeat: the third refinery left", !Beaten());
	house->ActiveBuildingTypes.Decrement(22);
	house->ActiveBuildingTypes.Increment(21);
	Check("defeat: the second does not count", Beaten());
	house->ActiveBuildingTypes.Decrement(21);
	world.Rules.BuildRefinery.Count = 0;

	// A short game: buildings and the three construction vehicles owned.
	static UnitTypeClass * const mcvs[3] = {new UnitTypeClass, new UnitTypeClass, new UnitTypeClass}; // kept
	for (int i = 0; i < 3; ++i) {
		mcvs[i]->ArrayIndex = 30 + i;
		world.Rules.BaseUnit.AddItem(mcvs[i]);
	}
	SessionClass::Instance.Config.ShortGame = true;
	house->ActiveUnitTypes.Increment(5);
	Check("short game: units do not count", Beaten());
	house->ActiveUnitTypes.Decrement(5);
	house->OwnedUnitTypes.Increment(31);
	Check("short game: a construction vehicle left", !Beaten());
	house->OwnedUnitTypes.Decrement(31);
	Check("short game: a building left", !Beaten(1));
	// Library Alpha 2 (RockPatch 1.05): a fourth entry counts.
	static UnitTypeClass * const fourth = new UnitTypeClass; // kept
	fourth->ArrayIndex = 33;
	world.Rules.BaseUnit.AddItem(fourth);
	house->OwnedUnitTypes.Increment(33);
	Check("short game: a fourth construction vehicle does not count", Beaten());
	Library::Select(Library::Id::Alpha2);
	Check("alpha2 short game: a fourth construction vehicle left", !Beaten());
	Library::Clear();
	house->OwnedUnitTypes.Decrement(33);
	world.Rules.BaseUnit.Count = 1;
	Check("short game: a list of one, nothing left", Beaten());
	world.Rules.BaseUnit.Clear();
	SessionClass::Instance.Config.ShortGame = false;

	// Not in a campaign, at frame 0, for a passive country or a defeated house.
	SessionClass::Instance.GameMode = 0;
	Check("defeat: campaign, nothing", !Beaten());
	SessionClass::Instance.GameMode = 3;
	Unsorted::CurrentFrame = 0;
	Check("defeat: frame 0, nothing", !Beaten());
	Unsorted::CurrentFrame = 100;
	Country->MultiplayPassive = true;
	Check("defeat: passive country, nothing", !Beaten() && !house->Defeated);
	Country->MultiplayPassive = false;
	Quiet(*house);
	house->MapIsClear = false;
	house->OwnedBuildings = 0;
	house->Update();
	Check("defeat: defeated already, nothing", !house->MapIsClear);
	Check("defeat: the game went on", !SessionClass::Instance.SawCompletion && !player->IsWinner && !player->IsLoser);
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::Observer = nullptr;
	player->IsHumanPlayer = false;
	player->Defeated = playerDefeated;
	world.Rules.BuildRefinery.Clear();
	Campaign();
}

// ---- production ------------------------------------------------------------------------

// The scenario's generator when Update began.
Randomizer ProductionStart(1u);

// The 0 .. 0x7FFFFFFE draws between `from` and the scenario's generator
// now (-1: not reached within 8). The infantry and aircraft picks
// (converted, wave 18b) each draw exactly one while nothing is chosen and
// no team wants anything (w18m_houseaipicks_test covers the rest).
int DrawsSince(Randomizer const & from)
{
	Randomizer probe = from;
	for (int n = 0; n <= 8; ++n) {
		if (SameGenerator(probe, ScenarioClass::Instance->Random)) {
			return n;
		}
		probe.RandomRanged(0, 0x7FFFFFFE);
	}
	return -1;
}

// What Update made of production: "b" when the building pick (converted,
// wave 18b) chose the plan's one node (the building being made became its
// type, 0), then "p" for each pick's draw (the infantry and the aircraft
// pick; the vehicle pick answers at once, Quiet chose a vehicle). The
// building pick draws nothing on this plan, so where it ran among the
// draws no longer shows; "b" comes first.
std::string Produced(HouseClass & who)
{
	ProductionStart = ScenarioClass::Instance->Random;
	int const before = who.ProducingBuildingTypeIndex;
	who.Update();
	int const total = DrawsSince(ProductionStart);
	if (total < 0) {
		return "?";
	}
	bool const picked = before == -1 && who.ProducingBuildingTypeIndex == 0;
	return std::string(picked ? "b" : "") + std::string(static_cast<std::size_t>(total), 'p');
}

void TestProduction()
{
	Campaign();
	// The building pick's plan: one node of the plant (type 0, no cell,
	// no drain), and a construction yard (only counted, never read).
	static BuildingTypeClass * const plant = new BuildingTypeClass; // kept
	BuildingTypeClass * buildingTypes[1] = {plant};
	LentArray<BuildingTypeClass *> lentBuildings(BuildingTypeClass::Array, buildingTypes, 1);
	static int yardStandIn = 0;
	house->ConYards.AddItem(reinterpret_cast<BuildingClass *>(&yardStandIn));
	house->Base.BaseNodes.AddItem(BaseNodeClass{0, CellStruct{0, 0}, false, 0});
	// No team wants members: the infantry and aircraft picks draw once,
	// then (0 percent) keep their -1.
	for (int i = 0; i < 3; ++i) {
		world.Rules.FillEarliestTeamProbability.AddItem(0);
	}
	Unsorted::CurrentFrame = 104;

	Quiet(*house);
	house->AIState_1E4 = 1;
	Check("production: campaign, every pick", Produced(*house) == "bpp");
	SessionClass::Instance.GameMode = 3;
	Quiet(*house);
	house->AIState_1E4 = 0;
	Check("production: state 0, every pick", Produced(*house) == "bpp");
	Quiet(*house);
	house->AIState_1E4 = 1;
	Check("production: state 1, no building being made: every pick", Produced(*house) == "bpp");
	// The building being made stays (the pick returns at once).
	Quiet(*house);
	house->AIState_1E4 = 1;
	house->ProducingBuildingTypeIndex = 0;
	Check("production: state 1, a building without a factory: every pick", Produced(*house) == "pp");
	Quiet(*house);
	house->AIState_1E4 = 3;
	Check("production: state 3, nothing", Produced(*house).empty());

	// State 2: the country's harvester (its bit: the country's index 0).
	std::strcpy(Country->ID, "Testland");
	std::strcpy(Country->ParentCountry, "Testland");
	Country->ArrayIndex = 0;
	HouseTypeClass * countries[1] = {Country};
	LentArray<HouseTypeClass *> lentCountries(HouseTypeClass::Array, countries, 1);
	static UnitTypeClass * const harvester = new UnitTypeClass; // kept
	harvester->ArrayIndex = 0;
	harvester->OwnerFlags = 1;
	UnitTypeClass * unitTypes[1] = {harvester};
	LentArray<UnitTypeClass *> lentUnits(UnitTypeClass::Array, unitTypes, 1);
	world.Rules.HarvesterUnit.AddItem(harvester);
	Quiet(*house);
	house->AIState_1E4 = 2;
	Check("production: state 2, a harvester being made, no factory: the buildings only", Produced(*house) == "b");
	harvester->OwnerFlags = 2;
	Quiet(*house);
	house->AIState_1E4 = 2;
	Check("production: state 2, no harvester of the country: every pick", Produced(*house) == "bpp");
	harvester->OwnerFlags = 1;
	harvester->ArrayIndex = 5; // the type being made (index 0) is not the harvester
	Quiet(*house);
	house->AIState_1E4 = 2;
	Check("production: state 2, another vehicle being made", Produced(*house) == "bpp");
	harvester->ArrayIndex = 0;
	world.Rules.HarvesterUnit.Clear();

	// Not for a human, a passive country, or off the 8th frame.
	Quiet(*house);
	house->AIState_1E4 = 0;
	house->IsHumanPlayer = true;
	Check("production: not for a human", Produced(*house).empty());
	Quiet(*house);
	house->AIState_1E4 = 0;
	Country->MultiplayPassive = true;
	Check("production: not for a passive country", Produced(*house).empty());
	Country->MultiplayPassive = false;
	Unsorted::CurrentFrame = 100;
	Quiet(*house);
	house->AIState_1E4 = 0;
	Check("production: frame 100, nothing", Produced(*house).empty());
	Quiet(*house);
	house->AIState_1E4 = 0;
	house->ProducingInfantryTypeIndex = 2;
	house->ProducingAircraftTypeIndex = 3;
	Unsorted::CurrentFrame = 104;
	Check("production: infantry and aircraft chosen, no draw", Produced(*house) == "b"
		&& house->ProducingInfantryTypeIndex == 2 && house->ProducingAircraftTypeIndex == 3);
	Quiet(*house);
	house->AIState_1E4 = 0;
	house->ProducingAircraftTypeIndex = 3;
	Check("production: the infantry pick only", Produced(*house) == "bp" && house->ProducingInfantryTypeIndex == -1);
	world.Rules.FillEarliestTeamProbability.Clear();
	house->ConYards.Clear();
	house->Base.BaseNodes.Clear();
	Campaign();
}

// ---- the tech tree, Repairing, IsToLook ------------------------------------------------

void TestTail()
{
	Campaign();
	Quiet(*house);
	house->RecheckTechTree = true;
	house->Update();
	Check("tech tree: another house's recheck done", !house->RecheckTechTree);
	Quiet(*player);
	player->RecheckTechTree = true;
	player->Update();
	Check("tech tree: the player's recheck done", !player->RecheckTechTree);

	Quiet(*house);
	house->Repairing = true;
	Stopped(house->RepairTimer);
	house->Update();
	Check("repairing: the timer run out, cleared", !house->Repairing);
	Quiet(*house);
	house->Repairing = true;
	house->Update();
	Check("repairing: running, kept", house->Repairing);
	house->Repairing = false;

	Quiet(*player);
	player->IsToLook = true;
	player->Update();
	Check("to look: the player's, cleared", !player->IsToLook);
	Quiet(*house);
	house->IsToLook = true;
	house->Update();
	Check("to look: another house's, kept", house->IsToLook);
	house->IsToLook = false;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	static BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	Load_Strings();
	for (int difficulty = 0; difficulty < 3; ++difficulty) {
		theWorld.Rules.TeamDelays.AddItem(600 + 300 * difficulty);
	}
	Country = new HouseTypeClass; // kept: its destructor would need the rules' lists
	house = new HouseClass;       // kept, as the executable's houses
	player = new HouseClass;
	house->Type = Country;
	player->Type = Country;
	house->ArrayIndex = 1;
	player->ArrayIndex = 0;
	HouseClass::CurrentPlayer = player;

	TestRecheck();
	TestAnger();
	TestOutsideAI();
	TestAutoBase();
	TestEndGame();
	TestPowerClamp();
	TestRandomBurn();
	TestFlagCell();
	TestTeams();
	TestSellMode();
	TestMoney();
	TestLowPower();
	TestCarrierAndTriggers();
	TestDefeat();
	TestProduction();
	TestTail();

	MessageListClass::Instance.Init(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
	BitFont::Instance = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
