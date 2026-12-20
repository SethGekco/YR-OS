// A building changes hands (wave 12a).
// VERIFIES 0x448260 (BuildingClass::SetOwningHouse)
//
// Expected values by hand from the disassembly. The building stays in limbo
// (TechnoClass's body, 0x7014A0, converted and verified by w11a_owner_test,
// then only clears the orders and registers the destruction); the slots
// the body calls are recorded in order on the building. The fake's slot
// 245 stays a recorder: the body is run by its qualified name. The links'
// slot 245 is the fake's recorder, so a link keeps its owner. Speech is
// seen as the announcement waiting in the announcer's queues (a stream
// without a device: nothing plays).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "convert/colorscheme.h"
#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "power/powerclass.h"
#include "radar/radareventclass.h"
#include "session/sessionclass.h"

#include <string>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// What the body called, in order.
std::string events;

// The building: the slots SetOwningHouse calls, recorded.
struct Captive : FakeBuilding
{
	void SetTarget(AbstractClass * target) override { events += target == nullptr ? "target0 " : "target "; }
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		events += destination == nullptr && unknown ? "dest0 " : "dest ";
	}
	void QueueMission(Mission mission, bool start) override
	{
		events += "queue" + std::to_string(static_cast<int>(mission)) + (start ? "+ " : " ");
		if (RealMissions) {
			MissionClass::QueueMission(mission, start); // 0x5B35E0: a building is always ready (slot 128)
		}
	}
	bool RealMissions = false;
	void RegisterDestruction(TechnoClass * destroyer) override { events += destroyer == nullptr ? "destroyed0 " : "destroyed "; }
	void vt_entry_48C(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house) override
	{
		events += !outerRingsOnly && !unused && !forHouse && house == nullptr ? "unsight " : "unsight? ";
		OwnerAtUnsight = Owner;
	}
	void UpdateSight(bool outerRingsOnly, bool unused, bool forHouse, HouseClass * house, int range) override
	{
		events += !outerRingsOnly && !unused && !forHouse && house == nullptr && range == 0 ? "sight " : "sight? ";
	}
	void UpdateCloak(bool force) override
	{
		events += force ? "cloak+ " : "cloak ";
		RadiusAtCloak = CloakRadius;
		OwnerAtCloak = Owner;
	}
	void CreateGap() override { events += "gap "; }
	void DestroyGap() override { events += "ungap "; }
	void Place(bool captured) override { events += captured ? "place+ " : "place "; }
	void Sell(int control) override
	{
		events += "sell" + std::to_string(control) + " ";
		LevelAtSale = UpgradeLevel;
	}
	bool IsPowerOnline() const override
	{
		events += "power? ";
		return Online;
	}
	bool Online = false;
	HouseClass * OwnerAtUnsight = nullptr;
	HouseClass * OwnerAtCloak = nullptr;
	unsigned char RadiusAtCloak = 0;
	int LevelAtSale = -1;
};

// A radio link: hears every command, answers QueryMoving by Moving and
// everything else AnswerPositive.
template<class Base>
struct Link : Base
{
	using Base::Base;
	RadioCommand ReceiveCommand(TechnoClass *, RadioCommand command, AbstractClass *&) override
	{
		Heard.push_back(static_cast<int>(command));
		if (command == RadioCommand::QueryMoving) {
			return Moving ? RadioCommand::AnswerPositive : RadioCommand::AnswerNegative;
		}
		return RadioCommand::AnswerPositive;
	}
	std::vector<int> Heard;
	bool Moving = true;
};

struct Fixture
{
	HouseTypeClass CountryA;
	HouseTypeClass CountryB;
	HouseTypeClass Passive;
	HouseClass From;
	HouseClass To;
	HouseClass Neutral;
	BuildingTypeClass Plain;
};

Fixture * fixturePointer = nullptr;
#define fx (*fixturePointer)

CoordStruct const Spot{5 * 256 + 128, 5 * 256 + 128, 0};

// A building of `type` owned by `owner`, in limbo at Spot, counted by its
// owner (by the type's index: 0 for a type without one; the owners count
// by it, so every type a building takes has one).
void Make(Captive & building, BuildingTypeClass & type, HouseClass & owner)
{
	if (type.ArrayIndex < 0) {
		type.ArrayIndex = 0;
	}
	building.Type = &type;
	building.Owner = &owner;
	building.Location = Spot;
	building.InitialOwner = &owner;
	owner.AddTracking(&building);
}

// The building leaves its new owner's count and goes back to nobody.
void Done(Captive & building)
{
	if (building.Owner != nullptr) {
		building.Owner->RemoveTracking(&building);
	}
	Retire(building);
}

