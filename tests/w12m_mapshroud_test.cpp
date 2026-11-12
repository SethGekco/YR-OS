// MapClass: the two whole-map shroud passes the team script steps, the
// defeat and the Megawealth mode call (wave 12b, middle range).
// VERIFIES 0x577BB0 (MapClass::ResetShroud (?))
// VERIFIES 0x577F30 (MapClass::ClearShroud (?))
// VERIFIES 0x5C9430 (MPMegawealthClass::vt_entry_8C)
//
// Expected values by hand from the disassembly; the cells the map's cell
// walk visits on the 16 x 16 test map come from the small Python model
// w11m_map_test.cpp names (84 cells, Walked below). The display's slot 39
// (DisplayClass::MapCellVisibility 0x4AA050, converted in wave 13a) maps
// each cell: a cell counts as mapped once its Mapped bit is set, and a
// vehicle standing in a mapped cell is discovered by the house the cell is
// mapped for (MapClass::RevealCheck), which shows that house.
#include "w10a_world.h"

#include "display/displayclass.h"
#include "housetype/housetypeclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "session/sessionclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

unsigned const MappedNoFog = static_cast<unsigned>(AltCellFlag::Mapped) | static_cast<unsigned>(AltCellFlag::NoFog);
unsigned const Revealed = static_cast<unsigned>(CellFlag::CenterRevealed) | static_cast<unsigned>(CellFlag::EdgeRevealed);

// The cells the map's cell walk visits (see w11m_map_test.cpp, Walked).
bool Walked(int x, int y)
{
	return x + y > 4 && x + y <= 28 && x - y < 4 && y - x < 4;
}

// Two houses on the list, the first the player.
struct Houses
{
	Houses()
	{
		player.Type = &country;
		other.Type = &country;
		player.ArrayIndex = 0;
		other.ArrayIndex = 1;
		items[0] = &player;
		items[1] = &other;
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = items;
		HouseClass::ArrayCount = 2;
		HouseClass::CurrentPlayer = &player;
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass country;
	HouseClass player;
	HouseClass other;
	HouseClass * items[2];
	HouseClass ** SavedItems;
	int SavedCount;
};

// Every cell seen and mapped, with counters ResetShroud must not touch.
void AllSeen()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.ShroudCounter = 3;
			cell.GapsCoveringThisCell = 2;
			cell.AltFlags = MappedNoFog | 0x1u;
			cell.Flags = Revealed | 0x40u;
		}
	}
}

bool IsSeen(CellClass const & cell)
{
	return cell.ShroudCounter == 3 && cell.GapsCoveringThisCell == 2 && cell.AltFlags == (MappedNoFog | 0x1u)
		&& cell.Flags == (Revealed | 0x40u);
}

bool IsForgotten(CellClass const & cell)
{
	return cell.ShroudCounter == 3 && cell.GapsCoveringThisCell == 2 && cell.AltFlags == 0x1u && cell.Flags == 0x40u;
}

// --- 0x577BB0 ---------------------------------------------------------------

void TestResetShroud()
{
	world.Reset();
	Houses houses;
	HouseClass & player = houses.player;
	HouseClass & other = houses.other;

	// Another house: only its MapIsClear goes.
	AllSeen();
	other.MapIsClear = true;
	player.MapIsClear = true;
	player.Visionary = 1;
	Map().ResetShroud(&other);
	Check("reset: another house loses MapIsClear only", !other.MapIsClear && player.MapIsClear && player.Visionary == 1
		&& IsSeen(world.At(6, 6)));

	// The player: every walked cell loses Mapped, NoFog and the two
	// revealed flags, the counters stay; the others keep all.
	AllSeen();
	Map().ResetShroud(&player);
	bool ok = true;
	int walked = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass const & cell = world.At(x, y);
			if (Walked(x, y)) {
				++walked;
				ok = ok && IsForgotten(cell);
			} else {
				ok = ok && IsSeen(cell);
			}
		}
	}
	Check("reset: the walked cells forget, the counters stay", ok && walked == 84);
	Check("reset: the player loses MapIsClear and Visionary", !player.MapIsClear && player.Visionary == 0);

	// No house (the team script step): the map anyway; MapIsClear stays.
	AllSeen();
	player.Visionary = 1;
	player.MapIsClear = true;
	Map().ResetShroud(nullptr);
	Check("reset: no house, the map anyway", IsForgotten(world.At(6, 6)) && player.Visionary == 0 && player.MapIsClear);
}

// --- 0x577F30 ---------------------------------------------------------------

struct Mode : MPGameModeClass
{
	explicit Mode(bool answer) : Answer(answer) {}
	bool vt_entry_04() override { return Answer; }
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
	bool Answer;
};

// Every cell unmapped again (the map bits and the shroud pictures).
void Unmapped()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).AltFlags &= ~MappedNoFog;
			world.At(x, y).Visibility = -2;
		}
	}
}

