// The game's main loop (see game/mainloop.h): the flag of wave 16b, the
// loop and its frame wait wave 17a (network pass).

#include "game/mainloop.h"

#include "abstract/abstractclass.h"
#include "audio/audiocontroller.h"
#include "beacon/beaconmanagerclass.h"
#include "cell/cellclass.h"
#include "color/colorscheme.h"
#include "command/commandclass.h"
#include "convert/palettefade.h"
#include "copyprotection/copyprotection.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "event/netqueue.h"
#include "file/ccfileclass.h"
#include "foggedobject/foggedobjectclass.h"
#include "game/debugpages.h"
#include "game/fpscounter.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/synclog.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "graphics/surface.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "layer/layerclass.h"
#include "layer/logicclass.h"
#include "library/liverules.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "library/performance.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "object/objectclass.h"
#include "pending/seams_net.h"
#include "planning/planningtokenclass.h"
#include "platform/sleep.h"
#include "platform/time.h"
#include "platform/wcsicmp.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "scenario/scenarioclass.h"
#include "scenario/scenarioend.h"
#include "sidebar/sidebarclass.h"
#include "session/framecrc.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "target/targetclass.h"
#include "techno/technoclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/gadgetclass.h"
#include "ui/tooltipmanager.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/textlabelclass.h"
#include "ui/wwmessagebox.h"
#include "ui/wwmouseclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

int Game::SpecialDialog = 0; // 0xA8EDA0
bool Game::InMainLoop = false; // 0xABCD58

// gamemd 0x40EB50 Game::FrameTimer initializer (?)
// gamemd 0x40EB80 Game::FrameTimer exit routine (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine (0x40EB80) is a lone ret.
CDTimerClass Game::FrameTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0x887348
bool Game::SpeedControl = false; // 0xA8EDDC
bool Game::unknown_A8ED72 = false; // 0xA8ED72
bool Game::PlayerWon = false; // 0xA83D49
bool Game::PlayerLost = false; // 0xA8ECD0
bool Game::RestartRequested = false; // 0x8B41C0
bool Game::ExitRequested = false; // 0xA83D48
unsigned Game::ScrollFlags = 0; // 0xABCE14
int Game::ChatAudience = 0;     // 0xABCE18
int Game::ScrollRate = 21; // 0x82A030
float Game::ScrollBoost = 2.5f; // 0x82A034
int Game::RecordedWords[2] = {}; // 0xABCDFC, 0xABCE00
int Game::FrameSlack = 0; // 0xA8E314
unsigned Game::FramesThisSecond = 0; // 0xABCD40

// gamemd 0x55CBF0 Game::IsInMainLoop() (?)
bool Game::IsInMainLoop()
{
	return InMainLoop;
}

// gamemd 0x55CC00 Game::EnterMainLoop() (?)
void Game::EnterMainLoop()
{
	InMainLoop = true;
}

// gamemd 0x55CC10 Game::LeaveMainLoop() (?)
void Game::LeaveMainLoop()
{
	InMainLoop = false;
}

// gamemd 0x5D5870 Game::MillisecondClock::MillisecondClock() (?)
Game::MillisecondClock::MillisecondClock()
{
	// timeBeginPeriod(1) (the import at 0x7E1538): the host's clock
	// already counts whole milliseconds.
}

// gamemd 0x5D5880 Game::MillisecondClock::~MillisecondClock() (?)
Game::MillisecondClock::~MillisecondClock()
{
	// timeEndPeriod(1) (0x7E152C): nothing to give back on the host.
}

// gamemd 0x55DEE0 Game::KeyboardProcess(DWORD &)
void Game::KeyboardProcess(unsigned & input)
{
	Message_Input(input); // 0x55E420
	if (input == 0) {
		return;
	}
	unsigned const pressed = input & ~0x800u;   // the release bit dropped
	unsigned const bare = input & 0xFFFFE0FFu;    // the modifiers (0x100 .. 0x1000) dropped
	// IndexClass::operator[] in line both times (0x55F6C0 for the archive,
	// 0x55F6E0 for the search; the static zero 0xB7883C when absent).
	CommandClass * command = CommandClass::Hotkeys[static_cast<int>(bare)]; // 0x87F680
	if (command == nullptr || !command->PreventCombinationOverride(pressed)) { // slot 5
		command = CommandClass::Hotkeys[static_cast<int>(pressed)];
	}

	if (command != nullptr) {
		// While the input is locked only the debug commands run (_wcsicmp
		// 0x7DD0F8 against "Debug", 0x8278B4). A null category (the base
		// class's) is read unchecked there.
		WideChar const * const category = Unsorted::UserInputLocked ? command->GetUICategory() : nullptr; // slot 3
		bool named = true;
		if constexpr (Fixes::Enabled) {
			// FIX HotkeyNullCategory: while the input is locked the
			// executable compares the command's category with "Debug"
			// unchecked (the base class's null: a fault); this counts it
			// as not "Debug".
			named = category != nullptr;
		}
		bool const allowed = !Unsorted::UserInputLocked // 0xA8ED9C
			|| (named && Platform_Wcsicmp(category, u"Debug") == 0);
		if (allowed) {
			if (command->ExtraTriggerCondition(input)) { // slot 6
				command->Execute(input); // slot 8
			}
			if (command->CheckLoop55E020(input)) { // slot 7
				int repeats = 0;
				if ((InputManagerClass::Instance->Check() & 0xFFFFu) == input) { // 0x54F000 on 0x87F770
					for (;;) {
						InputManagerClass::Instance->Get(); // 0x54F050
						unsigned const next = InputManagerClass::Instance->Check() & 0xFFFFu;
						++repeats;
						if (repeats >= 10 || next != input) {
							break;
						}
					}
				}
			}
			return;
		}
	}

	switch (bare) {
	case 0x1B: // Escape
		EventClass::Queue_Options(); // 0x647040, its answer dropped
		break;
	case 9: // Tab
		TabClass::Instance.Special_Dialog(); // 0x6ABC40 on 0x87F7E8 (the interface layer's object)
		break;
	case 0x25: // left
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x100u : ScrollFlags | 0x100u; // 0xABCE14
		break;
	case 0x27: // right
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x1000u : ScrollFlags | 0x1000u;
		break;
	case 0x26: // up
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x1u : ScrollFlags | 0x1u;
		break;
	case 0x28: // down
		ScrollFlags = (input & 0x800) != 0 ? ScrollFlags & ~0x10u : ScrollFlags | 0x10u;
		break;
	default:
		break;
	}
}

namespace {

// The source file the chat line names to the string table.
char const MainLoopSource[] = "D:\\ra2mdpost\\MainLoop.CPP"; // 0x82A170

WideChar const * MainLoopText(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, MainLoopSource, line); // 0x734E60
}

// wcslen (0x7CA405).
std::size_t WideLength(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcscpy (0x7CA489) / wcscat (0x7CA45F) into `capacity` characters. The
// originals are unbounded; every text the chat line copies fits its
// buffer (a typed line holds at most MaxCharacters, 98, characters), and
// where one could not, the call says what the executable does instead.
void WideCopy(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t i = 0;
	while (i + 1 < capacity && text[i] != 0) {
		out[i] = text[i];
		++i;
	}
	out[i] = 0;
}

void WideAppend(WideChar * out, std::size_t capacity, WideChar const * text)
{
	std::size_t const length = WideLength(out);
	if (length < capacity) {
		WideCopy(out + length, capacity - length, text);
	}
}

// swprintf (0x7CA564), cut at the buffer here (unbounded there).
template<std::size_t N>
void WideFormat(WideChar (&out)[N], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, N, format, args);
	va_end(args);
}

// wcsncmp(text, L" ", 1) == 0 (0x7CB4CC with 0x82083C).
bool AtSpace(WideChar const * text)
{
	return *text == u' ';
}

// A chat line's time on the list: the rules' MessageDelay minutes in
// frames (x 900), chopped.
int ChatTimeout()
{
	return FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0)); // +0x14C0; 0x7E27F8
}

// The colour scheme of the player's colour (0x69A310).
int PlayerScheme()
{
	return PlayerColorToColorScheme(SessionClass::Instance.PlayerColor); // 0xA8B394
}

// The first node: the local player's (0xA8DA78).
NodeNameType * FirstNode()
{
	return NodeNameType::Array.Items[0];
}

} // namespace

// (Declared in game/mainloop.h; the taunt command shares it.)
// SessionClass::ChatRecipients by house index. The executable indexes the
// eight bytes with any index below HouseClass::Array's count; past them it
// reads the bytes that follow (LANTaunts, WOLTaunts, then LastMessage's),
// which are answered here. A player's house lies below eight.
bool Game::IsRecipient(SessionClass const & session, int index)
{
	if (index < 8) {
		return session.ChatRecipients[index]; // 0xA8D108
	}
	if (index == 8) {
		return session.LANTaunts; // 0xA8D110
	}
	if (index == 9) {
		return session.WOLTaunts; // 0xA8D111
	}
	int byte = index - 10;
	if (byte < static_cast<int>(sizeof(session.LastMessage))) {
		WideChar const unit = session.LastMessage[byte / 2]; // 0xA8D112, little-endian
		return ((byte % 2 == 0 ? unit : unit >> 8) & 0xFF) != 0;
	}
	// Then the flag word at +0x1FBC and the two animation bytes.
	byte -= static_cast<int>(sizeof(session.LastMessage));
	if (byte < 4) {
		return ((session.unknown_1FBC >> (8 * byte)) & 0xFF) != 0; // 0xA8D1F4
	}
	if (byte == 4) {
		return session.AnimateLanMessages; // 0xA8D1F8
	}
	if (byte == 5) {
		return session.AnimateInternetMessages; // 0xA8D1F9
	}
	return false;
}

namespace {

// wcscat (0x7CA45F) of `text` onto a new typed line's text. The executable
// does not bound it: a long prompt and text run on past EditBuffer into
// OverflowBuffer (and its neighbours, laid out as in the executable),
// whose first character the caller clears next (the line then reads on
// unterminated).
void Retype(MessageListClass & list, WideChar const * text)
{
	WideChar * const edit = list.GetEditBuffer(); // 0x5D4400
	if (edit == nullptr) {
		return;
	}
	if constexpr (Fixes::Enabled) {
		// FIX MessageInputRetypeBound: the executable's wcscat runs a long
		// prompt and text on past the 162-character EditBuffer into
		// OverflowBuffer and the fields after it; this cuts the line at
		// 161 characters.
		WideAppend(edit, MessageListClass::BufferLength - list.EditInitialPos, text);
		return;
	}
	WideChar * out = edit + WideLength(edit);
	while ((*out++ = *text++) != 0) {
	}
}

// The text the chat line sends: the typed text (result 3) or the front
// cut into the overflow buffer (result 4).
WideChar const * SentText(int result)
{
	MessageListClass & list = MessageListClass::Instance;
	return result == 3 ? list.GetEditBuffer() : list.OverflowBuffer; // 0x5D4400; 0xA8BDCC
}

} // namespace

