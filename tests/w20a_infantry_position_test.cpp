// InfantryClass::UpdatePosition (slot 99) and InfantryClass::OccupyBuilding
// (wave 20a, foundation), run by their qualified names on the wave 10a
// world. Expected values by hand from the disassembly (the C4 fuse and the
// MultiEngineer damage worked out by hand under round-toward-zero: C4Delay
// 0.03 x 900 chops to 26.999999999999996, so the fuse is 26, not the 27 of
// a nearest-rounding product). Not exercised here: the bridge repair hut
// (the map's bridge repair is tested on its own), the C4 charge on a cell
// (MapClass::DamageArea), the Agent's infiltration and the tag events (no
// tags).
// VERIFIES 0x519630
// VERIFIES 0x522910
#include "alpha2_rail.h"
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "ground/groundtype.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;
HouseClass * me = nullptr;
HouseClass * enemy = nullptr;
HouseClass * houses[2] = {};
WarheadTypeClass * c4 = nullptr;

unsigned char const FootFlags = static_cast<unsigned char>(AbstractFlag::Techno)
	| static_cast<unsigned char>(AbstractFlag::Object) | static_cast<unsigned char>(AbstractFlag::Foot);
unsigned char const BuildingFlags =
	static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);

// A soldier whose radio answers, refund, rate of fire and scatter are
// scripted or recorded; the sight slots only count.
struct Soldier : FakeInfantry
{
	bool Mark(MarkType mark) override
	{
		MarkedOnBridge = OnBridge;
		if (RealMark) {
			++Marks;
			LastMark = mark;
			return FootClass::Mark(mark); // the cell lists too
		}
		return FakeInfantry::Mark(mark);
	}
	bool MarkedOnBridge = false;
	bool RealMark = false;
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterMission = ignoreMission;
		LastScatterDestination = ignoreDestination;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		++FirstLinkSent;
		LastFirstLink = command;
		return FirstLinkAnswer;
	}
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++Sent;
		LastCommand = command;
		LastCommandTarget = target;
		return CommandAnswer;
	}
	int GetRefund() const override { return 77; }
	int GetROF(int weaponIndex) override
	{
		LastRofWeapon = weaponIndex;
		return 45;
	}
	void vt_entry_48C(bool, bool, bool, HouseClass *) override { ++SightOuter; }
	void UpdateSight(bool, bool, bool, HouseClass *, int) override { ++Sights; }
	void Undiscover() override { ++Undiscovers; }

	int Scatters = 0;
	CoordStruct LastScatter{-1, -1, -1};
	bool LastScatterMission = false;
	bool LastScatterDestination = false;
	int FirstLinkSent = 0;
	RadioCommand LastFirstLink = RadioCommand::AnswerInvalid;
	RadioCommand FirstLinkAnswer = RadioCommand::AnswerInvalid;
	int Sent = 0;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	TechnoClass * LastCommandTarget = nullptr;
	RadioCommand CommandAnswer = RadioCommand::AnswerInvalid;
	int LastRofWeapon = -1;
	int SightOuter = 0;
	int Sights = 0;
	int Undiscovers = 0;
};

// A building whose hijack, repair and flash are recorded.
struct Structure : FakeBuilding
{
	void GotHijacked() override { ++Hijacks; }
	void OnFinishRepair() override { ++Repairs; }
	void Flash(int duration) override
	{
		++Flashes;
		LastFlash = duration;
	}
	int Hijacks = 0;
	int Repairs = 0;
	int Flashes = 0;
	int LastFlash = -1;
};

// Objects live on (never deleted), as in the wave 17a infantry tests.
// A locomotor at rest in the ground layer (FootClass::Mark asks the layer
// before it touches the cell lists).
struct GroundMotor : Motor
{
	GroundMotor() { RefCount = 2; } // never deleted by a release
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override { return Layer::Ground; }
};