int MappedCount()
{
	int count = 0;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			count += (world.At(x, y).AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0 ? 1 : 0;
		}
	}
	return count;
}

// A vehicle standing in the walked cell (6, 6) that records who discovered
// it (slot 102).
struct Witness : FakeUnit
{
	Witness()
	{
		Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		world.At(6, 6).FirstObject = this;
	}
	~Witness() { world.At(6, 6).FirstObject = nullptr; }
	bool DiscoveredBy(HouseClass * house) override
	{
		Finder = house;
		return true;
	}
	HouseClass * Finder = nullptr;
};

// Clears the shroud for the player in a game of the given kind and mode
// and answers whether exactly the walked cells but `kept` were mapped, in
// the walk's order (each once), for the player on the display.
bool ClearedBut(HouseClass & player, int gameMode, MPGameModeClass * mode, std::vector<CellStruct> const & kept)
{
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	MPGameModeClass * const savedGame = session.MPGameMode;
	session.GameMode = gameMode;
	session.MPGameMode = mode;
	Unmapped();
	Witness witness;
	player.Visionary = 0;
	Map().ClearShroud(&player);
	session.GameMode = savedMode;
	session.MPGameMode = savedGame;
	bool ok = true;
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			bool keep = !Walked(x, y);
			for (CellStruct const & cell : kept) {
				keep = keep || (cell.X == x && cell.Y == y);
			}
			bool const mapped = (world.At(x, y).AltFlags & static_cast<unsigned>(AltCellFlag::Mapped)) != 0;
			ok = ok && mapped == !keep;
		}
	}
	return player.Visionary == 1 && ok && witness.Finder == &player;
}

void TestClearShroud()
{
	world.Reset();
	Houses houses;
	HouseClass & player = houses.player;
	HouseClass & other = houses.other;
	{
		Unmapped();

		// Another house: only its MapIsClear is set.
		other.MapIsClear = false;
		player.MapIsClear = false;
		player.Visionary = 0;
		Map().ClearShroud(&other);
		Check("clear: another house gains MapIsClear only", other.MapIsClear && !player.MapIsClear
			&& player.Visionary == 0 && MappedCount() == 0);

		// A player who sees all already: MapIsClear, nothing mapped.
		player.Visionary = 1;
		Map().ClearShroud(&player);
		Check("clear: a Visionary player, MapIsClear only", player.MapIsClear && player.Visionary == 1 && MappedCount() == 0);
	}

	// A campaign: every walked cell is mapped once.
	player.MapIsClear = false;
	Check("clear: campaign, every walked cell", ClearedBut(player, 0, nullptr, {}) && player.MapIsClear);

	// A network game whose mode does not answer its slot 1: (7, Width + 5)
	// and (13, Width + 11) are not mapped (Width 4: (7, 9) and (13, 15),
	// both walked); the third, (Height + 13, Width - 15 + Height) = (24,
	// 0), is off the test map.
	Mode yes(true);
	Mode no(false);
	Check("clear: LAN game, the mode says no: two cells kept", ClearedBut(player, 3, &no, {{7, 9}, {13, 15}}));
	Check("clear: Internet game, the mode says no: two cells kept", ClearedBut(player, 4, &no, {{7, 9}, {13, 15}}));
	Check("clear: LAN game, the mode says yes: every cell", ClearedBut(player, 3, &yes, {}));
	Check("clear: LAN game without a mode: every cell", ClearedBut(player, 3, nullptr, {}));
	Check("clear: skirmish, the mode says no: every cell", ClearedBut(player, 5, &no, {}));

	// No house (the team script step): the map anyway, for the player.
	player.MapIsClear = false;
	Check("clear: no house, the map anyway", [&]() {
		Unmapped();
		Witness witness;
		player.Visionary = 0;
		Map().ClearShroud(nullptr);
		return MappedCount() == 84 && witness.Finder == HouseClass::CurrentPlayer && player.Visionary == 1 && !player.MapIsClear;
	}());
}

// --- 0x5C9430 ---------------------------------------------------------------

struct Wealth : MPMegawealthClass
{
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
};

void TestMegawealth()
{
	world.Reset();
	Houses houses;
	HouseClass & player = houses.player;
	Unmapped();
	Witness witness;
	player.Visionary = 0;
	player.MapIsClear = false;
	Wealth mode;
	// Slot 35: the map cleared with no house (the player's MapIsClear is
	// not set), every walked cell mapped for the player; true.
	Check("megawealth: true", mode.MPMegawealthClass::vt_entry_8C());
	Check("megawealth: the map cleared for the player", MappedCount() == 84 && witness.Finder == &player && player.Visionary == 1 && !player.MapIsClear);
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestResetShroud();
	TestClearShroud();
	TestMegawealth();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
