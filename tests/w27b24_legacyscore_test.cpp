// The old (RA2) score screen's wait for a key, its losses graphs and its
// money and time lines (wave 27, w27b24), on the clock, pages and font of
// tests/w24a_b_score_test.cpp (copied here: that fixture lives in its
// .cpp), the lent input manager (w24u_b_standins.h) and the game's null
// modem over a recorder connection. Expected values by hand from the
// disassembly:
// - 0x68EC20 Wait_For_Key: the stopwatch read once (0x887338's steps),
//   the input queue emptied (DoSomething); twenty rounds without looking
//   at the queue, each followed by DoSomething, then rounds that end when
//   Check finds a key (DoSomething again, then return). A round, in a
//   null-modem game (GameMode 1 or 2) only: when the stopwatch has moved
//   more than 0x28 since the last send (unsigned: a step back counts as
//   far), a 0xFA-byte packet, zero but for command 0x6A (dword 0), the
//   modem's Response_Time (dword at 0x9A) and SessionClass unknown_28F8's
//   low byte (0x18), is sent without acknowledgement and the send time
//   taken again; then Get_Message and Service. Every round ends with
//   Delay(1).
// - 0x68EF20 Draw_Losses: over the houses, killed units (+0x5434) and
//   buildings (+0x5488) summed for the player's side (allied both ways,
//   or the player itself) and the rest; Draw_Bar_Graph(buildings, 0xE3)
//   then (units, 0x11B), the player's side first for SideIndex 0, second
//   otherwise. The Debug::Log lines are not seen.
// - 0x68F8A0 Print_Money: the player's Available_Money as narrow "%d"
//   text handed to a ScorePrintClass as wide text (quirk), in Font at
//   (X + 0x24E - 12 per character, Y + 0xD6), added at the end of
//   Animations, then Delay(1) until it has left the list.
// - 0x68F9B0 Print_Time: hours (at most 99: more gives 359999 seconds),
//   minutes and seconds as "%02ld:%02ld:%02ld", in TimeFont centred on
//   X + 0x21E (half the width, rounded toward zero) at Y + 0x142; added
//   and waited for the same way.
// VERIFIES 0x68EC20
// VERIFIES 0x68EF20
// VERIFIES 0x68F8A0
// VERIFIES 0x68F9B0
#include "w24u_b_standins.h"

#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "rules/rulesclass.h"
#include "score/legacyscore.h"
#include "score/scoreanimclass.h"
#include "score/scorefontclass.h"
#include "scenario/scenarioclass.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"

#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// The test's clock, in milliseconds; a Sleep moves it on one tick (16 ms).
unsigned Now = 0x100000;

unsigned Clock()
{
	return Now;
}

void Sleep(unsigned)
{
	Now += 16;
}

// A surface of no size that keeps what it is asked to copy.
struct Page : Surface
{
	Page() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectTrans(RectangleStruct const *, ColorStruct const *, int) override { return true; }
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
	{
		++Copies;
		return true;
	}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	int Copies = 0;
};

// A font that keeps what it is asked: every character 5 wide, a text 6 a
// character (or Width when set), 12 high.
struct Printed
{
	char What; // 'p' Print, 'd' DrawChar, 't' GetTextWidth
	Surface * Target;
	std::u16string Text;
	int X;
	int Y;
};

struct Pen : ScoreFontClass
{
	Pen() : ScoreFontClass(9, 12, nullptr, nullptr) {}
	int GetCharWidth(WideChar) override { return 5; }
	int GetTextWidth(WideChar const * text) override
	{
		Log.push_back(Printed{'t', nullptr, text, 0, 0});
		return HasWidth ? Width : 6 * static_cast<int>(std::u16string(text).size());
	}
	void Print(Surface * surface, WideChar const * text, int x, int y, int) override
	{
		Log.push_back(Printed{'p', surface, text, x, y});
	}
	void DrawChar(Surface * surface, char character, int x, int y, int, int) override
	{
		Log.push_back(Printed{'d', surface, std::u16string(1, static_cast<WideChar>(static_cast<unsigned char>(character))), x, y});
	}
	std::vector<Printed> Only(char what) const
	{
		std::vector<Printed> only;
		for (Printed const & entry : Log) {
			if (entry.What == what) {
				only.push_back(entry);
			}
		}
		return only;
	}
	std::vector<Printed> Log;
	bool HasWidth = false;
	int Width = 0;
};

