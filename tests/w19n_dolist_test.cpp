// The frame's events executed (wave 19a, network pass:
// EventClass::Execute_DoList 0x64C380). Three houses: 0 the player at this
// computer (human, in its control), 1 a human player elsewhere, 2 a
// computer house; one country. The steps: the timing window and the
// leaving host's window move the events inside them; each human house's
// events due and not executed are carried out in order (Options of the
// player opens its dialog, another player's not; Exit of the player asks
// the game to end; another player's Exit ends its connection: the modem's
// house handed to the computer (HouseClass::Become_Computer 0x50A5C0, wave
// 19b: not human, the top IQ, named Computer, the handicap of difficulty
// 2; no buildings, so nothing else), the LAN's records moved
// up and its IPX connection deleted; while a recording plays back the
// house becomes a computer house), late events of a network game are
// skipped, FrameInfo compares the frame's CRC (a mismatch prints the dump,
// EventClass::Print_CRCs_Current_Player 0x64DEA0, real since wave 19b:
// SYNC0.TXT written in w19n_dolist_test.d with the offending event, see
// tests/w19u_crcworld.h; puts up the box with no dialog resource and
// answers 0), the Internet game's statistics (0x6C6F50, real since wave
// 19b: their send through tests/w19u_resultsworld.h's online object logs,
// and the send marks them sent) and
// the giver-up and game-over marks; the MegaMission orders gathered and
// grouped by runs (the real grouping, 0x64CDA0, wave 19a: its units, foot
// units out of play on one cell of a two-cell map, count the grouping's
// asks for their places, one per member; tests/w19n_megagroup_test.cpp
// pins the grouping itself) and executed (units out of play: no effect
// but the queue emptied). Expected values by hand from the disassembly.
// VERIFIES 0x64C380
#include "w24m_g1_standins.h"
#include "fakes.h"
#include "w19u_crcworld.h"
#include "w19u_resultsworld.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "library/performance.h"
#include "game/game.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "map/mapclass.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "target/targetindex.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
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
std::vector<std::string> Log;
std::vector<int> Asked;     // the members whose place the grouping asked, in order
int GroupQueueCount = -1;  // MegaMissionList.Count at the first ask

// The hidden surface the out-of-sync box's frame is drawn on.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override
	{
		Log.push_back("frame");
		return true;
	}
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

EventClass Make(int house, EventType type, int frame)
{
	EventClass event(house, type);
	std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
	event.Frame = static_cast<unsigned>(frame);
	return event;
}

// The MegaMission orders' units: foot units out of play (EventClass::
// Execute leaves them alone) whose place (GetCoords, slot 18) the grouping
// asks once for each member.
struct Soldier : FakeFoot
{
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		if (Asked.empty()) {
			GroupQueueCount = EventClass::MegaMissionList.Count;
		}
		Asked.push_back(Number);
		*coords = Location;
		return coords;
	}
	int Number = 0;
};
Soldier * Soldiers[6] = {};

// The cells (5, 5) and (6, 5) as targets.
EventTarget const Here{5 + 5 * 1000, 11};
EventTarget const There{6 + 5 * 1000, 11};

EventClass Mega(int house, int frame, unsigned char mission, int target, EventTarget destination, int soldier)
{
	EventClass event = Make(house, EventType::MegaMission, frame);
	event.MegaMission.Whom = EventTarget{Soldiers[soldier]->UniqueID, 52};
	event.MegaMission.Mission = mission;
	event.MegaMission.Target = EventTarget{target, 1};
	event.MegaMission.Destination = destination;
	return event;
}

// DoList made of `events` from slot 0x3FFE (the ring wraps), each queued
// 1,000 milliseconds ago.
void Fill(std::vector<EventClass> const & events)
{
	EventQueue<0x4000> & list = EventClass::DoList;
	list.Head = 0x3FFE;
	list.Count = static_cast<int>(events.size());
	list.Tail = (list.Head + list.Count) & 0x3FFF;
	unsigned const now = Platform_TimeGetTime();
	for (std::size_t i = 0; i < events.size(); ++i) {
		int const slot = (list.Head + static_cast<int>(i)) & 0x3FFF;
		std::memcpy(list.List[slot], &events[i], sizeof(EventClass));
		list.Timings[slot] = now - 1000;
	}
}