// gamemd 0x55E420 Game::Message_Input(DWORD &) (?)
void Game::Message_Input(unsigned & input)
{
	MessageListClass & list = MessageListClass::Instance; // 0xA8BC60
	SessionClass & session = SessionClass::Instance;      // 0xA8B238
	BeaconManagerClass & beacons = BeaconManagerClass::Instance; // 0x89C3B0

	// The input method's finished text goes into the typed line character
	// by character (one key word for all of them, cleared by Input).
	std::size_t const composed = WideLength(OwnerDraw::IMEResultString); // 0xB730EC
	if (composed != 0) {
		unsigned key = 0;
		for (std::size_t i = 0; i < composed; ++i) {
			list.Input(key, OwnerDraw::IMEResultString[i]); // 0x5D4510
		}
		OwnerDraw::IMEResultString[0] = 0;
	}
	if (input == 0) {
		return;
	}

	// Outside a campaign and a skirmish, with no line up, Enter, '\' and
	// Backspace's character open one (a key with alt, 0x8000, never does,
	// and nothing more is done with it).
	bool singleChat = false;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AllowChatBoxInSinglePlayer= (Phobos 0.5).
		singleChat = Library::Delta6::Single_Player_Chat();
	}
	if ((singleChat || (session.GameMode != 0 && session.GameMode != 5)) && !list.IsEdit) { // 0xA8BC79
		if ((input & 0x8000) != 0) {
			return;
		}
		char const typed = static_cast<char>(InputManagerClass::Instance->To_ASCII(static_cast<unsigned short>(input))); // 0x54F450
		if (typed == '\r' || typed == '\\' || typed == '\b') {
			WideChar prompt[224] = {};
			HouseClass * const player = HouseClass::CurrentPlayer; // 0xA83D4C
			bool const beacon = beacons.SelectedBeacon(player->ArrayIndex) != nullptr; // 0x431170; +0x30
			if (beacon) {
				// The table's text is the format (no arguments).
				WideFormat(prompt, MainLoopText("TXT_BEACON_MESSAGE", 0x747));
			} else {
				WideFormat(prompt, MainLoopText("TXT_FROM", 0x749), player->UIName); // +0x1602A
				if (typed == '\r') {
					ChatAudience = 1; // 0xABCE18
				} else if (typed == '\\') {
					ChatAudience = 3;
				} else {
					ChatAudience = 2;
				}
			}
			input = 0;
			TextLabelClass * const label = list.AddEdit(PlayerScheme(), 0x4046, prompt, 0, beacon ? 10000 : -1); // 0x5D4210
			if (beacon) {
				// The beacon shows the text; the line itself is not drawn.
				if (label != nullptr) {
					label->SkipDraw = true; // +0x40
				}
				list.EnableOverflow = false; // 0xA8BC78
				WideChar cursor[16] = {};
				WideCopy(cursor, 16, CharToWideRing("_")); // 0x735120 with 0x818D7C
				beacons.SetBeaconText(cursor, -1, -1, false); // 0x431450
			} else {
				list.EnableOverflow = true;
			}
			MapClass::Instance.RedrawSidebar(0); // 0x4F42F0 on 0x87F7E8
			OwnerDraw::IMEResultString[0] = 0;
		}
	}

	// The key goes to the typed line.
	unsigned const key = input;
	int const result = list.Input(input, 0); // 0x5D4510
	if (result == 1) {
		if (session.GameMode != 0) {
			MapClass::Instance.RedrawSidebar(0);
		}
	} else if (result == 2 && session.GameMode != 0) {
		if (key != 0x1B) {
			MapClass::Instance.RedrawSidebar(0);
		} else {
			MapClass::Instance.RedrawSidebar(2);
			ChatAudience = 0;
		}
	}

	// A beacon's text follows the line: the typed text, the input method's
	// composition and the cursor "_" (at most 161 characters; the
	// executable's wcsncat of 0xA2 can run past its 162-character buffer
	// into the Internet text buffer below, unused by then, and the cut at
	// 161 then gives the same text); Escape clears it and tells the others.
	if ((beacons.SelectedBeacon(HouseClass::CurrentPlayer->ArrayIndex) != nullptr && key != 0 && result == 1)
		|| result == 2 || result == 4 || OwnerDraw::IMEComposing != 0) { // 0xB7356C
		if (key != 0x1B) {
			WideChar text[162] = {};
			WideCopy(text, 162, list.GetEditBuffer()); // wcsncpy 0x7CA422 of 0xA2, [161] cleared
			WideAppend(text, 162, OwnerDraw::IMECompositionString); // wcsncat 0x7CB504; 0xB73318
			WideAppend(text, 162, CharToWideRing("_"));
			beacons.SetBeaconText(text, -1, -1, false);
		} else {
			beacons.SetBeaconText(nullptr, -1, -1, true);
		}
	}

	// A line sent (3) or overflowed (4) in a multiplayer game goes out.
	int const mode = session.GameMode;
	if constexpr (Library::Points) {
		// LIBRARY Delta6 AllowChatBoxInSinglePlayer= (Phobos 0.5): in a
		// campaign or a skirmish the line is the player's own message (or
		// the selected beacon's text); nobody else is told.
		if ((result == 3 || result == 4) && (mode == 0 || mode == 5) && singleChat) {
			HouseClass * const player = HouseClass::CurrentPlayer;
			if (player != nullptr && beacons.SelectedBeacon(player->ArrayIndex) != nullptr) {
				beacons.SetBeaconText(list.GetEditBuffer(), -1, -1, true);
			} else {
				list.AddMessage(player != nullptr ? player->UIName : nullptr, session.PlayerColor, SentText(result),
					PlayerScheme(), 0x4046, ChatTimeout(), false);
				WideCopy(session.LastMessage, sizeof(session.LastMessage) / sizeof(WideChar), SentText(result));
			}
			if (result == 4) {
				list.OverflowBuffer[0] = 0;
			}
			MapClass::Instance.RedrawSidebar(2);
			if (result == 3) {
				ChatAudience = 0;
			}
			return;
		}
	}
	if ((result != 3 && result != 4) || mode == 0 || mode == 5) {
		if (result == 3) {
			ChatAudience = 0;
		}
		return;
	}

	if (mode == 1 || mode == 2) {
		// A modem game: the serial packet 0x68 with the first node's name
		// (narrow, +0x04), the colour (+0x18) and the text (+0x19, as the
		// executable copies it, unaligned).
		char * const packet = NullModemClass::Instance.unknown_04; // 0xA8EA74
		int const command = 0x68;
		std::memcpy(packet, &command, sizeof(command));
		WideToCharString(packet + 4, FirstNode()->Name, -1); // 0x735090
		packet[0x18] = static_cast<char>(session.PlayerColor);
		WideChar const * const text = SentText(result);
		// wcscpy (0x7CA489); bounded by the packet's 0xFA bytes here.
		std::size_t i = 0;
		for (; i < (0xFA - 0x19) / 2 - 1 && text[i] != 0; ++i) {
			std::memcpy(packet + 0x19 + i * 2, &text[i], 2);
		}
		std::memset(packet + 0x19 + i * 2, 0, 2);
		if (result == 4) {
			list.OverflowBuffer[0] = 0;
		}
		NullModemClass::Instance.Send_Message(packet, 0xFA, 1); // 0x5F1BF0
		// wcscpy (0x7CA489) of the packet's text.
		WideChar sent[(0xFA - 0x19) / 2] = {};
		std::memcpy(sent, packet + 0x19, (i + 1) * 2);
		WideCopy(session.LastMessage, sizeof(session.LastMessage) / sizeof(WideChar), sent); // 0xA8D112
	} else if (mode == 3 || mode == 4) {
		if (beacons.SelectedBeacon(HouseClass::CurrentPlayer->ArrayIndex) != nullptr) {
			// The line was a beacon's: its text goes to the others.
			beacons.SetBeaconText(list.GetEditBuffer(), -1, -1, true);
		} else {
			if (mode == 4) {
				// An Internet game: the commands of the online service
				// first (session/wol.cpp).
				WideChar text[224] = {};
				WideCopy(text, 224, SentText(result));
				int const page = WOL::Page_Command(text); // 0x78A6B0
				if (page != 0) {
					if (page != 1) {
						list.OverflowBuffer[0] = 0;
						return;
					}
					// A page: the command, spaces, the name (at most 11
					// characters), spaces, the message.
					WideChar command[64] = {};
					WideCopy(command, 64, MainLoopText("TXT_PAGE_COMMAND", 0x803));
					WideChar const * p = text + WideLength(command);
					WideChar name[16] = {};
					int n = 0;
					if (*p != 0) {
						while (*p != 0 && AtSpace(p)) {
							++p;
						}
						while (*p != 0 && !AtSpace(p) && n <= 10) {
							name[n++] = *p++;
						}
					}
					name[n] = 0;
					while (*p != 0 && AtSpace(p)) {
						++p;
					}
					if (WideLength(name) == 0) {
						list.AddMessage(nullptr, -1, MainLoopText("TXT_NO_NAME_SPECIFIED", 0x813), PlayerScheme(), 0x4046,
							ChatTimeout(), false); // 0x5D3BA0
					} else if (WideLength(p) == 0) {
						list.AddMessage(nullptr, -1, MainLoopText("TXT_CANT_SEND_BLANK_PAGE", 0x818), PlayerScheme(),
							0x4046, ChatTimeout(), false);
					} else {
						WideChar from[64] = {};
						WideFormat(from, u"%s > %s", FirstNode()->Name, name); // 0x82A0F8
						list.AddMessage(from, session.PlayerColor, p, PlayerScheme(), 0x4046, ChatTimeout(), false);
					}
					// The line overflowed: what stays is typed on as a page
					// to the same player.
					if (result == 4) {
						WideChar * const rest = list.GetEditBuffer();
						if (rest != nullptr) {
							WideChar prompt[112] = {};
							WideFormat(prompt, MainLoopText("TXT_FROM", 0x82B), HouseClass::CurrentPlayer->UIName);
							WideChar again[224] = {};
							WideFormat(again, u"%s%s %s", command, name, rest); // 0x82A0E8
							list.RemoveEdit(); // 0x5D4390
							// Quirk kept: the colour, not its scheme.
							list.AddEdit(session.PlayerColor, 0x4046, prompt, 0, -1);
							Retype(list, again);
						}
					}
					list.OverflowBuffer[0] = 0;
					return;
				}
				if (WOL::Online_Command(text) != 0) { // 0x78A470
					list.OverflowBuffer[0] = 0;
					return;
				}
				int const reply = WOL::Reply_Command(text); // 0x78A8F0
				if (reply != 0) {
					if (reply != 1) {
						list.OverflowBuffer[0] = 0;
						return;
					}
					// A reply to the last pager: the long or the short
					// command, spaces, the message.
					WideChar longCommand[64] = {};
					WideCopy(longCommand, 64, MainLoopText("TXT_REPLY_COMMAND", 0x849));
					WideChar shortCommand[64] = {};
					WideCopy(shortCommand, 64, MainLoopText("TXT_REPLY_COMMAND_SHORT", 0x84A));
					std::size_t const longLength = WideLength(longCommand);
					bool isShort = false;
					for (std::size_t i = 0; i < longLength; ++i) { // wcsncmp 0x7CB4CC
						if (text[i] != longCommand[i]) {
							isShort = true;
							break;
						}
					}
					WideChar const * p = text + (isShort ? WideLength(shortCommand) : longLength);
					while (*p != 0 && AtSpace(p)) {
						++p;
					}
					WideChar from[112] = {};
					WideFormat(from, u"%s > %s", FirstNode()->Name, CharToWideRing(WOL::LastPagerName)); // 0xB77E30
					if (WideLength(CharToWideRing(WOL::LastPagerName)) == 0) {
						list.AddMessage(nullptr, session.PlayerColor, MainLoopText("TXT_NAME_NOT_SPECIFIED", 0x858),
							PlayerScheme(), 0x4046, ChatTimeout(), false);
					} else if (WideLength(p) == 0) {
						list.AddMessage(nullptr, session.PlayerColor, MainLoopText("TXT_CANT_SEND_BLANK_PAGE", 0x865),
							PlayerScheme(), 0x4046, ChatTimeout(), false);
					} else {
						list.AddMessage(from, session.PlayerColor, p, PlayerScheme(), 0x4046, ChatTimeout(), false);
					}
					if (result == 4) {
						WideChar * const rest = list.GetEditBuffer();
						if (rest != nullptr) {
							WideChar prompt[162] = {};
							WideFormat(prompt, MainLoopText("TXT_FROM", 0x871), HouseClass::CurrentPlayer->UIName);
							WideChar again[224] = {};
							WideFormat(again, u"%s %s", isShort ? shortCommand : longCommand, rest); // 0x826960
							list.RemoveEdit();
							list.AddEdit(session.PlayerColor, 0x4046, prompt, 0, -1); // the colour, as above
							Retype(list, again);
						}
					}
					list.OverflowBuffer[0] = 0;
					return;
				}
			}

			// A chat to the other players (command 0xC on the global
			// channel, in the session's packet).
			GlobalPacketType & packet = session.GlobalReceivePacket; // 0xA8D638
			packet.Command = 0xC;
			// strcpy of the narrowed name (at most 20 characters; bounded
			// by the field here; what lies past its NUL stays).
			char const * const narrow = WideToCharRing(FirstNode()->Name); // 0x7350C0
			std::size_t n = 0;
			while (n + 1 < sizeof(packet.Name) && narrow[n] != 0) {
				packet.Name[n] = narrow[n];
				++n;
			}
			packet.Name[n] = 0;
			packet.Color = session.PlayerColor; // +0x110
			packet.NameCRC = Name_CRC(NetworkText); // 0x5DAC00 on 0xA8D610
			packet.ChatMask = 0;
			WideCopy(packet.Message, 112, SentText(result)); // 0xA8D668
			if (result == 4) {
				list.OverflowBuffer[0] = 0;
			}
			int const count = HouseClass::ArrayCount; // 0xA80238, read once
			// An observer cannot chat to chosen players or allies when one
			// of the players is not among them.
			if (session.MultiplayerObserver != 0 && (ChatAudience == 1 || ChatAudience == 2)) { // 0xA8B538
				for (int i = 0; i < count; ++i) {
					HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
					if (house == nullptr || !house->Type->Multiplay) { // +0x34; +0x1A5
						continue;
					}
					if ((!IsRecipient(session, i) && ChatAudience == 1) // 0xA8D108
						|| (!HouseClass::ArrayItems[FirstNode()->HouseIndex]->IsAlliedWith(house) // 0x4F9A50; +0x6F
							&& ChatAudience == 2)) {
						list.AddMessage(nullptr, 0, MainLoopText("TXT_OBSERVER_CANT_SEND", 0x8BA),
							GadgetClass::GetColorScheme(), 0x16, ChatTimeout(), true); // 0x4E12D0
						ChatAudience = 0;
						break;
					}
				}
			}
			IPXManagerClass & ipx = IPXManagerClass::Instance; // 0xA8E9C0
			for (int i = 0; i < count; ++i) {
				HouseClass * const house = HouseClass::ArrayItems[i];
				if (house == nullptr || !house->Type->Multiplay) {
					continue;
				}
				bool const to = (IsRecipient(session, i) && ChatAudience == 1)
					|| (HouseClass::ArrayItems[FirstNode()->HouseIndex]->IsAlliedWith(house)
						&& ChatAudience == 2)
					|| ChatAudience == 3;
				if (!to) {
					continue;
				}
				// The connection named like the house (wcscmp 0x7CA5D3).
				int const connections = ipx.Num_Connections(); // 0x540F90
				for (int j = 0; j < connections; ++j) {
					int const id = ipx.Connection_ID(j); // 0x540FA0
					WideChar const * const name = ipx.Connection_Name(id); // 0x540FC0
					if (std::u16string_view(house->UIName) != std::u16string_view(name)) {
						continue;
					}
					IPXAddressClass * const address = ipx.Connection_Address(id); // 0x541000
					if (!Network::UseRouteServer) { // 0xA8DBA0
						ipx.Send_Global_Message(&packet, 0x1C7, 1, address, 0, 0); // 0x5410F0
						ipx.Service(); // 0x541820
					} else {
						packet.ChatMask |= static_cast<unsigned char>(OwnerTalkClass::Instance.GetChannel(id)); // 0x663D60
					}
				}
			}
			// Through the route server: one packet with the channels, to the
			// first node's address (the debug print "Sending chat, mask =
			// %d" 0x82A070 is dropped).
			if (Network::UseRouteServer && packet.ChatMask != 0) {
				ipx.Send_Global_Message(&packet, 0x1C7, 1,
					reinterpret_cast<IPXAddressClass const *>(FirstNode()->Address), 0, 0); // +0x28
				ipx.Service();
			}
			list.AddMessage(CharToWideRing(packet.Name), packet.Color, packet.Message,
				PlayerColorToColorScheme(packet.Color), 0x4046, ChatTimeout(), false);
			WideCopy(session.LastMessage, sizeof(session.LastMessage) / sizeof(WideChar), packet.Message);
		}
	}
	MapClass::Instance.RedrawSidebar(2);
	if (result == 3) {
		ChatAudience = 0;
	}
}