void Fresh()
{
	SessionClass::Instance.GameMode = 0;
	HouseClass::CurrentPlayer = nullptr;
	for (HouseClass * house : {&fx.From, &fx.To, &fx.Neutral}) {
		house->IsHumanPlayer = false;
		house->IsInPlayerControl = false;
		house->RecheckTechTree = false;
		house->ToCapture = nullptr;
	}
	PowerClass::Instance.PowerNeedRedraw = false;
	events.clear();
}

bool Only(DynamicVectorClass<BuildingClass *> const & list, BuildingClass const * building)
{
	return list.Count == 1 && list.Items[0] == building;
}

void TestSameOwner()
{
	Fresh();
	Captive building;
	Make(building, fx.Plain, fx.From);
	Check("same owner: false", !building.BuildingClass::SetOwningHouse(&fx.From, true));
	Check("same owner: nothing called, nothing changed", events.empty() && building.Owner == &fx.From
		&& !building.HasBeenCaptured && !fx.From.RecheckTechTree);
	Done(building);
}

// Every trait list, count and flag a capture moves, between two computer
// players in a campaign.
void TestTraits()
{
	Fresh();
	static BuildingTypeClass yard;
	yard.UnitRepair = true;
	yard.Grinding = true;
	yard.UnitAbsorb = true;
	yard.Bunker = true;
	yard.CanBeOccupied = true;
	yard.TechLevel = 1;
	yard.Cloning = true;
	yard.SecretLab = true;
	yard.PsychicDetectionRadius = 2;
	yard.FactoryPlant = true;
	yard.OrePurifier = true;
	yard.InfantryGainSelfHeal = 2;
	yard.UnitsGainSelfHeal = 3;
	yard.Helipad = true;
	yard.NumberOfDocks = 4;
	world.Rules.BuildConst.AddItem(&yard);

	Captive building;
	Make(building, yard, fx.From);
	building.ActuallyPlacedOnMap = true;
	building.IsPrimaryFactory = true;
	int const factories = FactoryClass::Array.Count;
	building.Factory = new FactoryClass;
	world.At(5, 5).Intensity_Normal = 777;
	// Another building of the old owner's in every list (in limbo: the
	// centre leaves it out).
	Captive other;
	other.Type = &yard;
	DynamicVectorClass<BuildingClass *> * const lists[] = {&fx.From.ConYards, &fx.From.UnitRepairStations,
		&fx.From.Grinders, &fx.From.Absorbers, &fx.From.Bunkers, &fx.From.Occupiables, &fx.From.CloningVats,
		&fx.From.SecretLabs, &fx.From.PsychicDetectionBuildings, &fx.From.FactoryPlants, &fx.From.Buildings};
	for (DynamicVectorClass<BuildingClass *> * list : lists) {
		list->AddItem(&other);
		list->AddItem(&building);
	}
	fx.From.NumOrePurifiers = 3;
	fx.From.InfantrySelfHeal = 5;
	fx.From.UnitsSelfHeal = 1;
	fx.From.AirportDocks = 10;
	fx.To.NumOrePurifiers = 0;
	fx.To.InfantrySelfHeal = 1;
	fx.To.UnitsSelfHeal = 0;
	fx.To.AirportDocks = 2;
	fx.To.ToCapture = &building;

	Check("traits: true", building.BuildingClass::SetOwningHouse(&fx.To, false));
	Check("traits: the new owner's", building.Owner == &fx.To);
	Check("traits: the calls in order (the sight taken back for the old owner, placed again as captured)",
		events == "unsight target0 dest0 queue5+ destroyed0 place+ " && building.OwnerAtUnsight == &fx.From);
	bool left = true;
	for (DynamicVectorClass<BuildingClass *> * list : lists) {
		left = left && Only(*list, &other);
	}
	Check("traits: out of every list of the old owner", left);
	Check("traits: into every list of the new owner", Only(fx.To.ConYards, &building)
		&& Only(fx.To.UnitRepairStations, &building) && Only(fx.To.Grinders, &building) && Only(fx.To.Absorbers, &building)
		&& Only(fx.To.Bunkers, &building) && Only(fx.To.Occupiables, &building) && Only(fx.To.CloningVats, &building)
		&& Only(fx.To.SecretLabs, &building) && Only(fx.To.PsychicDetectionBuildings, &building)
		&& Only(fx.To.FactoryPlants, &building) && Only(fx.To.Buildings, &building));
	Check("traits: the ore purifier counted over", fx.From.NumOrePurifiers == 2 && fx.To.NumOrePurifiers == 1);
	// 5 - 2 = 3; 1 - 3 stops at 0; the new owner gains both.
	Check("traits: the healing moves, never below 0", fx.From.InfantrySelfHeal == 3 && fx.From.UnitsSelfHeal == 0
		&& fx.To.InfantrySelfHeal == 3 && fx.To.UnitsSelfHeal == 3);
	Check("traits: the helipad's docks move", fx.From.AirportDocks == 6 && fx.To.AirportDocks == 6);
	Check("traits: the factory is gone", building.Factory == nullptr && FactoryClass::Array.Count == factories);
	Check("traits: captured, not primary, redrawn, with an engineer", building.HasBeenCaptured && !building.IsPrimaryFactory
		&& building.NeedsRedraw && building.HasEngineer);
	Check("traits: both owners recheck the tech tree", fx.From.RecheckTechTree && fx.To.RecheckTechTree);
	Check("traits: the old owner's ToCapture is left on the building, the new owner's cleared",
		fx.From.ToCapture == &building && fx.To.ToCapture == nullptr);
	Check("traits: the light from the cell", building.LightDrawn == 777);
	Check("traits: no speech for computer players", !PowerClass::Instance.PowerNeedRedraw);

	// The healing comes off only for a building that was placed; it is
	// added all the same.
	for (DynamicVectorClass<BuildingClass *> * list : lists) {
		list->Clear();
	}
	fx.To.Buildings.Clear();
	fx.To.ConYards.Clear();
	fx.To.UnitRepairStations.Clear();
	fx.To.Grinders.Clear();
	fx.To.Absorbers.Clear();
	fx.To.Bunkers.Clear();
	fx.To.Occupiables.Clear();
	fx.To.CloningVats.Clear();
	fx.To.SecretLabs.Clear();
	fx.To.PsychicDetectionBuildings.Clear();
	fx.To.FactoryPlants.Clear();
	building.ActuallyPlacedOnMap = false;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("not placed: the new owner gains, the old one keeps", fx.To.InfantrySelfHeal == 3 && fx.To.UnitsSelfHeal == 3
		&& fx.From.InfantrySelfHeal == 5 && fx.From.UnitsSelfHeal == 3);
	fx.From.Buildings.Clear();
	fx.From.ConYards.Clear();
	fx.From.UnitRepairStations.Clear();
	fx.From.Grinders.Clear();
	fx.From.Absorbers.Clear();
	fx.From.Bunkers.Clear();
	fx.From.Occupiables.Clear();
	fx.From.CloningVats.Clear();
	fx.From.SecretLabs.Clear();
	fx.From.PsychicDetectionBuildings.Clear();
	fx.From.FactoryPlants.Clear();
	fx.From.CalculateCostMultipliers();
	fx.To.CalculateCostMultipliers();
	world.Rules.BuildConst.Clear();
	Retire(other);
	Done(building);
}