Soldier * Trooper(HouseClass * owner, int x = 5, int y = 5)
{
	Soldier * const soldier = new Soldier;
	soldier->Type = new InfantryTypeClass;
	soldier->Type->Strength = 100;
	soldier->Type->ArrayIndex = 7;
	soldier->Owner = owner;
	soldier->AbstractFlags = FootFlags;
	Place(*soldier, Centre(x, y));
	soldier->unknown_bool_6B0 = true; // FootClass's body (how 2) clears it
	// A locomotor at rest: without one the executable raises E_POINTER
	// (FIX InfantryNullLocomotor counts the soldier as standing).
	soldier->Locomotor = new Motor; // never deleted
	return soldier;
}

Structure * Building(HouseClass * owner, int x = 5, int y = 5)
{
	Structure * const building = new Structure;
	building->Type = new BuildingTypeClass;
	building->Type->Strength = 100;
	building->Owner = owner;
	building->AbstractFlags = BuildingFlags;
	Place(*building, Centre(x, y));
	world->At(x, y).FirstObject = building;
	building->NextObject = nullptr;
	return building;
}

void Fresh()
{
	world->Reset();
	HouseClass::CurrentPlayer = me;
	me->IsHumanPlayer = true;
	enemy->IsHumanPlayer = false;
	me->Balance = 0;
	enemy->Balance = 0;
	enemy->HasBeenThieved = false;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.Config.MultiEngineer = false;
	world->Rules.C4Warhead = c4;
	world->Rules.ConditionYellow = 0.5;
	world->Rules.ConditionRed = 0.25;
	world->Rules.C4Delay = 0.03;
	Unsorted::CurrentFrame = 100;
	Game::IsActive = true; // CellClass::GetBuilding looks only in a game
}

void TestNotArrived()
{
	Fresh();
	Soldier * const soldier = Trooper(me);
	Structure * const grinder = Building(enemy);
	grinder->Type->Grinding = true;
	soldier->CurrentMission = Mission::Eaten;
	soldier->Destination = grinder;
	soldier->InfantryClass::UpdatePosition(1);
	Check("how 1: not eaten", soldier->UnInits == 0 && enemy->Balance == 0);
	Check("how 1: FootClass's body only (its flags kept)", soldier->unknown_bool_6B0);
}

void TestEaten()
{
	Fresh();
	Soldier * const soldier = Trooper(me);
	Structure * const grinder = Building(enemy);
	grinder->Type->Grinding = true;
	soldier->CurrentMission = Mission::Eaten;
	soldier->Target = grinder;
	soldier->Type->DieSound.AddItem(3);
	unsigned char before[sizeof(Randomizer)];
	std::memcpy(before, &Randomizer::Global, sizeof before);
	Randomizer twin = Randomizer::Global;
	twin.Random(); // the one DieSound draw (VoiceDie is empty)
	soldier->InfantryClass::UpdatePosition(2);
	CheckIs("eaten: the grinder's owner paid the refund", enemy->Balance, 77);
	CheckIs("eaten: gone", soldier->UnInits, 1);
	Check("eaten: one random draw", std::memcmp(&twin, &Randomizer::Global, sizeof twin) == 0
		&& std::memcmp(before, &Randomizer::Global, sizeof before) != 0);
	Check("eaten: FootClass's body not reached", soldier->unknown_bool_6B0);

	// Neither the destination nor the target: not eaten.
	Fresh();
	Soldier * const passer = Trooper(me);
	Building(enemy)->Type->Grinding = true;
	passer->CurrentMission = Mission::Eaten;
	passer->InfantryClass::UpdatePosition(2);
	Check("eaten, another building: not eaten", passer->UnInits == 0 && enemy->Balance == 0);
}

