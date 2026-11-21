// The frame's event steps (wave 18a, foundation pass): the Options event
// Escape queues, OutList's Next, an event put in front of DoList (the
// frame it gets with and without protocol 2; a full list in a campaign or
// a skirmish drops it: the network game's message box is in
// w18a_messagebox_test.cpp), the executed and late events dropped off
// DoList's front, the frame's events recorded (to a file in the test's
// directory, read back), the planned packets queued in front, and
// Game::Process_Events: a campaign's OutList moved over, the network's
// turn, and a recording played back (the keys and the attract mouse, the
// frame's CRC slot, the frames read, short reads). Execute_DoList
// (0x64C380, converted in wave 19a: w19n_dolist_test.cpp) runs for real:
// with no house listed it executes nothing and answers 1, its run seen by
// the leaving host's window it closes (armed by each case, Ran); an
// out-of-sync FrameInfo of the player's house (listed for it) prints the
// player's CRCs and puts up the box (no dialog resource: drawn on a
// stand-in hidden surface, answered at once), so it answers 0. The
// network's events (0x6475F0) are real since wave 19a (a frame between two
// sends: the check value kept, the manager served); the player's CRC
// printer (0x64DEA0, real since wave 19b) writes SYNC5.TXT (its lists and
// debug pages from tests/w19u_crcworld.h), the all-players printer
// (0x6516F0, converted: w18a_printcrcs_test.cpp) SYNC5_<slot>.TXT, both in
// w18a_events_test.d and read back. The
// printers' path ends
// the program, so it runs in a child process (fork) that reports through a
// pipe. The frame's CRC with every list empty is the
// scenario randomizer's first draw (a captured twin). Expected values by
// hand from the disassembly.
// VERIFIES 0x647040
// VERIFIES 0x652540
// VERIFIES 0x652230
// VERIFIES 0x64D990
// VERIFIES 0x64D9E0
// VERIFIES 0x647260
// VERIFIES 0x637550
#include "w19u_crcworld.h"

#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "event/eventclass.h"
#include "file/ccfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "game/synclog.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "planning/planningtokenclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

// The player's dump with the offending event (SYNC5.TXT, the player's
// index 5), the file then removed.
bool Dumped()
{
	std::string const text = W19uCrcWorld::Take("SYNC5.TXT");
	return text.rfind("RA2 Sync\r\n", 0) == 0 && W19uCrcWorld::Has(text, "Offending event:\r\n");
}

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Mouse : WWMouseClass
{
	int GetX() const override { return X; }
	int GetY() const override { return Y; }
	int X = 0;
	int Y = 0;
};

Mouse * mouse = nullptr;
InputManagerClass * input = nullptr;
std::vector<std::string> Log;
HouseClass * Player = nullptr;
HouseClass * PlayerList[1] = {};

