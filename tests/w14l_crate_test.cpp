// VERIFIES 0x481A00
// VERIFIES 0x482B80
// A crate picked up (CellClass::CollectCrate, wave 14b, lower range), on
// the wave 10a world: the refusals, the campaign crate's money and who
// gets it, the weighted draw, the multiplayer filters, the crate taken off
// the map and another one placed, and the powerups that change the objects
// around the crate (cloak, veterancy, armor, firepower, speed, healing,
// the explosions, napalm and gas) with the powerup's animation.
//
// Expected values by hand from the disassembly: the money amount is
// RandomRanged(arg, arg + 900) from the scenario's generator (after the
// draw's RandomRanged(1, sum of the weights) when OverlayData is 19 or
// more), predicted with a twin generator; the radius test is
// Ftol(sqrt(dx^2 + dy^2 + dz^2)) < CrateRadius from the cell's centre at
// floor height (5 * 256 + 128 = 1408 for cell 5). The next crate is
// MapClass::PlaceRandomCrate's (0x56BD40, converted by the middle range):
// the test lets it fail its 1,000 tries (two draws each) on a cell that
// cannot take a crate and predicts the draws. The gas warhead
// is found by WarheadTypeClass::Find (0x75E4A0, converted in wave 14b) in
// a WarheadTypeClass::Array the test fills.
#include "w12n_common.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "layer/logicclass.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/powerups.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <initializer_list>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

OverlayTypeClass * crateImage = nullptr; // index 0, Rules.CrateImg
OverlayTypeClass * otherCrate = nullptr; // index 1, a crate of no rules picture
OverlayTypeClass * rock = nullptr;       // index 2, not a crate
HouseTypeClass * country = nullptr;
HouseClass * mine = nullptr;
HouseClass * theirs = nullptr;
WarheadTypeClass * c4 = nullptr;
WarheadTypeClass * flame = nullptr;
UnitTypeClass * baseUnit = nullptr;      // the rules' BaseUnit, every country's

int const CellX = 5;
int const CellY = 5;

// The saved tables, put back after each test.
struct SavedPowerups
{
	SavedPowerups()
	{
		std::memcpy(Weights, Powerups::Weights, sizeof(Weights));
		std::memcpy(Anims, Powerups::Anims, sizeof(Anims));
		std::memcpy(Naval, Powerups::Naval, sizeof(Naval));
		std::memcpy(Arguments, Powerups::Arguments, sizeof(Arguments));
	}
	~SavedPowerups()
	{
		std::memcpy(Powerups::Weights, Weights, sizeof(Weights));
		std::memcpy(Powerups::Anims, Anims, sizeof(Anims));
		std::memcpy(Powerups::Naval, Naval, sizeof(Naval));
		std::memcpy(Powerups::Arguments, Arguments, sizeof(Arguments));
	}
	int Weights[Powerups::Count];
	int Anims[Powerups::Count];
	bool Naval[Powerups::Count];
	double Arguments[Powerups::Count];
};

// The crate cell, clear, holding overlay `overlay` with `data`.
CellClass & CrateCell(int overlay, int data)
{
	world->Reset();
	CellClass & cell = world->At(CellX, CellY);
	cell.OverlayTypeIndex = overlay;
	cell.OverlayData = static_cast<unsigned char>(data);
	return cell;
}

// A collector of `house` on the crate cell.
void Ready(FootClass & foot, HouseClass * house)
{
	foot.Owner = house;
	foot.Location = Centre(CellX, CellY);
	foot.IsAlive = true;
	foot.InLimbo = false;
	foot.IsOnMap = true;
	foot.ArmorMultiplier = 1.0;
	foot.FirepowerMultiplier = 1.0;
	foot.SpeedMultiplier = 1.0;
}

void Campaign()
{
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	mine->IsHumanPlayer = false;
	mine->IsInPlayerControl = false;
	theirs->IsHumanPlayer = false;
	theirs->IsInPlayerControl = false;
}

