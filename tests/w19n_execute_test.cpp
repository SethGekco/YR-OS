// An event carried out (wave 19a, network pass: EventClass::Execute
// 0x4C6CB0), the kinds that need no object on the map: Options and
// PageUser (not while a recording plays), Exit, ResponseTime (the byte at
// +0x0D), Timing (a raise sets the deferral window, fog of war lowers the
// event's own MaxAhead first, MaxMaxAhead only grows), ProcessTime,
// FallbackHost, LatencyFudge and GameSpeed (the player's own: no line),
// Special, Destruct, RemovePlayer (a human, a computer, an internet
// tournament), Place (HouseClass::Place_Object 0x4FB0E0, real since wave
// 19b and pinned by tests/w19m_houseplace_test.cpp: seen here through the
// probe products of the house's finished lines), AddPlayer (nothing),
// AddressChange (the node's address), AboutToExit (the master queues its
// Exit; a fallback host becomes the master), and the object kinds with no
// object. Expected values by hand from the disassembly.
// VERIFIES 0x4C6CB0
#include "event/eventclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxaddressclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "target/targetclass.h"
#include "unittype/unittypeclass.h"

#include "fakes.h"

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

HouseClass * Houses[3] = {};

// A finished product HouseClass::Place_Object (0x4FB0E0) reaches: its
// FindFactory (slot 100) keeps what it was asked and answers no factory,
// so nothing is placed and the answer is false.
class Product final : public FakeTechno
{
public:
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower) const override
	{
		Asked.emplace_back(allowOccupied, requirePower);
		return nullptr;
	}
	mutable std::vector<std::pair<bool, bool>> Asked;
};

// A production line holding `product`, finished (the stage at 54), owned
// by `house`.
FactoryClass * Done_Line(Product & product, HouseClass & house)
{
	auto * const line = new FactoryClass;
	line->Object = &product;
	line->Production.Value = FactoryClass::StepCount;
	line->Owner = &house;
	return line;
}

// A type array lent for a scope.
template<class T>
struct Lent
{
	Lent(DynamicVectorClass<T *> & vector, T ** items, int count)
		: Vector(vector), Items(vector.Items), Count(vector.Count), Capacity(vector.Capacity), Allocated(vector.IsAllocated)
	{
		vector.Items = items;
		vector.Count = count;
		vector.Capacity = count;
		vector.IsAllocated = false;
	}
	~Lent()
	{
		Vector.Items = Items;
		Vector.Count = Count;
		Vector.Capacity = Capacity;
		Vector.IsAllocated = Allocated;
	}
	Lent(Lent const &) = delete;
	Lent & operator=(Lent const &) = delete;
	DynamicVectorClass<T *> & Vector;
	T ** Items;
	int Count;
	int Capacity;
	bool Allocated;
};

EventClass Make(int house, EventType type)
{
	EventClass event(house, type);
	std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
	return event;
}

void ClearOutList()
{
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
}

void TestDialogs()
{
	Game::SpecialDialog = 0;
	Unsorted::RecordingFlag = 2;
	EventClass options = Make(1, EventType::Options);
	options.Execute();
	Check("Options while a recording plays: nothing", Game::SpecialDialog == 0);
	EventClass page = Make(1, EventType::PageUser);
	page.Execute();
	Check("PageUser while a recording plays: nothing", Game::SpecialDialog == 0);
	Unsorted::RecordingFlag = 0;
	options.Execute();
	Check("Options: dialog 1", Game::SpecialDialog == 1);
	page.Execute();
	Check("PageUser: dialog 7", Game::SpecialDialog == 7);
	Game::SpecialDialog = 0;

	Game::ExitRequested = false;
	EventClass exit = Make(2, EventType::Exit);
	exit.Execute();
	Check("Exit: the game asked to end", Game::ExitRequested);
	Game::ExitRequested = false;
}

