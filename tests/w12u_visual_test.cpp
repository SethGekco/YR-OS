// TechnoClass::VisualCharacter: how a techno is drawn for a house, from
// its type's Invisible flag and its cloak (wave 12b, upper range).
// VERIFIES 0x703860
//
// Expected values by hand from the disassembly. The world is the 16 x 16
// one of wave 10a; the object stands in cell (5, 5), whose sensor counts
// the cases set.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "session/sessionclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

struct Fixture
{
	Fixture()
	{
		me.Type = &country;
		them.Type = &country;
		me.ArrayIndex = 0;
		them.ArrayIndex = 1;
		RulesClass::Instance->CloakingStages = 20;
	}
	HouseTypeClass country;
	HouseClass me;
	HouseClass them;
	UnitTypeClass * tank = new UnitTypeClass;
	BuildingTypeClass * depot = new BuildingTypeClass;
};

Fixture * fx = nullptr;
World * map = nullptr;

int Look(FakeUnit const & unit, short specific = 0, HouseClass * asking = nullptr)
{
	return unit.TechnoClass::VisualCharacter(specific, asking);
}

void TestInvisible()
{
	FakeUnit unit;
	unit.Owner = &fx->them;
	unit.Type = fx->tank;
	fx->tank->Invisible = true;
	unit.IsOwnedByCurrentPlayer = true;
	Check("invisible: the player's own, normal", Look(unit) == 0);
	unit.IsOwnedByCurrentPlayer = false;
	Check("invisible: another's, hidden", Look(unit) == 5);
	Unsorted::ArmageddonMode = true;
	Check("invisible: Armageddon, normal", Look(unit) == 0);
	Unsorted::ArmageddonMode = false;
	fx->tank->Invisible = false;
	Check("plain: normal", Look(unit) == 0);
}

void TestCloaked()
{
	CellClass & cell = map->At(5, 5);
	FakeUnit unit;
	unit.Owner = &fx->them;
	unit.Type = fx->tank;
	unit.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	unit.CloakState = 2;
	Unsorted::ArmageddonMode = true;
	Check("cloaked: Armageddon, normal", Look(unit) == 0);
	Unsorted::ArmageddonMode = false;
	// For a given house: shadowy where it senses the cell.
	Check("cloaked: nobody asking, hidden", Look(unit, -1, nullptr) == 5);
	Check("cloaked: not sensed, hidden", Look(unit, -1, &fx->me) == 5);
	cell.SensorsOfHouses[0] = 1;
	Check("cloaked: sensed, shadowy", Look(unit, 1, &fx->me) == 3);
	// The low byte of the VARIANT_BOOL: 0x100 is false.
	HouseClass * const player = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &fx->me;
	cell.SensorsOfHouses[0] = 0;
	void * const window = Game::hWnd;
	int dummy = 0;
	Game::hWnd = &dummy;
	Check("cloaked: the VARIANT_BOOL's low byte", Look(unit, 0x100, nullptr) == 5);
	// For the player: no window, the player's own, sensed, allies outside a
	// campaign.
	Game::hWnd = nullptr;
	Check("cloaked: no window, shadowy", Look(unit) == 3);
	Game::hWnd = &dummy;
	unit.IsOwnedByCurrentPlayer = true;
	Check("cloaked: the player's own, shadowy", Look(unit) == 3);
	unit.IsOwnedByCurrentPlayer = false;
	cell.SensorsOfHouses[0] = 2;
	Check("cloaked: the player senses it, shadowy", Look(unit) == 3);
	cell.SensorsOfHouses[0] = 0;
	fx->me.Allies = 1u << 1;
	fx->them.Allies = 1u << 0;
	SessionClass::Instance.GameMode = 0;
	Check("cloaked: allies in a campaign, hidden", Look(unit) == 5);
	SessionClass::Instance.GameMode = 1;
	Check("cloaked: allies both ways, shadowy", Look(unit) == 3);
	fx->them.Allies = 0;
	Check("cloaked: allied one way, hidden", Look(unit) == 5);
	fx->me.Allies = 0;
	fx->them.Allies = 1u << 0;
	Check("cloaked: allied the other way, hidden", Look(unit) == 5);
	fx->them.Allies = 0;

	// Library Delta 4 (Phobos 0.4): allies both ways in a campaign,
	// shadowy; an enemy's still hidden; the observer sees it. Delta 3 as
	// before.
	SessionClass::Instance.GameMode = 0;
	fx->me.Allies = 1u << 1;
	fx->them.Allies = 1u << 0;
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3 cloaked: allies in a campaign, hidden", Look(unit) == 5);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4 cloaked: allies in a campaign, shadowy", Look(unit) == 3);
	fx->me.Allies = 0;
	fx->them.Allies = 0;
	Check("delta4 cloaked: an enemy in a campaign, hidden", Look(unit) == 5);
	HouseClass * const observer = HouseClass::Observer;
	HouseClass::Observer = &fx->me;
	Check("delta4 cloaked: the observer sees it", Look(unit) == 3);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3 cloaked: the observer does not", Look(unit) == 5);
	Library::Clear();
	HouseClass::Observer = observer;
	SessionClass::Instance.GameMode = 0;
	Game::hWnd = window;
	HouseClass::CurrentPlayer = player;

	// A building never is.
	FakeBuilding building;
	building.Owner = &fx->them;
	building.Type = fx->depot;
	building.CloakState = 2;
	Check("cloaked: a building, normal", building.TechnoClass::VisualCharacter(0, nullptr) == 0);
}

void TestCloaking()
{
	FakeUnit unit;
	unit.Owner = &fx->them;
	unit.Type = fx->tank;
	unit.CloakState = 1;
	struct Case
	{
		int Stage;
		int Expected;
	} const cases[] = {
		{0, 0},    // stage 0: normal
		{3, 1},    // 38 / 256: indistinct
		{6, 2},    // 76: darken
		{10, 3},   // 128: shadowy
		{15, 4},   // 192: ripple
		{19, 4},   // 243
		{20, 5},   // 256: hidden
	};
	bool all = true;
	for (Case const & c : cases) {
		unit.CloakProgress.Value = c.Stage;
		if (Look(unit) != c.Expected) {
			std::printf("stage %d: %d\n", c.Stage, Look(unit));
			all = false;
		}
	}
	Check("cloaking: by the share of the stages", all);
	// 255 of 256 stages is hidden; 254 ripple.
	RulesClass::Instance->CloakingStages = 256;
	unit.CloakProgress.Value = 255;
	unit.CloakState = 3;
	Check("uncloaking: 255, hidden", Look(unit) == 5);
	unit.CloakProgress.Value = 254;
	Check("uncloaking: 254, ripple", Look(unit) == 4);
	RulesClass::Instance->CloakingStages = 20;
	// The player's own past 192: shadowy, unless asked for a given house.
	unit.IsOwnedByCurrentPlayer = true;
	unit.CloakProgress.Value = 20;
	Check("cloaking: the player's own, shadowy", Look(unit) == 3);
	Check("cloaking: for a given house, hidden", Look(unit, 1, &fx->me) == 5);
	unit.CloakProgress.Value = 6;
	Check("cloaking: the player's own below 192 as anyone's", Look(unit) == 2);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	static Fixture fixture;
	fx = &fixture;
	map = &world;
	TestInvisible();
	TestCloaked();
	TestCloaking();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