void TestRefusals()
{
	Campaign();
	SavedPowerups saved;
	FakeFoot foot;
	Ready(foot, mine);
	mine->Balance = 0;

	CellClass & bare = CrateCell(-1, 0);
	Check("refused: no collector", bare.CollectCrate(nullptr));
	Check("refused: no overlay", bare.CollectCrate(&foot) && mine->Balance == 0);
	CellClass & stone = CrateCell(2, 0);
	Check("refused: an overlay that is no crate", stone.CollectCrate(&foot) && mine->Balance == 0
		&& stone.OverlayTypeIndex == 2);

	// A multiplayer game and a MultiplayPassive country: left alone.
	CellClass & crate = CrateCell(1, 0);
	SessionClass::Instance.GameMode = 1;
	country->MultiplayPassive = true;
	Check("refused: a passive house in a multiplayer game", crate.CollectCrate(&foot) && mine->Balance == 0
		&& crate.OverlayTypeIndex == 1);
	country->MultiplayPassive = false;
	SessionClass::Instance.GameMode = 0;
}

void TestCampaignMoney()
{
	Campaign();
	SavedPowerups saved;
	FakeFoot foot;
	Ready(foot, mine);
	world->Rules.SoloCrateMoney = 2000;
	world->Rules.SilverCrate = 0; // money
	mine->Balance = 100;

	// The rules' crate with OverlayData 0: SoloCrateMoney, the overlay gone.
	CellClass & crate = CrateCell(0, 0);
	Check("campaign: the collector goes on", crate.CollectCrate(&foot));
	CheckIs("campaign: SoloCrateMoney to the collector's house", mine->Balance, 2100);
	Check("campaign: the crate is gone", crate.OverlayTypeIndex == -1 && crate.OverlayData == 0);

	// A house of the player's: the money goes to the player's house.
	theirs->Balance = 0;
	HouseClass::CurrentPlayer = theirs;
	mine->IsHumanPlayer = true;
	CellClass & again = CrateCell(0, 0);
	again.CollectCrate(&foot);
	Check("campaign: a player's crate pays CurrentPlayer", theirs->Balance == 2000 && mine->Balance == 2100);

	// The rules' crate picks the powerup: SilverCrate 4 (an explosion) is
	// not money, and the amount stays unused.
	Campaign();
	world->Rules.SilverCrate = 4; // explosion
	Powerups::Arguments[4] = 0.0;
	int const anims = AnimClass::Array.Count;
	CellClass & blast = CrateCell(0, 0);
	blast.CollectCrate(&foot);
	Check("campaign: SilverCrate picks the powerup (an explosion, no money)", mine->Balance == 2100
		&& foot.DamagesReceived == 1 && foot.LastDamageWarhead == c4);
	DropAnims(anims, 0);
	world->Rules.SilverCrate = 0;

	// Another crate with OverlayData 0: SoloCrateMoney too, its powerup
	// (money) kept.
	mine->Balance = 0;
	CellClass & other = CrateCell(1, 0);
	other.CollectCrate(&foot);
	CheckIs("campaign: OverlayData 0 of another crate, SoloCrateMoney", mine->Balance, 2000);
}

void TestWeightedDraw()
{
	Campaign();
	SavedPowerups saved;
	FakeFoot foot;
	Ready(foot, mine);
	for (int & weight : Powerups::Weights) {
		weight = 0;
	}
	// Money 3 then cloak 2 (in table order): a roll of 1 to 3 is money, 4
	// or 5 cloak.
	Powerups::Weights[3] = 2;
	Powerups::Weights[0] = 3;
	Powerups::Arguments[0] = 100.0;
	int cloaks = 0;
	int monies = 0;
	for (int round = 0; round < 12; ++round) {
		mine->Balance = 0;
		foot.Cloakable = false;
		CellClass & crate = CrateCell(1, 19);
		Randomizer twin = world->Scenario.Random;
		int const roll = twin.RandomRanged(1, 5);
		int const amount = twin.RandomRanged(100, 1000);
		crate.CollectCrate(&foot);
		if (roll <= 3) {
			++monies;
			Check("draw: a roll of 1 to 3, the money", mine->Balance == amount && !foot.Cloakable);
		} else {
			++cloaks;
			Check("draw: a roll of 4 or 5, the cloak (no money)", mine->Balance == 0 && foot.Cloakable);
		}
	}
	Check("draw: both came out", cloaks > 0 && monies > 0);
}