void TestOccupy()
{
	// An Occupier at its own building: into the occupants.
	Fresh();
	Soldier * const soldier = Trooper(me);
	soldier->Type->Occupier = true;
	soldier->ShouldGarrisonStructure = true;
	soldier->ShouldEnterOccupiable = true;
	Structure * const bunker = Building(me);
	bunker->Type->CanBeOccupied = true;
	bunker->Type->MaxNumberOccupants = 5;
	soldier->CurrentMission = Mission::Capture;
	soldier->Destination = bunker;
	soldier->InfantryClass::UpdatePosition(2);
	Check("occupier: in the occupants", bunker->Occupants.Count == 1 && bunker->Occupants.Items[0] == soldier);
	CheckIs("occupier: off the map (Limbo)", soldier->Limbos, 1);
	Check("occupier: the first marks the building changed", bunker->Marks == 1 && bunker->LastMark == MarkType::Change);
	Check("occupier: a human player's orders forgotten", !soldier->ShouldGarrisonStructure && !soldier->ShouldEnterOccupiable);
	Check("occupier: not gone, not scattered", soldier->UnInits == 0 && soldier->Scatters == 0);

	// The second occupant does not mark the building again; a computer
	// player's soldier keeps its orders.
	Soldier * const second = Trooper(enemy);
	second->Type->Occupier = true;
	second->ShouldGarrisonStructure = true;
	second->InfantryClass::OccupyBuilding(bunker);
	Check("second occupant: listed", bunker->Occupants.Count == 2 && bunker->Occupants.Items[1] == second);
	CheckIs("second occupant: no second mark", bunker->Marks, 1);
	Check("second occupant: a computer's orders kept", second->ShouldGarrisonStructure);

	// One the building cannot take (full): it leaves.
	Fresh();
	Soldier * const late = Trooper(me);
	late->Type->Occupier = true;
	Structure * const full = Building(me);
	full->Type->CanBeOccupied = true;
	full->Type->MaxNumberOccupants = 0;
	late->CurrentMission = Mission::Capture;
	late->Destination = full;
	late->InfantryClass::UpdatePosition(2);
	CoordStruct centre;
	full->GetCoords(&centre);
	Check("full: no destination", late->DestinationsSet == 1 && late->LastDestinationSet == nullptr);
	Check("full: scattered from the building, both flags", late->Scatters == 1 && late->LastScatter.X == centre.X
		&& late->LastScatter.Y == centre.Y && late->LastScatterMission && late->LastScatterDestination);
	Check("full: not taken in", full->Occupants.Count == 0 && late->Limbos == 0);

	// An Assaulter kills the occupants and leaves; neither kind: nothing.
	Fresh();
	Soldier * const storm = Trooper(me);
	storm->Type->Assaulter = true;
	Structure * const held = Building(enemy);
	held->FiringOccupantIndex = 3;
	storm->InfantryClass::OccupyBuilding(held);
	CheckIs("assaulter: the occupants killed (KillOccupants resets the firing index)", held->FiringOccupantIndex, 0);
	Check("assaulter: leaves", storm->DestinationsSet == 1 && storm->Scatters == 1 && storm->Limbos == 0);
	Soldier * const plain = Trooper(me);
	held->FiringOccupantIndex = 3;
	plain->InfantryClass::OccupyBuilding(held);
	Check("neither: nothing", held->FiringOccupantIndex == 3 && plain->Scatters == 0 && plain->DestinationsSet == 0);
}