// Library Delta 4 (Phobos 0.4): a building that changes hands during its
// buildup is not placed as captured, and the counts only a placed building
// holds stay where they are; gamemd places it (ending the buildup) and
// moves them (the old owner never had them; the buildup's own Place gives
// the new owner them again).
void TestBuildup()
{
	static BuildingTypeClass purifier;
	purifier.OrePurifier = true;
	purifier.InfantryGainSelfHeal = 2;
	purifier.UnitsGainSelfHeal = 3;
	purifier.Helipad = true;
	purifier.NumberOfDocks = 4;
	auto const clear = [] {
		for (HouseClass * house : {&fx.From, &fx.To}) {
			house->Buildings.Clear();
			house->ConYards.Clear();
		}
	};
	for (bool const delta4 : {false, true}) {
		Fresh();
		Library::Clear();
		if (delta4) {
			Library::Select(Library::Id::Delta4);
		}
		Captive building;
		Make(building, purifier, fx.From);
		building.ActuallyPlacedOnMap = false;
		building.CurrentMission = Mission::Construction;
		fx.From.NumOrePurifiers = 3;
		fx.From.InfantrySelfHeal = 5;
		fx.From.UnitsSelfHeal = 1;
		fx.From.AirportDocks = 10;
		fx.To.NumOrePurifiers = 0;
		fx.To.InfantrySelfHeal = 1;
		fx.To.UnitsSelfHeal = 0;
		fx.To.AirportDocks = 2;
		building.RealMissions = true;
		building.BuildingClass::SetOwningHouse(&fx.To, false);
		building.RealMissions = false;
		bool const placed = events.find("place+") != std::string::npos;
		if (delta4) {
			// The real QueueMission: Guard would start at once and end the
			// buildup before BuildingClass asks; it is not queued.
			Check("delta4 buildup: the buildup goes on", building.CurrentMission == Mission::Construction
				&& building.QueuedMission != Mission::Guard && events.find("queue5") == std::string::npos);
			Check("delta4 buildup: the new owner's, not placed as captured", building.Owner == &fx.To && !placed);
			Check("delta4 buildup: the counts stay", fx.From.NumOrePurifiers == 3 && fx.From.AirportDocks == 10
				&& fx.To.NumOrePurifiers == 0 && fx.To.InfantrySelfHeal == 1 && fx.To.UnitsSelfHeal == 0
				&& fx.To.AirportDocks == 2);
		} else {
			Check("buildup: Guard at once, placed as captured", building.Owner == &fx.To && placed
				&& building.CurrentMission == Mission::Guard);
			Check("buildup: the counts move", fx.From.NumOrePurifiers == 2 && fx.From.AirportDocks == 6
				&& fx.To.NumOrePurifiers == 1 && fx.To.InfantrySelfHeal == 3 && fx.To.UnitsSelfHeal == 3
				&& fx.To.AirportDocks == 6);
		}
		// Placed: Delta 4 moves them as gamemd does.
		if (delta4) {
			clear();
			building.ActuallyPlacedOnMap = true;
			events.clear();
			building.BuildingClass::SetOwningHouse(&fx.From, false);
			Check("delta4 buildup: placed, as gamemd", events.find("place+") != std::string::npos
				&& fx.From.NumOrePurifiers == 4 && fx.To.NumOrePurifiers == -1);
		}
		Library::Clear();
		clear();
		Done(building);
	}
	fx.From.CalculateCostMultipliers();
	fx.To.CalculateCostMultipliers();
}