// A techno of `house` at `where`, on the map, in TechnoClass::Array (its
// constructor put it there).
void Stand(TechnoClass & techno, HouseClass * house, CoordStruct const & where)
{
	techno.Owner = house;
	techno.Location = where;
	techno.IsOnMap = true;
	techno.InLimbo = false;
	techno.IsAlive = true;
	techno.ArmorMultiplier = 1.0;
	techno.FirepowerMultiplier = 1.0;
}

struct Flier : FakeFoot
{
	Flier() : FakeFoot(AbstractType::Aircraft) {}
};

void TestMultiplayer()
{
	SavedPowerups saved;
	Campaign();
	SessionClass::Instance.GameMode = 1;
	HouseClass::CurrentPlayer = mine;
	mine->Balance = 5000; // no bases forced: money and bases off
	SessionClass::Instance.Config.Bases = false;
	Powerups::Arguments[0] = 0.0;
	FakeFoot foot;
	Ready(foot, mine);

	// The crate is taken off the map's list (and its overlay) and, with
	// crates on, another one tried (MapClass::PlaceRandomCrate): the map's
	// bounds hold the one cell (7, 7), which an overlay keeps from taking
	// a crate, so the 1,000 tries fail, two draws each, before the money's
	// draw; the freed slot stays free.
	Unsorted::Crates = true;
	MapClass::Instance.Crates[0].Location = CellStruct{CellX, CellY};
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f;
	world->Rules.WoodCrateImg = crateImage;
	world->Rules.WaterCrateImg = crateImage;
	LTRBStruct const savedBounds = MapClass::Instance.MapCoordBounds;

	// A cloak crate for a collector that cloaks already: money. (The rules'
	// crate picture: Crate::RemoveOverlay takes only those off the map.)
	foot.Cloakable = true;
	CellClass & crate = CrateCell(0, 3);
	MapClass::Instance.MapCoordBounds = LTRBStruct{7, 7, 1, 1};
	world->At(7, 7).OverlayTypeIndex = 2; // the rock
	Randomizer twin = world->Scenario.Random;
	for (int i = 0; i < 2000; ++i) {
		twin.RandomRanged(0, 0);
	}
	int const amount = twin.RandomRanged(0, 900);
	Check("multiplayer: the collector goes on", crate.CollectCrate(&foot));
	CheckIs("multiplayer: a cloaked collector's cloak crate is money", mine->Balance, 5000 + amount);
	Check("multiplayer: the crate off the list and the map", MapClass::Instance.Crates[0].Location.X == 0
		&& MapClass::Instance.Crates[0].Location.Y == 0 && crate.OverlayTypeIndex == -1);
	Check("multiplayer: another crate tried, 1,000 times", world->Scenario.Random.Random() == twin.Random());
	foot.Cloakable = false;

	// Crates off: none tried, only the money drawn.
	Unsorted::Crates = false;
	CellClass & off = CrateCell(1, 0);
	MapClass::Instance.MapCoordBounds = LTRBStruct{7, 7, 1, 1};
	world->At(7, 7).OverlayTypeIndex = 2; // the rock
	twin = world->Scenario.Random;
	twin.RandomRanged(0, 900);
	off.CollectCrate(&foot);
	Check("multiplayer: crates off, none tried", world->Scenario.Random.Random() == twin.Random());
	world->At(7, 7).OverlayTypeIndex = -1;
	MapClass::Instance.MapCoordBounds = savedBounds;
	world->Rules.WoodCrateImg = nullptr;
	world->Rules.WaterCrateImg = nullptr;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;

	// Armor for a collector already armored, firepower for an unarmed
	// one, speed for an aircraft: money (no multiplier changes).
	foot.ArmorMultiplier = 2.0;
	CrateCell(1, 9).CollectCrate(&foot);
	Check("multiplayer: armor twice is money", foot.ArmorMultiplier == 2.0);
	foot.ArmorMultiplier = 1.0;
	UnitTypeClass unarmed;
	foot.TypePtr = &unarmed;
	Powerups::Arguments[11] = 2.0;
	CrateCell(1, 11).CollectCrate(&foot); // a type without weapons
	Check("multiplayer: firepower for the unarmed is money", foot.FirepowerMultiplier == 1.0);
	foot.TypePtr = nullptr;
	Flier flier;
	Ready(flier, mine);
	Powerups::Arguments[10] = 2.0;
	CrateCell(1, 10).CollectCrate(&flier);
	Check("multiplayer: speed for an aircraft is money", flier.SpeedMultiplier == 1.0);

	// Water: a powerup that is not Naval is money.
	Powerups::Naval[9] = false;
	Powerups::Arguments[9] = 3.0;
	CellClass & wet = CrateCell(1, 9);
	wet.Land = LandType::Water;
	wet.CollectCrate(&foot);
	Check("multiplayer: armor on water (not Naval) is money", foot.ArmorMultiplier == 1.0);
	Powerups::Naval[9] = true;
	CellClass & wet2 = CrateCell(1, 9);
	wet2.Land = LandType::Water;
	wet2.CollectCrate(&foot);
	Check("multiplayer: armor on water when Naval", foot.ArmorMultiplier == 3.0);
	foot.ArmorMultiplier = 1.0;

	// A country that owns no BaseUnit, money above 1,500: the executable
	// reads the ArrayIndex of the null (a fault); FIX CrateNoBaseUnit
	// forces no unit, even with bases on.
	if constexpr (Fixes::Enabled) {
		baseUnit->OwnerFlags = 0;
		SessionClass::Instance.Config.Bases = true;
		CrateCell(1, 9).CollectCrate(&foot);
		Check("multiplayer: no BaseUnit owned, bases on: the armor (fixed)", foot.ArmorMultiplier == 3.0);
		foot.ArmorMultiplier = 1.0;
		SessionClass::Instance.Config.Bases = false;
		baseUnit->OwnerFlags = ~0u;
	}

	// The veteran crate for an elite collector: money.
	UnitTypeClass trainable;
	trainable.Trainable = true;
	foot.TypePtr = &trainable;
	foot.Veterancy.SetElite(true);
	Powerups::Arguments[14] = 1.0;
	Powerups::Arguments[0] = 1000.0;
	int const before = mine->Balance;
	CrateCell(1, 14).CollectCrate(&foot);
	Check("multiplayer: veterancy for the elite is money", mine->Balance >= before + 1000);
	foot.TypePtr = nullptr;

	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	MapClass::Instance.Crates[0].Location = CellStruct{0, 0};
}