EventClass const & At(int i)
{
	return EventClass::DoList[(EventClass::DoList.Head + i) & 0x3FFF];
}

bool Executed(int i)
{
	return (reinterpret_cast<unsigned char const *>(&At(i))[1] & 1) != 0;
}

void Fresh()
{
	for (HouseClass * house : Houses) {
		house->IsHumanPlayer = false;
		house->IsInPlayerControl = false;
		house->IsGiverUpper = false;
		house->IsGameOver = house->IsWinner = house->IsLoser = false;
		house->Defeated = false;
	}
	Houses[0]->IsHumanPlayer = true;
	Houses[0]->IsInPlayerControl = true;
	Houses[1]->IsHumanPlayer = true;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.unknown_30A0 = 0;
	session.unknown_30A4 = 0;
	session.unknown_30A8 = -1;
	session.Suspended = 0;
	session.SawCompletion = false;
	session.MPlayerCount = 3;
	EventClass::TimingFrame = 0;
	EventClass::TimingDeferFrame = 0;
	EventClass::MegaMissionList.Count = 0;
	EventClass::MegaMissionList.Head = 0;
	EventClass::MegaMissionList.Tail = 0;
	Unsorted::RecordingFlag = 0;
	Unsorted::CurrentFrame = 50;
	Game::SpecialDialog = 0;
	Game::ExitRequested = false;
	Game::StatisticsSent = false;
	Game::Network::LastEventAge = 0xFFFFFFFFu;
	Log.clear();
	Asked.clear();
	GroupQueueCount = -1;
}

int Run(void * connections = nullptr, void * timer = nullptr, void * records = nullptr)
{
	return EventClass::Execute_DoList(1, 0, connections, timer, records);
}

void TestWindows()
{
	// The timing window (10, 20): the events inside it move to 20, but
	// FrameInfo; the ends stay. The computer house's events: none run.
	Fresh();
	EventClass::TimingFrame = 10;
	EventClass::TimingDeferFrame = 20;
	Unsorted::CurrentFrame = 5;
	Fill({Make(2, EventType::Idle, 15), Make(2, EventType::FrameInfo, 15), Make(2, EventType::Idle, 10),
		Make(2, EventType::Idle, 20), Make(2, EventType::Idle, 11)});
	Check("timing window: answered 1", Run() == 1);
	Check("timing window: moved", At(0).Frame == 20 && At(4).Frame == 20);
	Check("timing window: FrameInfo and the ends stay", At(1).Frame == 15 && At(2).Frame == 10 && At(3).Frame == 20);

	// The leaving host's window (10, 20, house 1): its Exit events inside
	// move; another house's Exit and its other events stay; the window
	// stays open up to its end.
	Fresh();
	SessionClass & session = SessionClass::Instance;
	session.unknown_30A0 = 10;
	session.unknown_30A4 = 20;
	session.unknown_30A8 = 1;
	Unsorted::CurrentFrame = 5;
	Fill({Make(1, EventType::Exit, 15), Make(2, EventType::Exit, 15), Make(1, EventType::Idle, 15),
		Make(1, EventType::Exit, 20)});
	Run();
	Check("host window: its Exit moved", At(0).Frame == 20);
	Check("host window: the rest stay", At(1).Frame == 15 && At(2).Frame == 15 && At(3).Frame == 20);
	Check("host window: still open", session.unknown_30A0 == 10 && session.unknown_30A4 == 20 && session.unknown_30A8 == 1);
	Unsorted::CurrentFrame = 20;
	Fill({});
	Run();
	Check("host window: open at its end", session.unknown_30A4 == 20);
	Unsorted::CurrentFrame = 21;
	Run();
	Check("host window: closed past its end", session.unknown_30A0 == 0 && session.unknown_30A4 == 0
		&& session.unknown_30A8 == -1);
	// A window without a host is not looked at.
	session.unknown_30A0 = 10;
	session.unknown_30A4 = 20;
	session.unknown_30A8 = -1;
	Run();
	Check("host window: no host, left as it is", session.unknown_30A4 == 20);
	session.unknown_30A0 = session.unknown_30A4 = 0;
}

