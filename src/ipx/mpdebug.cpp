// The multiplayer debug text: DrawMPDebugInfo and the network manager's
// half of it, IPXManagerClass::DrawDebugInfo.
#include "convert/colorscheme.h"
#include "drawing/textprint.h"
#include "game/fpscounter.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "platform/wprintf.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/gadgetclass.h"
#include "ui/wwmouseclass.h"

#include <cstdarg>
#include <cstdint>

namespace {

// One line of the debug text at (`x`, `y`) of `surface`, within the
// surface's rectangle (slot 30), in `scheme`, no back scheme, style 0x19.
// The original formats the line with swprintf (0x7CA564, unbounded, into
// a stack buffer) and hands that buffer to Fancy_Text_Print_Wide (0x4A61C0)
// as the format, which formats it again: a '%' in the line (only a
// player's name can hold one) is a conversion there and reads arguments
// that were never passed. Here the line is formatted into 256 characters,
// "%%" in it becomes '%' and any other '%' stays, and that text is printed
// through "%s". A null scheme draws nothing (the original reads through
// it).
void Line(Surface * surface, int x, int y, ColorScheme * scheme, WideChar const * format, ...)
{
	if (scheme == nullptr) {
		return;
	}
	WideChar formatted[256];
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(formatted, 256, format, args);
	va_end(args);
	WideChar text[256];
	int out = 0;
	for (WideChar const * at = formatted; *at != 0 && out < 255; ++at) {
		if (at[0] == u'%' && at[1] == u'%') {
			++at;
		}
		text[out++] = *at;
	}
	text[out] = 0;
	Point2D const position{x, y};
	RectangleStruct bounds;
	Point2D where;
	Fancy_Text_Print_Wide(&where, u"%s", surface, surface->GetRect(&bounds), &position, scheme, nullptr, 0x19, text);
}

// What the text's milliseconds are made of: a time in 1/60 s steps times
// 1,000 over 60, in 32 bits; unsigned (mul) or signed (imul) as the
// original has it at each place.
int Unsigned_Ms(unsigned time)
{
	return static_cast<int>(time * 1000u / 60u);
}

int Signed_Ms(unsigned time)
{
	return static_cast<int>(time * 1000u) / 60;
}

bool Over_Route_Server()
{
	return SessionClass::Instance.GameMode == 4 && Game::Network::UseRouteServer; // 0xA8B238, 0xA8DBA0
}

} // namespace