// Wave 15a: the two fields the crate code wrote behind guards are declared.
// A game of mode 4 counts the powerup in the collector house's
// CollectedCrates (+0x4B70); a crate whose overlay type has CrateTrigger
// sets ScenarioClass::PickedUpAnyCrate (+0x34BE).
void TestCountAndTrigger()
{
	SavedPowerups saved;
	Campaign();
	SessionClass::Instance.GameMode = 4;
	HouseClass::CurrentPlayer = mine;
	mine->Balance = 5000;
	SessionClass::Instance.Config.Bases = false;
	Unsorted::Crates = false;
	Powerups::Arguments[0] = 0.0;
	FakeFoot foot;
	Ready(foot, mine);

	// A cloak crate (OverlayData 3) for a collector that does not cloak.
	int const cloaksBefore = mine->CollectedCrates.UnitTotals[3];
	int const moneyBefore = mine->CollectedCrates.UnitTotals[0];
	CrateCell(1, 3).CollectCrate(&foot);
	Check("mode 4: the cloak counted in CollectedCrates", foot.Cloakable
		&& mine->CollectedCrates.UnitTotals[3] == cloaksBefore + 1 && mine->CollectedCrates.UnitTotals[0] == moneyBefore);
	// The same crate for a collector that cloaks already: counted as money.
	CrateCell(1, 3).CollectCrate(&foot);
	Check("mode 4: the cloak turned money is counted as money", mine->CollectedCrates.UnitTotals[3] == cloaksBefore + 1
		&& mine->CollectedCrates.UnitTotals[0] == moneyBefore + 1);
	foot.Cloakable = false;
	// Mode 1 counts nothing.
	SessionClass::Instance.GameMode = 1;
	CrateCell(1, 0).CollectCrate(&foot);
	Check("mode 1: nothing counted", mine->CollectedCrates.UnitTotals[0] == moneyBefore + 1);

	// CrateTrigger: the scenario learns that a crate was picked up.
	Campaign();
	world->Scenario.PickedUpAnyCrate = false;
	CrateCell(1, 0).CollectCrate(&foot);
	Check("no CrateTrigger: PickedUpAnyCrate stays clear", !world->Scenario.PickedUpAnyCrate);
	otherCrate->CrateTrigger = true;
	CrateCell(1, 0).CollectCrate(&foot);
	Check("CrateTrigger: PickedUpAnyCrate set", world->Scenario.PickedUpAnyCrate);
	otherCrate->CrateTrigger = false;
	world->Scenario.PickedUpAnyCrate = false;
	HouseClass::CurrentPlayer = nullptr;
}