// The surfaces the code under test draws on, lent for a test's life.
struct Pages
{
	Pages()
	{
		SavedHidden = DSurface::Hidden;
		SavedAlternate = DSurface::Alternate;
		SavedPrimary = DSurface::Primary;
		SavedFocus = DSurface::IsFocused;
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
	}
	~Pages()
	{
		DSurface::Hidden = SavedHidden;
		DSurface::Alternate = SavedAlternate;
		DSurface::Primary = SavedPrimary;
		DSurface::IsFocused = SavedFocus;
	}
	Page Hidden;
	Page Alternate;
	Page Primary;
	Surface * SavedHidden = nullptr;
	Surface * SavedAlternate = nullptr;
	Surface * SavedPrimary = nullptr;
	bool SavedFocus = false;
};

// What happened, in order: 'D' a Delay's round of the animations, 'S' a
// packet sent, 'G' a message asked for, 'V' the connection serviced.
std::string Events;

// An animation that counts the rounds (one for each Delay(1)) and runs
// OnRound with the round's number.
struct Ticker : ScoreAnimClass
{
	Ticker() : ScoreAnimClass(0, 0, nullptr) {}
	bool Update(Surface *) override
	{
		++Rounds;
		Events += 'D';
		if (OnRound) {
			OnRound(Rounds);
		}
		return false;
	}
	int Rounds = 0;
	std::function<void(int)> OnRound;
};

// The modem's connection: keeps the packets sent, asks and services.
struct Line : ConnectionClass
{
	Line() : ConnectionClass(2, 2, 0x100, 0x1234, 2, 3, 60, 0) {}
	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char forward) override
	{
		Events += 'S';
		auto const * const bytes = static_cast<unsigned char const *>(buf);
		Packets.emplace_back(bytes, bytes + buflen);
		Acks.push_back(ack_req);
		Forwards.push_back(forward);
		return 1;
	}
	int Get_Packet(void * buf, int * buflen) override
	{
		Events += 'G';
		Asked = Asked && buf != nullptr && buflen != nullptr;
		return 0;
	}
	int Service() override
	{
		Events += 'V';
		return 0;
	}
	std::vector<std::vector<unsigned char>> Packets;
	std::vector<int> Acks;
	std::vector<int> Forwards;
	bool Asked = true;
};

// The serial port: nothing to read.
class Device : public Platform::CommDevice
{
public:
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		*errors = 0;
		status->Flags = 0;
		status->InQueue = 0;
		status->OutQueue = 0;
		return true;
	}
	bool Read(int, void *, unsigned, unsigned * read, Platform::CommOverlapped *) override
	{
		*read = 0;
		return false;
	}
	unsigned Last_Error() override { return 0; }
};

void PutKey()
{
	InputManagerClass::Instance->Put_Element(0x41);
}

// The expected events of a modem round: the send when due, then G V D.
std::string ModemRounds(int rounds, std::vector<int> const & sends)
{
	std::string expected;
	for (int round = 1; round <= rounds; ++round) {
		for (int const send : sends) {
			if (send == round) {
				expected += 'S';
			}
		}
		expected += "GVD";
	}
	return expected;
}

// The events less the services of Delay's Game::CallBack (which services
// the null modem in modes 1 and 2 but asks for no message while the
// scenario shows no progress): a service counts only right after an ask.
std::string Own(std::string const & events)
{
	std::string own;
	for (char const event : events) {
		if (event != 'V' || (!own.empty() && own.back() == 'G')) {
			own += event;
		}
	}
	return own;
}

bool PacketIs(std::vector<unsigned char> const & packet, unsigned response, unsigned char stamp)
{
	if (packet.size() != 0xFA) {
		return false;
	}
	unsigned command = 0;
	std::memcpy(&command, packet.data(), 4);
	unsigned time = 0;
	std::memcpy(&time, packet.data() + 0x9A, 4);
	bool zero = true;
	for (std::size_t i = 4; i < packet.size(); ++i) {
		if (i != 0x18 && (i < 0x9A || i >= 0x9E)) {
			zero = zero && packet[i] == 0;
		}
	}
	return command == 0x6A && time == response && packet[0x18] == stamp && zero;
}