int Game::PlaybackMouseX = 0; // 0xAC50F8
int Game::PlaybackMouseY = 0; // 0xAC5200

namespace {

// The country index the campaign's events are executed for: the player's
// house's type's ArrayIndex (HouseClass::CurrentPlayer +0x34, +0xB8).
int PlayerCountry()
{
	return HouseClass::CurrentPlayer->Type->ArrayIndex; // 0xA83D4C
}

// The events due executed and the done ones dropped; the game stops when
// Execute_DoList answers 0.
void Execute_Events(int players, int houseIndex)
{
	if (EventClass::Execute_DoList(players, houseIndex, nullptr, nullptr, nullptr) == 0) { // 0x64C380
		Game::IsActive = false; // 0xA8E9A0
		return;
	}
	EventClass::Drop_Done(); // 0x64D990
}

// Appends the 0x6F bytes at `event` to DoList's tail with the time,
// unless DoList is full (QueueClass::Add, inline).
void Append_To_DoList(void const * event)
{
	EventQueue<0x4000> & list = EventClass::DoList; // 0x8B41F8
	if (list.Count >= 0x4000) {
		return;
	}
	std::memcpy(list.List[list.Tail], event, sizeof(EventClass)); // 0x8B4204
	list.Timings[list.Tail] = Platform_TimeGetTime(); // 0x7E1530; 0xA70204
	list.Tail = (list.Tail + 1) & 0x3FFF;
	++list.Count;
}

} // namespace

// gamemd 0x647260 Game::Process_Events() (?)
void Game::Process_Events()
{
	SessionClass & session = SessionClass::Instance;
	if ((Unsorted::RecordingFlag & 2) == 0) { // 0xA8D5F8
		switch (session.GameMode) { // 0xA8B238
		case 0:
		case 5: {
			EventQueue<128> & out = EventClass::OutList; // 0xA802C8
			while (out.Count != 0) {
				out.List[out.Head][1] &= 0xFE; // IsExecuted, bit 0
				Append_To_DoList(out.List[out.Head]);
				out.Next(); // 0x652540
			}
			if ((Unsorted::RecordingFlag & 1) != 0) {
				EventClass::Record_Frame(); // 0x64D9E0
			}
			Execute_Events(1, PlayerCountry());
			return;
		}
		case 1:
		case 2:
		case 3:
		case 4:
			Process_Network_Events(); // 0x6475F0
			return;
		default:
			return;
		}
	}

	// A recording plays back.
	unsigned char event[sizeof(EventClass)];
	event[0] = 0; // the original clears the buffer's first byte first
	InputManagerClass * const input = InputManagerClass::Instance; // 0x87F770
	if (input->Check() != 0) { // 0x54F000
		if (input->Get() == 0x1B || (Unsorted::RecordingFlag & 4) != 0) { // 0x54F050
			IsActive = false;
			return;
		}
	} else if ((Unsorted::RecordingFlag & 4) != 0 && Unsorted::CurrentFrame > 0) {
		WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
		if (mouse->GetX() != PlaybackMouseX || mouse->GetY() != PlaybackMouseY) { // slots 11, 12
			IsActive = false;
			return;
		}
	}
	PlaybackMouseX = WWMouseClass::Instance->GetX();
	PlaybackMouseY = WWMouseClass::Instance->GetY();
	ComputeFrameCRC(); // 0x64DAB0
	int const frame = Unsorted::CurrentFrame; // 0xA8ED84
	EventClass::LatestFramesCRC[frame & 0xFF] = EventClass::CurrentFrameCRC; // 0xB04474, 0xAC51FC
	if (frame >= session.PrintCRCFrame) { // 0xA8E30C
		if (EnableMPSyncDebug) { // 0xB04880
			EventClass::Print_CRCs_All_Players(frame % 256, nullptr); // 0x6516F0
		} else {
			EventClass::Print_CRCs_Current_Player(nullptr); // 0x64DEA0
		}
		ShutDown(); // 0x6BEC60
		Exit(0);    // 0x6BEC50
	}

	int const mode = session.GameMode;
	if (frame == 0) {
		if (mode != 0) {
			return;
		}
	} else if (mode != 0 && mode != 5 && session.CommProtocol == 2) { // 0xA8B24C
		unsigned const rate = static_cast<unsigned>(Network::FrameSendRate); // 0xA8B554
		unsigned const at = static_cast<unsigned>(frame);
		if ((rate - 1 + at) / rate * rate != at) {
			return;
		}
	}

	int count = 0;
	if (session.RecordFile.CCFileClass::ReadBytes(&count, 4) != 4) { // 0x473B10 on 0xA8D58C
		IsActive = false;
		return;
	}
	for (int i = 0; i < count; ++i) {
		if (session.RecordFile.CCFileClass::ReadBytes(event, sizeof(EventClass)) != sizeof(EventClass)) {
			IsActive = false;
			return;
		}
		event[1] &= 0xFE; // IsExecuted, bit 0
		Append_To_DoList(event);
	}
	if (session.GameMode == 0) {
		Execute_Events(1, PlayerCountry());
	} else {
		Execute_Events(session.MPlayerMax, 0); // 0xA8B548
	}
}

