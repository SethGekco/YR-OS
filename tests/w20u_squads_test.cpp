// The houses readied as a scenario is read (wave 20b, upper range), on the
// wave 10a world with four houses lent to HouseClass's array (countries 0
// .. 3, SideIndex 0: no Civilian side, which CanAlly would refuse) while a
// scenario is being set up (ScenarioInit 1, as when Read_Scenario calls
// them: MakeAlly then sets Allies and AltAllies and, outside an Internet
// game, nothing more).
//
// SessionClass::Ally_Tournament_Squads (0x69B170): field_688 cleared
// outside the Internet with nothing else done; on the Internet the
// scenario's FixedAlliance (0x400) cleared, and with both squads given
// (WOL::Squad1 and Squad2) every human house a squad names (case-blind,
// comma-separated) allied to the others of its squad, field_688 and
// FixedAlliance set; a computer house named in a squad is left out. The
// countries are MultiplayPassive here, so MakeAlly announces nothing.
//
// ScenarioClass::Prepare_Houses (0x686890) in Armageddon mode (no starting
// units, no progress; ScenarioInit kept): every house's base owned by
// itself; the computer house of a non-passive country gets the first
// attack timer (StartTime the frame, Clock 0, TimeLeft AIHateDelays[its
// difficulty]) and its money times MultiplayerAICM[difficulty] percent
// (150% of 1000: 150 * 0.01 chops to 1.5, times 1000 is 1500; Balance
// 2500); WallOwner set unless the country is MultiplayPassive; every house
// and the Special house (the country named "Special") allied both ways;
// the chat recipients all on; no lab, no secret boon. The starting units
// (Create_Units, 0x6886B0, a handler counting calls) are not made.
// Expected values by hand from the disassembly.
// VERIFIES 0x69B170
// VERIFIES 0x686890
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

unsigned Bit(int index) { return 1u << index; }