void TestRates()
{
	EventClass response = Make(1, EventType::ResponseTime);
	response.FrameInfo.Delay = 9; // +0x0D
	response.DataBuffer[0] = 77; // +0x07, not read
	response.Execute();
	Check("ResponseTime: MaxAhead from +0x0D", Game::Network::MaxAhead == 9);

	SessionClass & session = SessionClass::Instance;
	ScenarioClass * const scenario = ScenarioClass::Instance;
	Game::Network::MaxAhead = 15;
	Game::Network::FrameSendRate = 5;
	session.MaxMaxAhead = 15;
	scenario->SpecialFlags = 0;
	EventClass timing = Make(1, EventType::Timing);
	timing.Frame = 100;
	timing.Timing.RequestedFPS = 45;
	timing.Timing.MaxAhead = 20;
	timing.Timing.FrameSendRate = 4;
	timing.Execute();
	// (20 + 4 - 1 + 100) / 4 * 4 = 120.
	Check("Timing raise: the window", EventClass::TimingFrame == 100 && EventClass::TimingDeferFrame == 120);
	Check("Timing raise: the rates", Game::Network::RequestedFPS == 45 && Game::Network::MaxAhead == 20
		&& Game::Network::FrameSendRate == 4 && session.MaxMaxAhead == 20);

	// Fog of war: 25 less 10 is 15, neither rate raised: the window closed;
	// MaxMaxAhead stays 20.
	scenario->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	timing.Timing.MaxAhead = 25;
	timing.Timing.RequestedFPS = 30;
	timing.Execute();
	Check("Timing under fog: the event's MaxAhead lowered", timing.Timing.MaxAhead == 15);
	Check("Timing under fog: the window closed", EventClass::TimingFrame == 0 && EventClass::TimingDeferFrame == 0);
	Check("Timing under fog: the rates", Game::Network::RequestedFPS == 30 && Game::Network::MaxAhead == 15
		&& Game::Network::FrameSendRate == 4 && session.MaxMaxAhead == 20);
	scenario->SpecialFlags = 0;

	// A higher send rate alone opens the window: (15 + 6 - 1 + 7) / 6 * 6.
	timing.Frame = 7;
	timing.Timing.MaxAhead = 15;
	timing.Timing.FrameSendRate = 6;
	timing.Execute();
	Check("Timing: a higher rate", EventClass::TimingFrame == 7 && EventClass::TimingDeferFrame == 24);
	EventClass::TimingFrame = 0;
	EventClass::TimingDeferFrame = 0;
	Game::Network::MaxAhead = 15;
	Game::Network::FrameSendRate = 5;
	Game::Network::RequestedFPS = 0;
	session.MaxMaxAhead = 15;

	// ProcessTime: the node of the sender's house.
	NodeNameType * const first = new NodeNameType();
	NodeNameType * const second = new NodeNameType();
	first->HouseIndex = 0;
	first->Time = 5;
	second->HouseIndex = 1;
	second->Time = 5;
	NodeNameType::Array.AddItem(first);
	NodeNameType::Array.AddItem(second);
	EventClass time = Make(1, EventType::ProcessTime);
	time.ProcessTime.Time = 0xFFFE;
	time.Execute();
	Check("ProcessTime: the sender's node", second->Time == 0xFFFE && first->Time == 5);

	// AddressChange: the node of the player named in the event.
	EventClass address = Make(0, EventType::AddressChange);
	address.AddressChange.PlayerID = 1;
	address.AddressChange.Address = 0x0400A8C0u; // 192.168.0.4
	std::memset(second->Address, 0xEE, sizeof(second->Address));
	address.Execute();
	unsigned char const expected[12] = {0, 0, 0, 0, 0xC0, 0xA8, 0x00, 0x04, 0, 0, 0xEE, 0xEE};
	Check("AddressChange: the node's address", std::memcmp(second->Address, expected, 12) == 0);
	Check("AddressChange: the other node kept", first->HouseIndex == 0);

	NodeNameType::Array.Clear();
	delete first;
	delete second;

	EventClass fallback = Make(1, EventType::FallbackHost);
	fallback.FallbackHost.FallbackHost = 2;
	fallback.Execute();
	Check("FallbackHost", session.unknown_3094 == 2);
	session.unknown_3094 = -1;

	// The player's own changes put no line up (the house is CurrentPlayer).
	EventClass fudge = Make(0, EventType::LatencyFudge);
	fudge.LatencyFudge.LatencyFudge = 3;
	fudge.Execute();
	Check("LatencyFudge", Game::Network::LatencyFudge == 3);
	Game::Network::LatencyFudge = 1;
	EventClass speed = Make(0, EventType::GameSpeed);
	speed.GameSpeed.GameSpeed = 4;
	speed.Execute();
	Check("GameSpeed", GameOptionsClass::Instance.GameSpeed == 4);
	GameOptionsClass::Instance.GameSpeed = 0;
}