namespace {

// The source lines Process_Network_Events' message boxes name (the
// executable's two copies of the failure code), for the reasons 7, 2, 3
// and 9.
int const FirstWaitLines[4] = {0x40C, 0x40F, 0x412, 0x418};
int const FrameWaitLines[4] = {0x4AA, 0x4AE, 0x4B2, 0x4BA};

// (?) Process_Network_Events' end when the wait for the players failed
// (0x647963 .. 0x647B04 and 0x648081 .. 0x648209 in the executable, the
// second ending in the first): an Internet game's end time noted; with
// the session suspended the box of the reason (7 "TXT_SYSTEM_NOT_RESPONDING",
// 2 "TXT_SCENARIOS_DO_NOT_MATCH", 3 "TXT_QUEUE_FULL", 9 "TXT_DISCON_ABORT";
// 8 and any other none); the load and save requests cleared, the game no
// longer active, the debug pages hidden (DebugView); an Internet game is
// marked as ended abnormally, seen to completion (not for 8 and 9), out of
// sync, its end time noted again and its statistics sent; the frame
// reloaded and the display mode set back. Named by behavior.
void Wait_Failed(int result, int const (&lines)[4])
{
	SessionClass & session = SessionClass::Instance;
	if (session.GameMode == 4) {
		Game::RegisterGameEndTime(); // 0x6C8820
	}
	bool completion = true;
	char const * message = nullptr;
	int line = 0;
	++session.Suspended; // 0xA8DAB4
	switch (result) {
	case 7:
		message = "TXT_SYSTEM_NOT_RESPONDING";
		line = lines[0];
		break;
	case 2:
		message = "TXT_SCENARIOS_DO_NOT_MATCH";
		line = lines[1];
		break;
	case 3:
		message = "TXT_QUEUE_FULL";
		line = lines[2];
		break;
	case 9:
		message = "TXT_DISCON_ABORT";
		line = lines[3];
		completion = false;
		break;
	case 8:
		completion = false;
		break;
	default:
		break;
	}
	if (message != nullptr) {
		WWMessageBox box(u" "); // the caption at 0x82083C
		WideChar const * const ok = StringTable::LoadString("TXT_OK", nullptr, "D:\\ra2mdpost\\Queue.CPP", line); // 0x734E60
		WideChar const * const text = StringTable::LoadString(message, nullptr, "D:\\ra2mdpost\\Queue.CPP", line);
		box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
	}
	--session.Suspended;
	session.LoadGame = 0;      // 0xA8B8B8
	session.SaveGame = 0;      // 0xA8B8BC
	Game::IsActive = false;    // 0xA8E9A0
	if (Game::Network::DebugView != 0) { // 0xB04874
		DebugPages::Hide();    // 0x5BC400
	}
	if (session.GameMode == 4) {
		Game::Network::AbnormalEnd = true; // 0xB0BD78
		if (completion) {
			session.SawCompletion = true;  // 0xA8B8C1
		}
		session.OutOfSync = true;          // 0xA8B8C2
		Game::RegisterGameEndTime();
		Game::SendStatisticsPacket(false); // 0x6C6F50
	}
	OwnerDraw::LoadFrame();                  // 0x72DDB0
	ScenarioClass::ToggleDisplayMode(false); // 0x6842F0
}

// (?) Process_Network_Events' timing event ("Generate_Real_Timing_Event",
// 0x647B82 .. 0x647F30): see the function's description. Named by
// behavior.
void Timing_Event(void * manager)
{
	SessionClass & session = SessionClass::Instance;
	// The event's bytes the code does not write are a stack buffer's
	// leftovers.
	unsigned char event[sizeof(EventClass)];
	if constexpr (Fixes::Enabled) {
		// FIX TimingEventZeroed (named in Process_Network_Events).
		std::memset(event, 0, sizeof(event));
	}
	auto put16 = [&event](int at, unsigned value) {
		std::uint16_t const word = static_cast<std::uint16_t>(value);
		std::memcpy(event + at, &word, 2);
	};
	auto put32 = [&event](int at, unsigned value) { std::memcpy(event + at, &value, 4); };
	unsigned const sent = NetQueue::MySent; // 0xAFA400
	if (session.PrecalcMaxAhead != 0 || session.PrecalcDesiredFrameRate != 0) { // +0x334, +0x338
		// "Sending precalculated network timings on frame %d" (compiled
		// out; the frame is not passed).
		unsigned const rate = static_cast<unsigned>(session.PrecalcDesiredFrameRate);
		event[0x00] = static_cast<unsigned char>(EventType::Timing); // 0x20
		put16(0x07, rate);                                          // RequestedFPS
		put16(0x09, static_cast<unsigned>(session.PrecalcMaxAhead)); // MaxAhead
		event[0x0B] = rate > 30 ? 10 : 5;                            // FrameSendRate (unsigned compare)
		event[0x02] = static_cast<unsigned char>(HouseClass::CurrentPlayer->ArrayIndex); // 0xA83D4C, +0x30
		put32(0x03, static_cast<unsigned>(Unsorted::CurrentFrame));
		EventClass::OutList.Add(*reinterpret_cast<EventClass const *>(event)); // inlined
		session.PrecalcMaxAhead = 0;
		session.PrecalcDesiredFrameRate = 0;
		return;
	}
	if (sent < 5) {
		return;
	}
	// The frame rate: 1,000 over the slowest lobby node's Time (at least
	// 1); 60 without nodes or times; none while a node's Time is -1.
	int slowest = 0;
	DynamicVectorClass<NodeNameType *> const & nodes = NodeNameType::Array; // 0xA8DA74
	for (int i = 0; i < nodes.Count; ++i) { // 0xA8DA84
		int const time = nodes.Items[i]->Time; // +0x73
		if (time == -1) {
			return;
		}
		if (time > slowest) {
			slowest = time;
		}
	}
	int fps = 60;
	if (nodes.Count > 0 && slowest != 0) {
		fps = 1000 / slowest;
		if (fps < 1) {
			fps = 1;
		}
	}
	int const speed = GameOptionsClass::Instance.GameSpeed; // 0xA8EB60
	int const cap = speed == 0 ? 60 : speed == 1 ? 45 : 60 / speed;
	if (fps >= cap) {
		fps = cap;
	}
	// The response time: over the route server the multicast connection's
	// plus the largest of the records' (as many as the manager's
	// connections, unsigned); otherwise the manager's (slot 12). The
	// manager's is asked again for the timeouts.
	unsigned response = 0;
	if (session.GameMode == 4 && Game::Network::UseRouteServer) { // 0xA8DBA0
		response = IPXManagerClass::Instance.Multicast_Response_Time(); // 0x542500 on the manager
		unsigned longest = 0;
		for (int i = 0; i < NetQueue::Manager_Num_Connections(manager); ++i) { // slot 4, asked each time
			if (longest <= NetQueue::Timings[i].Response) {
				longest = NetQueue::Timings[i].Response;
			}
		}
		response += longest;
	} else {
		response = NetQueue::Manager_Response_Time(manager);
	}
	int timing = static_cast<int>(NetQueue::Manager_Response_Time(manager));
	int rate = static_cast<unsigned char>(Game::Network::FrameSendRate); // 0xA8B554, its low byte
	if (session.GameMode == 4) {
		rate = fps <= 30 ? 5 : 10;
	}
	int fudge = 0;
	if (response != 0) {
		switch (Game::Network::LatencyFudge) { // 0xA8DB9C
		case 1:
			response += response >> 1;
			timing += timing / 2;
			fudge = 10;
			break;
		case 2:
			response *= 2;
			timing *= 2;
			fudge = 20;
			break;
		case 3:
			response *= 3;
			timing *= 3;
			fudge = 30;
			break;
		default:
			break;
		}
		// "Response time = %d" for 0 .. 3 (compiled out).
	}
	// The frames ahead: the response (unsigned) times the rate over 120
	// plus the fudge; above MaxAhead no more than MaxAhead plus the send
	// rate; rounded up to a multiple of the send rate (signed), at least
	// three of them and no more than the multiple of 249 plus the rate.
	int ahead = static_cast<int>(response * static_cast<unsigned>(fps) / 120u) + fudge;
	int const maxAhead = Game::Network::MaxAhead; // 0xA8B550
	if (ahead > maxAhead && ahead >= maxAhead + rate) {
		ahead = maxAhead + rate;
	}
	// A send rate of 0 (a LAN or modem game whose FrameSendRate is a
	// multiple of 256) divides by zero.
	int most;
	if constexpr (Fixes::Enabled) {
		// FIX TimingEventRateZero (named in Process_Network_Events): 0.
		ahead = rate != 0 ? (ahead + rate - 1) / rate * rate : 0;
		if (ahead <= rate * 3) {
			ahead = rate * 3;
		}
		most = rate != 0 ? (rate + 249) / rate * rate : 0;
	} else {
		ahead = (ahead + rate - 1) / rate * rate;
		if (ahead <= rate * 3) {
			ahead = rate * 3;
		}
		most = (rate + 249) / rate * rate;
	}
	if (ahead >= most) {
		ahead = most;
	}
	event[0x00] = static_cast<unsigned char>(EventType::Timing);
	put32(0x03, static_cast<unsigned>(Unsorted::CurrentFrame));
	put16(0x07, static_cast<unsigned>(fps));
	event[0x02] = static_cast<unsigned char>(HouseClass::CurrentPlayer->ArrayIndex);
	event[0x0B] = static_cast<unsigned char>(rate);
	// Ten frames more under fog of war (EventClass::Execute takes them off).
	bool const fog = (ScenarioClass::Instance->SpecialFlags & static_cast<unsigned>(ScenarioFlag::FogOfWar)) != 0; // 0xA8B230
	put16(0x09, static_cast<unsigned>(ahead + (fog ? 10 : 0)));
	EventClass::OutList.Add(*reinterpret_cast<EventClass const *>(event));
	int timeout = timing * 8 + 15; // signed
	if (timeout < 120) {
		timeout = 120;
	}
	NetQueue::Manager_Set_Timing(manager, timing + 10, -1, timeout, false); // slot 13
}

} // namespace