void TestEngineer()
{
	// An engineer at an enemy Capturable building: captured.
	Fresh();
	Soldier * const engineer = Trooper(me);
	engineer->Type->Engineer = true;
	Structure * const plant = Building(enemy);
	plant->Type->Capturable = true;
	engineer->CurrentMission = Mission::Capture;
	engineer->Destination = plant;
	engineer->InfantryClass::UpdatePosition(2);
	Check("capture: the owner robbed", enemy->HasBeenThieved);
	Check("capture: the engineer's owner, announced", plant->OwningHousesSet == 1 && plant->LastOwningHouseSet == me
		&& plant->LastOwningHouseAnnounce);
	CheckIs("capture: the hijacker's type", plant->HijackerInfantryType, 7);
	CheckIs("capture: GotHijacked", plant->Hijacks, 1);
	CheckIs("capture: the engineer is gone", engineer->UnInits, 1);

	// Being sold: the engineer leaves.
	Fresh();
	Soldier * const late = Trooper(me);
	late->Type->Engineer = true;
	Structure * const sold = Building(enemy);
	sold->Type->Capturable = true;
	sold->CurrentMission = Mission::Selling;
	late->CurrentMission = Mission::Patrol;
	late->Target = sold;
	late->InfantryClass::UpdatePosition(2);
	Check("selling: left, not captured", late->Scatters == 1 && late->UnInits == 0 && sold->OwningHousesSet == 0
		&& !enemy->HasBeenThieved);

	// A MultiEngineer game above ConditionRed: damaged instead.
	// Strength 100, red 0.25: cut = Ftol(12.5) = 12; at full health the
	// cap 100 x (1 - 0.125) x 0.5 = 43.75 wins (43); at 50 health 50 - 12
	// = 38 is less.
	for (int health : {100, 50}) {
		Fresh();
		SessionClass::Instance.GameMode = 1;
		SessionClass::Instance.Config.MultiEngineer = true;
		Soldier * const engineer2 = Trooper(me);
		engineer2->Type->Engineer = true;
		Structure * const target = Building(enemy);
		target->Type->Capturable = true;
		target->Health = health;
		engineer2->CurrentMission = Mission::Capture;
		engineer2->Destination = target;
		engineer2->InfantryClass::UpdatePosition(2);
		Check("multi engineer: damaged with C4, defenses ignored", target->DamagesReceived == 1
			&& target->LastDamageWarhead == c4 && target->LastDamageAttacker == engineer2
			&& target->LastDamageIgnoredDefenses && target->LastDamageDistance == 0);
		CheckIs("multi engineer: the damage", target->LastDamage, health == 100 ? 43 : 38);
		Check("multi engineer: not captured, gone", target->OwningHousesSet == 0 && engineer2->UnInits == 1);
	}
	// At or below ConditionRed (25 of 100): captured after all.
	Fresh();
	SessionClass::Instance.GameMode = 1;
	SessionClass::Instance.Config.MultiEngineer = true;
	Soldier * const engineer3 = Trooper(me);
	engineer3->Type->Engineer = true;
	Structure * const weak = Building(enemy);
	weak->Type->Capturable = true;
	weak->Health = 25;
	engineer3->CurrentMission = Mission::Capture;
	engineer3->Destination = weak;
	engineer3->InfantryClass::UpdatePosition(2);
	Check("multi engineer at red: captured", weak->DamagesReceived == 0 && weak->OwningHousesSet == 1);

	// A friendly building: left at full health, repaired otherwise.
	Fresh();
	Soldier * const fixer = Trooper(me);
	fixer->Type->Engineer = true;
	Structure * const own = Building(me);
	fixer->CurrentMission = Mission::Capture;
	fixer->Destination = own;
	fixer->InfantryClass::UpdatePosition(2);
	Check("friendly, full health: left", fixer->Scatters == 1 && own->Repairs == 0 && fixer->UnInits == 0);
	Fresh();
	Soldier * const fixer2 = Trooper(me);
	fixer2->Type->Engineer = true;
	Structure * const hurt = Building(me);
	hurt->Health = 60;
	fixer2->CurrentMission = Mission::Capture;
	fixer2->Destination = hurt;
	fixer2->InfantryClass::UpdatePosition(2);
	Check("friendly, hurt: repaired, gone", hurt->Repairs == 1 && fixer2->UnInits == 1 && fixer2->Scatters == 0);

	// Not an engineer nor an agent: it leaves.
	Fresh();
	Soldier * const grunt = Trooper(me);
	Structure * const foe = Building(enemy);
	grunt->CurrentMission = Mission::Capture;
	grunt->Destination = foe;
	grunt->InfantryClass::UpdatePosition(2);
	Check("plain soldier: left", grunt->Scatters == 1 && grunt->DestinationsSet == 1 && grunt->UnInits == 0);

	// An engineer at a bridge repair hut: the bridge around is mended
	// (RepairWood/ConcreteBridgeAt, their own tests; here none is there)
	// and the hut hijacked. Library Alpha 2 (RockPatch 1.05,
	// TrainBridgeSet): with a rail tile near (the rail set here at 200),
	// the concrete call has a rail bridge in hand (seen in the hut tests
	// w13l_bombdetonate and w18l_buildingupdate, which pick the same way);
	// none is left in hand afterwards.
	for (bool library : {false, true}) {
		Fresh();
		int const savedSound = world->Rules.RepairBridgeSound;
		world->Rules.RepairBridgeSound = -1;
		Soldier * const mender = Trooper(enemy); // no EVA: not the player's
		mender->Type->Engineer = true;
		Structure * const hut = Building(me);
		hut->Type->BridgeRepairHut = true;
		world->At(4, 4).IsoTileTypeIndex = 205;
		if (library) {
			Alpha2Rail::Choose(200);
		}
		mender->CurrentMission = Mission::Capture;
		mender->Destination = hut;
		mender->InfantryClass::UpdatePosition(2);
		Check(library ? "hut alpha2: hijacked, no rail bridge left in hand" : "hut: hijacked",
			hut->Hijacks == 1 && Library::Alpha2::Work_Set(true, 100) == 100);
		Library::Clear();
		world->At(4, 4).IsoTileTypeIndex = 0xFFFF;
		world->Rules.RepairBridgeSound = savedSound;
	}
}