void TestCloakAndVeterancy()
{
	SavedPowerups saved;
	Campaign();
	world->Rules.CrateRadius = 640;
	FakeFoot foot;
	Ready(foot, mine);
	FakeTechno near;
	Stand(near, theirs, Centre(CellX + 2, CellY)); // 512 away
	FakeTechno far;
	Stand(far, theirs, Centre(CellX + 3, CellY)); // 768 away
	FakeTechno off;
	Stand(off, theirs, Centre(CellX, CellY + 1));
	off.IsOnMap = false;

	CrateCell(1, 3).CollectCrate(&foot);
	Check("cloak: within the radius", near.Cloakable && foot.Cloakable);
	Check("cloak: not beyond it, not off the map", !far.Cloakable && !off.Cloakable);

	// Veterancy: two steps per techno for an argument of 2.
	UnitTypeClass trainable;
	trainable.Trainable = true;
	UnitTypeClass untrainable;
	near.TypePtr = &trainable;
	far.TypePtr = &trainable;
	off.TypePtr = &trainable;
	foot.TypePtr = &untrainable;
	near.Veterancy.Veterancy = 0.0f;
	Powerups::Arguments[14] = 2.0;
	CrateCell(1, 14).CollectCrate(&foot);
	Check("veterancy: a rookie within the radius, two ranks up", near.Veterancy.Veterancy == 2.0f);
	Check("veterancy: not the untrainable collector, not beyond", foot.Veterancy.Veterancy == 0.0f
		&& far.Veterancy.Veterancy == 0.0f && off.Veterancy.Veterancy == 0.0f);
	// One step: a veteran becomes elite, a rookie veteran, a negative
	// rank 0.
	Powerups::Arguments[14] = 1.0;
	near.Veterancy.Veterancy = -0.25f;
	CrateCell(1, 14).CollectCrate(&foot);
	Check("veterancy: below 0 to 0 in one step", near.Veterancy.Veterancy == 0.0f);
	near.Veterancy.Veterancy = 1.0f;
	CrateCell(1, 14).CollectCrate(&foot);
	Check("veterancy: a veteran to elite in one step", near.Veterancy.Veterancy == 2.0f);
	// An argument of 0: nothing.
	Powerups::Arguments[14] = 0.0;
	near.Veterancy.Veterancy = 0.0f;
	CrateCell(1, 14).CollectCrate(&foot);
	Check("veterancy: an argument of 0, nothing", near.Veterancy.Veterancy == 0.0f);
	near.TypePtr = nullptr;
	far.TypePtr = nullptr;
	off.TypePtr = nullptr;
	foot.TypePtr = nullptr;
}