void TestExecute()
{
	// The player's Options runs, another player's not; the computer
	// house's, a future one and an executed one are passed over.
	Fresh();
	EventClass executed = Make(0, EventType::PageUser, 50);
	reinterpret_cast<unsigned char *>(&executed)[1] = 1;
	Fill({Make(1, EventType::Options, 50), Make(2, EventType::Options, 50), Make(0, EventType::Options, 51),
		executed, Make(0, EventType::Options, 50)});
	Check("execute: answered 1", Run() == 1);
	Check("execute: the player's Options", Game::SpecialDialog == 1);
	Check("execute: marks", Executed(0) && !Executed(1) && !Executed(2) && Executed(3) && Executed(4));
	unsigned const age = Game::Network::LastEventAge;
	Check("execute: the event's age", age >= 1000 && age < 61000);

	// Exit: the player's asks the game to end; another player's does not
	// (a campaign: no connection); both marked as givers-up; humans left:
	// nobody out.
	Fresh();
	Fill({Make(1, EventType::Exit, 50), Make(0, EventType::Exit, 50)});
	Run();
	Check("Exit: the player's asks the end", Game::ExitRequested && Executed(0) && Executed(1));
	Check("Exit: givers-up", Houses[0]->IsGiverUpper && Houses[1]->IsGiverUpper && !Houses[2]->IsGiverUpper);
	Check("Exit: nobody out", !Houses[0]->IsGameOver && !Houses[1]->IsGameOver);
	Check("Exit: no statistics outside the Internet", Log.empty() && !SessionClass::Instance.SawCompletion);

	// The last human leaves: out.
	Fresh();
	Houses[0]->IsHumanPlayer = false; // in this computer's control only
	Fill({Make(1, EventType::Exit, 50)});
	Run();
	Check("Exit: no human left, out", Houses[1]->IsGameOver && !Houses[0]->IsGameOver);

	// Late events: skipped (not marked) in a network game, FrameInfo
	// aside; a campaign runs them.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	EventClass info = Make(0, EventType::FrameInfo, 49);
	Fill({Make(0, EventType::Options, 49), info});
	Run(&IPXManagerClass::Instance);
	Check("late: skipped in a network game", Game::SpecialDialog == 0 && !Executed(0));
	Check("late: FrameInfo marked", Executed(1));
	SessionClass::Instance.GameMode = 0;
	Run();
	Check("late: a campaign runs it", Game::SpecialDialog == 1 && Executed(0));
	Fresh();
	SessionClass::Instance.GameMode = 5;
	Fill({Make(0, EventType::Options, 49)});
	Run();
	Check("late: a skirmish runs it", Game::SpecialDialog == 1 && Executed(0));
}