// A neutral house's building that produces cash pays its startup money.
void TestCash()
{
	Fresh();
	static BuildingTypeClass derrick;
	derrick.ProduceCashStartup = 500;
	derrick.ProduceCashDelay = 90;
	Unsorted::CurrentFrame = 100;
	Captive building;
	Make(building, derrick, fx.Neutral);
	building.CashProductionTimer.StartTime = 7;
	building.CashProductionTimer.TimeLeft = 3;
	fx.To.Balance = 1000;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("cash: the startup money paid", fx.To.Balance == 1500);
	Check("cash: the timer started over", building.CashProductionTimer.StartTime == 100
		&& building.CashProductionTimer.TimeLeft == 90);
	// From a house that is not neutral: nothing.
	building.CashProductionTimer.StartTime = 7;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("cash: not from a player", fx.From.Balance == 0 && building.CashProductionTimer.StartTime == 7);
	// No startup money: nothing either.
	derrick.ProduceCashStartup = 0;
	building.Owner->RemoveTracking(&building);
	building.Owner = &fx.Neutral;
	fx.Neutral.AddTracking(&building);
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("cash: none to pay", fx.To.Balance == 1500 && building.CashProductionTimer.StartTime == 7);
	fx.To.Balance = 0;
	fx.To.Buildings.Clear();
	fx.From.Buildings.Clear();
	Done(building);
}

// A spy's bit for the new owner goes; a radar building recounts which
// houses its old owner shows the radar to.
void TestSpied()
{
	Fresh();
	static BuildingTypeClass radar;
	radar.Radar = true;
	static BuildingTypeClass plain;
	plain.ArrayIndex = 0;
	Captive building;
	Make(building, radar, fx.From);
	// The new owner's country is index 7: bit 0x80.
	building.DisplayProductionTo = 0x81;
	// The old owner's other buildings: a radar on the map (no health, so
	// the centre leaves it out), another building and a radar in limbo.
	Captive tower, shed, stored;
	tower.Type = &radar;
	tower.InLimbo = false;
	tower.Health = 0;
	tower.DisplayProductionTo = 0x20;
	shed.Type = &plain;
	shed.InLimbo = false;
	shed.Health = 0;
	shed.DisplayProductionTo = 0x40;
	stored.Type = &radar;
	stored.DisplayProductionTo = 0x08;
	fx.From.Buildings.AddItem(&tower);
	fx.From.Buildings.AddItem(&shed);
	fx.From.Buildings.AddItem(&stored);
	fx.From.Buildings.AddItem(&building);
	fx.From.RadarVisibleTo = 0xFF;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("spied: the new owner's bit goes", building.DisplayProductionTo == 0x01);
	Check("spied: the old owner's radar recounted from its radars on the map", fx.From.RadarVisibleTo == 0x20);

	// Not a radar: the bit goes, the old owner's radar stays.
	building.Type = &plain;
	building.DisplayProductionTo = 0x81 & ~0x80;
	building.DisplayProductionTo |= 1u << fx.CountryA.ArrayIndex;
	fx.To.RadarVisibleTo = 0x33;
	fx.To.Buildings.AddItem(&tower);
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("spied, no radar: the bit goes, the radar is left", building.DisplayProductionTo == 0x01
		&& fx.To.RadarVisibleTo == 0x33);
	// No bit: nothing.
	building.Type = &radar;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("not spied: nothing", building.DisplayProductionTo == 0x01 && fx.From.RadarVisibleTo == 0x20);
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	fx.From.RadarVisibleTo = 0;
	fx.To.RadarVisibleTo = 0;
	Retire(tower);
	Retire(shed);
	Retire(stored);
	Done(building);
}