// gamemd 0x6475F0 Game::Process_Network_Events() (?)
//
// Nothing in a skirmish (GameMode 5). The manager is the IPX one in a LAN
// or Internet game (3, 4) with the session's packet buffer and its length,
// else the null-modem one with its buffer and its packet length less 14.
// The frame's check value is computed (ComputeFrameCRC) and kept in
// EventClass::LatestFramesCRC (frame & 0xFF). Then:
// - on frame 0 or while a game is loaded (LoadGame), the queue starts
//   over: the seven records reset (-1, 0, 0, 0, 20, 0), CrcWait started
//   (the frame, TimeLeft the frame plus 256), MySent 0, LatestFramesCRC,
//   the run caches and the stall bookkeeping cleared (the value just kept
//   too, quirk kept), SyncKey set while loading (0 when SaveGame is set,
//   else the check value), FrameSyncCount 0 and FrameSyncStart now
//   (SystemTimer); a FrameSync sent and the first wait made
//   (Wait_For_Players(1, ...) with the mode's interval, timeout and abort
//   delay). A failed wait ends the game (Wait_Failed). After one that went
//   well the first seven PlayerFrames and the records' first words are 0,
//   the response times start over (slot 11, reset), under CommProtocol 2
//   on a frame that is not a multiple of FrameSendRate the manager is
//   served (and the debug pages hidden), and a load request clears both
//   requests;
// - otherwise every 128 frames the manager's timing is set from its
//   response time (with LatencyFudge 1, 2, 3 half again, twice, three
//   times): retry delta the time plus 10, no retry limit, timeout eight
//   times it plus 15 and at least 120 (unsigned); under DebugView page 4
//   of the debug pages shows "Processing Ticks:%03d Frames:%03d"; a
//   ProcessTime event (the average milliseconds a frame, ProcessTicks over
//   ProcessFrames, signed; a word) is queued on OutList (unless full), both
//   counts start over, and an Internet game's response times start over
//   (slot 11, not reset) every 2,048 frames.
// Then the master (SessionClass::Am_I_Master) queues a Timing event when
// precalculated timings are set (those sent and cleared) or on a frame
// whose low byte is 0 (Timing_Event: after five commands sent, from the
// lobby nodes' times, the game speed and the response times; the
// manager's timing set from them). Under CommProtocol 2 a frame that is
// not a multiple of FrameSendRate only serves the manager (and hides the
// debug pages twice under DebugView, quirk kept). Otherwise the events go
// out (Send_Packets, added to MySent); frame 0 ends there; then the wait
// between frames (Wait_For_Players(0, ...) with 180, the mode's timeout or
// three times the response time when longer, and its abort delay; a failed
// one ends the game), the frame recorded under RecordingFlag 1, and DoList
// executed (EventClass::Execute_DoList(MPlayerMax, 0, the manager,
// CrcWait, the records)): when that answers 1 the events at DoList's head
// that are executed or due before this frame are dropped; when 0 the game
// ends as for a failed wait without a box (an Internet game's end time
// noted first, then the same marks with completion).
void Game::Process_Network_Events()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode == 5) {
		return;
	}
	if (!NetQueue::CrcWaitMade) { // 0xAFA268, bit 0
		NetQueue::CrcWaitMade = true;
		NetQueue::CrcWait.StartTime = Unsorted::CurrentFrame; // 0xAFA450
		NetQueue::CrcWait.TimeLeft = 0;
		// Its destructor registered (atexit, 0x648340): nothing to undo here.
	}
	void * manager = nullptr;
	char * buffer = nullptr;
	int maxlen = 0;
	if (session.GameMode >= 3 && session.GameMode <= 4) {
		maxlen = session.PacketBufferLength; // +0x2808  0xA8DA40
		buffer = session.PacketBuffer;       // +0x25DA  0xA8D812
		manager = &IPXManagerClass::Instance; // 0xA8E9C0
	} else {
		maxlen = NullModemClass::Instance.MaxPacketLen - 14; // 0xA8EA78
		buffer = NullModemClass::Instance.unknown_04;       // 0xA8EA74
		manager = &NullModemClass::Instance;                // 0xA8EA70
	}
	ComputeFrameCRC(); // 0x64DAB0
	int const frame = Unsorted::CurrentFrame;       // 0xA8ED84
	unsigned const crc = EventClass::CurrentFrameCRC; // 0xAC51FC
	int const loading = session.LoadGame;           // 0xA8B8B8
	EventClass::LatestFramesCRC[frame & 0xFF] = crc; // 0xB04474

	if (frame == 0 || loading != 0) {
		for (NetQueue::PlayerTiming & timing : NetQueue::Timings) {
			timing.unknown_00 = -1;
			timing.unknown_04 = 0;
			timing.unknown_08 = 0;
			timing.RoundTrip = 0;
			timing.LastTime = 0;
			timing.Response = 20;
		}
		NetQueue::CrcWait.StartTime = frame;
		NetQueue::CrcWait.TimeLeft = frame + 256; // quirk kept: the frame plus 256
		NetQueue::MySent = 0;
		std::memset(EventClass::LatestFramesCRC, 0, sizeof(EventClass::LatestFramesCRC));
		std::memset(NetQueue::RunFrames, 0, sizeof(NetQueue::RunFrames));
		NetQueue::unknown_B04884 = 0;
		NetQueue::unknown_B04888 = 0;
		NetQueue::unknown_B0488C = false;
		NetQueue::unknown_B0488D = false;
		NetQueue::unknown_B04878 = false;
		std::memset(NetQueue::RunCounts, 0, sizeof(NetQueue::RunCounts));
		std::memset(EventClass::MegaMissionTargetNum, 0, sizeof(EventClass::MegaMissionTargetNum)); // 0xAC50FC
		if (loading != 0) {
			NetQueue::SyncKey = session.SaveGame != 0 ? 0 : crc; // 0xA8E7A8; 0xA8B8BC
		}
		Network::FrameSyncCount = 0;                // 0xB0487C
		Network::FrameSyncStart = static_cast<int>(SystemTimer::GetTime()); // 0xAC6648; 0x6C8C40
		NetQueue::Send_FrameSync(manager, NetQueue::MySent); // 0x64A000
		NetQueue::WaitTimes const & waits = NetQueue::Waits[session.GameMode]; // 0x837340
		int const result = NetQueue::Wait_For_Players(1, manager, waits.SyncInterval, waits.Timeout, waits.AbortDelay, buffer,
			NetQueue::MySent, NetQueue::Timings); // 0x648710
		if (result != 0) {
			Wait_Failed(result, FirstWaitLines);
			return;
		}
		for (int i = 0; i < 7; ++i) {
			Network::PlayerFrames[i] = 0; // 0xA8DB7C: seven of the eight
		}
		for (NetQueue::PlayerTiming & timing : NetQueue::Timings) {
			timing.unknown_00 = 0;
		}
		NetQueue::Manager_Reset_Response_Time(manager, true); // slot 11
		if (session.CommProtocol == 2) { // 0xA8B24C
			unsigned const rate = static_cast<unsigned>(Network::FrameSendRate);
			unsigned const now = static_cast<unsigned>(Unsorted::CurrentFrame);
			bool between;
			if constexpr (Fixes::Enabled) {
				// FIX NetEventsRateZero: a rate of 0 divides by zero in the
				// executable; here every frame counts as a multiple.
				between = rate != 0 && now != (rate - 1 + now) / rate * rate;
			} else {
				between = now != (rate - 1 + now) / rate * rate;
			}
			if (between) {
				NetQueue::Manager_Service(manager); // slot 1
				if (Network::DebugView != 0) {
					DebugPages::Hide();
				}
			}
		}
		if (session.LoadGame != 0) {
			session.SaveGame = 0;
			session.LoadGame = 0;
		}
	} else if ((frame & 0x7F) == 0) {
		unsigned response = NetQueue::Manager_Response_Time(manager); // slot 12
		switch (Network::LatencyFudge) { // 0xA8DB9C
		case 1:
			response += response >> 1;
			break;
		case 2:
			response *= 2;
			break;
		case 3:
			response *= 3;
			break;
		default:
			break;
		}
		// "Response time = %d" for 0 .. 3 (compiled out).
		unsigned timeout = response * 8 + 15;
		if (timeout < 120) { // unsigned
			timeout = 120;
		}
		NetQueue::Manager_Set_Timing(manager, static_cast<int>(response + 10), -1, static_cast<int>(timeout), false); // slot 13
		if (Network::DebugView != 0) {
			DebugPages::Show();                             // 0x5BC3C0
			DebugPage * const page = DebugPages::Page(4);   // 0x5BC450
			if constexpr (Fixes::Enabled) {
				// FIX NetEventsDebugPageNull: without the pages (0x5BC180,
				// start-up) the executable sets the cursor through null;
				// this sets none (the print is DebugPagePrintfNullPage's).
				if (page != nullptr) {
					page->Set_Cursor(0, 0x17);              // 0x5BCC40
				}
			} else {
				page->Set_Cursor(0, 0x17);
			}
			DebugPage::Printf(page, "Processing Ticks:%03d Frames:%03d\n", session.ProcessTicks, session.ProcessFrames); // 0x5BD1F0
			DebugPages::Hide();
		}
		unsigned char event[sizeof(EventClass)];
		if constexpr (Fixes::Enabled) {
			// FIX ProcessTimeEventZeroed: the event's bytes the code does
			// not write are a stack buffer's leftovers in the executable
			// (garbage C++ cannot reproduce); this zeroes them.
			std::memset(event, 0, sizeof(event));
		}
		event[0x00] = static_cast<unsigned char>(EventType::ProcessTime); // 0x21
		std::memcpy(event + 0x03, &frame, 4);
		std::uint16_t time;
		if constexpr (Fixes::Enabled) {
			// FIX ProcessTimeFramesZero: no frames counted divides by zero
			// in the executable; this gives 0.
			time = static_cast<std::uint16_t>(
				session.ProcessFrames != 0 ? session.ProcessTicks / session.ProcessFrames : 0); // +0x328, +0x32C
		} else {
			time = static_cast<std::uint16_t>(session.ProcessTicks / session.ProcessFrames);
		}
		std::memcpy(event + 0x07, &time, 2);
		event[0x02] = static_cast<unsigned char>(HouseClass::CurrentPlayer->ArrayIndex); // 0xA83D4C, +0x30
		EventClass::OutList.Add(*reinterpret_cast<EventClass const *>(event)); // inlined
		session.ProcessTicks = 0;
		session.ProcessFrames = 0;
		if (session.GameMode == 4 && (Unsorted::CurrentFrame & 0x7FF) == 0) {
			NetQueue::Manager_Reset_Response_Time(manager, false);
		}
	}

	if (session.Am_I_Master(nullptr)) { // 0x697E70
		if (session.PrecalcMaxAhead != 0 || session.PrecalcDesiredFrameRate != 0
			|| (Unsorted::CurrentFrame & 0xFF) == 0) {
			// "Generate_Real_Timing_Event" (compiled out), in line in the
			// executable; the blocks in Timing_Event:
			// FIX TimingEventZeroed: the event's bytes the code does not
			// write are a stack buffer's leftovers in the executable
			// (garbage C++ cannot reproduce); this zeroes them.
			// FIX TimingEventRateZero: a send rate of 0 (a LAN or modem
			// game whose FrameSendRate is a multiple of 256) divides by
			// zero in the executable; this makes the frames ahead 0.
			Timing_Event(manager);
		}
	}

	if (session.CommProtocol == 2) {
		unsigned const rate = static_cast<unsigned>(Network::FrameSendRate);
		unsigned const now = static_cast<unsigned>(Unsorted::CurrentFrame);
		bool between;
		if constexpr (Fixes::Enabled) {
			between = rate != 0 && now != (rate - 1 + now) / rate * rate; // FIX NetEventsRateZero (as above)
		} else {
			between = now != (rate - 1 + now) / rate * rate;
		}
		if (between) {
			NetQueue::Manager_Service(manager);
			if (Network::DebugView != 0) {
				DebugPages::Hide();
				if (Network::DebugView != 0) {
					DebugPages::Hide();
				}
			}
			return;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta6 (Phobos 0.6): the orders waiting past a full
		// OutList go out first, the same frame.
		Library::Delta6::Send_Waiting_Orders(manager, buffer, maxlen);
	}
	int const added = NetQueue::Send_Packets(manager, buffer, maxlen, Network::MaxAhead, NetQueue::MySent); // 0x649CA0
	NetQueue::MySent = static_cast<unsigned short>(NetQueue::MySent + added);
	// "Frame %d, my sent = %d" when any were added (compiled out).
	if (Unsorted::CurrentFrame == 0) {
		if (Network::DebugView != 0) {
			DebugPages::Hide();
		}
		return;
	}
	int timeout = NetQueue::Waits[session.GameMode].FrameTimeout; // 0x837348
	if (static_cast<int>(NetQueue::Manager_Response_Time(manager)) * 3 > timeout) {
		timeout = static_cast<int>(NetQueue::Manager_Response_Time(manager)) * 3; // asked again
	}
	int const result = NetQueue::Wait_For_Players(0, manager, 180, timeout, NetQueue::Waits[session.GameMode].AbortDelay,
		buffer, NetQueue::MySent, NetQueue::Timings);
	if (result != 0) {
		// "Wait_For_Players returned %d" (compiled out).
		Wait_Failed(result, FrameWaitLines);
		return;
	}
	if ((Unsorted::RecordingFlag & 1) != 0) { // 0xA8D5F8
		EventClass::Record_Frame(); // 0x64D9E0
	}
	if (EventClass::Execute_DoList(session.MPlayerMax, 0, manager, &NetQueue::CrcWait, NetQueue::Timings) != 0) { // 0x64C380
		EventQueue<0x4000> & done = EventClass::DoList;
		int const now = Unsorted::CurrentFrame;
		while (done.Count != 0) {
			unsigned char const * const event = done.List[done.Head]; // 0x8B4204
			int due = 0;
			std::memcpy(&due, event + 0x03, 4); // Frame, signed here
			if ((event[0x01] & 1) == 0 && due >= now) { // IsExecuted, bit 0
				break;
			}
			done.Head = (done.Head + 1) & 0x3FFF;
			--done.Count;
		}
		if (Network::DebugView != 0) {
			DebugPages::Hide();
		}
		return;
	}
	// "Failure executing DoList" (compiled out).
	if (session.GameMode == 4) {
		RegisterGameEndTime();
	}
	session.LoadGame = 0;
	session.SaveGame = 0;
	IsActive = false;
	if (Network::DebugView != 0) {
		DebugPages::Hide();
	}
	if (session.GameMode == 4) {
		Network::AbnormalEnd = true;
		session.SawCompletion = true;
		session.OutOfSync = true;
		RegisterGameEndTime();
		SendStatisticsPacket(false);
	}
	OwnerDraw::LoadFrame();
	ScenarioClass::ToggleDisplayMode(false);
}