void TestEnter()
{
	// Into a building that answers RequestCompleteEnter.
	Fresh();
	Soldier * const soldier = Trooper(me);
	Structure * const bunker = Building(me);
	soldier->CurrentMission = Mission::Enter;
	soldier->Destination = bunker;
	soldier->MissionAccumulateTime = 9;
	soldier->FirstLinkAnswer = RadioCommand::AnswerPositive;
	soldier->InfantryClass::UpdatePosition(2);
	Check("enter building: asked to complete", soldier->FirstLinkSent == 1
		&& soldier->LastFirstLink == RadioCommand::RequestCompleteEnter);
	Check("enter building: linked", soldier->Sent == 1 && soldier->LastCommand == RadioCommand::RequestLink
		&& soldier->LastCommandTarget == bunker);
	Check("enter building: a passenger", bunker->Passengers.NumPassengers == 1 && bunker->Passengers.FirstPassenger == soldier);
	// Limbo once here and once more by PassengersClass::AddPassenger.
	Check("enter building: off the map, motion aborted", soldier->Limbos == 2 && soldier->Destination == nullptr);
	CheckIs("enter building: mission time reset", soldier->MissionAccumulateTime, 0);

	// An InfantryAbsorb building with extra power: absorbed, power rechecked.
	Fresh();
	Soldier * const fuel = Trooper(me);
	Structure * const reactor = Building(me);
	reactor->Type->InfantryAbsorb = true;
	reactor->Type->ExtraPowerBonus = 5;
	me->RecheckPower = false;
	fuel->CurrentMission = Mission::Enter;
	fuel->Target = reactor;
	fuel->FirstLinkAnswer = RadioCommand::AnswerPositive;
	fuel->InfantryClass::UpdatePosition(2);
	Check("absorbed: no radio link, power rechecked", fuel->Absorbed && fuel->Sent == 0 && me->RecheckPower);

	// The building says no: nothing but the rest of the update.
	Fresh();
	Soldier * const refused = Trooper(me);
	Structure * const shut = Building(me);
	refused->CurrentMission = Mission::Enter;
	refused->Destination = shut;
	refused->InfantryClass::UpdatePosition(2);
	Check("refused: not inside", shut->Passengers.NumPassengers == 0 && refused->Limbos == 0);
	Check("refused: FootClass's body at the end", !refused->unknown_bool_6B0);

	// Into a transport in the same cell.
	Fresh();
	Soldier * const rider = Trooper(me);
	FakeUnit * const bus = new FakeUnit;
	bus->Type = new UnitTypeClass;
	bus->Type->Strength = 100;
	bus->Owner = me;
	bus->AbstractFlags = FootFlags;
	Place(*bus, Centre(5, 5));
	world->At(5, 5).FirstObject = bus;
	bus->NextObject = nullptr;
	rider->CurrentMission = Mission::Enter;
	rider->Destination = bus;
	rider->OnBridge = true;
	world->At(5, 5).AltObject = bus; // on the bridge it looks there
	rider->CommandAnswer = RadioCommand::AnswerPositive;
	rider->InfantryClass::UpdatePosition(2);
	Check("transport: asked QueryCanEnter", rider->Sent == 1 && rider->LastCommand == RadioCommand::QueryCanEnter
		&& rider->LastCommandTarget == bus);
	Check("transport: aboard", rider->Transporter == bus && bus->Passengers.NumPassengers == 1
		&& bus->Passengers.FirstPassenger == rider);
	// Limbo here and in the transport's AddPassenger.
	Check("transport: off the bridge, off the map, undiscovered", !rider->OnBridge && rider->Limbos == 2
		&& rider->Undiscovers == 1);
	world->At(5, 5).AltObject = nullptr;

	// LIBRARY Delta4 (Phobos 0.4): the same rider listed on the deck (as
	// TeleportLocomotionClass::Process leaves one, marked Down there).
	// FootClass::Mark(Up) takes it out of the list its OnBridge names: off
	// the bridge (gamemd's Limbo after the branch) it stays on the deck's
	// list. From Delta 4 the branch marks it Up while still on the bridge.
	for (int library = 0; library < 2; ++library) {
		Fresh();
		Soldier * const chrono = Trooper(me);
		chrono->Type->AllowCellContent = true;
		FakeUnit * const ifv = new FakeUnit;
		ifv->Type = new UnitTypeClass;
		ifv->Type->Strength = 100;
		ifv->Owner = me;
		ifv->AbstractFlags = FootFlags;
		Place(*ifv, Centre(5, 5));
		world->At(5, 5).FirstObject = nullptr;
		world->At(5, 5).AltObject = chrono; // the rider, then the transport
		chrono->NextObject = ifv;
		ifv->NextObject = nullptr;
		chrono->CurrentMission = Mission::Enter;
		chrono->Destination = ifv;
		chrono->OnBridge = true;
		chrono->CommandAnswer = RadioCommand::AnswerPositive;
		chrono->RealMark = true;
		static GroundMotor legs; // the ground layer, which FootClass::Mark asks
		chrono->Locomotor = &legs;
		Library::Clear();
		if (library == 1) {
			Library::Select(Library::Id::Delta4);
		}
		chrono->InfantryClass::UpdatePosition(2);
		Check("deck: aboard", chrono->Transporter == ifv && !chrono->OnBridge);
		if (library == 0) {
			Check("deck: gamemd, not marked here", chrono->Marks == 0 && chrono->IsOnMap);
			// What Limbo's Mark(Up) does after the branch.
			chrono->FootClass::Mark(MarkType::Up);
			Check("deck: gamemd, still on the deck's list", world->At(5, 5).AltObject == chrono);
		} else {
			Check("deck: Delta4, marked Up while on the bridge", chrono->Marks == 1
				&& chrono->LastMark == MarkType::Up && chrono->MarkedOnBridge && !chrono->IsOnMap);
			Check("deck: Delta4, off the deck's list", world->At(5, 5).AltObject == ifv && chrono->NextObject == nullptr);
			// Limbo's Mark(Up) after it does nothing more.
			Check("deck: Delta4, a second Mark(Up) does nothing", !chrono->FootClass::Mark(MarkType::Up)
				&& world->At(5, 5).AltObject == ifv);
		}
		Library::Clear();
		world->At(5, 5).AltObject = nullptr;
		world->At(5, 5).FirstObject = nullptr;
	}

	// The transport says no: Guard, scattered from the zero position.
	Fresh();
	Soldier * const turned = Trooper(me);
	FakeUnit * const full = new FakeUnit;
	full->Type = new UnitTypeClass;
	full->Owner = me;
	full->AbstractFlags = FootFlags;
	Place(*full, Centre(5, 5));
	world->At(5, 5).FirstObject = full;
	full->NextObject = nullptr;
	turned->CurrentMission = Mission::Enter;
	turned->Destination = full;
	turned->InfantryClass::UpdatePosition(2);
	Check("transport refused: no destination, Guard queued", turned->DestinationsSet == 1
		&& turned->LastDestinationSet == nullptr && turned->QueuedMission == Mission::Guard);
	Check("transport refused: scattered from zero", turned->Scatters == 1 && turned->LastScatter.X == 0
		&& turned->LastScatter.Y == 0 && turned->LastScatter.Z == 0 && turned->LastScatterMission
		&& turned->LastScatterDestination);
}