void TestWaitForKey()
{
	Pages pages;
	LegacyScoreClass score;
	score.X = 0;
	score.Y = 0;
	Ticker * const ticker = new Ticker;
	score.Animations.AddItem(ticker);
	InputManagerClass & input = *InputManagerClass::Instance;
	TickStopwatch::Instance.Started = -1;
	int const savedMode = SessionClass::Instance.GameMode;

	// Campaign (mode 0): no modem. Keys typed in rounds 1, 10 and 20 are
	// dropped (the queue emptied after each of the first twenty); the one
	// typed in round 23 is found after it.
	Events.clear();
	SessionClass::Instance.GameMode = 0;
	PutKey(); // before the call: dropped at once
	ticker->Rounds = 0;
	ticker->OnRound = [](int round) {
		if (round == 1 || round == 10 || round == 20 || round == 23) {
			PutKey();
		}
	};
	score.Wait_For_Key(7);
	CheckIs("campaign: 23 rounds", ticker->Rounds, 23);
	Check("campaign: only Delays", Events == std::string(23, 'D'));
	Check("campaign: the queue emptied after the key", input.Is_Buffer_Empty());

	// The 21st round is the first after which a key is looked for.
	Events.clear();
	ticker->Rounds = 0;
	ticker->OnRound = [](int round) {
		if (round == 21) {
			PutKey();
		}
	};
	score.Wait_For_Key(0);
	CheckIs("campaign: a key in round 21 ends it", ticker->Rounds, 21);
	Check("campaign: queue empty", input.Is_Buffer_Empty());

	// Skirmish (mode 5): no modem either.
	Events.clear();
	SessionClass::Instance.GameMode = 5;
	ticker->Rounds = 0;
	score.Wait_For_Key(0);
	Check("skirmish: only Delays", ticker->Rounds == 21 && Events == std::string(21, 'D'));

	// The null modem: a connection of the test's, a serial port with
	// nothing to read; the scenario Game::CallBack reads (no progress).
	ScenarioClass * const scenario = new ScenarioClass; // never deleted
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario;
	Device device;
	Platform::CommDevice * const savedComm = Platform::Comm;
	Platform::Comm = &device;
	WinModemClass * const port = new WinModemClass;
	WinModemClass * const savedPort = WinModemClass::Instance;
	WinModemClass::Instance = port;
	NullModemClass & modem = NullModemClass::Instance;
	Line * const line = new Line;
	line->Queue->AverageResponseTime = 0x0A0B0C0D;
	modem.Connection = line;
	modem.Connected = 1;
	modem.SerialBufferSize = 0x100;
	modem.SerialBuffer = static_cast<char *>(::operator new(0x100));
	std::memset(modem.SerialBuffer, 0, 0x100);
	modem.SerialBufferUsed = 0;
	int const savedStamp = SessionClass::Instance.unknown_28F8;
	SessionClass::Instance.unknown_28F8 = 0x1C7;

	// Mode 1: the stopwatch moves 20 a round; 40 is not more than 0x28,
	// 60 is: sends in rounds 4, 7, 10, 13, 16 and 19.
	Events.clear();
	SessionClass::Instance.GameMode = 1;
	TickStopwatch::Instance.Accumulated = 1000;
	ticker->Rounds = 0;
	ticker->OnRound = [](int round) {
		TickStopwatch::Instance.Accumulated += 20;
		if (round == 21) {
			PutKey();
		}
	};
	score.Wait_For_Key(0);
	Check("modem 1: the rounds", Own(Events) == ModemRounds(21, {4, 7, 10, 13, 16, 19}));
	CheckIs("modem 1: six packets", static_cast<long long>(line->Packets.size()), 6);
	bool packets = true;
	for (std::size_t i = 0; i < line->Packets.size(); ++i) {
		packets = packets && PacketIs(line->Packets[i], 0x0A0B0C0D, 0xC7) && line->Acks[i] == 0 && line->Forwards[i] == 0;
	}
	Check("modem 1: command 0x6A, the response time, the stamp, no ack", packets);
	Check("modem 1: messages asked with a buffer and a length", line->Asked);

	// Mode 2: the stopwatch steps back one a round: -1 is far (unsigned),
	// a packet every round from the second on.
	Events.clear();
	line->Packets.clear();
	SessionClass::Instance.GameMode = 2;
	line->Queue->AverageResponseTime = 7;
	ticker->Rounds = 0;
	ticker->OnRound = [](int round) {
		TickStopwatch::Instance.Accumulated -= 1;
		if (round == 21) {
			PutKey();
		}
	};
	std::vector<int> every;
	for (int round = 2; round <= 21; ++round) {
		every.push_back(round);
	}
	score.Wait_For_Key(0);
	Check("modem 2: a send every round after the first", Own(Events) == ModemRounds(21, every));
	Check("modem 2: the response time", !line->Packets.empty() && PacketIs(line->Packets.back(), 7, 0xC7));

	// Mode 3 (LAN): the modem left alone.
	Events.clear();
	SessionClass::Instance.GameMode = 3;
	ticker->Rounds = 0;
	score.Wait_For_Key(0);
	Check("LAN: no modem", Events == std::string(21, 'D'));

	modem.Connection = nullptr;
	modem.Connected = 0;
	::operator delete(modem.SerialBuffer);
	modem.SerialBuffer = nullptr;
	modem.SerialBufferSize = 0;
	delete line;
	WinModemClass::Instance = savedPort;
	delete port;
	Platform::Comm = savedComm;
	SessionClass::Instance.unknown_28F8 = savedStamp;
	SessionClass::Instance.GameMode = savedMode;
	ScenarioClass::Instance = savedScenario;
	TickStopwatch::Instance.Accumulated = 0;
	delete ticker;
	score.Animations.Count = 0;
}

