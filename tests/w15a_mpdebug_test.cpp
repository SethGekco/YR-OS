// The multiplayer debug text (wave 15a): DrawMPDebugInfo, the network
// manager's half of it and the response times it shows, printed through
// the real text code on the w15a_textspy.h page and read back off its
// pixels.
// VERIFIES 0x55F1E0
// VERIFIES 0x542620
// VERIFIES 0x542450
// VERIFIES 0x48BA80
// VERIFIES 0x48BA90
//
// Expected values by hand from the disassembly; the two 32-bit products of
// 0xFFFFFFF0 were checked in Python (times 1,000 is 0xFFFFC180: -16,000
// signed, over 60 -266; 4,294,951,296 unsigned, over 60 71,582,521).
#include "runtime/fixes.h"
#include "convert/colorscheme.h"
#include "drawing/drawing.h"
#include "drawing/textprint.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/library.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/wwmouseclass.h"
#include "w15a_textspy.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

W15aText::Page page(1024, 512);

// The mouse: counts hides and shows and notes what the page held then.
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override
	{
		++Hides;
		FillsAtHide = static_cast<int>(page.Fills.size());
	}
	void ShowCursor() override
	{
		++Shows;
		NetworkDrawnAtShow = page.Column(0, 402) != 0;
	}
	int Hides = 0;
	int Shows = 0;
	int FillsAtHide = -1;
	bool NetworkDrawnAtShow = false;
};

ColorScheme * Scheme(char const * id, unsigned char value)
{
	ColorScheme * const scheme = new ColorScheme; // appends itself to Array; one shade
	scheme->ID = static_cast<char *>(std::malloc(std::strlen(id) + 1));
	std::strcpy(scheme->ID, id);
	scheme->BaseColor = ColorStruct{0, 0, value}; // grey of that value
	return scheme;
}

// The ink a scheme prints in (calibrated through the text code, which is
// not under test).
unsigned short InkOf(ColorScheme * scheme)
{
	W15aText::Page probe(16, 8);
	RectangleStruct const box{0, 0, 16, 8};
	Point2D const at{0, 0};
	Point2D out;
	Fancy_Text_Print_Wide(&out, u"A", &probe, &box, &at, scheme, nullptr, 0);
	return probe.Ink(0, 0);
}

ColorScheme * red = nullptr;  // index 0: house A
ColorScheme * grey = nullptr; // index 1
ColorScheme * next = nullptr; // index 2: GetColorScheme answers grey's index + 1
ColorScheme * blue = nullptr; // index 3: house B

HouseClass me;
HouseClass houseA;
HouseClass houseB;
HouseClass * houses[3] = {&me, &houseA, &houseB};

CommBufferClass queues[3];
IPXConnClass connections[3];
CommBufferClass multicastQueue;
ConnectionClass multicast;

NodeNameType nodeMe{};
NodeNameType nodeB{};

void SetUp()
{
	red = Scheme("Red", 40);
	grey = Scheme("Grey", 90);
	next = Scheme("Next", 140);
	blue = Scheme("Blue", 200);
	me.ColorSchemeIndex = 1;
	houseA.ColorSchemeIndex = 0;
	houseB.ColorSchemeIndex = 3;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = &me;

	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.NumConnections = 3;
	ipx.RetryDelta = 12;
	ipx.Timeout = 90;
	for (int i = 0; i < 3; ++i) {
		connections[i].Queue = &queues[i];
		ipx.Connection[i] = &connections[i];
	}
	connections[0].ID = 1;
	std::memcpy(connections[0].Name, u"ann", sizeof(u"ann"));
	queues[0].AverageResponseTime = 6;
	queues[0].MaxResponseTime = 9;
	queues[0].SendQueued = 3;
	queues[0].ReceiveQueued = 4;
	connections[0].Resends = 5;
	connections[0].Lost = -2;
	connections[0].PercentLost = 7;
	connections[0].unknown_14 = 8;
	connections[0].unknown_18 = 9;
	connections[1].ID = 0; // the player's own: no column
	queues[1].AverageResponseTime = 18;
	connections[2].ID = 2;
	std::memcpy(connections[2].Name, u"bob%%", sizeof(u"bob%%"));
	queues[2].AverageResponseTime = 72;
	connections[2].Lost = 6;
	multicast.Queue = &multicastQueue;

	nodeMe.HouseIndex = 0;
	nodeMe.Time = 77;
	nodeB.HouseIndex = 2;
	nodeB.Time = 55;
	NodeNameType::Array.AddItem(&nodeMe);
	NodeNameType::Array.AddItem(&nodeB);

	Game::Network::PlayerFrames[0] = 4;
	Game::Network::ConnectionRouteResponse[0] = 3;
	Game::Network::ConnectionRouteResponse[2] = 6;
	Game::Network::LatencyFudge = 4;
	Game::Network::RouteResponse = 9;
	Game::Network::MaxAhead = 12;
	Game::Network::RequestedFPS = 30;
	Game::FrameDelayTimer.StartTime = 5555;
	Game::FrameDelayTimer.TimeLeft = 7;
	Game::FrameDelayLeft = -3;
	FPSCounter::CurrentFrameRate = 45;
}