void TestHouses()
{
	HouseClass & computer = *Houses[1];
	HouseClass & other = *Houses[2];
	EventClass destruct = Make(1, EventType::Destruct);
	destruct.Execute();
	Check("Destruct: the house out", computer.IsGameOver);
	computer.IsGameOver = false;

	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	EventClass remove = Make(0, EventType::RemovePlayer);
	remove.RemovePlayer.HouseID = 2;
	remove.Execute();
	Check("RemovePlayer: a computer house stays", !other.IsGameOver);
	other.IsHumanPlayer = true;
	remove.Execute();
	Check("RemovePlayer: a human's house out", other.IsGameOver);
	other.IsGameOver = false;
	other.IsHumanPlayer = false;
	session.GameMode = 4;
	Game::Network::UseRouteServer = false;
	WOL::Tournament = 1;
	remove.Execute();
	Check("RemovePlayer: an internet tournament puts any house out", other.IsGameOver);
	other.IsGameOver = false;
	WOL::Tournament = 0;
	remove.Execute();
	Check("RemovePlayer: no tournament, a computer house stays", !other.IsGameOver);
	session.GameMode = 0;

	// Place: the event's house puts out the finished object of its line
	// for the kind (HouseClass::Place_Object, 0x4FB0E0), seen through the
	// probe products of the computer house's lines. A building type's
	// BuildCat picks the line: 12 is a defense (5), the defenses' line; 11
	// is not, the buildings' line. A unit's naval flag picks the ships'
	// line over the vehicles' (none here: nothing asked). A cell other than
	// the zero cell asks the product for a free factory without power
	// (false, false), once; it answers none, so the placement ends there.
	// The types are left alive, as the executable's are.
	BuildingTypeClass * buildingTypes[13] = {};
	buildingTypes[11] = new BuildingTypeClass;
	buildingTypes[12] = new BuildingTypeClass;
	buildingTypes[12]->BuildCat = 5; // +0xE08
	UnitTypeClass * unitTypes[4] = {};
	{
		Lent<BuildingTypeClass> lentBuildings(BuildingTypeClass::Array, buildingTypes, 13);
		Lent<UnitTypeClass> lentUnits(UnitTypeClass::Array, unitTypes, 4);
		Product building;
		Product defense;
		Product ship;
		computer.Primary_ForBuildings = Done_Line(building, computer);
		computer.Primary_ForDefenses = Done_Line(defense, computer);
		computer.Primary_ForShips = Done_Line(ship, computer);
		using Asks = std::vector<std::pair<bool, bool>>;
		Asks const once{{false, false}};

		EventClass place(1, EventType::Place, AbstractType::BuildingType, 12, 7, CellStruct{40, 51});
		place.Execute();
		Check("Place: a defense type, the defenses' line, a cell: a free factory without power asked",
			defense.Asked == once && building.Asked.empty() && ship.Asked.empty());
		EventClass plain(1, EventType::Place, AbstractType::BuildingType, 11, 0, CellStruct{40, 51});
		plain.Execute();
		Check("Place: another building type, the buildings' line", building.Asked == once && defense.Asked == once);
		EventClass vessel(1, EventType::Place, AbstractType::UnitType, 3, 7, CellStruct{40, 51});
		vessel.Execute();
		Check("Place: a naval unit, the ships' line", ship.Asked == once && building.Asked == once
			&& defense.Asked == once);
		EventClass vehicle(1, EventType::Place, AbstractType::UnitType, 3, 0, CellStruct{40, 51});
		vehicle.Execute();
		Check("Place: a vehicle, its line (none): nothing asked", ship.Asked == once && building.Asked == once
			&& defense.Asked == once);
		EventClass otherHouse(2, EventType::Place, AbstractType::BuildingType, 12, 0, CellStruct{40, 51});
		otherHouse.Execute();
		Check("Place: another house's (no lines): nothing asked", defense.Asked == once);

		delete computer.Primary_ForBuildings;
		delete computer.Primary_ForDefenses;
		delete computer.Primary_ForShips;
		computer.Primary_ForBuildings = nullptr;
		computer.Primary_ForDefenses = nullptr;
		computer.Primary_ForShips = nullptr;
	}

	// Special: the flags kept twice.
	ScenarioClass * const scenario = ScenarioClass::Instance;
	EventClass special(1, 0x1040);
	special.Execute();
	Check("Special: the flags", EventClass::SpecialFlags == 0x1040 && scenario->SpecialFlags == 0x1040);
	scenario->SpecialFlags = 0;
	EventClass::SpecialFlags = 0;

	// AddPlayer from another house: nothing (its pointer is not freed here).
	EventClass add = Make(1, EventType::AddPlayer);
	add.AddPlayer.Pointer = 0x12345678;
	add.Execute();

	// Object kinds whose target names no object: nothing happens.
	TargetClass nothing(static_cast<AbstractClass *>(nullptr));
	nothing.m_ID = 999;
	nothing.m_RTTI = 1;
	for (EventType kind : {EventType::PowerOn, EventType::PowerOff, EventType::Idle, EventType::Scatter,
			 EventType::Deploy, EventType::Detonate, EventType::Primary, EventType::Repair, EventType::Sell}) {
		EventClass event(0, kind, nothing.m_ID, nothing.m_RTTI);
		event.Execute();
	}
	EventClass archive(0, EventType::Archive, nothing, nothing);
	archive.Execute();
	EventClass empty = Make(0, EventType::FrameSync);
	empty.Execute();
}