// gamemd 0x55F690 Game::Unpack_Target(TargetClass *, unsigned) (?)
void Game::Unpack_Target(TargetClass * target, TargetClass * result, unsigned packed)
{
	target->m_ID = static_cast<int>(packed & 0xFFFFFF);
	target->m_RTTI = static_cast<unsigned char>(packed >> 24);
	result->m_ID = target->m_ID;
	result->m_RTTI = target->m_RTTI;
}

namespace {

// What is left of FrameDelayTimer (on timeGetTime), as the loop computes
// it in line: TimeLeft less the milliseconds since StartTime, 0 once they
// reach it; TimeLeft for a stopped timer.
int Frame_Delay_Remaining()
{
	int left = Game::FrameDelayTimer.TimeLeft; // 0x887330
	if (Game::FrameDelayTimer.StartTime != -1) { // 0x887328
		int const elapsed = static_cast<int>(Platform_TimeGetTime() - static_cast<unsigned>(Game::FrameDelayTimer.StartTime));
		left = elapsed < left ? left - elapsed : 0;
	}
	return left;
}

// FrameDelayTimer started anew with `duration` ms: the clock read, the
// clock object made for the store and gone after it.
void Start_Frame_Delay(int duration)
{
	unsigned const start = Platform_TimeGetTime(); // 0x5D5890
	Game::MillisecondClock clock;                   // 0x5D5870
	Game::FrameDelayTimer.TimeLeft = duration;      // 0x887330
	Game::FrameDelayTimer.StartTime = static_cast<int>(start); // 0x887328
	// The Clock word (0x88732C) gets the stack word the clock object
	// lives in; left as it is here. The clock's destructor (0x5D5880)
	// runs at the end of the scope.
}

// FrameTimer started with `ticks` (the Clock word left as it is).
void Start_Frame_Timer(int ticks)
{
	Game::FrameTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x887348
	Game::FrameTimer.TimeLeft = ticks; // 0x887350
}

// A recorded selection entry: the TargetClass kind in the top byte and
// the id's low 24 bits; -1 for the null kind.
unsigned Pack_Target(ObjectClass * object)
{
	TargetClass const target(object); // 0x6E6AB0
	if (target.m_RTTI == 0) {
		return 0xFFFFFFFFu;
	}
	return (static_cast<unsigned>(target.m_RTTI) << 24) | (static_cast<unsigned>(target.m_ID) & 0xFFFFFF);
}

// The checksum of the selection: its packed entries summed.
int Selection_Sum()
{
	unsigned sum = 0;
	for (int i = 0; i < ObjectClass::CurrentObjects.Count; ++i) { // 0xA8ECC8
		sum += Pack_Target(ObjectClass::CurrentObjects.Items[i]); // 0xA8ECBC
	}
	return static_cast<int>(sum);
}

// The view and the selection into the recording (RecordingFlag 1).
void Record_Frame()
{
	CCFileClass & file = SessionClass::Instance.RecordFile; // 0xA8D58C
	Point2D view{};
	TacticalClass::Instance->GetTacticalCoord1(&view); // 0x6D6170
	file.WriteBytes(&view, 8); // 0x473AE0
	int count = ObjectClass::CurrentObjects.Count;
	file.WriteBytes(&count, 4);
	int sum = Selection_Sum();
	file.WriteBytes(&sum, 4);
	for (int i = 0; i < count; ++i) {
		unsigned packed = Pack_Target(ObjectClass::CurrentObjects.Items[i]);
		file.WriteBytes(&packed, 4);
	}
	file.WriteBytes(&Game::RecordedWords[0], 4); // 0xABCDFC
	file.WriteBytes(&Game::RecordedWords[1], 4); // 0xABCE00
	Game::RecordedWords[0] = 0;
	Game::RecordedWords[1] = 0;
}

// The view and the selection read back (RecordingFlag 2).
void Play_Frame()
{
	CCFileClass & file = SessionClass::Instance.RecordFile;
	Point2D view{};
	if (file.ReadBytes(&view, 8) == 8) { // 0x473B10
		TacticalClass::Instance->SetTacticalCoord(&view); // 0x6D6000
	}
	int count = 0;
	if (file.ReadBytes(&count, 4) == 4) {
		int const sum = Selection_Sum(); // over the selection as it is now
		int recorded = 0;
		file.ReadBytes(&recorded, 4); // the answer not looked at
		if (recorded != sum) {
			MapClass::UnselectAll(); // 0x48DC90
		}
		TechnoClass::MoveFeedback = true; // 0x822CF2
		for (int i = 0; i < count; ++i) {
			unsigned packed = 0;
			if (file.ReadBytes(&packed, 4) == 4) {
				TargetClass target(static_cast<AbstractClass *>(nullptr));
				TargetClass copy(static_cast<AbstractClass *>(nullptr));
				target.m_RTTI = 0;
				Game::Unpack_Target(&target, &copy, packed); // 0x55F690
				ObjectClass * const object = target.As_Object(); // 0x6E6FF0
				if (object != nullptr && recorded != sum) {
					object->Select(); // slot 83 (+0x14C)
					TechnoClass::MoveFeedback = false;
				}
			}
		}
		TechnoClass::MoveFeedback = true;
	}
	file.ReadBytes(&Game::RecordedWords[0], 4);
	file.ReadBytes(&Game::RecordedWords[1], 4);
	MapClass::Instance.RedrawSidebar(0); // 0x4F42F0
	MapClass::Instance.Render();         // 0x4F4480
}

// A campaign's first save: the scenario's file name with ".sav" for its
// extension, described as "[%s]" (0x82A05C) of the loaded UI name.
void Save_First_Frame()
{
	ScenarioClass const * const scenario = ScenarioClass::Instance;
	// The executable copies the name unbounded into 0x108 bytes and cuts
	// it at 260 characters; bounded here (room for ".sav" after it).
	char name[0x10C] = {};
	std::strncpy(name, scenario->FileName, 0x104); // +0x125C, char[0x104]
	name[0x104] = '\0';
	char * const dot = std::strrchr(name, '.'); // 0x7C8DF0
	if (dot != nullptr) {
		*dot = '\0';
	}
	std::strcat(name, ".sav"); // 0x82A068
	// swprintf (0x7CA564) of L"[%s]": the name between brackets (45
	// characters at most, the field's size).
	WideChar description[0x30] = {};
	WideChar const * const ui = scenario->UINameLoaded; // +0x13DA
	int at = 0;
	description[at++] = u'[';
	for (int i = 0; i < 0x2D && ui[i] != 0; ++i) {
		description[at++] = ui[i];
	}
	description[at++] = u']';
	description[at] = 0;
	ScenarioClass::SaveGame(name, description, false); // 0x67CEF0
}

} // namespace