// The announcer's queues empty, with a stream so requests are queued.
void Quiet()
{
	VoxClass::ClearQueues();
	VoxClass::Current = nullptr;
}

void TestSpeech()
{
	static AudioStream stream;
	VoxClass::QueuedInterrupts.InitHead();
	VoxClass::Criticals.InitHead();
	for (AudioListNode & queue : VoxClass::PriorityQueues) {
		queue.InitHead();
	}
	VoxClass::Reserved = nullptr;
	VoxClass::Current = nullptr;
	VoxClass::DisableCount = 0;
	int const ready = VoxClass::QueuesReady;
	VoxClass::QueuesReady = 1;
	VoxClass::Stream = &stream;
	int const first = VoxClass::Array.Count;
	VoxClass * const captured = new VoxClass("EVA_BuildingCaptured");
	VoxClass * const lost = new VoxClass("EVA_TechBuildingLost");
	VoxClass * const own = new VoxClass("EVA_OwnTechBuilding");
	static BuildingTypeClass hut;
	static BuildingTypeClass tech;
	tech.NeedsEngineer = true;
	tech.ArrayIndex = 0;
	tech.CaptureEvaEvent = first + 2;
	int const events0 = RadarEventClass::Array.Count;
	auto const waiting = [](VoxClass const * vox) { return vox->State == VoxClass::Waiting; };

	// The player takes a building: a radar event at its cell and
	// "EVA_BuildingCaptured"; the sidebar is redrawn. The player's own
	// building then also looks around.
	Fresh();
	fx.To.IsHumanPlayer = true;
	Captive building;
	Make(building, hut, fx.From);
	building.BuildingClass::SetOwningHouse(&fx.To, true);
	RadarEventClass const * const event = RadarEventClass::Array.Count == events0 + 1
		? RadarEventClass::Array.Items[events0] : nullptr;
	Check("speech: a radar event of kind 10 at the building's cell", event != nullptr && event->Type == 10
		&& event->MapCoords.X == 5 && event->MapCoords.Y == 5);
	Check("speech: EVA_BuildingCaptured", waiting(captured) && !waiting(lost) && !waiting(own));
	Check("speech: the sidebar redrawn", PowerClass::Instance.PowerNeedRedraw);
	Check("speech: the player's building looks around",
		events == "unsight target0 dest0 queue5+ destroyed0 place+ sight ");
	Quiet();

	// Not announced: no speech, the sidebar all the same.
	Fresh();
	fx.From.IsHumanPlayer = true;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("not announced: no speech", RadarEventClass::Array.Count == events0 + 1 && !waiting(captured)
		&& PowerClass::Instance.PowerNeedRedraw);
	// Taken by a neutral house: no speech.
	Fresh();
	fx.From.IsHumanPlayer = true;
	building.BuildingClass::SetOwningHouse(&fx.Neutral, true);
	Check("to a neutral house: no speech", RadarEventClass::Array.Count == events0 + 1 && !waiting(captured)
		&& PowerClass::Instance.PowerNeedRedraw);
	// Between two computer players: nothing at all.
	Fresh();
	building.BuildingClass::SetOwningHouse(&fx.From, true);
	Check("computer players: nothing", RadarEventClass::Array.Count == events0 + 1 && !waiting(captured)
		&& !PowerClass::Instance.PowerNeedRedraw);

	// A tech building the player loses: "EVA_TechBuildingLost", no radar
	// event; it is switched on.
	Fresh();
	fx.From.IsHumanPlayer = true;
	building.Type = &tech;
	building.BuildingClass::SetOwningHouse(&fx.To, true);
	Check("tech lost: EVA_TechBuildingLost only", waiting(lost) && !waiting(own) && !waiting(captured)
		&& RadarEventClass::Array.Count == events0 + 1);
	Check("tech lost: switched on", building.StuffEnabled && building.HasEngineer);
	Quiet();
	// One the player takes: its CaptureEvaEvent.
	Fresh();
	fx.From.IsHumanPlayer = true;
	building.BuildingClass::SetOwningHouse(&fx.From, true);
	Check("tech taken: the type's announcement", waiting(own) && !waiting(lost) && !waiting(captured));
	Quiet();
	// No CaptureEvaEvent: nothing.
	Fresh();
	fx.To.IsHumanPlayer = true;
	tech.CaptureEvaEvent = -1;
	building.BuildingClass::SetOwningHouse(&fx.To, true);
	Check("tech taken, no announcement of its own: nothing", !waiting(own) && !waiting(lost) && !waiting(captured));
	Quiet();

	while (RadarEventClass::Array.Count > events0) {
		delete RadarEventClass::Array.Items[RadarEventClass::Array.Count - 1];
		if (RadarEventClass::Array.Count > events0) {
			--RadarEventClass::Array.Count;
		}
	}
	delete own;
	delete lost;
	delete captured;
	VoxClass::Stream = nullptr;
	VoxClass::QueuesReady = ready;
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	fx.Neutral.Buildings.Clear();
	Done(building);
}