void TestAboutToExit()
{
	SessionClass & session = SessionClass::Instance;
	HouseClass & player = *Houses[0];
	HouseClass & host = *Houses[2];
	session.GameMode = 0;
	session.unknown_3094 = -1;
	Unsorted::CurrentFrame = 37;
	Game::Network::MaxAhead = 15;
	ClearOutList();

	// The player's house is the first human one: the master. No host is
	// found: only the Exit event and the flag.
	player.IsHumanPlayer = true;
	EventClass leaving = Make(1, EventType::AboutToExit);
	leaving.Execute();
	Check("AboutToExit, master: an Exit queued", EventClass::OutList.Count == 1);
	EventClass const & queued = EventClass::OutList[0];
	Check("AboutToExit, master: the event", queued.Type == EventType::Exit && queued.HouseIndex == 0
		&& queued.Frame == 37);
	Check("AboutToExit, master: the flags", session.unknown_3078 && !session.ChoosingHost);
	Check("AboutToExit, no host: the window untouched", session.unknown_30A8 == -1 && session.unknown_30A4 == 0);
	session.unknown_3078 = false;
	ClearOutList();

	// Another computer's player first: not the master. The fallback host 2
	// becomes the host.
	player.IsHumanPlayer = false;
	Houses[1]->IsHumanPlayer = true;
	std::memset(host.UIName, 0, sizeof(host.UIName));
	std::memcpy(host.UIName, u"Hostess", 8 * sizeof(WideChar));
	session.unknown_3094 = 2;
	session.MasterPlayerID = -1;
	leaving.Execute();
	Check("AboutToExit, not master: nothing queued", EventClass::OutList.Count == 0 && !session.unknown_3078);
	Check("AboutToExit: the host's name and id", session.MasterPlayerID == 2
		&& std::memcmp(session.MasterPlayerName, u"Hostess", 8 * sizeof(WideChar)) == 0);
	// (15 + 10 + 37) / 10 * 10 = 60.
	Check("AboutToExit: the window", session.unknown_30A0 == 37 && session.unknown_30A8 == 2
		&& session.unknown_3094 == -1 && session.unknown_30A4 == 60 && !session.ChoosingHost);

	Houses[1]->IsHumanPlayer = false;
	session.MasterPlayerID = -1;
	std::memset(session.MasterPlayerName, 0, sizeof(session.MasterPlayerName));
	session.unknown_30A0 = 0;
	session.unknown_30A4 = 0;
	session.unknown_30A8 = -1;
	Unsorted::CurrentFrame = 0;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = country;
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = Houses[0];

	TestDialogs();
	TestRates();
	TestHouses();
	TestAboutToExit();

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	ScenarioClass::Instance = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