// gamemd 0x55F1E0 DrawMPDebugInfo() (?)
void Unsorted::DrawMPDebugInfo()
{
	// LIBRARY Delta6 (Phobos 0.5's fix): the event age (the timer at the
	// top) only while the stats are shown.
	bool const timer = !(Library::Points && Library::Delta6::In_Series() && !Unsorted::DrawMPDebugStats);
	if (timer && Game::Network::LastEventAge != 0xFFFFFFFFu) { // 0x8373A0
		// x87: the unsigned milliseconds widened to 64 bits, times 0.001
		// (0x7E3818); only printed.
		double const seconds = static_cast<double>(Game::Network::LastEventAge) * 0.001;
		int const index = GadgetClass::GetColorScheme(); // 0x4E12D0
		// The scheme is read unchecked (GetColorScheme answers one more
		// than the index of "Grey", past the end when it is the last
		// scheme), and the composite surface drawn through unchecked.
		bool drawn = true;
		if constexpr (Fixes::Enabled) {
			// FIX MPDebugSchemeBound: the executable reads ColorScheme::Array
			// at the index unchecked and draws through the composite
			// surface without a look (null before it is made); this draws
			// nothing then.
			drawn = index >= 0 && index < ColorScheme::Array.Count && DSurface::Composite != nullptr;
		}
		if (drawn) {
			RectangleStruct const box{0, 0, 500, 15};
			Point2D const position{100, 0};
			Point2D where;
			// The back scheme is 0x1F (passed on, never read), and the
			// scenario's file name (+0x125C) follows the value, unread by
			// the format.
			Fancy_Text_Print_Wide(&where, u"%.2f", DSurface::Composite, &box, &position, // 0x88731C
				ColorScheme::Array.Items[index], reinterpret_cast<ColorScheme *>(std::uintptr_t{0x1F}), 6, seconds, // 0xB054D4
				ScenarioClass::Instance != nullptr ? ScenarioClass::Instance->FileName : nullptr); // 0xA8B230
		}
	}
	if (!Unsorted::DrawMPDebugStats) { // 0xA8B8B5
		return;
	}
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238
	if (mode == 0 || mode == 1 || mode == 2) {
		return;
	}
	Surface * const surface = DSurface::Composite; // 0x88731C, read once
	// The mouse is hidden and shown again through WWMouseClass::Instance
	// unchecked (through null before it is made).
	bool haveMouse = true;
	if constexpr (Fixes::Enabled) {
		// FIX MPDebugNoMouse: the executable hides and shows the mouse
		// through WWMouseClass::Instance unchecked (null before it is
		// made); this skips both without one.
		haveMouse = WWMouseClass::Instance != nullptr;
	}
	if (haveMouse) {
		WWMouseClass::Instance->HideCursor(); // 0x887640; slot 3
	}
	// The panel and its lines are drawn through the surface unchecked.
	bool haveSurface = true;
	if constexpr (Fixes::Enabled) {
		// FIX MPDebugNoSurface: the executable draws the panel and its
		// lines through the composite surface unchecked (null before it is
		// made); this draws nothing then.
		haveSurface = surface != nullptr;
	}
	if (haveSurface) {
		RectangleStruct const panel{0, 300, 639, 230};
		surface->FillRect(panel, 0); // slot 5
		// Looked up for each line in the original (0x68CA50, the name at
		// 0x822728, one shade).
		ColorScheme * const grey = ColorScheme::Find("Grey", 1);
		Line(surface, 0, 302, grey, u"Frame : %d", Unsorted::CurrentFrame); // 0xA8ED84
		Line(surface, 0, 312, grey, u"FPS : %d", static_cast<int>(FPSCounter::CurrentFrameRate)); // 0xABCD44
		Line(surface, 0, 322, grey, u"MaxAhead : %d", Game::Network::MaxAhead); // 0xA8B550
		Line(surface, 0, 332, grey, u"Resp Time : %d ms", Signed_Ms(IPXManagerClass::Instance.ResponseTime())); // 0x542450
		Line(surface, 0, 342, grey, u"Req fps : %d", Game::Network::RequestedFPS); // 0xA8B558
		// The first node's Time (+0x73), the vector's first item read
		// unchecked.
		int process = 0;
		if constexpr (Fixes::Enabled) {
			// FIX MPDebugNoNode: the executable reads the first node of
			// NodeNameType::Array unchecked (a stale or null pointer without
			// one); this prints 0 then.
			process = NodeNameType::Array.Count > 0 ? NodeNameType::Array.Items[0]->Time : 0; // 0xA8DA78
		} else {
			process = NodeNameType::Array.Items[0]->Time; // 0xA8DA78
		}
		Line(surface, 0, 352, grey, u"Process : %d", process);
		Line(surface, 0, 362, grey, u"Rout resp: %d", Unsigned_Ms(Game::Network::RouteResponse)); // 0xA8E2D4
		// Quirk kept: the timer itself is passed (its 12 bytes by value);
		// the format's %d reads its first word, StartTime.
		Line(surface, 0, 372, grey, u"NFT : %d", Game::FrameDelayTimer.StartTime); // 0x887328
		Line(surface, 0, 382, grey, u"LNFT : %d", Game::FrameDelayLeft); // 0xABCE04
	}
	IPXManagerClass::Instance.DrawDebugInfo(); // 0x542620
	if (haveMouse) {
		WWMouseClass::Instance->ShowCursor(); // slot 4, the mouse read again
	}
}