// The reveal crate (8) in a campaign: gamemd's Reveal acts only for the
// current player's own house. LIBRARY Delta6 (Phobos 0.5's fix): another
// house the player controls reveals the map for the player. (The player
// is a Visionary already: Reveal sets MapIsClear and stops there.)
void TestReveal()
{
	SavedPowerups saved;
	// Reveal reaches the house through HouseClass::ArrayItems.
	HouseClass * houses[3] = {nullptr, mine, theirs};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		Campaign();
		HouseClass::CurrentPlayer = theirs;
		theirs->IsHumanPlayer = true;
		theirs->Visionary = 1;
		theirs->MapIsClear = false;
		mine->IsInPlayerControl = true;
		mine->MapIsClear = false;
		FakeFoot foot;
		Ready(foot, mine);
		Library::Select(id);
		CrateCell(1, 8).CollectCrate(&foot);
		Library::Clear();
		bool const delta6 = id == Library::Id::Delta6;
		Check(delta6 ? "reveal, delta6: the player's map too" : "reveal, delta5: only the collector's house",
			mine->MapIsClear && theirs->MapIsClear == delta6);
		theirs->Visionary = 0;
		theirs->MapIsClear = false;
		mine->MapIsClear = false;
	}
	// A house the player does not control: gamemd's.
	Campaign();
	HouseClass::CurrentPlayer = theirs;
	theirs->IsHumanPlayer = true;
	theirs->Visionary = 1;
	FakeFoot foot;
	Ready(foot, mine);
	Library::Select(Library::Id::Delta6);
	CrateCell(1, 8).CollectCrate(&foot);
	Library::Clear();
	Check("reveal, delta6: a computer house's, not the player's", mine->MapIsClear && !theirs->MapIsClear);
	theirs->Visionary = 0;
	mine->MapIsClear = false;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	Campaign();
}

void TestMultipliers()
{
	SavedPowerups saved;
	Campaign();
	world->Rules.CrateRadius = 640;
	FakeFoot foot;
	Ready(foot, mine);
	FakeTechno near;
	Stand(near, theirs, Centre(CellX + 2, CellY));
	FakeTechno far;
	Stand(far, theirs, Centre(CellX + 3, CellY));
	FakeFoot runner;
	Stand(runner, theirs, Centre(CellX, CellY + 2));
	runner.SpeedMultiplier = 1.0;
	Flier flier;
	Stand(flier, theirs, Centre(CellX + 1, CellY));
	flier.SpeedMultiplier = 1.0;

	Powerups::Arguments[9] = 1.5;
	CrateCell(1, 9).CollectCrate(&foot);
	Check("armor: within the radius, the argument", near.ArmorMultiplier == 1.5 && foot.ArmorMultiplier == 1.5
		&& runner.ArmorMultiplier == 1.5);
	Check("armor: not beyond", far.ArmorMultiplier == 1.0);
	// Only a multiplier still at 1.0 changes.
	Powerups::Arguments[9] = 3.0;
	CrateCell(1, 9).CollectCrate(&foot);
	Check("armor: only once", near.ArmorMultiplier == 1.5);

	Powerups::Arguments[11] = 2.0;
	CrateCell(1, 11).CollectCrate(&foot);
	Check("firepower: within the radius", near.FirepowerMultiplier == 2.0 && far.FirepowerMultiplier == 1.0);

	// Speed: feet only, not aircraft.
	Powerups::Arguments[10] = 1.25;
	CrateCell(1, 10).CollectCrate(&foot);
	Check("speed: the feet within the radius", foot.SpeedMultiplier == 1.25 && runner.SpeedMultiplier == 1.25);
	Check("speed: not an aircraft", flier.SpeedMultiplier == 1.0);
}