// The player loses a construction yard: the building being placed is
// dropped.
void TestConYard()
{
	Fresh();
	static BuildingTypeClass yard;
	yard.ConstructionYard = true;
	Captive building;
	Make(building, yard, fx.From);
	fx.From.IsHumanPlayer = true;
	Captive placing;
	DisplayClass & display = DisplayClass::Instance;
	display.CurrentBuilding = &placing;
	display.CurrentBuildingType = &yard;
	display.CurrentBuildingOwnerArrayIndex = 3;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("yard lost: the placement dropped", display.CurrentBuilding == nullptr && display.CurrentBuildingType == nullptr
		&& display.CurrentBuildingOwnerArrayIndex == -1);
	// Lost by a computer player: kept.
	Fresh();
	display.CurrentBuilding = &placing;
	display.CurrentBuildingType = &yard;
	display.CurrentBuildingOwnerArrayIndex = 3;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("yard lost by a computer: the placement kept", display.CurrentBuilding == &placing
		&& display.CurrentBuildingType == &yard && display.CurrentBuildingOwnerArrayIndex == 3);
	display.CurrentBuilding = nullptr;
	display.CurrentBuildingType = nullptr;
	display.CurrentBuildingOwnerArrayIndex = -1;
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	Retire(placing);
	Done(building);
}

// The cloak and gap generators: taken back before the owner changes, put
// up again after when the building works.
void TestGenerators()
{
	static BuildingTypeClass cloak;
	cloak.CloakGenerator = true;
	cloak.CloakRadiusInCells = 3;
	Fresh();
	Captive building;
	Make(building, cloak, fx.From);
	fx.To.HasCloakingRanges = 0;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("cloak, no power: the calls in order", events == "cloak+ unsight target0 dest0 queue5+ destroyed0 power? place+ ");
	Check("cloak: the new owner has cloaking ranges", fx.To.HasCloakingRanges == 1);
	// The radius noted (3) is overwritten with 1 before the cloak is
	// updated, by the old owner.
	Check("cloak: radius 1 at the update, the old owner's", building.RadiusAtCloak == 1 && building.OwnerAtCloak == &fx.From);
	Check("cloak, no power: taken back", building.HasCloakingData == -1 && building.CloakRadius == 1);
	// With power: put up again; the radius stays unless it equals the
	// type's.
	Fresh();
	building.Online = true;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("cloak, power: put up again, the radius kept", events == "cloak+ unsight target0 dest0 queue5+ destroyed0 power? place+ "
		&& building.HasCloakingData == 1 && building.CloakRadius == 1);
	cloak.CloakRadiusInCells = 1;
	Fresh();
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("cloak, power, a radius of 1: cleared", building.HasCloakingData == 1 && building.CloakRadius == 0);

	static BuildingTypeClass gap;
	gap.GapGenerator = true;
	gap.ArrayIndex = 0;
	building.Type = &gap;
	Fresh();
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("gap, power: closed and opened again", events == "ungap unsight target0 dest0 queue5+ destroyed0 power? gap place+ ");
	Fresh();
	building.Online = false;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("gap, no power: only closed", events == "ungap unsight target0 dest0 queue5+ destroyed0 power? place+ ");
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	fx.To.HasCloakingRanges = 0;
	Done(building);
}