// gamemd 0x55CFD0 Game::Handle_End() (?)
bool Game::Handle_End()
{
	// Every 0x400th frame without the protected data: the player's own
	// house destroys itself (a Destruct event, queued while OutList holds
	// fewer than 128; the event is made either way).
	if ((Unsorted::CurrentFrame & 0x3FF) == 0 && !CopyProtection::CheckProtectedData()) { // 0xA8ED84; 0x49F7A0
		EventClass const event(HouseClass::CurrentPlayer->ArrayIndex, EventType::Destruct); // 0xA83D4C, +0x30; 0x4C66C0
		EventClass::OutList.Add(event); // inlined: 0xA802C8, 0xA802D0, 0xA802D4, 0xA83A54
	}
	if (!PlayerWon && !PlayerLost && !RestartRequested && !ExitRequested) { // 0xA83D49, 0xA8ECD0, 0x8B41C0, 0xA83D48
		return !IsActive; // 0xA8E9A0
	}
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	++session.Suspended; // 0xA8DAB4
	ScenarioClass::LockUserInput(); // 0x684240
	auto const clear = [] {
		PlayerWon = false;
		PlayerLost = false;
		RestartRequested = false;
		ExitRequested = false;
	};
	if (PlayerWon || PlayerLost) {
		if (ToolTipManager::GameInstance != nullptr) { // 0x887368
			ToolTipManager::GameInstance->SetState(false); // 0x7241A0
		}
		if (session.MPGameMode != nullptr && (session.GameMode == 3 || session.GameMode == 4)) { // 0xA8B23C
			// Modelling: the executable pushes the whole EAX with only its
			// low byte set to PlayerWon (the rest left by the call
			// before); the slot only logs the value.
			session.MPGameMode->vt_entry_A0(PlayerWon ? 1 : 0); // slot 40
		}
		// PlayerWon read again here picks the way (Do_Win, else Do_Lose).
		bool const won = PlayerWon;
		if (session.GameMode == 4 && !StatisticsSent) { // 0xA8F900
			if (WOL::Tournament != 0) { // 0xB779C4
				session.SawCompletion = true; // 0xA8B8C1
			}
			RegisterGameEndTime();       // 0x6C8820
			SendStatisticsPacket(false); // 0x6C6F50
		}
		clear();
		OwnerDraw::ReloadFrame(); // 0x72DFB0
		session.Pause();          // 0x69BB40
		if (won) {
			Do_Win();  // 0x685670
		} else {
			Do_Lose(); // 0x685DC0
		}
		session.Resume(); // 0x69BAB0
		InMainLoop = false; // 0xABCD58
		if (ToolTipManager::GameInstance != nullptr) {
			ToolTipManager::GameInstance->SetState(GameOptionsClass::Instance.Tooltips); // 0xA8EB80
		}
	} else if (RestartRequested) {
		clear();
		session.Pause();
		Do_Restart(); // 0x6863E0
		session.Resume();
		InMainLoop = false;
	} else if (ExitRequested) {
		clear();
		OwnerDraw::ReloadFrame(); // 0x72DFB0
		session.Pause();
		Do_Abort(); // 0x686570
		session.Resume();
		InMainLoop = false;
		Debug::Log("Disconnect_Gracefully\n"); // 0x82A044
		if (session.GameMode == 4 && WinsockInterfaceClass::Instance != nullptr && Network::UseRouteServer) { // 0x887628; 0xA8DBA0
			if (IPXManagerClass::Instance.IPXGlobalConn2 != nullptr) { // 0xA8EA0C
				OwnerTalkClass::Instance.Send_Shutdown(); // 0xB052D0; 0x664530
				// Up to 0x1E0 ticks of the system timer for the router.
				CDTimerClass wait;
				wait.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
				wait.TimeLeft = 0x1E0;
				while (wait.GetSystemTimeLeft() != 0) {
					CallBack(); // 0x48D080
					if (OwnerTalkClass::Instance.Wait_For_Router(10, false)) { // 0x664610
						break;
					}
				}
			}
			if (session.MPGameMode == nullptr || !session.MPGameMode->vt_entry_08()) { // slot 2
				NetQueue::Send_Port_Unreachable(); // 0x6523A0
			}
		}
	}
	--session.Suspended;
	return !IsActive;
}