void TestHealBase()
{
	SavedPowerups saved;
	Campaign();
	FakeFoot foot;
	Ready(foot, mine);
	UnitTypeClass sturdy;
	sturdy.Strength = 100;
	FakeTechno hurt;
	Stand(hurt, mine, Centre(1, 1));
	hurt.TypePtr = &sturdy;
	hurt.Health = 30;
	FakeTechno enemy;
	Stand(enemy, theirs, Centre(2, 2));
	enemy.TypePtr = &sturdy;
	enemy.Health = 10;
	LogicClass::Instance.AddItem(&hurt);
	LogicClass::Instance.AddItem(&enemy);

	CrateCell(1, 2).CollectCrate(&foot);
	Check("heal: the house's object, Health - Strength with C4Warhead", hurt.DamagesReceived == 1
		&& hurt.LastDamage == -70 && hurt.LastDamageWarhead == c4 && hurt.LastDamageAttacker == nullptr
		&& hurt.LastDamageIgnoredDefenses && hurt.LastDamagePreventedEscape && hurt.LastDamageHouse == nullptr);
	Check("heal: not another house's", enemy.DamagesReceived == 0);

	// At full strength: hit for 0 (the scatter); LIBRARY Delta6
	// HealBaseNoScatter= (Phobos 0.6, yes by default): passed over, the
	// hurt one still healed; no: hit as before.
	FakeTechno full;
	Stand(full, mine, Centre(3, 3));
	full.TypePtr = &sturdy;
	full.Health = 100;
	LogicClass::Instance.AddItem(&full);
	CrateCell(1, 2).CollectCrate(&foot);
	Check("heal: full strength, hit for 0", full.DamagesReceived == 1 && full.LastDamage == 0);
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	full.DamagesReceived = 0;
	hurt.DamagesReceived = 0;
	hurt.Health = 30;
	CrateCell(1, 2).CollectCrate(&foot);
	Check("delta6 heal: full strength passed over", full.DamagesReceived == 0);
	Check("delta6 heal: the hurt one healed", hurt.DamagesReceived == 1 && hurt.LastDamage == -70);
	CCINIClass rules;
	rules.WriteString("CrateRules", "HealBaseNoScatter", "no");
	Library::Read_General(&rules);
	CrateCell(1, 2).CollectCrate(&foot);
	Check("delta6 heal, HealBaseNoScatter=no: hit for 0", full.DamagesReceived == 1 && full.LastDamage == 0);
	Library::Clear();
	LogicClass::Instance.RemoveItem(LogicClass::Instance.FindItemIndex(&full));
	full.TypePtr = nullptr;

	LogicClass::Instance.RemoveItem(LogicClass::Instance.FindItemIndex(&enemy));
	LogicClass::Instance.RemoveItem(LogicClass::Instance.FindItemIndex(&hurt));
	hurt.TypePtr = nullptr;
	enemy.TypePtr = nullptr;
}

void TestExplosionAndNapalm()
{
	SavedPowerups saved;
	Campaign();
	FakeFoot foot;
	Ready(foot, mine);
	foot.Location = CoordStruct{CellX * 256 + 128 + 64, CellY * 256 + 128 - 32, 20};
	Powerups::Arguments[4] = 150.0;
	int const anims = AnimClass::Array.Count;
	CrateCell(1, 4).CollectCrate(&foot);
	Check("explosion: the collector hit with C4Warhead", foot.DamagesReceived == 1 && foot.LastDamage == 150
		&& foot.LastDamageWarhead == c4 && foot.LastDamageIgnoredDefenses && !foot.LastDamagePreventedEscape);
	CheckIs("explosion: five blasts' animations", AnimClass::Array.Count, anims + 5);
	DropAnims(anims, 0);

	// Napalm: the first animation type halfway between the crate's centre
	// (1408, 1408, 0) and the collector (1472, 1376, 20). (A running game:
	// the animation is put on the map; a ground layer: at ground height.)
	Game::IsActive = true;
	AnimTypeClass * const fire = new AnimTypeClass("NAPALM");
	fire->Layer = Layer::Ground;
	Check("napalm: the fire is the first animation type", AnimTypeClass::Array.Items[0] == fire);
	Powerups::Arguments[5] = 80.0;
	CrateCell(1, 5).CollectCrate(&foot);
	Check("napalm: the collector hit with FlameDamage", foot.DamagesReceived == 2 && foot.LastDamage == 80
		&& foot.LastDamageWarhead == flame);
	bool found = false;
	for (int i = anims; i < AnimClass::Array.Count; ++i) {
		AnimClass * const anim = AnimClass::Array.Items[i];
		if (anim->Type == fire) {
			found = anim->Location.X == 1440 && anim->Location.Y == 1392;
		}
	}
	Check("napalm: the fire halfway", found);
	DropAnims(anims, 0);
	delete fire;
	Game::IsActive = false;
}