void TestMegaMissions()
{
	// A map of two cells and six units on (5, 5).
	static CellClass here;
	static CellClass there;
	here.MapCoords = CellStruct{5, 5};
	there.MapCoords = CellStruct{6, 5};
	std::vector<CellClass *> cells(0x40000, nullptr);
	cells[5 * 0x200 + 5] = &here;
	cells[5 * 0x200 + 6] = &there;
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();
	Soldier soldiers[6];
	for (int i = 0; i < 6; ++i) {
		soldiers[i].Number = i;
		soldiers[i].UniqueID = 301 + i;
		soldiers[i].IsAlive = false;
		soldiers[i].InLimbo = true;
		soldiers[i].Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
		TargetIndex.Add_Index(soldiers[i].UniqueID, &soldiers[i]);
		Soldiers[i] = &soldiers[i];
	}

	// The orders gathered, grouped by runs (A A B C C C: the first two and
	// the last three; B alone is not), then all executed (the units out of
	// play) and taken off.
	Fresh();
	Fill({Mega(0, 50, 5, 1, Here, 0), Mega(0, 50, 5, 1, Here, 1), Mega(0, 50, 5, 2, Here, 2), Mega(0, 50, 1, 2, Here, 3),
		Mega(0, 50, 1, 2, Here, 4), Mega(0, 50, 1, 2, Here, 5), Make(0, EventType::Options, 50)});
	// Six short of the ring's end (256 slots; 8,192 in YR OS's own build,
	// library Performance), so that the orders wrap.
	int const ring = static_cast<int>(sizeof(EventClass::MegaMissionList.Timings) / sizeof(unsigned));
	EventClass::MegaMissionList.Head = ring - 6;
	EventClass::MegaMissionList.Tail = ring - 6;
	Check("megamission: answered 1", Run() == 1);
	Check("megamission: the groups", Asked == (std::vector<int>{0, 1, 3, 4, 5}));
	Check("megamission: all six in the queue then", GroupQueueCount == 6);
	Check("megamission: executed and taken off", EventClass::MegaMissionList.Count == 0
		&& EventClass::MegaMissionList.Head == 0 && EventClass::MegaMissionList.Tail == 0);
	Check("megamission: marked; the Options ran", Executed(0) && Executed(5) && Game::SpecialDialog == 1);

	// Each field breaks a run: the destination (the last order alone), then
	// its kind (kind 3: that run is not grouped).
	Fresh();
	Fill({Mega(0, 50, 5, 1, Here, 0), Mega(0, 50, 5, 1, Here, 1), Mega(0, 50, 5, 1, There, 2)});
	Run();
	Check("megamission: the destination", Asked == (std::vector<int>{0, 1}));
	EventTarget other = Here;
	other.RTTI = 3;
	Fresh();
	Fill({Mega(0, 50, 5, 1, Here, 0), Mega(0, 50, 5, 1, Here, 1), Mega(0, 50, 5, 1, other, 2),
		Mega(0, 50, 5, 1, other, 3)});
	Run();
	Check("megamission: the destination's kind", Asked == (std::vector<int>{0, 1}));
	// A single order: no group.
	Fresh();
	Fill({Mega(0, 50, 5, 1, Here, 0)});
	Run();
	Check("megamission: one order, no group", Asked.empty() && EventClass::MegaMissionList.Count == 0);

	// 300 orders of one run: 256 kept for the group (the rest dropped);
	// LIBRARY Performance UnitLimit= (YR OS): all 300 in a campaign or
	// skirmish, 256 with UnitLimit=0.
	std::vector<EventClass> many;
	for (int i = 0; i < 300; ++i) {
		many.push_back(Mega(0, 50, 5, 1, Here, i % 6));
	}
	Fresh();
	Fill(many);
	Run();
	Check("megamission: 300 orders, 256 kept", GroupQueueCount == 256 && EventClass::MegaMissionList.Count == 0);
	Library::Clear();
	Library::Select(Library::Id::Performance);
	CCINIClass settings;
	Library::Performance::Load_Settings(settings, 3);
	Fresh();
	Fill(many);
	Run();
	Check("performance: 300 orders, all kept", GroupQueueCount == 300 && Asked.size() == 300
		&& EventClass::MegaMissionList.Count == 0);
	settings.WriteInteger("Performance", "UnitLimit", 0, false);
	Library::Performance::Load_Settings(settings, 3);
	Fresh();
	Fill(many);
	Run();
	Check("performance, UnitLimit=0: 256 kept", GroupQueueCount == 256);
	Library::Clear();
	// LIBRARY Delta6 (Phobos 0.6, no 128-unit limit on an order): every
	// order, in a network game too.
	Library::Select(Library::Id::Delta6);
	Fresh();
	Fill(many);
	Run();
	Check("delta6: 300 orders, all kept", GroupQueueCount == 300 && Asked.size() == 300
		&& EventClass::MegaMissionList.Count == 0);
	Fresh();
	SessionClass::Instance.GameMode = 3;
	Fill(many);
	Run();
	Check("delta6, a network game: 300 orders, all kept", GroupQueueCount == 300);
	SessionClass::Instance.GameMode = 0;
	Library::Clear();

	for (int i = 0; i < 6; ++i) {
		TargetIndex.Remove_Index(soldiers[i].UniqueID);
		Soldiers[i] = nullptr;
	}
	MapClass::Instance.Cells.Items = savedCells;
}