// gamemd 0x55D360 Game::MainLoop()
bool Game::MainLoop()
{
	if (!Game::IsActive) { // 0xA8E9A0
		return true; // AL 1, the rest of EAX as it was
	}
	InMainLoop = true; // 0xABCD58
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	while (!DSurface::IsFocused) { // 0xA8ED80
		if (session.GameMode != 0 && session.GameMode != 5) {
			Platform::Sleep_For(10); // Sleep, 0x7E11F0
			Message_Pump();          // 0x5D4D50
			break;
		}
		Platform::Sleep_For(500);
		Message_Pump();
	}
	if constexpr (Library::Points) {
		// LIBRARY LiveRules (YR OS's own): a changed rules or art file, or
		// the Reload rules key, read again before the frame's logic.
		Library::LiveRules::Frame();
	}
	// An empty SessionClass function (0x69A300, dropped) is called once
	// the frame reaches the session's unknown_30AC.
	session.ProcessTimer = Platform_TimeGetTime(); // +0x324; timeGetTime 0x7E1530
	if (session.unknown_30D0 != 0) { // +0x30D0
		unknown_A8ED72 = true;
	}
	if (Unsorted::TacticalActive && Audio::HasDevice()) { // 0xA8E378 compared with 1; 0x407000
		int theme = ThemeClass::Instance.LastTheme; // 0xA83D14
		if (theme == -1) {
			theme = ThemeClass::Instance.QueuedTheme; // 0xA83D18
		}
		if (!GameOptionsClass::Instance.InGameMusic) { // 0xA8EBA5
			if (theme != -3) {
				ThemeClass::Instance.Stop(true); // 0x720EA0
				ThemeClass::Instance.Queue(-3);  // 0x720B20
			}
		} else if (theme == -1) {
			ThemeClass::Instance.Queue(-2);
		}
	}

	int const speed = GameOptionsClass::Instance.GameSpeed; // 0xA8EB60
	if constexpr (Library::Points) {
		// LIBRARY Performance (Udo's Revenge): the tick's slot on its own
		// clock (nothing in a network game).
		Library::Performance::Start_Frame();
	}
	// LIBRARY Delta4 CampaignDefaultGameSpeed=, CustomGS= (Phobos 0.4).
	if (Library::Points && Library::Performance::Local()) {
		// LIBRARY Performance: its speeds pace the ticks, not the timer.
		Start_Frame_Timer(0);
	} else if (session.GameMode == 0) {
		if (!SpeedControl) { // 0xA8EDDC
			GameOptionsClass::Instance.GameSpeed = Library::Points ? Library::Delta4::Campaign_Speed() : 2;
			Start_Frame_Timer(Library::Points ? Library::Delta4::Frame_Ticks(GameOptionsClass::Instance.GameSpeed) : 2);
		} else {
			Start_Frame_Timer(Library::Points ? Library::Delta4::Frame_Ticks(speed) : speed);
		}
	} else if (session.GameMode == 5 || session.CommProtocol != 2) { // +0x14
		Start_Frame_Timer(Library::Points ? Library::Delta4::Frame_Ticks(speed) : speed);
	} else if ((Unsorted::RecordingFlag & 2) != 0) { // 0xA8D5F8
		Start_Frame_Timer(0);
	} else {
		int delay = 33;
		int const fps = Game::Network::RequestedFPS; // 0xA8B558
		if (fps == 0) {
			Start_Frame_Timer(2);
		} else {
			Start_Frame_Timer(60 / fps);
			delay = 1000 / fps;
		}
		Start_Frame_Delay(delay);
		FrameDelayLeft = Frame_Delay_Remaining(); // 0xABCE04
		if (session.GameMode == 4) {
			int const maxAhead = Game::Network::MaxAhead; // 0xA8B550
			if (maxAhead > 30) {
				// The largest PlayerFrames entry of the connections (the
				// count asked again each time round; no more than the
				// array's eight entries here).
				int most = 0;
				for (int i = 0; i < IPXManagerClass::Instance.Num_Connections() && i < 8; ++i) { // 0x540F90
					if (most <= Game::Network::PlayerFrames[i]) { // 0xA8DB7C
						most = Game::Network::PlayerFrames[i];
					}
				}
				if (most != 0) {
					if (maxAhead / 4 <= most) {
						Start_Frame_Delay(Frame_Delay_Remaining() + 10);
					}
					if (maxAhead / 2 <= most) {
						Start_Frame_Delay(Frame_Delay_Remaining() + 10);
					}
					if (maxAhead * 3 / 4 <= most) {
						Start_Frame_Delay(Frame_Delay_Remaining() + 10);
					}
				}
			}
		}
	}

	if (session.GameMode == 0 || session.GameMode == 5) {
		ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
		if (scenario->IsGamePaused) { // +0x630
			int left = scenario->PauseTimer.TimeLeft; // +0x628
			bool over = false;
			if (scenario->PauseTimer.StartTime == -1) { // +0x620
				over = left <= 0;
			} else {
				int const elapsed = static_cast<int>(SystemTimer::GetTime()) - scenario->PauseTimer.StartTime;
				if (elapsed < left) {
					left -= elapsed;
					over = left <= 0;
				} else {
					over = true;
				}
			}
			if (over) {
				scenario->IsGamePaused = false;
				ScenarioClass::EndPause(); // 0x684180
			}
		}
		if (scenario->PauseCount != 0) { // +0x62C
			Message_Pump();
			Game::CallBack(); // 0x48D080
			ChronoScreenEffect::Update(); // 0x53B560
			TacticalClass::Instance->Update(); // slot 23 (+0x5C)
			MapClass::Instance.Render(); // 0x4F4480
			Frame_Wait(); // 0x55E160
			InMainLoop = false;
			return !Game::IsActive;
		}
		if constexpr (Library::Points) {
			// LIBRARY Delta3 (Phobos 0.3): Frame By Frame holds the logic
			// but for the frames Frame Step lets through; the keys, the
			// mouse and the map go on.
			if (Library::Delta3::Frame_Held()) {
				Message_Pump();
				Game::CallBack();
				if ((Unsorted::RecordingFlag & 2) == 0 && SpecialDialog == 0 && DSurface::IsFocused) {
					unsigned key = 0;
					int x = 0;
					int y = 0;
					DisplayClass::Instance.GetInputAndUpdate(key, x, y);
					KeyboardProcess(key);
				}
				TacticalClass::Instance->Update();
				MapClass::Instance.Render();
				Frame_Wait();
				InMainLoop = false;
				return !Game::IsActive;
			}
		}
	}

	if ((Unsorted::RecordingFlag & 2) == 0 && SpecialDialog == 0 && DSurface::IsFocused) {
		unsigned key = 0;
		int x = 0;
		int y = 0;
		// LIBRARY Performance (Udo's Revenge): faster than its draw cap,
		// the map is drawn only when a draw is due; the interface still
		// answers every tick the mouse, a key or a held button needs it.
		bool const draw = Library::Points
			? (Unsorted::RecordingFlag != 0
				  || Library::Performance::Draw_Due(Unsorted::CurrentFrame, LogicClass::Instance.Count,
					  DisplayClass::BandJustEnded))
			: true;
		if (!Library::Points || Library::Performance::Interface_Due(draw)) {
			DisplayClass::Instance.GetInputAndUpdate(key, x, y); // 0x4F4320 on the map object
			if constexpr (Library::Points) {
				Library::Performance::Interface_Done(x, y);
			}
		}
		KeyboardProcess(key); // 0x55DEE0
		if (Unsorted::EnableMPDebug) { // 0xA8B8B4
			Unsorted::DrawMPDebugInfo(); // 0x55F1E0 (CL 0 passed, not read)
		}
		if ((Unsorted::CurrentFrame & 7) == 7 && session.GameMode == 4) {
			IPXManagerClass::Instance.Update_Stats(); // 0x542520
		}
		FoggedObjectClass::MarkFoggedCells(); // 0x4D2370
		if (draw || key != 0 || DisplayClass::BandJustEnded) {
			MapClass::Instance.Render();
		}
	}
	DisplayClass::BandJustEnded = false; // 0xA8ED9D
	if ((Unsorted::RecordingFlag & 1) != 0 || (Unsorted::RecordingFlag & 2) != 0) {
		if ((Unsorted::RecordingFlag & 1) != 0) {
			Record_Frame();
		}
		if ((Unsorted::RecordingFlag & 2) != 0) {
			Play_Frame();
		}
	}
	LayerArray[2].Sort(); // 0x551A30 on 0x8A0390
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the other layers sorted too.
		Library::Delta4::Sort_Layers();
	}
	if (session.GameMode == 0 && !ScenarioClass::WasGameSaved) { // 0xABCE08
		ScenarioClass::WasGameSaved = true;
		if constexpr (Library::Points) {
			// LIBRARY Delta4 RA2MD.INI SaveGameOnScenarioStart= (Phobos 0.4).
			if (Library::Delta4::Start_Save()) {
				Save_First_Frame();
			}
		} else {
			Save_First_Frame();
		}
	}
	LogicClass::Instance.Update(); // 0x55AFB0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): alpha lights follow their objects.
		Library::Gamma1::Move_Alpha_Lights();
		// LIBRARY Gamma6 forest fires (Ares 0.8): the fires spread.
		Library::Gamma6::Burn_Trees();
		// LIBRARY Delta3 retint (Phobos 0.3; once a frame with Delta 4's
		// 0.4): the cells' light converts made again.
		Library::Delta3::Pending_Retint();
		// LIBRARY Delta3 trigger action 500 (Phobos 0.3): the save it asked.
		Library::Delta3::Pending_Save();
	}

	int scroll = ScrollRate; // 0x82A030
	if (InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceSelect1) // 0x54F5C0
		|| InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceSelect2)) {
		// fild, fmul DWORD (2.5), _ftol (0x7C5F00).
		scroll = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(scroll), static_cast<double>(ScrollBoost)));
	} else if (InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceFire1)
		|| InputManagerClass::IsKeyPressed(GameOptionsClass::Instance.KeyForceFire2)) {
		RectangleStruct const & rect = MapClass::Instance.MapRect; // 0x87F8DC, 0x87F8E0
		scroll = (rect.Width > rect.Height ? rect.Width : rect.Height) << 8;
	}
	DisplayClass * const display = &DisplayClass::Instance;
	if ((ScrollFlags & 0x100) != 0) { // 0xABCE14
		display->ScrollMap(6, &scroll, true); // 0x4A9840
	}
	if ((ScrollFlags & 0x1000) != 0) {
		display->ScrollMap(2, &scroll, true);
	}
	if ((ScrollFlags & 0x1) != 0) {
		display->ScrollMap(0, &scroll, true);
	}
	if ((ScrollFlags & 0x10) != 0) {
		display->ScrollMap(4, &scroll, true);
	}
	Planning::Queue_Taken_Packets(); // 0x637550
	MessageListClass::Instance.Manage(); // 0x5D4430 on 0xA8BC60

	if ((session.GameMode == 3 || session.GameMode == 4) && session.MPGameMode != nullptr // +0x04
		&& !session.MPGameMode->vt_entry_04()) { // slot 1
		// The cell at (7, MapRect.Width + 5), read unchecked.
		MapClass & map = MapClass::Instance;
		int const index = map.MapRect.Width * 512 + 0xA07; // shl 0xB, +0x281C bytes
		CellClass * cell;
		if constexpr (Fixes::Enabled) {
			// FIX MainLoopCellBound: the executable reads the cell vector
			// past its capacity for a wide map (heap data, garbage C++
			// cannot reproduce); this takes such an index as no cell.
			cell = index >= 0 && index < map.Cells.Capacity ? map.Cells.Items[index] : nullptr; // 0x87F924
		} else {
			cell = map.Cells.Items[index];
		}
		if (cell != nullptr && (cell->ShroudCounter != 1 || (cell->AltFlags & 0x18) != 0)) { // +0x130, +0x12C
			ScenarioClass::Instance->Random.RandomRanged(0, 2); // 0x65C7E0 on +0x218; the answer dropped
		}
	}

	int elapsed = static_cast<int>(Platform_TimeGetTime() - session.ProcessTimer);
	if (elapsed > 1000) {
		elapsed = 1000;
	}
	session.ProcessTicks += elapsed; // +0x328
	++session.ProcessFrames;         // +0x32C
	Process_Events();                // 0x647260
	Planning::Queue_Taken_Packets();
	Game::CallBack();

	if (!PlayerWon && !PlayerLost && !RestartRequested && !ExitRequested) {
		++Unsorted::CurrentFrame; // 0xA8ED84
		if (ScenarioClass::InputUnlockFrame != 0 && ScenarioClass::InputUnlockFrame < Unsorted::CurrentFrame) { // 0xB07784
			ScenarioClass::UnlockUserInput(); // 0x684290
			ScenarioClass::InputUnlockFrame = 0;
		}
		Frame_Wait();                            // 0x55E160
		AbstractClass::RemoveAllInactive();      // 0x725C70
		Planning::Update();                      // 0x637270
		InMainLoop = false;
		return !Game::IsActive;
	}
	InMainLoop = false;
	return true;
}

// gamemd 0x55E160 Game::Frame_Wait() (?)
void Game::Frame_Wait()
{
	int left = FrameTimer.TimeLeft; // 0x887350
	if (FrameTimer.StartTime != -1) { // 0x887348
		int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
		left = elapsed < left ? left - elapsed : 0;
	}
	int ticks = FrameTimer.TimeLeft;
	FrameSlack += left; // 0xA8E314
	SessionClass const & session = SessionClass::Instance;
	if (session.GameMode != 0 && session.GameMode != 5) {
		for (;;) {
			if (Frame_Delay_Remaining() == 0) {
				break;
			}
			Game::CallBack(); // 0x48D080
			if (SpecialDialog == 0 && DSurface::IsFocused) { // 0xA8EDA0; 0xA8ED80 compared with 1
				unsigned key = 0;
				// The input runs while more than 10 ms are left.
				if (Frame_Delay_Remaining() >= 11) {
					int x = 0;
					int y = 0;
					DisplayClass::Instance.GetInputAndUpdate(key, x, y); // 0x4F4320 on the map object
					KeyboardProcess(key); // 0x55DEE0
					TacticalClass::Instance->Update(); // slot 23 (+0x5C)
					MapClass::Instance.Render();       // 0x4F4480
				} else {
					Platform::Sleep_For(0);
				}
				if (Frame_Delay_Remaining() == 0) {
					break;
				}
			}
			Platform::Sleep_For(0);
		}
	} else if (Library::Points && Library::Performance::Local()) {
		// LIBRARY Performance (Udo's Revenge): the rest of the tick's slot
		// on its clock.
		if (Library::Performance::Pending()) {
			Wait_Blit(); // 0x4A4830
			Library::Performance::Finish_Frame();
		}
	} else {
		bool wait = false;
		if (FrameTimer.StartTime == -1) {
			wait = ticks != 0;
		} else {
			int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
			if (elapsed < ticks) {
				ticks -= elapsed;
				wait = ticks != 0;
			}
		}
		if (wait) {
			Wait_Blit(); // 0x4A4830
			for (;;) {
				left = FrameTimer.TimeLeft;
				if (FrameTimer.StartTime != -1) {
					int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
					if (left <= elapsed) {
						break;
					}
					left -= elapsed;
				}
				if (left == 0) {
					break;
				}
				// The ticks (16 ms each) are slept as milliseconds.
				int sleep = FrameTimer.TimeLeft;
				if (FrameTimer.StartTime != -1) {
					int const elapsed = static_cast<int>(SystemTimer::GetTime()) - FrameTimer.StartTime;
					sleep = sleep <= elapsed ? 0 : sleep - elapsed;
				}
				Platform::Sleep_For(static_cast<unsigned>(sleep));
			}
		}
	}

	// The frame rate, once a second: a function-local countdown (guard bit
	// 1 of 0xABCD94; StartTime 0xABCD88, TimeLeft 0xABCD90, made started
	// with nothing left; its destructor 0x55E410 to atexit).
	static CDTimerClass second{static_cast<int>(SystemTimer::GetTime()), 0, 0};
	int secondLeft = second.TimeLeft;
	if (second.StartTime != -1) {
		int const elapsed = static_cast<int>(SystemTimer::GetTime()) - second.StartTime;
		if (secondLeft <= elapsed) {
			secondLeft = 0;
		} else {
			secondLeft -= elapsed;
		}
	}
	if (secondLeft != 0) {
		return;
	}
	unsigned & frames = FPSCounter::TotalFramesElapsed;  // 0xABCD48
	unsigned & seconds = FPSCounter::TotalTimeElapsed; // 0xABCD4C
	frames += FramesThisSecond; // 0xABCD48 += 0xABCD40
	++seconds;                  // 0xABCD4C
	FPSCounter::CurrentFrameRate = FramesThisSecond; // 0xABCD44
	FramesThisSecond = 0;
	if (frames > 0x7FFFFFFFu) {
		frames = 0;
		seconds = 0;
	}
	second.StartTime = static_cast<int>(SystemTimer::GetTime());
	second.TimeLeft = 60;
	// The Clock word (0xABCD8C) gets a stack word; left as it is here.
}