struct Four
{
	explicit Four(char const * const (&names)[4])
		: LentTypes(HouseTypeClass::Array, TypeItems, 4)
	{
		for (int i = 0; i < 4; ++i) {
			Country[i].ArrayIndex = i;
			Country[i].SideIndex = 0;
			TypeItems[i] = &Country[i];
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			std::strcpy(House[i].PlainName, names[i]);
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 4;
		HouseClass::CurrentPlayer = &House[0];
	}
	~Four()
	{
		HouseClass::CurrentPlayer = nullptr;
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
	}
	HouseTypeClass Country[4];
	HouseTypeClass * TypeItems[4];
	LentArray<HouseTypeClass *> LentTypes;
	HouseClass House[4];
	HouseClass * Items[4];
	HouseClass ** SavedItems;
	int SavedCount;
};

void TestSquads(World & world)
{
	world.Reset();
	SessionClass & session = SessionClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	char const * const names[4] = {"Alpha", "Beta", "Gamma", "Delta"};
	Four four(names);
	for (HouseTypeClass & country : four.Country) {
		country.MultiplayPassive = true;
	}
	four.House[0].IsHumanPlayer = true;
	four.House[1].IsHumanPlayer = true;
	four.House[2].IsHumanPlayer = true;
	four.House[3].IsHumanPlayer = false; // Delta: a computer house
	Unsorted::ScenarioInit = 1;
	unsigned const fixed = 0x400;

	// Outside the Internet only field_688 changes.
	session.GameMode = 3;
	session.field_688 = true;
	scenario.SpecialFlags = fixed;
	std::strcpy(WOL::Squad1, "alpha,BETA");
	std::strcpy(WOL::Squad2, "Gamma,Delta");
	session.Ally_Tournament_Squads();
	Check("LAN: field_688 cleared", !session.field_688);
	Check("LAN: FixedAlliance kept, no alliance", scenario.SpecialFlags == fixed && four.House[0].Allies == 0);

	// The Internet with one squad empty: FixedAlliance cleared, nothing
	// allied.
	session.GameMode = 4;
	session.field_688 = true;
	WOL::Squad2[0] = '\0';
	session.Ally_Tournament_Squads();
	Check("one squad: field_688 cleared, FixedAlliance cleared", !session.field_688 && scenario.SpecialFlags == 0);
	Check("one squad: no alliance", four.House[0].Allies == 0 && four.House[1].Allies == 0);

	// Both squads: Alpha and Beta allied both ways; Gamma alone (Delta is
	// a computer house), so nobody else.
	std::strcpy(WOL::Squad2, "Gamma,Delta");
	session.Ally_Tournament_Squads();
	Check("squads: Alpha and Beta allied both ways", four.House[0].Allies == Bit(1) && four.House[1].Allies == Bit(0));
	Check("squads: set-up alliances in AltAllies", four.House[0].AltAllies == Bit(1) && four.House[1].AltAllies == Bit(0));
	Check("squads: a squad of one allies nobody", four.House[2].Allies == 0 && four.House[3].Allies == 0);
	Check("squads: field_688 and FixedAlliance set", session.field_688 && scenario.SpecialFlags == fixed);

	WOL::Squad1[0] = '\0';
	WOL::Squad2[0] = '\0';
	session.field_688 = false;
	scenario.SpecialFlags = 0;
	session.GameMode = 0;
	Unsorted::ScenarioInit = 0;
}

int CreateUnitCalls = 0;

void TestPrepareHouses(World & world)
{
	world.Reset();
	SessionClass & session = SessionClass::Instance;
	RulesClass & rules = world.Rules;
	char const * const names[4] = {"P0", "P1", "P2", "P3"};
	Four four(names);
	std::strcpy(four.Country[3].ID, "Special");
	four.Country[2].MultiplayPassive = true;
	four.Country[3].MultiplayPassive = true;
	four.House[0].IsHumanPlayer = true;
	four.House[1].AIDifficulty = 1;
	four.House[1].Balance = 1000;
	four.House[2].Balance = 1000;
	// WallOwner the opposite of what it becomes.
	for (HouseTypeClass & country : four.Country) {
		country.WallOwner = country.MultiplayPassive;
	}
	rules.AIHateDelays.Clear();
	rules.AIHateDelays.AddItem(100);
	rules.AIHateDelays.AddItem(200);
	rules.AIHateDelays.AddItem(300);
	rules.MultiplayerAICM.Clear();
	rules.MultiplayerAICM.AddItem(50);
	rules.MultiplayerAICM.AddItem(150);
	rules.MultiplayerAICM.AddItem(25);
	bool const savedArmageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = true;
	session.GameMode = 3;
	session.MPGameMode = nullptr;
	session.Config.Crates = false;
	for (bool & recipient : session.ChatRecipients) {
		recipient = false;
	}
	BuildingClass::SecretLabs.Clear();
	Unsorted::ScenarioInit = 1;
	Unsorted::CurrentFrame = 1234;
	CreateUnitCalls = 0;
	Pending::Handler units(0x6886B0, [](bool) { ++CreateUnitCalls; });

	ScenarioClass::Prepare_Houses(true);

	Check("no starting units in Armageddon mode", CreateUnitCalls == 0);
	Check("ScenarioInit kept", Unsorted::ScenarioInit == 1);
	bool owners = true;
	for (HouseClass & house : four.House) {
		owners = owners && house.Base.Owner == &house;
	}
	Check("every base owned by its house", owners);
	CDTimerClass const & hate = four.House[1].Unknown_Timer_5640;
	Check("the computer house's first attack timer", hate.StartTime == 1234 && hate.Clock == 0 && hate.TimeLeft == 200);
	Check("the computer house's money: 150% of 1000", four.House[1].Balance == 2500);
	Check("the human and the passive house: no timer, no money", four.House[0].Unknown_Timer_5640.StartTime == -1
		&& four.House[2].Unknown_Timer_5640.StartTime == -1 && four.House[2].Balance == 1000);
	Check("WallOwner unless passive", four.Country[0].WallOwner && four.Country[1].WallOwner && !four.Country[2].WallOwner
		&& !four.Country[3].WallOwner);
	Check("every house allied with Special", four.House[0].Allies == Bit(3) && four.House[1].Allies == Bit(3)
		&& four.House[2].Allies == Bit(3));
	Check("Special allied with every house", four.House[3].Allies == (Bit(0) | Bit(1) | Bit(2)));
	bool chat = true;
	for (bool recipient : session.ChatRecipients) {
		chat = chat && recipient;
	}
	Check("every chat recipient on", chat);

	rules.AIHateDelays.Clear();
	rules.MultiplayerAICM.Clear();
	Unsorted::ArmageddonMode = savedArmageddon;
	Unsorted::ScenarioInit = 0;
	Unsorted::CurrentFrame = 0;
	session.GameMode = 0;
}

} // namespace

int main()
{
	RulesToTheEnd(); // type destructors announce themselves to the rules
	static World theWorld;
	TestSquads(theWorld);
	TestPrepareHouses(theWorld);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