// The houses of the losses and money tests.
struct Houses
{
	HouseTypeClass & Allied = *new HouseTypeClass("W27B24A"); // never deleted
	HouseTypeClass & Soviet = *new HouseTypeClass("W27B24S");
	HouseClass * List[5] = {};
	HouseClass * SavedPlayer = HouseClass::CurrentPlayer;

	Houses()
	{
		Allied.SideIndex = 0;
		Allied.IncomeMult = 1.0f;
		Soviet.SideIndex = 1;
		Soviet.IncomeMult = 1.0f;
		Check("houses: none before", HouseClass::Array.Count == 0);
		for (HouseClass *& house : List) {
			house = new HouseClass(); // never deleted
			house->Type = &Allied;
			HouseClass::Array.AddItem(house);
			house->ArrayIndex = HouseClass::Array.FindItemIndex(house);
		}
		HouseClass::CurrentPlayer = List[0];
	}
	~Houses()
	{
		HouseClass::CurrentPlayer = SavedPlayer;
		HouseClass::Array.Count = 0;
	}
};

// The last print at `x` (its text; "" when none) and its place in the
// prints.
std::u16string LastAt(std::vector<Printed> const & prints, int x, int * at = nullptr, Surface ** target = nullptr)
{
	for (int i = static_cast<int>(prints.size()) - 1; i >= 0; --i) {
		if (prints[i].X == x) {
			if (at != nullptr) {
				*at = i;
			}
			if (target != nullptr) {
				*target = prints[i].Target;
			}
			return prints[i].Text;
		}
	}
	return u"";
}

int FirstAt(std::vector<Printed> const & prints, int x)
{
	for (int i = 0; i < static_cast<int>(prints.size()); ++i) {
		if (prints[i].X == x) {
			return i;
		}
	}
	return -1;
}