void TearDown()
{
	NodeNameType::Array.Clear();
	IPXManagerClass::Instance = IPXManagerClass{};
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::CurrentPlayer = nullptr;
	delete blue;
	delete next;
	delete grey;
	delete red;
	Game::Network::PlayerFrames[0] = 0;
	Game::Network::ConnectionRouteResponse[0] = 0;
	Game::Network::ConnectionRouteResponse[2] = 0;
	Game::Network::LatencyFudge = 0;
	Game::Network::RouteResponse = 0;
	Game::Network::MaxAhead = 0;
	Game::Network::RequestedFPS = 0;
	Game::Network::LastEventAge = 0xFFFFFFFFu;
	Game::Network::FrameSyncCount = 0;
	Game::Network::FrameSyncStart = 0;
	Game::Network::UseRouteServer = false;
	Game::FrameDelayTimer = CDTimerClass{};
	Game::FrameDelayLeft = 0;
	FPSCounter::CurrentFrameRate = 0;
	Unsorted::CurrentFrame = 0;
	Unsorted::DrawMPDebugStats = false;
	SessionClass::Instance.GameMode = 0;
}

void TestResponseTime()
{
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	Check("getters", queues[2].AverageResponse() == 72 && queues[0].MaxResponse() == 9);
	Check("response: the longest average, the player's own connection included", ipx.ResponseTime() == 72);
	multicastQueue.AverageResponseTime = 50;
	ipx.MulticastConnection = &multicast;
	Check("response: a shorter multicast one does not count", ipx.ResponseTime() == 72);
	multicastQueue.AverageResponseTime = 80;
	Check("response: a longer multicast one does", ipx.ResponseTime() == 80);
	multicastQueue.AverageResponseTime = 0xFFFFFFF0u;
	Check("response: compared unsigned", ipx.ResponseTime() == 0xFFFFFFF0u);
	ipx.NumConnections = 0;
	ipx.MulticastConnection = nullptr;
	Check("response: none, 0", ipx.ResponseTime() == 0);
	ipx.NumConnections = 3;
	multicastQueue.AverageResponseTime = 0;
}

struct Expect
{
	int X;
	int Y;
	char16_t const * Text;
};

void Texts(char const * what, Expect const * rows, int count, unsigned short ink)
{
	for (int i = 0; i < count; ++i) {
		std::string const label = std::string(what) + ": line " + std::to_string(i);
		Check(label.c_str(), page.Text(rows[i].X, rows[i].Y) == rows[i].Text);
		Check((label + " ink").c_str(), page.Ink(rows[i].X, rows[i].Y) == ink);
	}
}