// The hidden surface the out-of-sync box's frame is drawn on.
struct Hidden : BSurface
{
	Hidden() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

EventClass Make(int house, EventType type, unsigned frame, bool executed = false)
{
	EventClass event(house, type);
	event.Frame = frame;
	reinterpret_cast<unsigned char *>(&event)[1] = executed ? 1 : 0;
	return event;
}

// Execute_DoList ran: the leaving host's window ResetEvents arms (its end
// before any frame) closed.
bool Ran()
{
	return SessionClass::Instance.unknown_30A8 == -1;
}

// A FrameInfo of the player's house (5) at frame 100 whose CRC (1) is not
// slot 99's (0); the player's house listed, so Execute_DoList looks at it
// and answers 0.
EventClass Out_Of_Sync()
{
	PlayerList[0] = Player;
	HouseClass::ArrayItems = PlayerList;
	HouseClass::ArrayCount = 1;
	EventClass event = Make(5, EventType::FrameInfo, 100);
	std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
	event.FrameInfo.CRC = 1;
	event.FrameInfo.Delay = 1;
	EventClass::LatestFramesCRC[99] = 0;
	return event;
}

unsigned char ExecutedByte(EventClass const & event)
{
	return reinterpret_cast<unsigned char const *>(&event)[1];
}

void ClearLists()
{
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	std::memset(EventClass::DoList.List, 0, sizeof(EventClass::DoList.List));
}

EventClass const & DoAt(int i)
{
	return EventClass::DoList[(EventClass::DoList.Head + i) & 0x3FFF];
}

// Places `event` at slot `index` of DoList (no count change).
void Put(int index, EventClass const & event)
{
	std::memcpy(EventClass::DoList.List[index & 0x3FFF], &event, sizeof(EventClass));
}

void TestQueueOptions(HouseClass & player)
{
	ClearLists();
	Unsorted::CurrentFrame = 100;
	Check("Options: queued", EventClass::Queue_Options());
	EventQueue<128> const & out = EventClass::OutList;
	Check("Options: one on OutList", out.Count == 1 && out.Head == 0 && out.Tail == 1);
	Check("Options: the player's house, this frame", out[0].Type == EventType::Options && out[0].HouseIndex == 5
		&& out[0].Frame == 100);

	player.IsWinner = true;
	Check("Options: a winner queues nothing", !EventClass::Queue_Options() && out.Count == 1);
	player.IsWinner = false;
	player.IsLoser = true;
	Check("Options: a loser neither", !EventClass::Queue_Options() && out.Count == 1);
	player.IsLoser = false;
	player.IsGameOver = true;
	Check("Options: nor a house that is out", !EventClass::Queue_Options() && out.Count == 1);
	player.IsGameOver = false;

	EventClass::OutList.Count = 128;
	EventClass::OutList.Tail = 7;
	Check("Options: a full OutList", !EventClass::Queue_Options() && out.Count == 128 && out.Tail == 7);
	ClearLists();
}

void TestNext()
{
	EventQueue<128> & out = EventClass::OutList;
	out.Count = 2;
	out.Head = 127;
	Check("Next: the head moves on, wrapping", out.Next() == 1 && out.Head == 0 && out.Count == 1);
	Check("Next: the last", out.Next() == 0 && out.Head == 1 && out.Count == 0);
	Check("Next: empty, nothing", out.Next() == 0 && out.Head == 1 && out.Count == 0);
	ClearLists();
}

void TestQueueFront()
{
	SessionClass & session = SessionClass::Instance;
	ClearLists();
	session.GameMode = 3;
	session.CommProtocol = 1;
	Unsorted::CurrentFrame = 100;
	EventClass event = Make(2, EventType::Idle, 0);
	event.Queue_Front();
	EventQueue<0x4000> const & list = EventClass::DoList;
	Check("Queue_Front: the next frame, on the event too", event.Frame == 101);
	Check("Queue_Front: before the head, wrapping", list.Count == 1 && list.Head == 0x3FFF && list.Tail == 0);
	Check("Queue_Front: the copy",
		std::memcmp(list.List[0x3FFF], &event, sizeof(EventClass)) == 0);

	// Protocol 2, four frames a send: the first multiple above the frame.
	session.CommProtocol = 2;
	Game::Network::FrameSendRate = 4;
	unsigned const frames[] = {100, 103, 104};
	unsigned const expected[] = {104, 104, 108};
	for (int i = 0; i < 3; ++i) {
		Unsorted::CurrentFrame = static_cast<int>(frames[i]);
		EventClass other = Make(3 + i, EventType::Scatter, 0);
		other.Queue_Front();
		Check("Queue_Front: protocol 2's frame", other.Frame == expected[i] && list.Head == 0x3FFE - i
			&& list[list.Head].HouseIndex == 3 + i && list.Count == 2 + i);
	}

	// Full: a campaign or a skirmish drops it (the frame still set).
	for (int mode : {0, 5}) {
		session.GameMode = mode;
		EventClass::DoList.Count = 0x4000;
		int const head = list.Head;
		Game::IsActive = true;
		EventClass dropped = Make(9, EventType::Idle, 0);
		dropped.Queue_Front();
		Check("Queue_Front: full, dropped", list.Count == 0x4000 && list.Head == head && Game::IsActive
			&& dropped.Frame == 108 && session.Suspended == 0);
	}
	session.CommProtocol = 1;
	session.GameMode = 3;
	Game::Network::FrameSendRate = 0;
	ClearLists();
}

void TestDropDone()
{
	ClearLists();
	EventQueue<0x4000> & list = EventClass::DoList;
	list.Head = 0x3FFE;
	Put(0x3FFE, Make(1, EventType::Idle, 500, true)); // executed
	Put(0x3FFF, Make(2, EventType::Idle, 99));       // late
	Put(0, Make(3, EventType::Idle, 0xFFFFFFFFu));   // -1 as a signed frame: late
	Put(1, Make(4, EventType::Idle, 100));           // due now: kept
	Put(2, Make(5, EventType::Idle, 50));
	list.Count = 5;
	list.Tail = 3;
	Unsorted::CurrentFrame = 100;
	EventClass::Drop_Done();
	Check("Drop_Done: up to the first due", list.Count == 2 && list.Head == 1 && list.Tail == 3);
	EventClass::Drop_Done();
	Check("Drop_Done: again, nothing", list.Count == 2 && list.Head == 1);
	Unsorted::CurrentFrame = 101;
	EventClass::Drop_Done();
	Check("Drop_Done: a frame later, all", list.Count == 0 && list.Head == 3);
	EventClass::Drop_Done();
	Check("Drop_Done: empty", list.Count == 0 && list.Head == 3);
	ClearLists();
}

char const * const RecordName = "w18a_events_record.tmp";

std::vector<unsigned char> ReadRecord()
{
	std::vector<unsigned char> bytes;
	if (FILE * file = std::fopen(RecordName, "rb")) {
		int c;
		while ((c = std::fgetc(file)) != EOF) {
			bytes.push_back(static_cast<unsigned char>(c));
		}
		std::fclose(file);
	}
	return bytes;
}

bool Recorded(std::vector<unsigned char> const & bytes, int count, std::vector<EventClass> const & events)
{
	if (bytes.size() != 4 + events.size() * sizeof(EventClass)) {
		return false;
	}
	int stored = 0;
	std::memcpy(&stored, bytes.data(), 4);
	if (stored != count) {
		return false;
	}
	for (std::size_t i = 0; i < events.size(); ++i) {
		if (std::memcmp(bytes.data() + 4 + i * sizeof(EventClass), &events[i], sizeof(EventClass)) != 0) {
			return false;
		}
	}
	return true;
}

void TestRecordFrame()
{
	SessionClass & session = SessionClass::Instance;
	ClearLists();
	EventQueue<0x4000> & list = EventClass::DoList;
	list.Head = 0x3FFE;
	EventClass const a = Make(1, EventType::Idle, 100);
	EventClass const b = Make(2, EventType::Idle, 100, true);
	EventClass const c = Make(3, EventType::Idle, 101);
	EventClass const d = Make(4, EventType::Scatter, 100);
	Put(0x3FFE, a);
	Put(0x3FFF, b);
	Put(0, c);
	Put(1, d);
	list.Count = 4;
	list.Tail = 2;
	Unsorted::CurrentFrame = 100;
	session.GameMode = 3;

	Check("Record_Frame: the file opens", session.RecordFile.OpenEx(RecordName, FileAccessMode::Write));
	EventClass::Record_Frame();
	session.RecordFile.Close();
	Check("Record_Frame: the count, then the frame's unexecuted events", Recorded(ReadRecord(), 2, {a, d}));
	Check("Record_Frame: DoList untouched", list.Count == 4 && list.Head == 0x3FFE);

	// Frame 0 of a network game: nothing written; of a campaign: written.
	Unsorted::CurrentFrame = 0;
	session.RecordFile.OpenEx(RecordName, FileAccessMode::Write);
	EventClass::Record_Frame();
	session.RecordFile.Close();
	Check("Record_Frame: frame 0 of a network game", ReadRecord().empty());
	session.GameMode = 0;
	session.RecordFile.OpenEx(RecordName, FileAccessMode::Write);
	EventClass::Record_Frame();
	session.RecordFile.Close();
	Check("Record_Frame: frame 0 of a campaign, none due", Recorded(ReadRecord(), 0, {}));
	std::remove(RecordName);
	session.GameMode = 3;
	ClearLists();
}

void TestTakenPackets()
{
	SessionClass & session = SessionClass::Instance;
	ClearLists();
	session.CommProtocol = 1;
	Unsorted::CurrentFrame = 40;
	DynamicVectorClass<EventClass *> & packets = PlanningTokenClass::TakenPackets;
	for (int house = 1; house <= 3; ++house) {
		auto * const event = static_cast<EventClass *>(::operator new(sizeof(EventClass)));
		*event = Make(house, EventType::PlanCommit, 0);
		packets.AddItem(event);
	}
	Planning::Queue_Taken_Packets();
	EventQueue<0x4000> const & list = EventClass::DoList;
	Check("Queue_Taken_Packets: the list emptied", packets.Count == 0);
	// The last first: each goes in front, so the first ends up at the head.
	Check("Queue_Taken_Packets: in front, in order", list.Count == 3 && list.Head == 0x3FFD
		&& DoAt(0).HouseIndex == 1 && DoAt(1).HouseIndex == 2 && DoAt(2).HouseIndex == 3);
	Check("Queue_Taken_Packets: the next frame", DoAt(0).Frame == 41 && DoAt(2).Frame == 41);
	Planning::Queue_Taken_Packets();
	Check("Queue_Taken_Packets: none, nothing", list.Count == 3);
	ClearLists();
}

void ResetEvents()
{
	SessionClass & session = SessionClass::Instance;
	ClearLists();
	Log.clear();
	HouseClass::ArrayCount = 0;
	session.unknown_30A0 = -2; // 0xA8E2D8
	session.unknown_30A4 = -1; // 0xA8E2DC: closed once the frame is past it
	session.unknown_30A8 = 0;  // 0xA8E2E0
	Game::IsActive = true;
	Unsorted::RecordingFlag = 0;
	Unsorted::CurrentFrame = 100;
	session.GameMode = 0;
	session.CommProtocol = 1;
	session.MPlayerMax = 4;
	session.PrintCRCFrame = 0x7FFFFFFF;
	Game::Network::FrameSendRate = 0;
	*input = InputManagerClass();
	mouse->X = 10;
	mouse->Y = 20;
	Game::PlaybackMouseX = 0;
	Game::PlaybackMouseY = 0;
}

void TestCampaign()
{
	// Two events on OutList (the second marked executed there) moved over
	// with their bit cleared, OutList emptied; Execute_DoList run (no house
	// listed: nothing executed); Drop_Done after (the late event at the
	// head dropped).
	ResetEvents();
	EventQueue<128> & out = EventClass::OutList;
	out.Head = 126;
	out.Tail = 0;
	out.Count = 2;
	EventClass const late = Make(1, EventType::Idle, 50);
	EventClass const now = Make(2, EventType::Idle, 100, true);
	std::memcpy(out.List[126], &late, sizeof(EventClass));
	std::memcpy(out.List[127], &now, sizeof(EventClass));
	Game::Process_Events();
	EventQueue<0x4000> const & list = EventClass::DoList;
	Check("campaign: OutList emptied", out.Count == 0 && out.Head == 0);
	Check("campaign: the bit cleared in OutList", ExecutedByte(out[127]) == 0);
	Check("campaign: Execute_DoList run", Ran() && Log.empty());
	Check("campaign: the late one dropped after", list.Count == 1 && list.Head == 1 && list.Tail == 2
		&& DoAt(0).HouseIndex == 2 && ExecutedByte(DoAt(0)) == 0);
	Check("campaign: the game goes on", Game::IsActive);

	// Execute_DoList answers 0 (the player's house out of sync): the game
	// stops, nothing dropped.
	ResetEvents();
	EventClass::DoList.Count = 2;
	EventClass::DoList.Tail = 2;
	Put(0, late);
	Put(1, Out_Of_Sync());
	SessionClass::Instance.GameMode = 5;
	{
		W19uCrcWorld::Scope world;
		Game::Process_Events();
	}
	Check("skirmish: stopped, the late event kept", !Game::IsActive && EventClass::DoList.Count == 2
		&& EventClass::DoList.Head == 0 && Log.empty() && Dumped());
	HouseClass::ArrayCount = 0;

	// DoList full: OutList emptied all the same, nothing added; recorded
	// under flag 1. The full list's slots hold zeros (frame 0), all late:
	// Drop_Done takes them all off.
	ResetEvents();
	EventClass::DoList.Count = 0x4000;
	out.Count = 1;
	out.Tail = 1;
	std::memcpy(out.List[0], &now, sizeof(EventClass));
	Unsorted::RecordingFlag = 1;
	SessionClass::Instance.RecordFile.OpenEx(RecordName, FileAccessMode::Write);
	Game::Process_Events();
	SessionClass::Instance.RecordFile.Close();
	Check("campaign, full: OutList emptied, nothing added", out.Count == 0 && EventClass::DoList.Count == 0
		&& EventClass::DoList.Head == 0 && EventClass::DoList.Tail == 0 && Ran());
	// None of the full list's events is this frame's.
	Check("campaign, recorded", Recorded(ReadRecord(), 0, {}));
	std::remove(RecordName);

	// The network modes have the network's turn (wave 19a: the real
	// Game::Process_Network_Events, which keeps the frame's check value
	// and, over protocol 2 on a frame between two sends, only serves the
	// manager), OutList untouched; other modes nothing.
	for (int mode : {1, 2, 3, 4}) {
		ResetEvents();
		SessionClass::Instance.GameMode = mode;
		SessionClass::Instance.CommProtocol = 2;
		Game::Network::FrameSendRate = 3; // frame 100 is not a multiple
		EventClass::LatestFramesCRC[100] = 0xDEADBEEFu;
		EventClass::OutList.Count = 1;
		Game::Process_Events();
		Check("network: its turn", Log.empty() && EventClass::OutList.Count == 1
			&& EventClass::LatestFramesCRC[100] == EventClass::CurrentFrameCRC
			&& EventClass::CurrentFrameCRC != 0xDEADBEEFu);
	}
	for (int mode : {6, -1}) {
		ResetEvents();
		SessionClass::Instance.GameMode = mode;
		EventClass::OutList.Count = 1;
		Game::Process_Events();
		Check("other modes: nothing", Log.empty() && EventClass::OutList.Count == 1 && Game::IsActive);
	}
	ResetEvents();
}

// A recording's frame: the count, then the events.
std::vector<unsigned char> Frame(int count, std::vector<EventClass> const & events)
{
	std::vector<unsigned char> bytes(4);
	std::memcpy(bytes.data(), &count, 4);
	for (EventClass const & event : events) {
		unsigned char const * raw = reinterpret_cast<unsigned char const *>(&event);
		bytes.insert(bytes.end(), raw, raw + sizeof(EventClass));
	}
	return bytes;
}

std::vector<unsigned char> Played;

void Play(std::vector<unsigned char> const & bytes)
{
	Played = bytes;
	CCFileClass & file = SessionClass::Instance.RecordFile;
	file.Buffer.Block = Played.empty() ? nullptr : Played.data();
	file.Buffer.Size = static_cast<int>(Played.size());
	file.Buffer.IsAllocated = false;
	file.Position = 0;
	Unsorted::RecordingFlag = 2;
}

int ReadPosition()
{
	return SessionClass::Instance.RecordFile.Position;
}

void TestPlayback(ScenarioClass & scenario)
{
	EventClass const a = Make(1, EventType::Idle, 100, true);
	EventClass const b = Make(2, EventType::Scatter, 100);
	int const both = 4 + 2 * static_cast<int>(sizeof(EventClass));

	// A campaign's frame: the mouse kept, the CRC computed into its slot,
	// two events read (the executed bit cleared) and executed.
	ResetEvents();
	Play(Frame(2, {a, b}));
	Randomizer twin = scenario.Random;
	unsigned const crc = static_cast<unsigned>(twin.Random());
	EventClass::LatestFramesCRC[100] = 0;
	Game::Process_Events();
	Check("playback: the mouse kept", Game::PlaybackMouseX == 10 && Game::PlaybackMouseY == 20);
	Check("playback: the frame's CRC in its slot", EventClass::CurrentFrameCRC == crc
		&& EventClass::LatestFramesCRC[100] == crc);
	Check("playback: both read", ReadPosition() == both && EventClass::DoList.Count == 2
		&& DoAt(0).HouseIndex == 1 && ExecutedByte(DoAt(0)) == 0 && DoAt(1).HouseIndex == 2);
	Check("playback: Execute_DoList run", Ran() && Log.empty() && Game::IsActive);

	// A LAN game (Execute_DoList is given MPlayerMax and 0, not read).
	ResetEvents();
	SessionClass::Instance.GameMode = 3;
	Unsorted::CurrentFrame = 356; // slot 100 again
	Play(Frame(1, {b}));
	Game::Process_Events();
	// (The event's frame 100 is late at 356: Drop_Done takes it off.)
	Check("playback, LAN: Execute_DoList run", Ran()
		&& EventClass::DoList.Count == 0 && EventClass::DoList.Tail == 1
		&& ReadPosition() == 4 + static_cast<int>(sizeof(EventClass)));
	Check("playback: the slot by frame & 0xFF", EventClass::LatestFramesCRC[100] == EventClass::CurrentFrameCRC);

	// Protocol 2 at 3 frames a send: frame 100 is not a multiple (no read,
	// the mouse and the CRC done all the same), 99 is.
	ResetEvents();
	SessionClass::Instance.GameMode = 3;
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::FrameSendRate = 3;
	Play(Frame(1, {b}));
	Game::Process_Events();
	Check("playback, protocol 2: not this frame", ReadPosition() == 0 && !Ran() && Game::PlaybackMouseX == 10);
	Unsorted::CurrentFrame = 99;
	Game::Process_Events();
	Check("playback, protocol 2: a multiple", ReadPosition() == 4 + static_cast<int>(sizeof(EventClass))
		&& Ran());
	// A skirmish under protocol 2 reads any frame.
	ResetEvents();
	SessionClass::Instance.GameMode = 5;
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::FrameSendRate = 3;
	Play(Frame(0, {}));
	Game::Process_Events();
	Check("playback, skirmish: read", ReadPosition() == 4 && Ran());

	// Frame 0: a network game reads nothing, a campaign does.
	ResetEvents();
	SessionClass::Instance.GameMode = 3;
	Unsorted::CurrentFrame = 0;
	Play(Frame(0, {}));
	Game::Process_Events();
	Check("playback, frame 0 of a network game", ReadPosition() == 0 && !Ran());
	ResetEvents();
	Unsorted::CurrentFrame = 0;
	Play(Frame(0, {}));
	Game::Process_Events();
	Check("playback, frame 0 of a campaign", ReadPosition() == 4 && Ran());

	// Short reads stop the game: the count, then an event (the first one
	// kept, nothing executed).
	ResetEvents();
	Play(std::vector<unsigned char>{2, 0});
	Game::Process_Events();
	Check("playback: a short count", !Game::IsActive && !Ran() && EventClass::DoList.Count == 0);
	ResetEvents();
	std::vector<unsigned char> cut = Frame(2, {a, b});
	cut.resize(cut.size() - 1);
	Play(cut);
	Game::Process_Events();
	Check("playback: a short event", !Game::IsActive && !Ran() && EventClass::DoList.Count == 1);

	// Execute_DoList answers 0 (the player's house out of sync): stopped,
	// nothing dropped.
	ResetEvents();
	EventClass::DoList.Count = 1;
	EventClass::DoList.Tail = 1;
	Put(0, Out_Of_Sync());
	Play(Frame(0, {}));
	{
		W19uCrcWorld::Scope world;
		Game::Process_Events();
	}
	Check("playback: Execute_DoList refuses", !Game::IsActive && EventClass::DoList.Count == 1
		&& Log.empty() && Dumped());
	HouseClass::ArrayCount = 0;
	// A full DoList: the event is read and not added; the list's zeros
	// (frame 0, late) all dropped after.
	ResetEvents();
	EventClass::DoList.Count = 0x4000;
	Play(Frame(1, {b}));
	Game::Process_Events();
	Check("playback: a full DoList", ReadPosition() == 4 + static_cast<int>(sizeof(EventClass))
		&& EventClass::DoList.Count == 0 && EventClass::DoList.Head == 0 && EventClass::DoList.Tail == 0 && Ran());

	// The keys: Escape stops (nothing else done); another key with the
	// attract flag stops too; without it the frame goes on, the mouse not
	// looked at.
	ResetEvents();
	Play(Frame(0, {}));
	input->Put(0x1B);
	Game::Process_Events();
	Check("playback: Escape", !Game::IsActive && Game::PlaybackMouseX == 0 && ReadPosition() == 0
		&& input->Check() == 0);
	ResetEvents();
	Play(Frame(0, {}));
	Unsorted::RecordingFlag = 6;
	input->Put(0x41);
	Game::Process_Events();
	Check("playback: a key in an attract recording", !Game::IsActive && ReadPosition() == 0);
	ResetEvents();
	Play(Frame(0, {}));
	input->Put(0x41);
	Game::Process_Events();
	Check("playback: another key", Game::IsActive && ReadPosition() == 4 && Game::PlaybackMouseX == 10);

	// An attract recording: the mouse where it was goes on; moved (either
	// way) stops; at frame 0 it is not looked at.
	ResetEvents();
	Play(Frame(0, {}));
	Unsorted::RecordingFlag = 6;
	Game::PlaybackMouseX = 10;
	Game::PlaybackMouseY = 20;
	Game::Process_Events();
	Check("attract: the mouse still", Game::IsActive && ReadPosition() == 4);
	for (int moved = 0; moved < 2; ++moved) {
		ResetEvents();
		Play(Frame(0, {}));
		Unsorted::RecordingFlag = 6;
		Game::PlaybackMouseX = moved == 0 ? 11 : 10;
		Game::PlaybackMouseY = moved == 0 ? 20 : 21;
		Game::Process_Events();
		Check("attract: the mouse moved", !Game::IsActive && ReadPosition() == 0 && Game::PlaybackMouseX != 0);
	}
	ResetEvents();
	Play(Frame(0, {}));
	Unsorted::RecordingFlag = 6;
	Unsorted::CurrentFrame = 0;
	Game::Process_Events();
	Check("attract: frame 0", Game::IsActive && ReadPosition() == 4 && Game::PlaybackMouseX == 10);
	ResetEvents();
}

// The CRC printers' path in a child: the printer's call written to the
// pipe; the child's exit status answered (-1 when it did not exit).
int PrintChild(int frame, int printFrame, bool syncDebug, std::string & said)
{
	int pipeEnds[2];
	if (pipe(pipeEnds) != 0) {
		return -1;
	}
	pid_t const child = fork();
	if (child == 0) {
		close(pipeEnds[0]);
		static int out;
		out = pipeEnds[1];
		// The printers write SYNC5_<slot>.TXT and SYNC5.TXT, read back by
		// the parent. (Wave 19b: the pipe no longer carries the player's
		// printer's handler and the version resource's read, which the
		// in-process dumps now make first, once per process.)
		// The player's printer's lists and debug pages.
		(void)new W19uCrcWorld::Scope; // left alive: the child ends in Game::Exit
		// Game::ShutDown's last callee, the game's data freed
		// (Game::FreeGameData, converted in wave 20a), runs for real. What
		// it deletes must be blocks of its own: the debug page, the
		// scenario and the shell frame's rectangles become heap copies of
		// the Scope's and main's statics, and the stand-in surfaces
		// (statics and locals) count as disposed of already
		// (DirectDrawWrap::Disposed: DisposeOfStuff leaves them). At exit
		// (Game::Exit ends in exit) the pipe carries whether the frees
		// ran: "freed" for the page freed, the scenario deleted and the
		// game no longer active.
		auto * const page = static_cast<DebugPage *>(::operator new(sizeof(DebugPage)));
		*page = W19uCrcWorld::Page;
		DebugPages::Pages[4] = page;
		ScenarioClass::Instance = new ScenarioClass(*ScenarioClass::Instance);
		RectangleStruct ** const rects[] = {&OwnerDraw::SmallButtonAnimRect, &OwnerDraw::MainScreenRect,
			&OwnerDraw::SideTopRect, &OwnerDraw::ButtonBackgroundRect, &OwnerDraw::SideBottomRect,
			&OwnerDraw::LowerScreenRect}; // main's `none`, freed with the frame
		for (RectangleStruct ** const rect : rects) {
			*rect = new RectangleStruct(**rect);
		}
		DirectDrawWrap::Disposed = true;
		std::atexit(+[]() {
			bool const freed = DebugPages::Pages[4] == nullptr && ScenarioClass::Instance == nullptr && !Game::IsActive;
			char const * const text = freed ? "freed" : "kept";
			(void)!write(out, text, std::strlen(text));
		});
		ResetEvents();
		WWMouseClass::Instance = new Mouse; // ShutDown deletes it
		Unsorted::CurrentFrame = frame;
		SessionClass::Instance.PrintCRCFrame = printFrame;
		Game::EnableMPSyncDebug = syncDebug;
		Play(Frame(0, {}));
		Game::Process_Events();
		_exit(99); // not reached: Game::Exit(0)
	}
	close(pipeEnds[1]);
	char buffer[64];
	ssize_t const got = read(pipeEnds[0], buffer, sizeof(buffer));
	said.assign(buffer, got > 0 ? static_cast<std::size_t>(got) : 0);
	close(pipeEnds[0]);
	int status = 0;
	waitpid(child, &status, 0);
	return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// A file's bytes; empty when it cannot be read.
std::string ReadAll(char const * name)
{
	std::string text;
	if (std::FILE * const file = std::fopen(name, "rb")) {
		char buffer[4096];
		std::size_t got = 0;
		while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
			text.append(buffer, got);
		}
		std::fclose(file);
	}
	return text;
}

void TestPrint()
{
	std::string said;
	std::remove("SYNC5_044.TXT");
	std::remove("SYNC5.TXT");
	int status = PrintChild(300, 300, true, said);
	std::string const sync = ReadAll("SYNC5_044.TXT");
	std::remove("SYNC5_044.TXT");
	Check("print: all players, the frame's slot", status == 0 && said == "freed"
		&& sync.find("\r\nSlot: 44\r\n") != std::string::npos && sync.find("CRC[44]=") != std::string::npos
		&& sync.find("Offending") == std::string::npos && W19uCrcWorld::Take("SYNC5.TXT").empty());
	// The player's printer: frame 301, no event.
	status = PrintChild(301, 300, false, said);
	std::string current = W19uCrcWorld::Take("SYNC5.TXT");
	Check("print: the current player", status == 0 && said == "freed" && current.rfind("RA2 Sync\r\n", 0) == 0
		&& W19uCrcWorld::Has(current, "My Frame:301\r\n") && !W19uCrcWorld::Has(current, "Offending")
		&& ReadAll("SYNC5_044.TXT").empty());
	// The comparison is signed: a negative PrintCRCFrame is reached. (A
	// negative frame, which the game never has, would index the sync log
	// before its start under EnableMPSyncDebug; not tried.)
	status = PrintChild(301, -5, false, said);
	current = W19uCrcWorld::Take("SYNC5.TXT");
	Check("print: a negative print frame", status == 0 && said == "freed"
		&& W19uCrcWorld::Has(current, "My Frame:301\r\n"));
	// Below the frame: nothing printed (the child goes on to its own exit).
	status = PrintChild(299, 300, true, said);
	Check("print: not yet", status == 99 && said.empty() && W19uCrcWorld::Take("SYNC5.TXT").empty());
	if (failures != 0) {
		std::printf("last child: %d '%s'\n", status, said.c_str());
	}
}

} // namespace