// A laser fence post: its fences come down (none here) and, in limbo, its
// fence frame is cleared; not while the scenario starts.
void TestFencePost()
{
	static BuildingTypeClass post;
	post.LaserFencePost = true;
	Fresh();
	Captive building;
	Make(building, post, fx.From);
	building.LaserFenceFrame = 0x30;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("fence post: the frame cleared", building.LaserFenceFrame == 0);
	building.LaserFenceFrame = 0x30;
	Unsorted::ScenarioInit = 1;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Unsorted::ScenarioInit = 0;
	Check("fence post, scenario starting: kept", building.LaserFenceFrame == 0x30);
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	Done(building);
}

// Game mode 4 counts the captured buildings by type.
void TestCapturedCount()
{
	Fresh();
	SessionClass::Instance.GameMode = 4;
	static BuildingTypeClass hut;
	hut.ArrayIndex = 6;
	Captive building;
	Make(building, hut, fx.From);
	building.InitialOwner = &fx.To; // no sale
	fx.To.CapturedBuildings.PopulateUnitCount(10);
	fx.From.CapturedBuildings.PopulateUnitCount(10);
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("mode 4: counted for the new owner", fx.To.CapturedBuildings.GetArray()[6] == 1
		&& fx.To.CapturedBuildings.GetUnitCount() == 1);
	hut.DontScore = true;
	building.InitialOwner = &fx.From;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("mode 4, DontScore: not counted", fx.From.CapturedBuildings.GetUnitCount() == 0);
	hut.DontScore = false;
	SessionClass::Instance.GameMode = 3;
	building.InitialOwner = &fx.To;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("mode 3: not counted", fx.To.CapturedBuildings.GetUnitCount() == 1);
	fx.To.CapturedBuildings.PopulateUnitCount(0);
	fx.From.CapturedBuildings.PopulateUnitCount(0);
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	Done(building);
}

// A computer player that takes a player's building in a multiplayer game
// sells its upgrades back, then the building.
void TestSale()
{
	static BuildingTypeClass base;
	static BuildingTypeClass first;
	static BuildingTypeClass second;
	first.Cost = 800;
	second.Cost = 1000;
	auto const upgraded = [](Captive & building) {
		building.UpgradeLevel = 2;
		building.Upgrades[0] = &first;
		building.Upgrades[1] = &second;
	};

	Fresh();
	SessionClass::Instance.GameMode = 3;
	Captive building;
	Make(building, base, fx.From);
	upgraded(building);
	fx.To.Balance = 0;
	fx.To.RecheckPower = false;
	fx.To.RecheckRadar = false;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("sale: the upgrades refunded in full to the new owner", fx.To.Balance == 1800);
	Check("sale: no upgrades left", building.UpgradeLevel == 0 && building.Upgrades[0] == nullptr && building.Upgrades[1] == nullptr);
	Check("sale: power and radar rechecked", fx.To.RecheckPower && fx.To.RecheckRadar);
	Check("sale: sold last", events == "unsight target0 dest0 queue5+ destroyed0 place+ sell1 " && building.LevelAtSale == 0);

	// Back to the first owner: no sale.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	upgraded(building);
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("no sale: back to the first owner", events == "unsight target0 dest0 queue5+ destroyed0 place+ "
		&& building.UpgradeLevel == 2);
	// To a human player: no sale.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	fx.To.IsHumanPlayer = true;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("no sale: a human player's", events.find("sell") == std::string::npos && building.UpgradeLevel == 2);
	// Taken from a neutral first owner: no sale.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	building.InitialOwner = &fx.Neutral;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("no sale: first owned by a neutral house", events.find("sell") == std::string::npos && building.UpgradeLevel == 2);
	// A campaign: no sale.
	Fresh();
	building.InitialOwner = &fx.To;
	building.BuildingClass::SetOwningHouse(&fx.Neutral, false);
	Check("no sale: a campaign", events.find("sell") == std::string::npos && building.UpgradeLevel == 2);
	// No upgrades: only the sale.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	building.UpgradeLevel = 0;
	building.Upgrades[0] = nullptr;
	building.Upgrades[1] = nullptr;
	fx.From.Balance = 0;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("sale, no upgrades: sold, nothing paid", events.find("sell1") != std::string::npos && fx.From.Balance == 0);
	fx.To.Balance = 0;
	fx.To.RecheckPower = false;
	fx.To.RecheckRadar = false;
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	fx.Neutral.Buildings.Clear();
	Done(building);
}