// gamemd 0x542620 IPXManagerClass::DrawDebugInfo() (?)
void IPXManagerClass::DrawDebugInfo()
{
	Surface * const surface = DSurface::Composite; // 0x88731C, read once
	// Drawn through the surface unchecked.
	if constexpr (Fixes::Enabled) {
		// FIX IPXDebugInfoNoSurface: the executable draws the manager's
		// panel through the composite surface unchecked (null before it is
		// made); this draws nothing then.
		if (surface == nullptr) {
			return;
		}
	}
	// Looked up for each line in the original (0x68CA50, "Grey" at
	// 0x822728, one shade).
	ColorScheme * const grey = ColorScheme::Find("Grey", 1);
	Line(surface, 0, 402, grey, u"Rtry delta: %d", Unsigned_Ms(RetryDelta)); // +0x58
	Line(surface, 0, 412, grey, u"Rtry timeout: %d", Unsigned_Ms(Timeout)); // +0x60
	Line(surface, 0, 422, grey, u"Lat Fudge : %d", Game::Network::LatencyFudge); // 0xA8DB9C

	// The frame-sync packets per second once the stopwatch (0xAC6648) has
	// run a whole second (60 steps, signed); the clock (0x6C8C40) is read
	// a second time for the rate.
	if (static_cast<int>(SystemTimer::GetTime() - static_cast<unsigned>(Game::Network::FrameSyncStart)) / 60 != 0) {
		int const seconds = static_cast<int>(SystemTimer::GetTime() - static_cast<unsigned>(Game::Network::FrameSyncStart)) / 60;
		// The second reading is not looked at: one that makes no whole
		// second (the clock gone back) divides by zero.
		bool rated = true;
		if constexpr (Fixes::Enabled) {
			// FIX MPDebugZeroSeconds: the executable divides the count by a
			// second reading of the clock that may make no whole second (an
			// integer divide fault); this draws no rate then.
			rated = seconds != 0;
		}
		if (rated) {
			Line(surface, 0, 432, grey, u"FSPS : %d", Game::Network::FrameSyncCount / seconds); // 0xB0487C
		}
		// Every 128th frame the stopwatch starts again and the count with
		// it. The word after the start (the stopwatch's clock) gets a copy
		// of a temporary clock object's, which carries no data; not kept.
		if ((Unsorted::CurrentFrame & 0x7F) == 0x7F) { // 0xA8ED84
			Game::Network::FrameSyncStart = static_cast<int>(SystemTimer::GetTime());
			Game::Network::FrameSyncCount = 0;
		}
	}
	if (Over_Route_Server()) {
		unsigned const response = MulticastConnection != nullptr // +0x50
			? MulticastConnection->Queue->AverageResponse() // +0x04; 0x48BA80
			: 0;
		Line(surface, 0, 442, grey, u"MC resp: %d", Unsigned_Ms(response));
	}

	// The connections, one column each. The count is read again each
	// round, on past the seven slots as NumConnections says.
	for (int i = 0; i < NumConnections; ++i) { // +0x44
		if constexpr (Fixes::Enabled) {
			if (i >= 7) { // (FIX IPXConnectionSlots, see ResponseTime) no more than the seven slots
				break;
			}
		}
		IPXConnClass const * const connection = Connection[i]; // +0x28
		int const id = connection->ID; // +0x64
		// The house array indexed by the id unchecked, and the colour
		// scheme by the house's index.
		HouseClass const * house = nullptr;
		ColorScheme * scheme = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX MPDebugHouseBound: the executable indexes the house array
			// with the connection's id and ColorScheme::Array with the
			// house's ColorSchemeIndex unchecked; this takes an id outside
			// the array as no house and an index outside the schemes as no
			// scheme (drawing nothing).
			house = id >= 0 && id < HouseClass::ArrayCount ? HouseClass::ArrayItems[id] : nullptr; // 0xA8022C
		} else {
			house = HouseClass::ArrayItems[id]; // 0xA8022C
		}
		if (house == nullptr || house == HouseClass::CurrentPlayer) { // 0xA83D4C
			continue;
		}
		int const index = house->ColorSchemeIndex; // +0x16054
		if constexpr (Fixes::Enabled) {
			scheme = index >= 0 && index < ColorScheme::Array.Count ? ColorScheme::Array.Items[index] : nullptr; // 0xB054D4
		} else {
			scheme = ColorScheme::Array.Items[index]; // 0xB054D4
		}
		int const x = 100 * (i + 1);
		CommBufferClass const * const queue = connection->Queue; // +0x04
		Line(surface, x, 302, scheme, u"%s", connection->Name); // +0x68
		Line(surface, x, 311, scheme, u"Average  : %d", Signed_Ms(queue->AverageResponse())); // 0x48BA80
		Line(surface, x, 319, scheme, u"Max      : %d", Signed_Ms(queue->MaxResponse())); // 0x48BA90
		Line(surface, x, 327, scheme, u"Resends  : %d", connection->Resends); // +0x08
		Line(surface, x, 335, scheme, u"Num lost : %d", connection->Lost < 0 ? 0 : connection->Lost); // +0x0C
		Line(surface, x, 343, scheme, u"Pcnt lost: %d", connection->PercentLost); // +0x10
		// The Time (+0x73) of the first node whose house (+0x6F) is the
		// connection's, 0 for none; the count is read once.
		int process = 0;
		int const nodes = NodeNameType::Array.Count; // 0xA8DA84
		for (int n = 0; n < nodes; ++n) {
			if (NodeNameType::Array.Items[n]->HouseIndex == id) {
				process = NodeNameType::Array.Items[n]->Time;
				break;
			}
		}
		Line(surface, x, 351, scheme, u"Process : %d", process);
		Line(surface, x, 359, scheme, u"Frame   : %d", // negated (neg)
			static_cast<int>(0u - static_cast<unsigned>(Game::Network::PlayerFrames[i]))); // 0xA8DB7C
		Line(surface, x, 367, scheme, u"Queue s/r: %d/%d", queue->SendQueued, queue->ReceiveQueued); // +0x28, +0x38
		Line(surface, x, 375, scheme, u"Missed o/m: %d/%d", connection->unknown_14, connection->unknown_18); // +0x14, +0x18
		if (Over_Route_Server()) {
			Line(surface, x, 383, scheme, u"Rout resp: %d", Unsigned_Ms(Game::Network::ConnectionRouteResponse[i])); // 0xAC5210
		}
	}
}