int main()
{
	// The printers write SYNC5.TXT and SYNC5_<slot>.TXT, the recording its
	// file: in this test's own directory.
	std::string const back = W19uCrcWorld::Enter("w18a_events_test");
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	scenario.Random = Randomizer(4321u);
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	country->ArrayIndex = 7;
	auto * const player = new HouseClass;
	player->ArrayIndex = 5;
	player->Type = country;
	player->IsHumanPlayer = true; // looked at by Execute_DoList when listed
	Player = player;
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	SessionClass & session = SessionClass::Instance;
	int const savedWindow[3] = {session.unknown_30A0, session.unknown_30A4, session.unknown_30A8};
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = player;
	mouse = new Mouse;
	WWMouseClass::Instance = mouse;
	input = new InputManagerClass;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = input;

	// The out-of-sync box: its frame drawn on a stand-in, no dialog
	// resource (the box answers at once); no string table (its texts read
	// the fatal text).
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
	Hidden hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;

	TestQueueOptions(*player);
	TestNext();
	TestQueueFront();
	TestDropDone();
	TestRecordFrame();
	TestTakenPackets();
	TestCampaign();
	TestPlayback(scenario);
	TestPrint();

	ResetEvents();
	CCFileClass & file = SessionClass::Instance.RecordFile;
	file.Buffer.Block = nullptr;
	file.Buffer.Size = 0;
	Unsorted::RecordingFlag = 0;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPlayerMax = 0;
	SessionClass::Instance.PrintCRCFrame = 0;
	Game::IsActive = false;
	Unsorted::CurrentFrame = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	session.unknown_30A0 = savedWindow[0];
	session.unknown_30A4 = savedWindow[1];
	session.unknown_30A8 = savedWindow[2];
	DSurface::Hidden = savedHidden;
	InputManagerClass::Instance = savedInput;
	WWMouseClass::Instance = nullptr;
	ScenarioClass::Instance = savedScenario;
	W19uCrcWorld::Leave(back);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