void TestPanel(Mouse & mouse)
{
	unsigned short const greyInk = InkOf(grey);
	unsigned short const redInk = InkOf(red);
	unsigned short const blueInk = InkOf(blue);
	unsigned short const nextInk = InkOf(next);
	Check("set-up: four inks", greyInk != redInk && greyInk != blueInk && greyInk != nextInk && redInk != blueInk
		&& greyInk != W15aText::Page::Blank);

	// A LAN game; the frame-sync stopwatch ten seconds old; frame 1234 is
	// not a 128th; the last event 1,234 ms old.
	SessionClass::Instance.GameMode = 3;
	Unsorted::DrawMPDebugStats = true;
	Unsorted::CurrentFrame = 1234;
	Game::Network::LastEventAge = 1234;
	Game::Network::FrameSyncCount = 1000;
	int const start = static_cast<int>(SystemTimer::GetTime()) - 600;
	Game::Network::FrameSyncStart = start;
	page.Clear();
	unsigned const before = SystemTimer::GetTime();
	Unsorted::DrawMPDebugInfo();
	unsigned const after = SystemTimer::GetTime();

	Check("event age: seconds at (100, 0) in the scheme after Grey", page.Text(100, 0) == u"1.23"
		&& page.Ink(100, 0) == nextInk);
	Check("mouse: hidden once before the panel, shown once after the network lines", mouse.Hides == 1
		&& mouse.Shows == 1 && mouse.FillsAtHide == 0 && mouse.NetworkDrawnAtShow);
	Check("panel: one fill, (0, 300, 639, 230) with 0", page.Fills.size() == 1 && page.Fills[0].Rect.X == 0
		&& page.Fills[0].Rect.Y == 300 && page.Fills[0].Rect.Width == 639 && page.Fills[0].Rect.Height == 230
		&& page.Fills[0].Color == 0);

	Expect const game[] = {
		{0, 302, u"Frame : 1234"},
		{0, 312, u"FPS : 45"},
		{0, 322, u"MaxAhead : 12"},
		{0, 332, u"Resp Time : 1200 ms"},
		{0, 342, u"Req fps : 30"},
		{0, 352, u"Process : 77"},
		{0, 362, u"Rout resp: 150"},
		{0, 372, u"NFT : 5555"},
		{0, 382, u"LNFT : -3"},
		{0, 402, u"Rtry delta: 200"},
		{0, 412, u"Rtry timeout: 1500"},
		{0, 422, u"Lat Fudge : 4"},
	};
	Texts("game lines", game, static_cast<int>(sizeof(game) / sizeof(game[0])), greyInk);

	// FSPS: 1000 packets over the whole seconds of the second clock read.
	std::u16string const fsps = page.Text(0, 432);
	bool rateOk = false;
	for (unsigned now = before; now <= after; ++now) {
		std::string const text = "FSPS : " + std::to_string(1000 / (static_cast<int>(now - static_cast<unsigned>(start)) / 60));
		rateOk = rateOk || fsps == std::u16string(text.begin(), text.end());
	}
	Check("FSPS: the count over the seconds", rateOk && page.Ink(0, 432) == greyInk);
	Check("FSPS: not a 128th frame, the stopwatch runs on", Game::Network::FrameSyncStart == start
		&& Game::Network::FrameSyncCount == 1000);
	Check("not over a route server: no multicast line", page.Column(0, 442) == 0);

	Expect const ann[] = {
		{100, 302, u"ann"},
		{100, 311, u"Average  : 100"},
		{100, 319, u"Max      : 150"},
		{100, 327, u"Resends  : 5"},
		{100, 335, u"Num lost : 0"},
		{100, 343, u"Pcnt lost: 7"},
		{100, 351, u"Process : 0"},
		{100, 359, u"Frame   : -4"},
		{100, 367, u"Queue s/r: 3/4"},
		{100, 375, u"Missed o/m: 8/9"},
	};
	Texts("first connection", ann, static_cast<int>(sizeof(ann) / sizeof(ann[0])), redInk);
	Check("first connection: no route line", page.Column(100, 383) == 0);
	Check("the player's own connection: no column", page.Column(200, 302) == 0 && page.Column(200, 311) == 0);
	// The name's "%%" is one '%' (formatted twice in the original).
	Expect const bob[] = {
		{300, 302, u"bob%"},
		{300, 311, u"Average  : 1200"},
		{300, 319, u"Max      : 0"},
		{300, 335, u"Num lost : 6"},
		{300, 351, u"Process : 55"},
		{300, 359, u"Frame   : 0"},
	};
	Texts("third connection", bob, static_cast<int>(sizeof(bob) / sizeof(bob[0])), blueInk);

	// An Internet game over a route server, a 128th frame, no event age;
	// the multicast connection's average is the longest (unsigned), shown
	// signed in the game lines and unsigned in the multicast line.
	SessionClass::Instance.GameMode = 4;
	Game::Network::UseRouteServer = true;
	Game::Network::LastEventAge = 0xFFFFFFFFu;
	Unsorted::CurrentFrame = 0x17F;
	IPXManagerClass::Instance.MulticastConnection = &multicast;
	multicastQueue.AverageResponseTime = 0xFFFFFFF0u;
	page.Clear();
	unsigned const restartBefore = SystemTimer::GetTime();
	Unsorted::DrawMPDebugInfo();
	unsigned const restartAfter = SystemTimer::GetTime();
	Check("no event age: nothing at the top", page.Column(100, 0) == 0);
	Check("response: signed in the game lines", page.Text(0, 332) == u"Resp Time : -266 ms");
	Check("multicast: unsigned", page.Text(0, 442) == u"MC resp: 71582521" && page.Ink(0, 442) == greyInk);
	Check("route: per connection", page.Text(100, 383) == u"Rout resp: 50" && page.Ink(100, 383) == redInk
		&& page.Text(300, 383) == u"Rout resp: 100" && page.Ink(300, 383) == blueInk);
	unsigned const restarted = static_cast<unsigned>(Game::Network::FrameSyncStart);
	Check("FSPS: a 128th frame starts the stopwatch and the count again", restarted >= restartBefore
		&& restarted <= restartAfter && Game::Network::FrameSyncCount == 0);

	// Under a second on the stopwatch: no rate, and no restart even on a
	// 128th frame. Without a multicast connection its line shows 0.
	IPXManagerClass::Instance.MulticastConnection = nullptr;
	Game::Network::FrameSyncCount = 9;
	page.Clear();
	Unsorted::DrawMPDebugInfo();
	Check("FSPS: under a second, no line", page.Column(0, 432) == 0);
	Check("FSPS: under a second, the count kept", Game::Network::FrameSyncCount == 9
		&& static_cast<unsigned>(Game::Network::FrameSyncStart) == restarted);
	Check("multicast: none, 0", page.Text(0, 442) == u"MC resp: 0");
	Check("response: back to the connections'", page.Text(0, 332) == u"Resp Time : 1200 ms");

	// Game modes 0 to 2 and the switch off: nothing but the event age.
	Game::Network::LastEventAge = 20;
	int const hides = mouse.Hides;
	for (int mode = 0; mode < 3; ++mode) {
		SessionClass::Instance.GameMode = mode;
		page.Clear();
		Unsorted::DrawMPDebugInfo();
		Check("modes 0 to 2: only the event age", page.Text(100, 0) == u"0.02" && page.Fills.empty()
			&& page.Column(0, 302) == 0 && page.Column(0, 402) == 0 && mouse.Hides == hides);
	}
	SessionClass::Instance.GameMode = 3;
	Unsorted::DrawMPDebugStats = false;
	page.Clear();
	Unsorted::DrawMPDebugInfo();
	Check("switched off: only the event age", page.Text(100, 0) == u"0.02" && page.Fills.empty()
		&& page.Column(0, 302) == 0 && mouse.Hides == hides);
	// LIBRARY Delta6 (Phobos 0.5's fix): switched off, not the event age
	// either; switched on, it is drawn.
	Library::Select(Library::Id::Delta6);
	page.Clear();
	Unsorted::DrawMPDebugInfo();
	Check("delta6, switched off: nothing", page.Empty() && mouse.Hides == hides);
	SessionClass::Instance.GameMode = 0;
	Unsorted::DrawMPDebugStats = true;
	page.Clear();
	Unsorted::DrawMPDebugInfo();
	Check("delta6, switched on, mode 0: the event age", page.Text(100, 0) == u"0.02");
	Library::Clear();
	SessionClass::Instance.GameMode = 3;
	Unsorted::DrawMPDebugStats = false;

	// Grey the last scheme: GetColorScheme answers one past the end; the
	// executable reads past the vector there, so only FIX
	// MPDebugSchemeBound is run: the event age is not drawn.
	if constexpr (Fixes::Enabled) {
		delete blue;
		delete next;
		next = nullptr;
		blue = nullptr;
		page.Clear();
		Unsorted::DrawMPDebugInfo();
		Check("event age: no scheme after Grey, not drawn (fix)", page.Empty());
		blue = Scheme("Blue", 200);
		next = Scheme("Next", 140);
	}
}

} // namespace

int main()
{
	W15aText::Font font;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	DSurface::Composite = &page;

	SetUp();
	TestResponseTime();
	TestPanel(mouse);
	TearDown();

	DSurface::Composite = nullptr;
	WWMouseClass::Instance = savedMouse;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
	// The connections' destructor (0x48BEE0) deletes its queue: these
	// queues are the test's own.
	for (IPXConnClass & connection : connections) {
		connection.Queue = nullptr;
	}
	multicast.Queue = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