void TestGas()
{
	SavedPowerups saved;
	Campaign();
	FakeFoot foot;
	Ready(foot, mine);
	// WarheadTypeClass::Find looks "GAS" up by name, case ignored: the
	// second of the two.
	static WarheadTypeClass other;
	static WarheadTypeClass gas;
	std::strcpy(other.ID, "GASSY");
	std::strcpy(gas.ID, "gas");
	gas.CellSpread = 0.5f;
	WarheadTypeClass * items[2] = {&other, &gas};
	auto & warheads = WarheadTypeClass::Array;
	WarheadTypeClass ** const savedItems = warheads.Items;
	int const savedCount = warheads.Count;
	warheads.Items = items;
	warheads.Count = 2;
	CellClass & crate = CrateCell(1, 16);
	// One techno on the crate cell and one on each neighbour.
	std::vector<FakeTechno *> struck;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			FakeTechno * const techno = new FakeTechno;
			Stand(*techno, theirs, Centre(CellX + dx, CellY + dy));
			techno->Health = 100;
			world->At(CellX + dx, CellY + dy).FirstObject = techno;
			struck.push_back(techno);
		}
	}
	Powerups::Arguments[16] = 25.0;
	crate.CollectCrate(&foot);
	bool each = true;
	for (FakeTechno * techno : struck) {
		each = each && techno->DamagesReceived == 1 && techno->LastDamage == 25 && techno->LastDamageWarhead == &gas;
	}
	Check("gas: the warhead found by name; the crate's cell and each neighbour, once", each);
	warheads.Items = savedItems;
	warheads.Count = savedCount;
	for (int dy = -1; dy <= 1; ++dy) {
		for (int dx = -1; dx <= 1; ++dx) {
			world->At(CellX + dx, CellY + dy).FirstObject = nullptr;
		}
	}
	for (FakeTechno * techno : struck) {
		delete techno;
	}
}

void TestAnimation()
{
	SavedPowerups saved;
	Campaign();
	FakeFoot foot;
	Ready(foot, mine);
	// (A running game: the animation is put on the map, at the height it
	// was given, as an air animation is.)
	Game::IsActive = true;
	AnimTypeClass * const sparkle = new AnimTypeClass("SPARKLE");
	int const index = AnimTypeClass::Array.Count - 1;
	Powerups::Anims[13] = index; // invulnerability: nothing but the animation
	int const anims = AnimClass::Array.Count;
	CrateCell(1, 13).CollectCrate(&foot);
	CheckIs("animation: one", AnimClass::Array.Count, anims + 1);
	if (AnimClass::Array.Count == anims + 1) {
		AnimClass * const anim = AnimClass::Array.Items[anims];
		Check("animation: the powerup's type, 200 above the centre", anim->Type == sparkle
			&& anim->Location.X == 1408 && anim->Location.Y == 1408 && anim->Location.Z == 200);
	}
	DropAnims(anims, 0);
	Powerups::Anims[13] = -1;
	CrateCell(1, 13).CollectCrate(&foot);
	CheckIs("animation: none for -1", AnimClass::Array.Count, anims);
	delete sparkle;
	Game::IsActive = false;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	SessionClass::Instance.GameMode = 0;

	// Three overlay types: the rules' crate picture, another crate, a rock.
	crateImage = new OverlayTypeClass;
	crateImage->Crate = true;
	otherCrate = new OverlayTypeClass;
	otherCrate->Crate = true;
	rock = new OverlayTypeClass;
	static OverlayTypeClass * overlays[3] = {crateImage, otherCrate, rock};
	LentArray<OverlayTypeClass *> lent(OverlayTypeClass::Array, overlays, 3);
	theWorld.Rules.CrateImg = crateImage;

	country = new HouseTypeClass;
	mine = new HouseClass;
	mine->Type = country;
	mine->ArrayIndex = 1;
	theirs = new HouseClass;
	theirs->Type = country;
	theirs->ArrayIndex = 2;
	c4 = new WarheadTypeClass;
	flame = new WarheadTypeClass;
	theWorld.Rules.C4Warhead = c4;
	theWorld.Rules.FlameDamage = flame;
	// A multiplayer crate reads the ArrayIndex of the first BaseUnit the
	// collector's country owns (unchecked in the executable).
	baseUnit = new UnitTypeClass; // never deleted
	baseUnit->OwnerFlags = ~0u;
	baseUnit->ArrayIndex = 0;
	theWorld.Rules.BaseUnit.AddItem(baseUnit);

	TestRefusals();
	TestCampaignMoney();
	TestWeightedDraw();
	TestMultiplayer();
	TestCountAndTrigger();
	TestCloakAndVeterancy();
	TestReveal();
	TestMultipliers();
	TestHealBase();
	TestExplosionAndNapalm();
	TestGas();
	TestAnimation();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