void TestDrawLosses()
{
	if (RulesClass::Instance == nullptr) {
		RulesClass::Instance = new RulesClass; // never deleted
	}
	Houses houses;
	HouseClass & player = *houses.List[0];
	HouseClass & friendly = *houses.List[1];
	HouseClass & oneWay = *houses.List[2];   // the player allies it, not back
	HouseClass & enemy = *houses.List[3];
	HouseClass & backAlly = *houses.List[4]; // it allies the player, not back
	player.Allies = (1u << friendly.ArrayIndex) | (1u << oneWay.ArrayIndex);
	friendly.Allies = 1u << player.ArrayIndex;
	backAlly.Allies = 1u << player.ArrayIndex;
	player.TotalKilledUnits = 1;
	player.TotalKilledBuildings = 2;
	friendly.TotalKilledUnits = 3;
	friendly.TotalKilledBuildings = 4;
	oneWay.TotalKilledUnits = 2;
	oneWay.TotalKilledBuildings = 1;
	enemy.TotalKilledUnits = 1;
	enemy.TotalKilledBuildings = 3;
	backAlly.TotalKilledUnits = 0;
	backAlly.TotalKilledBuildings = 1;
	// The player's side: 4 units, 6 buildings; the rest: 3 units, 5
	// buildings.

	Pages pages;
	Page work;
	Pen pen;
	LegacyScoreClass score;
	score.X = 0;
	score.Y = 0;
	score.Work = &work;
	score.Font = &pen;
	Now = 0x500000;

	// SideIndex 0: (6, 5) at 0xE3 (bars at 227 and 359), then (4, 3) at
	// 0x11B (283 and 415).
	score.Draw_Losses();
	std::vector<Printed> prints = pen.Only('p');
	int buildingsEnd = -1;
	Surface * target = nullptr;
	Check("side 0: buildings, ours first", LastAt(prints, 227, nullptr, &target) == u"6" && target == &pages.Alternate
		&& LastAt(prints, 359, &buildingsEnd) == u"5");
	Check("side 0: units, ours first", LastAt(prints, 283) == u"4" && LastAt(prints, 415) == u"3");
	Check("side 0: buildings before units", buildingsEnd >= 0 && buildingsEnd < FirstAt(prints, 283));

	// SideIndex 1: the rest first.
	player.Type = &houses.Soviet;
	pen.Log.clear();
	score.Draw_Losses();
	prints = pen.Only('p');
	buildingsEnd = -1;
	Check("side 1: buildings, theirs first", LastAt(prints, 227) == u"5" && LastAt(prints, 359, &buildingsEnd) == u"6");
	Check("side 1: units, theirs first", LastAt(prints, 283) == u"3" && LastAt(prints, 415) == u"4");
	Check("side 1: buildings before units", buildingsEnd >= 0 && buildingsEnd < FirstAt(prints, 283));

	// No houses in the list: zeros (the player still read for its side).
	int const count = HouseClass::Array.Count;
	HouseClass::Array.Count = 0;
	pen.Log.clear();
	score.Draw_Losses();
	prints = pen.Only('p');
	Check("no houses: zeros", !prints.empty() && LastAt(prints, 227) == u"0" && LastAt(prints, 359) == u"0"
		&& LastAt(prints, 283) == u"0" && LastAt(prints, 415) == u"0");
	HouseClass::Array.Count = count;
}

// What the line being waited for looked like before its first update.
struct Seen
{
	bool Found = false;
	int X = 0;
	int Y = 0;
	ScoreFontClass * Font = nullptr;
	bool Plain = true;
	int Stage = -1;
	int Passes = -1;
	int TimeLeft = -1;
	std::string Narrow;
	std::u16string Wide;
};

// A ticker that looks at the animation after it (the line printed).
Ticker * Watch(LegacyScoreClass & score, Seen & seen)
{
	Ticker * const ticker = new Ticker;
	score.Animations.AddItem(ticker);
	ticker->OnRound = [&score, &seen](int round) {
		if (round != 1 || score.Animations.Count != 2) {
			return;
		}
		auto * const print = dynamic_cast<ScorePrintClass *>(score.Animations.Items[1]);
		if (print == nullptr) {
			return;
		}
		seen.Found = true;
		seen.X = print->XPos;
		seen.Y = print->YPos;
		seen.Font = print->Font;
		seen.Plain = print->Plain;
		seen.Stage = print->Stage;
		seen.Passes = print->Passes;
		seen.TimeLeft = print->Timer.TimeLeft;
		seen.Narrow = static_cast<char const *>(print->Data);
		seen.Wide = static_cast<WideChar const *>(print->Data);
	};
	return ticker;
}