void TestFrameInfo()
{
	// The frame's CRC: the slot of the frame less the delay.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	EventClass::LatestFramesCRC[48] = 0x1234;
	EventClass good = Make(0, EventType::FrameInfo, 50);
	good.FrameInfo.CRC = 0x1234;
	good.FrameInfo.Delay = 2;
	Fill({good});
	Check("CRC: the same, answered 1", Run() == 1 && Executed(0) && Log.empty());

	// A mismatch while the caller's countdown runs: not compared.
	EventClass bad = good;
	bad.FrameInfo.CRC = 0x9999;
	Fill({bad});
	CDTimerClass wait;
	wait.StartTime = 45;
	wait.TimeLeft = 10;
	Check("CRC: the countdown runs, answered 1", Run(nullptr, &wait) == 1 && Executed(0) && Log.empty());

	// Over: the dump, the box, 0; the events after it not looked at.
	wait.TimeLeft = 5;
	Fill({bad, Make(0, EventType::Options, 50)});
	std::string const back = W19uCrcWorld::Enter("w19n_dolist_test");
	std::string sync;
	{
		W19uCrcWorld::Scope world;
		Check("CRC: out of sync, answered 0", Run(nullptr, &wait) == 0);
		sync = W19uCrcWorld::Take("SYNC0.TXT");
	}
	W19uCrcWorld::Leave(back);
	Check("CRC: the box", Log == (std::vector<std::string>{"frame"}));
	Check("CRC: the dump with the event", sync.rfind("RA2 Sync\r\n", 0) == 0
		&& W19uCrcWorld::Has(sync, "Offending event:\r\n") && W19uCrcWorld::Has(sync, "CRC:          9999\r\n"));
	Check("CRC: not suspended after", SessionClass::Instance.Suspended == 0);
	Check("CRC: nothing after it", !Executed(0) && !Executed(1) && Game::SpecialDialog == 0);

	// Another frame's FrameInfo: marked, not compared.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	Unsorted::CurrentFrame = 51;
	bad.Frame = 49;
	Fill({bad});
	Check("CRC: another frame", Run() == 1 && Executed(0) && Log.empty());
}

void TestConnections()
{
	SessionClass & session = SessionClass::Instance;
	// A modem game: the house handed to the computer (0x50A5C0).
	Fresh();
	session.GameMode = 1;
	Fill({Make(1, EventType::Exit, 50)});
	Run(&IPXManagerClass::Instance);
	{
		HouseClass & handed = *Houses[1];
		char16_t const cut[] = u"computer player name"; // 20 characters (cut from 23 under the fix)
		bool same = true;
		for (int i = 0; i < 21; ++i) {
			same = same && handed.UIName[i] == cut[i];
		}
		Check("modem: to the computer", Log.empty() && !handed.IsHumanPlayer && handed.IQLevel2 == 5
			&& std::strcmp(handed.PlainName, "Computer") == 0 && same && session.MPlayerCount == 2);
		// Difficulty 2 (AIDifficulty 0): TeamDelays[2] plus 175 for index 1.
		Check("modem: the handicap", handed.AIDifficulty == 2 && handed.TeamDelayTimer.TimeLeft == 30 + 175);
		// The names and the IQ cleared again for the playback case below.
		handed.PlainName[0] = 0;
		handed.UIName[0] = 0;
		handed.IQLevel2 = 0;
		handed.AIDifficulty = 0;
	}

	// A LAN game: the connection with the house's index; the records after
	// it move up a place (up to the count less one); the connection
	// deleted, one player fewer.
	Fresh();
	session.GameMode = 3;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.IPXStatus = 1;
	for (int i = 0; i < 3; ++i) {
		auto * const connection = new IPXConnClass;
		connection->ID = i;
		manager.Connection[i] = connection;
	}
	manager.NumConnections = 3;
	unsigned char records[7 * 0x18];
	for (int i = 0; i < 7 * 0x18; ++i) {
		records[i] = static_cast<unsigned char>(i / 0x18 + 1);
	}
	Fill({Make(1, EventType::Exit, 50)});
	Run(&manager, nullptr, records);
	Check("LAN: the record moved up", records[0] == 1 && records[0x18] == 3 && records[0x2F] == 3
		&& records[0x30] == 3 && records[0x48] == 4);
	Check("LAN: the connection deleted", manager.NumConnections == 2 && manager.Connection[0]->ID == 0
		&& manager.Connection[1]->ID == 2);
	Check("LAN: one player fewer", session.MPlayerCount == 2);
	// No connection for the index: nothing.
	Fill({Make(1, EventType::Exit, 50)});
	Run(&manager, nullptr, records);
	Check("LAN: no connection, nothing", manager.NumConnections == 2 && session.MPlayerCount == 2);
	// No manager: nothing.
	manager.Connection[2] = manager.Connection[1];
	manager.Connection[1] = new IPXConnClass;
	manager.Connection[1]->ID = 1;
	manager.NumConnections = 3;
	Fill({Make(1, EventType::Exit, 50)});
	Run();
	Check("LAN: no manager, nothing", manager.NumConnections == 3 && session.MPlayerCount == 2);
	for (int i = 0; i < manager.NumConnections; ++i) {
		delete manager.Connection[i];
		manager.Connection[i] = nullptr;
	}
	manager.NumConnections = 0;
	manager.IPXStatus = 0;

	// A recording played back: the house becomes a computer house.
	Fresh();
	Unsorted::RecordingFlag = 2;
	Fill({Make(1, EventType::Exit, 50)});
	Run();
	HouseClass const & left = *Houses[1];
	Check("playback: not human, the highest IQ", !left.IsHumanPlayer && left.IQLevel2 == 5);
	Check("playback: named Computer", std::strcmp(left.PlainName, "Computer") == 0);
	char16_t const cut[] = u"computer player name"; // 20 characters (cut from 23 under the fix)
	bool same = true;
	for (int i = 0; i < 21; ++i) {
		same = same && left.UIName[i] == cut[i];
	}
	Check("playback: the UI name cut at 20", same);
	Check("playback: one player fewer", session.MPlayerCount == 2);
}