// The radio links: a foot that wants to move and stands at the dock
// changes hands and is linked again; the others are told to leave. A link
// that is no foot sends the two to the first link instead.
void TestLinks()
{
	Fresh();
	Captive building;
	Make(building, fx.Plain, fx.From);
	building.RadioLinks.SetCapacity(4, nullptr);
	Link<FakeFoot> near(AbstractType::Unit), far(AbstractType::Unit), still(AbstractType::Unit);
	Link<FakeTechno> strange(AbstractType::Building);
	// 30, 40: 50 leptons from the dock (the building's position).
	near.Location = CoordStruct{Spot.X + 30, Spot.Y + 40, 0};
	near.IsTether = true;
	// Exactly 64 away: too far.
	far.Location = CoordStruct{Spot.X + 64, Spot.Y, 0};
	still.Location = Spot;
	still.Moving = false;
	building.RadioLinks.Items[0] = &near;
	building.RadioLinks.Items[1] = &far;
	building.RadioLinks.Items[2] = &still;
	building.RadioLinks.Items[3] = &strange;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	// QueryMoving 19, NotifyLeave 23, NotifyUnlink 3, RequestLink 2.
	Check("links: the near one asked, unlinked through the strange link, linked again",
		near.Heard == std::vector<int>{19, 23, 3, 2} && building.RadioLinks.Items[0] == &near);
	Check("links: the near one handed over, announced", near.OwningHousesSet == 1 && near.LastOwningHouseSet == &fx.To
		&& near.LastOwningHouseAnnounce);
	Check("links: tethered again", building.IsTether && near.IsTether);
	Check("links: the far one told to leave", far.Heard == std::vector<int>{19, 23, 3} && far.OwningHousesSet == 0
		&& building.RadioLinks.Items[1] == nullptr);
	Check("links: the one that does not move told to leave", still.Heard == std::vector<int>{19, 23, 3}
		&& still.OwningHousesSet == 0 && building.RadioLinks.Items[2] == nullptr);
	Check("links: the one that is no foot is not asked and stays", strange.Heard.empty() && strange.OwningHousesSet == 0
		&& building.RadioLinks.Items[3] == &strange);

	// A weapons factory hands over a link at any distance; a link that
	// was not tethered is not tethered again.
	static BuildingTypeClass factory;
	factory.WeaponsFactory = true;
	factory.ArrayIndex = 0;
	building.Type = &factory;
	building.IsTether = false;
	far.Heard.clear();
	building.RadioLinks.Items[0] = &far;
	building.RadioLinks.Items[1] = nullptr;
	building.RadioLinks.Items[2] = nullptr;
	building.RadioLinks.Items[3] = nullptr;
	building.BuildingClass::SetOwningHouse(&fx.From, false);
	Check("weapons factory: handed over at 64, still linked (not asked again)", far.Heard == std::vector<int>{19}
		&& far.LastOwningHouseSet == &fx.From && building.RadioLinks.Items[0] == &far);
	Check("weapons factory: not tethered", !building.IsTether && !far.IsTether);
	// LIBRARY Delta6 BuildingRadioLink.SyncOwner=no (Phobos 0.5): the
	// link keeps its owner and is told to leave.
	CCINIClass ini;
	ini.WriteString("General", "BuildingRadioLink.SyncOwner", "no");
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Library::Read_General(&ini);
	far.Heard.clear();
	int const sets = far.OwningHousesSet;
	building.BuildingClass::SetOwningHouse(&fx.To, false);
	Check("SyncOwner=no: told to leave, its owner kept", far.Heard == std::vector<int>{19, 23, 3}
		&& far.OwningHousesSet == sets && building.RadioLinks.Items[0] == nullptr);
	Library::Clear();
	building.RadioLinks.Items[0] = nullptr;
	fx.From.Buildings.Clear();
	fx.To.Buildings.Clear();
	Done(building);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	// ColorScheme::Array[0], a scheme without a light convert: what
	// TechnoClass::GetRemapColour (0x705D70, wave 12b) answers for an owner
	// of colour 0 is null, as before.
	new ColorScheme();
	static Fixture fixture;
	fixturePointer = &fixture;
	fx.CountryA.ArrayIndex = 6;
	fx.CountryB.ArrayIndex = 7;
	fx.Passive.ArrayIndex = 8;
	fx.Passive.MultiplayPassive = true;
	fx.From.Type = &fx.CountryA;
	fx.To.Type = &fx.CountryB;
	fx.Neutral.Type = &fx.Passive;
	fx.From.ArrayIndex = 3;
	fx.To.ArrayIndex = 4;
	fx.Neutral.ArrayIndex = 5;
	int const savedMode = SessionClass::Instance.GameMode;

	TestSameOwner();
	TestTraits();
	TestBuildup();
	TestCash();
	TestSpied();
	TestSpeech();
	TestConYard();
	TestGenerators();
	TestFencePost();
	TestCapturedCount();
	TestSale();
	TestLinks();

	SessionClass::Instance.GameMode = savedMode;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