void TestC4()
{
	Fresh();
	Soldier * const sapper = Trooper(me);
	sapper->Type->C4 = true;
	Structure * const target = Building(enemy);
	sapper->CurrentMission = Mission::Sabotage;
	sapper->Destination = target;
	sapper->InfantryClass::UpdatePosition(2);
	Check("c4: planted by the sapper", target->C4Applied && target->C4AppliedBy == sapper);
	Check("c4: the fuse, C4Delay x 900 chopped", target->C4Timer.StartTime == 100 && target->C4Timer.TimeLeft == 26);
	CheckIs("c4: the flash, half the fuse", target->LastFlash, 13);
	Check("c4: rearming with weapon 1", sapper->LastRofWeapon == 1 && sapper->RearmTimer.StartTime == 100
		&& sapper->RearmTimer.TimeLeft == 45);
	Check("c4: uncloaked, motion aborted, scattered", sapper->Uncloaks == 1 && sapper->Destination == nullptr
		&& sapper->Scatters == 1 && sapper->DestinationsSet == 0);

	// Already planted: only leaves (no destination, rearm, scatter).
	Fresh();
	Soldier * const second = Trooper(me);
	second->Type->C4 = true;
	Structure * const done = Building(enemy);
	done->C4Applied = true;
	done->C4Timer.TimeLeft = 500;
	second->CurrentMission = Mission::Sabotage;
	second->Destination = done;
	second->InfantryClass::UpdatePosition(2);
	Check("c4 planted: fuse untouched, no flash", done->C4Timer.TimeLeft == 500 && done->Flashes == 0);
	Check("c4 planted: leaves", second->DestinationsSet == 1 && second->LastDestinationSet == nullptr
		&& second->Scatters == 1 && second->Uncloaks == 0 && second->RearmTimer.TimeLeft == 45);
}

