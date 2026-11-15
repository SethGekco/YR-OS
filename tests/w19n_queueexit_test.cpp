// The player's PageUser and leaving events (wave 19a, network pass):
// EventClass::Queue_PageUser (queued; not for a winner, a loser or a
// house that is out; a full OutList) and Queue_Exit (Exit in a LAN game,
// in an Internet game without the route server, with two nodes or as a
// guest; AboutToExit for the host of an Internet game through the route
// server with three nodes; a winner still queues; a full OutList). The
// player's house is index 5, the frame 100; the host is the session's
// MasterPlayerID. Expected values by hand from the disassembly.
// VERIFIES 0x6470F0
// VERIFIES 0x6471A0
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void ClearOut()
{
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
}

HouseClass * player = nullptr;
NodeNameType Nodes[3] = {};

void TestPageUser()
{
	ClearOut();
	Unsorted::CurrentFrame = 100;
	EventQueue<128> const & out = EventClass::OutList;
	Check("page: queued", EventClass::Queue_PageUser());
	Check("page: the player's house, this frame", out.Count == 1 && out.Tail == 1
		&& out[0].Type == EventType::PageUser && out[0].HouseIndex == 5 && out[0].Frame == 100);

	player->IsWinner = true;
	Check("page: a winner queues nothing", !EventClass::Queue_PageUser() && out.Count == 1);
	player->IsWinner = false;
	player->IsLoser = true;
	Check("page: a loser neither", !EventClass::Queue_PageUser() && out.Count == 1);
	player->IsLoser = false;
	player->IsGameOver = true;
	Check("page: nor a house that is out", !EventClass::Queue_PageUser() && out.Count == 1);
	player->IsGameOver = false;

	EventClass::OutList.Count = 128;
	EventClass::OutList.Tail = 7;
	Check("page: a full OutList", !EventClass::Queue_PageUser() && out.Count == 128 && out.Tail == 7);
	ClearOut();
}

// An Internet game through the route server, three nodes, this computer
// the host.
void Fresh_Exit()
{
	ClearOut();
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.MasterPlayerID = 5;
	Game::Network::UseRouteServer = true;
	NodeNameType::Array.Clear();
	for (NodeNameType & node : Nodes) {
		NodeNameType::Array.AddItem(&node);
	}
}

EventType Exit_Type()
{
	ClearOut();
	if (!EventClass::Queue_Exit() || EventClass::OutList.Count != 1) {
		return EventType::Empty;
	}
	return EventClass::OutList[0].Type;
}

void TestExit()
{
	Fresh_Exit();
	Unsorted::CurrentFrame = 200;
	Check("exit: the host online through the route server, AboutToExit", Exit_Type() == EventType::AboutToExit);
	Check("exit: the player's house, this frame",
		EventClass::OutList[0].HouseIndex == 5 && EventClass::OutList[0].Frame == 200);

	Fresh_Exit();
	SessionClass::Instance.MasterPlayerID = 2;
	Check("exit: a guest, Exit", Exit_Type() == EventType::Exit);

	Fresh_Exit();
	NodeNameType::Array.RemoveItem(2);
	Check("exit: two nodes, Exit", Exit_Type() == EventType::Exit);

	Fresh_Exit();
	Game::Network::UseRouteServer = false;
	Check("exit: no route server, Exit", Exit_Type() == EventType::Exit);

	Fresh_Exit();
	SessionClass::Instance.GameMode = 3;
	Check("exit: a LAN game, Exit", Exit_Type() == EventType::Exit);

	Fresh_Exit();
	player->IsWinner = true;
	player->IsGameOver = true;
	Check("exit: a winner that is out still queues", Exit_Type() == EventType::AboutToExit);
	player->IsWinner = false;
	player->IsGameOver = false;

	Fresh_Exit();
	EventClass::OutList.Count = 128;
	EventClass::OutList.Tail = 9;
	Check("exit: a full OutList", !EventClass::Queue_Exit() && EventClass::OutList.Count == 128
		&& EventClass::OutList.Tail == 9);
	ClearOut();
}

} // namespace

int main()
{
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	player = new HouseClass;                    // left alive
	player->ArrayIndex = 5;
	player->Type = country;
	player->IsHumanPlayer = true;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;

	TestPageUser();
	TestExit();

	HouseClass::CurrentPlayer = savedPlayer;
	NodeNameType::Array.Clear();
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MasterPlayerID = -1;
	Game::Network::UseRouteServer = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