void TestPrintMoney()
{
	if (RulesClass::Instance == nullptr) {
		RulesClass::Instance = new RulesClass;
	}
	Houses houses;
	Pages pages;
	Page work;
	Pen pen;
	Pen other;
	LegacyScoreClass score;
	score.X = 4;
	score.Y = 6;
	score.Work = &work;
	score.Font = &pen;
	score.TimeFont = &other;
	Now = 0x600000;

	struct Case
	{
		int Balance;
		char const * Text;
		std::u16string Wide; // the narrow bytes read two at a time
		char16_t First;
		char16_t Second;
	};
	// Even lengths: the NUL and the next byte make the wide end.
	Case const cases[] = {
		{1234, "1234", u"\x3231\x3433", u'1', u'3'},
		{-5, "-5", u"\x352D", u'-', 0},
		{100000, "100000", u"\x3031\x3030\x3030", u'1', u'0'},
	};
	for (Case const & test : cases) {
		houses.List[0]->Balance = test.Balance;
		Seen seen;
		Ticker * const ticker = Watch(score, seen);
		pen.Log.clear();
		score.Print_Money();
		int const length = static_cast<int>(std::strlen(test.Text));
		std::string const what = std::string("money ") + test.Text;
		Check((what + ": the line seen").c_str(), seen.Found);
		CheckIs((what + ": x").c_str(), seen.X, 4 + 0x24E - 12 * length);
		CheckIs((what + ": y").c_str(), seen.Y, 6 + 0xD6);
		Check((what + ": Font, faded, due at once").c_str(), seen.Font == &pen && !seen.Plain && seen.Stage == 0
			&& seen.Passes == 0 && seen.TimeLeft == 0);
		Check((what + ": the narrow text").c_str(), seen.Narrow == test.Text);
		Check((what + ": read as wide characters").c_str(), seen.Wide == test.Wide);
		std::vector<Printed> const drawn = pen.Only('d');
		Check((what + ": typed from (x, y)").c_str(), !drawn.empty() && drawn[0].X == seen.X && drawn[0].Y == seen.Y
			&& drawn[0].Text == std::u16string(1, test.First));
		bool second = test.Second == 0;
		for (Printed const & entry : drawn) {
			second = second || (entry.Text == std::u16string(1, test.Second) && entry.X == seen.X + 6);
		}
		Check((what + ": the second wide character's low byte next").c_str(), second);
		Check((what + ": waited until it left").c_str(), score.Animations.Count == 1 && score.Animations.Items[0] == ticker
			&& ticker->Rounds > 1);
		Check((what + ": the other font not used").c_str(), other.Log.empty());
		delete ticker;
		score.Animations.Count = 0;
	}
}

void TestPrintTime()
{
	Pages pages;
	Page work;
	Pen pen;
	Pen time;
	LegacyScoreClass score;
	score.X = 30;
	score.Y = 8;
	score.Work = &work;
	score.Font = &pen;
	score.TimeFont = &time;
	Now = 0x700000;

	struct Case
	{
		unsigned Seconds;
		std::u16string Text;
	};
	Case const cases[] = {
		{3723u, u"01:02:03"},
		{0u, u"00:00:00"},
		{359999u, u"99:59:59"},
		{360000u, u"99:59:59"},       // 100 hours: 359999
		{363661u, u"99:59:59"},
		{356459u, u"99:00:59"},
		{0xFFFFFFFFu, u"99:59:59"},   // unsigned
		{0x80000000u, u"99:59:59"},
	};
	for (Case const & test : cases) {
		Seen seen;
		Ticker * const ticker = Watch(score, seen);
		time.Log.clear();
		score.Print_Time(test.Seconds);
		std::string const what = "time " + std::to_string(test.Seconds);
		std::vector<Printed> const widths = time.Only('t');
		Check((what + ": measured").c_str(), !widths.empty() && widths[0].Text == test.Text);
		Check((what + ": the line").c_str(), seen.Found && seen.Wide == test.Text);
		// 8 characters, 48 wide: 24 to the left.
		CheckIs((what + ": x").c_str(), seen.X, 30 - 24 + 0x21E);
		CheckIs((what + ": y").c_str(), seen.Y, 8 + 0x142);
		Check((what + ": TimeFont, faded, due at once").c_str(), seen.Font == &time && !seen.Plain && seen.Stage == 0
			&& seen.TimeLeft == 0);
		Check((what + ": waited until it left").c_str(), score.Animations.Count == 1 && ticker->Rounds > 1);
		Check((what + ": Font not used").c_str(), pen.Log.empty());
		delete ticker;
		score.Animations.Count = 0;
	}

	// Half the width rounded toward zero: 49 gives 24, -7 gives -3.
	time.HasWidth = true;
	int const widths[2][2] = {{49, 24}, {-7, -3}};
	for (auto const & pair : widths) {
		time.Width = pair[0];
		Seen seen;
		Ticker * const ticker = Watch(score, seen);
		score.Print_Time(61);
		Check("time: the text", seen.Wide == u"00:01:01");
		CheckIs("time: half the width toward zero", seen.X, 30 - pair[1] + 0x21E);
		delete ticker;
		score.Animations.Count = 0;
	}
}

} // namespace

int main()
{
	auto * const savedClock = TimeGetTimeHandler;
	auto * const savedSleep = Platform::SleepHandler;
	TimeGetTimeHandler = Clock;
	Platform::SleepHandler = Sleep;

	TestWaitForKey();
	TestDrawLosses();
	TestPrintMoney();
	TestPrintTime();

	TimeGetTimeHandler = savedClock;
	Platform::SleepHandler = savedSleep;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