void TestStatistics()
{
	SessionClass & session = SessionClass::Instance;
	// The Internet: another player leaves, one side left (the computer
	// house defeated): the end noted and the statistics sent once.
	Fresh();
	session.GameMode = 4;
	Houses[2]->Defeated = true;
	Game::GameRunning = true;
	Fill({Make(1, EventType::Exit, 50)});
	Run();
	Check("one side: sent", Log == std::vector<std::string>{"statistics"} && session.SawCompletion
		&& !Game::GameRunning);
	// Already sent: nothing.
	Fresh();
	session.GameMode = 4;
	Houses[2]->Defeated = true;
	Game::StatisticsSent = true;
	Fill({Make(1, EventType::Exit, 50)});
	Run();
	Check("one side, sent before: nothing", Log.empty() && !session.SawCompletion);

	// The player quits with two sides left: sent once.
	Fresh();
	session.GameMode = 4;
	Fill({Make(0, EventType::Exit, 50)});
	Run();
	Check("the player quits: sent", Log == std::vector<std::string>{"statistics"} && !session.SawCompletion
		&& Game::ExitRequested);
	// The player quits, one side left (house 1): sent, and again unless
	// the first send marked it; the real send marks it: once.
	Fresh();
	session.GameMode = 4;
	Houses[2]->Defeated = true;
	Fill({Make(0, EventType::Exit, 50)});
	Run();
	Check("the player quits last, marked by the send: once", Log == std::vector<std::string>{"statistics"}
		&& Game::StatisticsSent);
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static RulesClass rules;
	rules.MaxIQLevels = 5;
	rules.AlliesAllowed = false;
	for (int delay : {10, 20, 30}) {
		rules.TeamDelays.AddItem(delay);
	}
	RulesClass::Instance = &rules;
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

	// The string table: TXT_COMPUTER only (the rest read MISSING).
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::Values = new WideChar *[1];
	StringTable::ExtraValues = new char *[1];
	std::strcpy(StringTable::Labels[0].Name, "TXT_COMPUTER");
	StringTable::Labels[0].NumValues = 1;
	StringTable::Labels[0].FirstValueIndex = 0;
	// The executable copies the text into the 21-unit UIName unbounded
	// (on into ColorSchemeIndex and what follows): the default build gets
	// a text that fits, as the game's does; under FIX
	// HouseComputerNameUnbounded a longer one is cut at 20.
	std::u16string const computer = Fixes::Enabled ? u"computer player name ai" : u"computer player name";
	StringTable::Values[0] = new WideChar[computer.size() + 1];
	for (std::size_t c = 0; c <= computer.size(); ++c) {
		StringTable::Values[0][c] = computer.c_str()[c];
	}
	StringTable::ExtraValues[0] = nullptr;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::IsLoaded = true;

	// The out-of-sync box: its frame drawn on a recorder, no dialog
	// resource (the box answers at once).
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;

	W19uResults::Scope results([] { Log.push_back("statistics"); });

	TestWindows();
	TestExecute();
	TestMegaMissions();
	TestFrameInfo();
	TestConnections();
	TestStatistics();

	Fresh();
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	Unsorted::CurrentFrame = 0;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPlayerCount = 0;
	Game::ExitRequested = false;
	Game::SpecialDialog = 0;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	DSurface::Hidden = savedHidden;
	RulesClass::Instance = nullptr;
	ScenarioClass::Instance = savedScenario;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