void TestTail()
{
	// Nothing to do: idle; the next mission and the sight; FootClass's body.
	Fresh();
	Soldier * const idle = Trooper(me);
	idle->CurrentMission = Mission::Guard;
	idle->InfantryClass::UpdatePosition(2);
	Check("idle: EnterIdleMode(false, true)", idle->EnterIdles == 1 && !idle->LastEnterIdleInitial
		&& idle->LastEnterIdleUnused);
	Check("idle: the sight slots", idle->SightOuter == 1 && idle->Sights == 1);
	Check("idle: FootClass's body", !idle->unknown_bool_6B0 && idle->DamagesReceived == 0);

	// A queued mission: not idle.
	Fresh();
	Soldier * const busy = Trooper(me);
	busy->QueuedMission = Mission::Hunt;
	busy->Ready = false; // the queued mission stays queued
	busy->InfantryClass::UpdatePosition(2);
	CheckIs("queued: not idle", busy->EnterIdles, 0);

	// Tethered: NotifyUnloaded to the link.
	Fresh();
	Soldier * const tied = Trooper(me);
	tied->IsTether = true;
	tied->InfantryClass::UpdatePosition(2);
	Check("tethered: NotifyUnloaded", tied->FirstLinkSent == 1 && tied->LastFirstLink == RadioCommand::NotifyUnloaded);

	// Standing still on water: its Health in C4 damage, no FootClass body.
	for (LandType land : {LandType::Water, LandType::Rock}) {
		Fresh();
		world->At(5, 5).Land = land;
		Soldier * const wet = Trooper(me);
		wet->Health = 60;
		wet->InfantryClass::UpdatePosition(2);
		Check("water or rock: drowned with its health", wet->DamagesReceived == 1 && wet->LastDamage == 60
			&& wet->LastDamageWarhead == c4 && wet->LastDamageAttacker == nullptr && wet->LastDamageIgnoredDefenses);
		Check("water or rock: FootClass's body not reached", wet->unknown_bool_6B0);
	}
	// A C4 soldier, or one on a bridge head, stays alive there.
	Fresh();
	world->At(5, 5).Land = LandType::Water;
	Soldier * const diver = Trooper(me);
	diver->Type->C4 = true;
	diver->InfantryClass::UpdatePosition(2);
	Check("water, C4: alive", diver->DamagesReceived == 0 && !diver->unknown_bool_6B0);
	Fresh();
	world->At(5, 5).Land = LandType::Water;
	world->At(5, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Soldier * const crosser = Trooper(me);
	crosser->OnBridge = true;
	crosser->InfantryClass::UpdatePosition(2);
	CheckIs("water, on a bridge head: alive", crosser->DamagesReceived, 0);
	Fresh();
	world->At(5, 5).Land = LandType::Water;
	Soldier * const swimmer = Trooper(me);
	swimmer->OnBridge = true; // on a bridge, but not at its head
	swimmer->InfantryClass::UpdatePosition(2);
	CheckIs("water, on the bridge off its head: drowned", swimmer->DamagesReceived, 1);
	world->At(5, 5).Flags = 0;
	world->At(5, 5).Land = LandType::Clear;

	// Library Delta 4 (Phobos 0.4): a soldier whose SpeedType moves on the
	// ground lives there (Amphibious, 6, on water here; Winged anywhere);
	// a Foot one drowns as before, and Delta 3 drowns the amphibious one.
	float & wet = GroundType::Array[static_cast<int>(LandType::Water)].Cost[6];
	float const savedWet = wet;
	wet = 1.0f;
	for (int library = 0; library < 2; ++library) {
		Library::Clear();
		Library::Select(library == 0 ? Library::Id::Delta3 : Library::Id::Delta4);
		Fresh();
		world->At(5, 5).Land = LandType::Water;
		Soldier * const frog = Trooper(me);
		int const savedSpeed = frog->Type->SpeedType;
		frog->Type->SpeedType = 6;
		frog->InfantryClass::UpdatePosition(2);
		CheckIs(library == 0 ? "delta3 amphibious on water: drowned" : "delta4 amphibious on water: alive",
			frog->DamagesReceived, library == 0 ? 1 : 0);
		if (library == 1) {
			Check("delta4 amphibious: FootClass's body", !frog->unknown_bool_6B0);
			Fresh();
			world->At(5, 5).Land = LandType::Rock;
			Soldier * const rock = Trooper(me);
			rock->Type->SpeedType = 6;
			rock->InfantryClass::UpdatePosition(2);
			CheckIs("delta4 amphibious on rock: dies", rock->DamagesReceived, 1);
			Fresh();
			world->At(5, 5).Land = LandType::Rock;
			Soldier * const flyer = Trooper(me);
			flyer->Type->SpeedType = 4;
			flyer->InfantryClass::UpdatePosition(2);
			CheckIs("delta4 winged on rock: alive", flyer->DamagesReceived, 0);
			Fresh();
			world->At(5, 5).Land = LandType::Water;
			Soldier * const walker = Trooper(me);
			walker->Type->SpeedType = 0;
			walker->InfantryClass::UpdatePosition(2);
			CheckIs("delta4 foot on water: drowned", walker->DamagesReceived, 1);
			walker->Type->SpeedType = savedSpeed;
		}
		frog->Type->SpeedType = savedSpeed;
	}
	Library::Clear();
	wet = savedWet;
	world->At(5, 5).Land = LandType::Clear;
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	me = new HouseClass;    // never deleted
	enemy = new HouseClass; // never deleted
	me->ArrayIndex = 0;
	enemy->ArrayIndex = 1;
	me->Type = new HouseTypeClass;    // never deleted
	enemy->Type = new HouseTypeClass; // never deleted
	houses[0] = me;
	houses[1] = enemy;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	c4 = new WarheadTypeClass; // never deleted

	TestNotArrived();
	TestEaten();
	TestOccupy();
	TestEngineer();
	TestEnter();
	TestC4();
	TestTail();

	Game::IsActive = false;
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w20a_infantry_position: all passed\n");
	return 0;
}
