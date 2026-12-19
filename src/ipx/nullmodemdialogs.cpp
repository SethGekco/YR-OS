// The connection dialogs the game runs while it plays
// (ipx/nullmodemdialogs.h), wave 20b.

#include "platform/systemcall.h"
#include "ipx/nullmodemdialogs.h"

#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/modemlobby.h"
#include "ipx/nullmodemclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/commbreak.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "serial/winmodemclass.h"
#include "session/phonebookdialog.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/serialsettingsdialog.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

#include <cctype>
#include <cstdio>
#include <cstring>

SerialSettingsType * NullModemDialogs::Settings = nullptr; // 0xAC1234
bool NullModemDialogs::Cancelled = false;                  // 0xAC1344
char NullModemDialogs::DialNumber[0x4C] = {};              // 0xAC11E8
char NullModemDialogs::ConnectText[0x50] = {};             // 0xAC1288

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\NullDlg.CPP"; // 0x831E84

// The hello both sides send while they wait for each other (0xFA bytes,
// zero but for these). Field names by behavior.
#pragma pack(push, 1)
struct Hello
{
	int Command = 100;                // +0x00
	unsigned char Gap[0x14] = {};     // +0x04
	unsigned char Color = 0;          // +0x18  the sender's SessionClass::PlayerColor (Connection_Dialog: see there)
	unsigned char Gap2[0x79] = {};    // +0x19
	int Time = 0;                     // +0x92  Connection_Dialog: the tick stopwatch when it was sent
	unsigned char Rest[0x64] = {};    // +0x96
};
#pragma pack(pop)
static_assert(sizeof(Hello) == 0xFA, "a hello is 0xFA bytes");

int Now()
{
	return TickStopwatch::Instance.Value(); // 0x887338, read in line
}

} // namespace

// gamemd 0x5F0120 NullModemDialogs::Reconnect() (?)
bool NullModemDialogs::Reconnect()
{
	switch (SessionClass::Instance.unknown_28F8) { // 0xA8DB30
	case 0:
	case 1:
		return Reconnect_Cable(); // 0x5F03B0
	case 2:
		if ((NullModemClass::Instance.Get_Modem_Status() & 0x80) != 0) { // 0xA8EA70; 0x5F3450
			return Reconnect_Cable();
		}
		return Dial_Modem(Settings, true); // 0x5F0690
	case 3:
		if ((NullModemClass::Instance.Get_Modem_Status() & 0x80) != 0) {
			return Reconnect_Cable();
		}
		return Answer_Modem(Settings, true); // 0x5F0D60
	default:
		return false;
	}
}

// gamemd 0x5F03B0 NullModemDialogs::Reconnect_Cable() (?)
bool NullModemDialogs::Reconnect_Cable()
{
	Cancelled = false; // 0xAC1344
	WideChar const * const button = StringTable::LoadString("TXT_CANCEL", nullptr, SourceFile, 0x1959); // 0x734E60
	WideChar const * const text = StringTable::LoadString("TXT_NULL_CONNERR_CHECK_CABLES", nullptr, SourceFile, 0x1959);
	void * const dialog = UI::BeginStatusDialog(text, button, &Cancelled); // 0x623230
	if (dialog == nullptr) {
		return false;
	}
	UI::FocusOnWindow(dialog); // 0x622800
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	SessionClass & session = SessionClass::Instance;   // 0xA8B238
	bool back = false;
	bool waiting = true;
	int sent = Now();  // the last hello's time
	int heard = sent;  // the last message's time
	do {
		if (UI::Updated() || Cancelled) { // 0x623120
			back = false;
			break;
		}
		modem.Service(); // 0x5F1C60
		if (static_cast<unsigned>(Now() - sent) > 0x1E) {
			sent = Now();
			Hello hello;
			hello.Color = static_cast<unsigned char>(session.PlayerColor); // 0xA8B394, +0x15C
			modem.Send_Message(&hello, sizeof hello, 0); // 0x5F1BF0
		}
		unsigned char reply[0xFC] = {};
		int length = 0;
		if (modem.Get_Message(reply, &length) > 0) { // 0x5F1C30
			heard = Now();
			int command = 0;
			std::memcpy(&command, reply, sizeof command);
			if (command == 100) {
				if (static_cast<int>(reply[0x18]) == session.PlayerColor) {
					// Its own hello come back: the box, and no link.
					WWMessageBox box(u" "); // 0x82083C
					box.Process(StringTable::LoadString("TXT_SYSTEM_NOT_RESPONDING", nullptr, SourceFile, 0x1982), // 0x5D3490
						StringTable::LoadString("TXT_OK", nullptr, SourceFile, 0x1982), nullptr, nullptr, false);
					back = false;
					break;
				}
				Hello hello;
				hello.Color = static_cast<unsigned char>(session.PlayerColor);
				modem.Send_Message(&hello, sizeof hello, 1);
				int const start = Now();
				sent = start;
				while (static_cast<unsigned>(Now() - start) < 0x3C) {
					modem.Service();
				}
				back = true;
				waiting = false;
			}
		}
		if (static_cast<unsigned>(Now() - heard) > 900) {
			back = false;
			break;
		}
	} while (waiting);
	UI::EndDialog(dialog); // 0x622720
	return back;
}

namespace {

char const ManagerFile[] = "D:\\ra2mdpost\\NullMgr.CPP"; // 0x832730

WideChar const * Dialog_Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, SourceFile, line); // 0x734E60
}

WideChar const * Manager_Text(char const * label, int line)
{
	return StringTable::LoadString(label, nullptr, ManagerFile, line);
}

// A box with an empty caption (u" ", 0x82083C) and one button, TXT_OK
// (loaded first, as the executable does).
void Ok_Box(char const * label, int line, bool manager)
{
	WideChar const * const ok = manager ? Manager_Text("TXT_OK", line) : Dialog_Text("TXT_OK", line);
	WideChar const * const text = manager ? Manager_Text(label, line) : Dialog_Text(label, line);
	WWMessageBox box(u" ");
	box.Process(text, ok, nullptr, nullptr, false); // 0x5D3490
}

// Detect_Modem's question: TXT_IGNORE or TXT_CANCEL (loaded in reverse);
// nonzero is Cancel.
int Ignore_Box(char const * label, int line)
{
	WideChar const * const cancel = Manager_Text("TXT_CANCEL", line);
	WideChar const * const ignore = Manager_Text("TXT_IGNORE", line);
	WideChar const * const text = Manager_Text(label, line);
	WWMessageBox box(u" ");
	return box.Process(text, ignore, cancel, nullptr, false);
}

// The serial port object's slot 7: `command`, a carriage return after it,
// the answer into `answer` (0x51 bytes).
int Command(char const * command, char * answer, int delay, int retries)
{
	return WinModemClass::Instance->Send_Command_To_Modem(command, '\r', answer, 0x51, delay, retries, -1); // 0xB72D20
}

// "AT" and a string of the modem's description (the executable copies it
// after "AT" into a zeroed buffer of 256 bytes with an unbounded strcpy in
// line, inline in Detect_Modem 0x5F1FA0; FIX NullModemATBound cuts a
// longer string there), 60 ticks, one try.
int Registry_Command(char const * text, char * answer)
{
	char command[0x100] = {'A', 'T'};
	if constexpr (Fixes::Enabled) {
		std::strncat(command, text, sizeof command - 3); // (FIX NullModemATBound, see Detect_Modem)
	} else {
		std::strcpy(command + 2, text); // unbounded, as the executable
	}
	return Command(command, answer, 0x3C, 1);
}

// "\r" (the 3-byte copy of 0x8327A0) written, its two bytes.
void Write_Return()
{
	if (WinModemClass::Instance != nullptr) {
		char const text[3] = {'\r', 0, 0};
		WinModemClass::Instance->Write_To_Serial_Port(text, 2); // 0x774C70
	}
}

// _strupr (0x7DCFC4) of the answer: the C locale's upper case.
void Upper(char * text)
{
	for (; *text != 0; ++text) {
		*text = static_cast<char>(std::toupper(static_cast<unsigned char>(*text)));
	}
}

// ConnectText cleared and given the answer (strncpy, 0x4F bytes).
void Keep_Connect(char const * answer)
{
	std::memset(NullModemDialogs::ConnectText, 0, sizeof NullModemDialogs::ConnectText);
	std::strncpy(NullModemDialogs::ConnectText, answer, 0x4F); // 0x7C91D0
}

} // namespace

// gamemd 0x5F1350 NullModemDialogs::Echo(char) (?)
void NullModemDialogs::Echo(char character)
{
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	if (modem.unknown_14 < modem.unknown_10 - 1) { // +0x14, +0x10
		modem.unknown_0C[modem.unknown_14] = character; // +0x0C
		modem.unknown_0C[modem.unknown_14 + 1] = 0;
		++modem.unknown_14;
	}
}

// gamemd 0x5F33B0 NullModemDialogs::Abort() (?)
int NullModemDialogs::Abort()
{
	Game::CallBack(); // 0x48D080
	Message_Pump();   // 0x5D4D50
	unsigned short const key = InputManagerClass::Instance->Check(); // 0x87F770, 0x54F000
	if (key != 0) {
		InputManagerClass::Instance->DoSomething(); // 0x54F720, as the executable calls it
		if (key == 0x1B) {
			Cancelled = true;
			return -1000;
		}
	}
	return Cancelled ? -1000 : 0;
}

// gamemd 0x5F1FA0 NullModemDialogs::Detect_Modem(NullModemClass&, SerialSettingsType*, bool) (?)
bool NullModemDialogs::Detect_Modem(NullModemClass & modem, SerialSettingsType * settings, bool reconnect)
{
	(void)reconnect;
	// FIX NullModemATBound: the executable copies the description's
	// strings after "AT" unbounded (Registry_Command, inline here; a longer
	// one runs past the 256 bytes on the stack); this cuts them at the
	// buffer's end.
	int ignored = 0; // the questions answered Ignore
	// The progress prints (0x4068E0, the answers' names from the table at
	// 0x8322C0) are compiled out.
	if (!WinModemClass::Instance->Enter_Failsafe_Mode()) { // 0x774670
		return false;
	}
	void * const dialog = UI::BeginStatusDialog(Manager_Text("TXT_INITIALIZING_MODEM", 0x46E), nullptr, nullptr); // 0x623230
	auto const abort = [dialog]() {
		if (dialog != nullptr) {
			UI::EndDialog(dialog); // 0x622720
		}
		WinModemClass::Instance->Leave_Failsafe_Mode(); // 0x7747C0
		return false;
	};
	if (dialog == nullptr) {
		return abort();
	}
	UI::FocusOnWindow(dialog); // 0x622800

	char answer[0x51];
	Command("ATE1", answer, 0x5A, 2);
	Command("ATQ0", answer, 0x5A, 2);
	Command("ATV1", answer, 0x5A, 2);
	modem.unknown_1C = 1; // +0x1C
	modem.unknown_20 = 1; // +0x20
	int result = Command("AT", answer, 0xB4, 2);
	if (result < 2) {
		return abort();
	}

	if (settings->InitStringIndex == -1) { // +0x10
		result = Command("", answer, 0x12C, 1); // the empty string at 0x889F64
	} else {
		// A copy of the init string (operator new, its length plus 2),
		// split at '|' (strtok, 0x7C9CC2).
		char const * const init = SessionClass::Instance.InitStrings.Items[settings->InitStringIndex]; // 0xA8DB50, unchecked
		char * const copy = static_cast<char *>(::operator new(std::strlen(init) + 2)); // 0x7C8E17
		std::strcpy(copy, init);
		for (char * token = std::strtok(copy, "|"); token != nullptr; token = std::strtok(nullptr, "|")) {
			result = Command(token, answer, 0x5A, 1);
			if (result < 2) {
				if (Ignore_Box("TXT_ERROR_NO_INIT", 0x4BF) != 0) {
					::operator delete(copy); // 0x7C8B3D
					return abort();
				}
				ignored = 1;
				break;
			}
		}
		::operator delete(copy);
	}

	ModemRegistryEntry const * const entry = modem.unknown_34; // +0x34
	if (settings->Port == 1 && entry != nullptr) { // +0x00
		// Quirk kept: only the flow control's command keeps its answer;
		// the compression and error control checks test `result`, the
		// flow control's answer or, without one, the init string's.
		if (entry->FlowControlHard != nullptr) { // +0x18
			result = Registry_Command(entry->FlowControlHard, answer);
			if (result != 2 && result != 3 && Ignore_Box("TXT_NO_FLOW_CONTROL_RESPONSE", 0x4DF) != 0) {
				return abort();
			}
		}
		char const * const compression = settings->Compression != 0 ? entry->CompressionOn : entry->CompressionOff; // +0x18; +0x10, +0x14
		if (compression != nullptr) {
			Registry_Command(compression, answer);
			bool const on = settings->Compression != 0;
			if (result != 2 && result != 3
				&& Ignore_Box(on ? "TXT_NO_COMP_ENABLE_RESPONSE" : "TXT_NO_COMP_DISABLE_RESPONSE", on ? 0x4F2 : 0x501) != 0) {
				return abort();
			}
		}
		char const * const correction = settings->ErrorCorrection != 0 ? entry->ErrorControlOn : entry->ErrorControlOff; // +0x1C; +0x08, +0x0C
		if (correction != nullptr) {
			Registry_Command(correction, answer);
			bool const on = settings->ErrorCorrection != 0;
			if (result != 2 && result != 3
				&& Ignore_Box(on ? "TXT_NO_EC_ENABLE_RESPONSE" : "TXT_NO_EC_DISABLE_RESPONSE", on ? 0x515 : 0x524) != 0) {
				return abort();
			}
		}
	}

	// Auto answer off.
	if (Command("ATS0=0", answer, 0x5A, 2) != 2) {
		if (Ignore_Box("TXT_ERROR_NO_DISABLE", 0x536) != 0) {
			return abort();
		}
		++ignored;
	}
	if (ignored >= 3) {
		// Unreachable: at most two questions are answered Ignore. Kept.
		Ok_Box("TXT_ERROR_TOO_MANY", 0x543, true);
		return abort();
	}
	UI::EndDialog(dialog);
	WinModemClass::Instance->Leave_Failsafe_Mode();
	return Command("AT", answer, 0x5A, 2) >= 2;
}

// gamemd 0x5F2950 NullModemDialogs::Modem_Dial(NullModemClass&, char const*, int, bool) (?)
int NullModemDialogs::Modem_Dial(NullModemClass & modem, char const * number, int dialMethod, bool reconnect)
{
	int result = 3;
	WideChar const * const text = reconnect ? Manager_Text("TXT_MODEM_CONNERR_REDIALING", 0x581)
		: Manager_Text("TXT_DIALING", 0x583);
	Cancelled = false; // 0xAC1344
	void * const dialog = UI::BeginStatusDialog(text, Manager_Text("TXT_CANCEL", 0x587), &Cancelled);
	if (dialog == nullptr) {
		return result;
	}
	UI::FocusOnWindow(dialog);
	char answer[0xF0];
	WinModemClass::Instance->Set_Modem_Dial_Type(dialMethod);               // slot 2
	WinModemClass::Instance->Get_Modem_Result(0x3C, answer, 0x51, -1);      // slot 5: the talk read off
	WinModemClass::Instance->Dial_Modem(number);                            // slot 6
	WinModemClass::Instance->Set_Abort_Function(&Abort);                    // slot 9, 0x5F33B0
	Cancelled = false;
	int ticks = modem.unknown_24; // +0x24
	bool waiting = true;
	for (;;) {
		if (UI::Updated() || Cancelled) { // 0x623120
			result = 6;
			Write_Return();
			break;
		}
		Refresh_Dialog_Frame(false); // 0x532100
		std::memset(answer, 0, sizeof answer);
		ticks = WinModemClass::Instance->Get_Modem_Result(ticks, answer, 0x51, 0xF); // slot 5
		if (ticks == -1000) {
			result = 6;
			Write_Return();
			break;
		}
		Upper(answer);
		if (std::strstr(answer, "CON") != nullptr) { // 0x7CA4B0
			Keep_Connect(answer);
			result = 0;
			waiting = false;
		} else if (std::strncmp(answer, "BUSY", 4) == 0) { // 0x7CA610
			result = 2;
			waiting = false;
		} else if (std::strncmp(answer, "NO C", 4) == 0) {
			result = 1;
			waiting = false;
		} else if (std::strncmp(answer, "NO D", 4) == 0) {
			result = 4;
			waiting = false;
		} else if (std::strncmp(answer, "ERRO", 4) == 0) {
			result = 3;
			waiting = false;
		}
		if (ticks <= 0) {
			// Quirk kept: time up overrides an answer that came with it.
			Write_Return();
			result = 5;
			break;
		}
		if (!waiting) {
			break;
		}
	}
	WinModemClass::Instance->Set_Abort_Function(nullptr);
	Cancelled = false;
	UI::EndDialog(dialog);
	return result;
}

// gamemd 0x5F2CE0 NullModemDialogs::Modem_Answer(NullModemClass&, bool) (?)
int NullModemDialogs::Modem_Answer(NullModemClass & modem, bool reconnect)
{
	int result = 3;
	WideChar const * const text = reconnect ? Manager_Text("TXT_MODEM_CONNERR_WAITING", 0x62C)
		: Manager_Text("TXT_WAITING_FOR_CALL", 0x62E);
	Cancelled = false;
	void * const dialog = UI::BeginStatusDialog(text, Manager_Text("TXT_CANCEL", 0x635), &Cancelled);
	if (dialog == nullptr) {
		return result;
	}
	UI::FocusOnWindow(dialog);
	WinModemClass::Instance->Set_Abort_Function(&Abort);
	Cancelled = false;
	int ticks = 0xE10;
	bool rang = false;
	bool waiting = true;
	char answer[0xF0];
	for (;;) {
		if (UI::Updated() || Cancelled) {
			result = 6;
			Write_Return();
			break;
		}
		Refresh_Dialog_Frame(false);
		std::memset(answer, 0, sizeof answer);
		ticks = WinModemClass::Instance->Get_Modem_Result(ticks, answer, 0x51, rang ? 0xF : -1);
		if (ticks == -1000) {
			result = 6;
			Write_Return();
			break;
		}
		Upper(answer);
		if (std::strncmp(answer, "RING", 4) == 0) {
			UI::SetDialogStatus(dialog, Manager_Text("TXT_ANSWERING", 0x66F)); // 0x623310
			WinModemClass::Instance->Write_To_Serial_Port("ATA\r", 4); // 0x83293C, its length
			rang = true;
			ticks = modem.unknown_24;
		} else if (std::strstr(answer, "CONNECT") != nullptr) {
			Keep_Connect(answer);
			result = 0;
			waiting = false;
		} else if (std::strncmp(answer, "BUSY", 4) == 0) {
			result = 2;
			waiting = false;
		} else if (std::strncmp(answer, "NO C", 4) == 0) {
			result = 1;
			waiting = false;
		} else if (std::strncmp(answer, "ERRO", 4) == 0) {
			result = 3;
			Ok_Box("TXT_ERROR_ERROR", 0x687, true);
			waiting = false;
		}
		if (ticks <= 0) {
			if (rang) {
				// Time up after the ring: the line decides, whatever
				// answer came last.
				if ((WinModemClass::Instance->Get_Modem_Status() & 0x80) != 0) { // slot 3
					std::sprintf(ConnectText, "%s", "Connected"); // 0x7C8EF4
					result = 0;
				} else {
					Ok_Box("TXT_ERROR_TIMEOUT", 0x697, true);
					result = 5;
				}
				break;
			}
			ticks = 0xE10;
		}
		if (!waiting) {
			break;
		}
	}
	WinModemClass::Instance->Set_Abort_Function(nullptr);
	Cancelled = false;
	UI::EndDialog(dialog);
	return result;
}

namespace {

// Dial_Modem's and Answer_Modem's start: the flag cleared, the settings
// kept, the line read. True (and the flag set) when a reconnection finds
// the carrier up; a line up otherwise is hung up.
bool Line_Up(SerialSettingsType * settings, bool reconnect)
{
	unsigned & flags = SessionClass::Instance.ModemFlags; // 0xA8DAB8
	flags &= ~1u;
	NullModemDialogs::Settings = settings; // 0xAC1234
	NullModemClass & modem = NullModemClass::Instance;
	unsigned const status = modem.Get_Modem_Status(); // 0x5F3450
	// The lines' prints (CTS, DSR, RING, RLSD) are compiled out.
	bool const carrier = (status & 0x80) != 0;
	if (reconnect && carrier) {
		flags |= 1;
		return true;
	}
	if (!reconnect && carrier) {
		modem.Hangup_Modem(); // 0x5F3170
		flags &= ~1u;
	}
	return false;
}

// The echo marked and emptied (0x5F3340 before them is a bare return).
void Echo_Done()
{
	NullModemClass & modem = NullModemClass::Instance;
	modem.Mark_Line_Ends();    // 0x5F3350
	modem.Clear_Echo_Buffer(); // 0x5F33A0
}

// The modem found, or found again one speed up; false after the box.
bool Find_Modem(SerialSettingsType * settings, bool reconnect, int line28800, int line14400, int lineOther)
{
	NullModemClass & modem = NullModemClass::Instance;
	modem.Setup_Modem_Echo(&NullModemDialogs::Echo); // 0x5F3320, 0x5F1350
	// The answer is tested as a byte; the -1 branch after it (a box
	// TXT_ERROR_IN_INITSTRING) can never be taken. Dropped.
	if (NullModemDialogs::Detect_Modem(modem, settings, reconnect)) { // 0x5F1FA0
		return true;
	}
	Echo_Done();
	int line = lineOther;
	if (settings->Baud == 14400 || settings->Baud == 28800) { // +0x08: 0x3840, 0x7080
		bool const slow = settings->Baud == 14400;
		settings->Baud = slow ? 19200 : 38400; // "Upshifting to ..."
		line = slow ? line14400 : line28800;
		if ((Unsorted::RecordingFlag & 2) == 0 && SessionClass::Instance.GameMode == 1) { // 0xA8D5F8; 0xA8B238
			modem.Hangup_Modem();
		}
		modem.Close_Port(); // 0x5F1B70
		modem.Init(settings->Port, settings->IRQ, settings->ModemName, settings->Baud, 0, 8, 1); // 0x5F16E0; +0x00, +0x04, +0x30
		modem.Setup_Modem_Echo(&NullModemDialogs::Echo);
		if (NullModemDialogs::Detect_Modem(modem, settings, reconnect)) {
			return true;
		}
		Echo_Done();
	}
	Ok_Box("TXT_UNABLE_FIND_MODEM", line, false);
	SessionClass::Instance.ModemFlags |= 1;
	return false;
}

} // namespace

// gamemd 0x5F0690 NullModemDialogs::Dial_Modem(SerialSettingsType *, bool) (?)
bool NullModemDialogs::Dial_Modem(SerialSettingsType * settings, bool reconnect)
{
	if (Line_Up(settings, reconnect)) {
		return true;
	}
	if (!Find_Modem(settings, reconnect, 0x1A1D, 0x1A08, 0x1A24)) {
		return false;
	}
	int const answer = Modem_Dial(NullModemClass::Instance, DialNumber, settings->DialMethod, reconnect); // 0x5F2950; 0xAC11E8, +0x0C
	if (reconnect) {
		MapClass::Instance.RedrawSidebar(2); // 0x4F42F0 on 0x87F7E8
		MapClass::Instance.Render();         // 0x4F4480
	}
	bool connected = false;
	switch (answer) {
	case 0:
		connected = true;
		break;
	case 1:
		Ok_Box("TXT_NO_CARRIER", 0x1A66, false);
		break;
	case 2:
		Ok_Box("TXT_LINE_BUSY", 0x1A6C, false);
		break;
	case 3:
		Ok_Box("TXT_NUMBER_INVALID", 0x1A72, false);
		break;
	case 4:
		Ok_Box("TXT_NO_DIAL_TONE", 0x1A7E, false);
		break;
	case 5:
		Ok_Box("TXT_ERROR_TIMEOUT", 0x1A78, false);
		break;
	case 6:
		NullModemClass::Instance.Hangup_Modem();
		SessionClass::Instance.ModemFlags &= ~1u;
		Ok_Box("TXT_DIALING_CANCELED", 0x1A86, false);
		break;
	default:
		break;
	}
	Echo_Done();
	SessionClass::Instance.ModemFlags |= 1;
	return connected;
}

// gamemd 0x5F0D60 NullModemDialogs::Answer_Modem(SerialSettingsType *, bool) (?)
bool NullModemDialogs::Answer_Modem(SerialSettingsType * settings, bool reconnect)
{
	if (Line_Up(settings, reconnect)) {
		return true;
	}
	if (!Find_Modem(settings, reconnect, 0x1AFC, 0x1AE7, 0x1B03)) {
		return false;
	}
	bool connected = false;
	switch (Modem_Answer(NullModemClass::Instance, reconnect)) { // 0x5F2CE0
	case 0:
		connected = true;
		break;
	case 1:
		Ok_Box("TXT_NO_CARRIER", 0x1B1D, false);
		break;
	case 3:
		Ok_Box("TXT_NUMBER_INVALID", 0x1B23, false);
		break;
	case 5:
		Ok_Box("TXT_ERROR_TIMEOUT", 0x1B29, false);
		break;
	case 6:
		// No hang up here, unlike the dial.
		Ok_Box("TXT_ANSWERING_CANCELED", 0x1B2F, false);
		break;
	default:
		// 2 and 4 (and anything else): false without a box.
		break;
	}
	Echo_Done();
	SessionClass::Instance.ModemFlags |= 1;
	return connected;
}

// gamemd 0x5EFF70 NullModemDialogs::Enable_Port_Buttons(void *) (?)
void NullModemDialogs::Enable_Port_Buttons(void * dialog)
{
	SerialSettingsType & settings = SessionClass::Instance.SerialDefaults; // +0x2888, 0xA8DAC0
	bool enable = false;
	if (settings.Port != 0 && settings.IRQ != -1 && settings.Baud != -1) {
		enable = NullModemClass::Instance.Detect_Port(&settings) == 0; // 0xA8EA70; 0x5F19E0
	}
	for (int id = 0x653; id <= 0x655; ++id) {
		if (void * const button = Platform::Get_Dialog_Item(dialog, id)) { // GetDlgItem 0x7E14A8
			Platform::Enable_Window(button, enable ? 1 : 0);              // EnableWindow 0x7E14A0
		}
	}
}

// ---- Wave 26 (w26a13).

// gamemd 0x5EFF00 NullModemDialogs::Connection_Dialog_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK NullModemDialogs::Connection_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam)
{
	if (std::intptr_t const handled = UI::StandardWndProc(dialog, message, wParam, lParam)) { // 0x622B50
		return handled;
	}
	if (message == 0x111) { // WM_COMMAND
		int * const answer = reinterpret_cast<int *>(Platform::Get_Window_Long(dialog, 8)); // 0x7E1474
		// The whole wParam compared, unsigned: no notification code.
		if (wParam == 2 || (wParam > 0x651 && wParam <= 0x655)) {
			*answer = static_cast<int>(wParam);
		}
	} else if (message == 0x497) {
		Enable_Port_Buttons(dialog); // 0x5EFF70
	}
	return 0;
}

// gamemd 0x5F0010 NullModemDialogs::Open_Port(SerialSettingsType const *) (?)
bool NullModemDialogs::Open_Port(SerialSettingsType const * settings)
{
	return NullModemClass::Instance.Init(settings->Port, settings->IRQ, settings->ModemName, settings->Baud,
		0, 8, 1) != 0; // 0xA8EA70; 0x5F16E0; +0x00, +0x04, +0x30, +0x08
}

// gamemd 0x5F3400 NullModemDialogs::Set_Abort() (?)
void NullModemDialogs::Set_Abort()
{
	WinModemClass::Instance->Set_Abort_Function(&Abort); // 0xB72D20; slot 9, 0x5F33B0
	Cancelled = false;                                   // 0xAC1344
}

// gamemd 0x5F3420 NullModemDialogs::Clear_Abort() (?)
void NullModemDialogs::Clear_Abort()
{
	WinModemClass::Instance->Set_Abort_Function(nullptr); // slot 9
	Cancelled = false;
}

// ---- Wave 26 (w26c04): the connection dialog.

namespace {

char const * Template(unsigned id)
{
	return reinterpret_cast<char const *>(static_cast<std::uintptr_t>(id));
}

int Command_Of(unsigned char const * message)
{
	int command = 0;
	std::memcpy(&command, message, sizeof command);
	return command;
}

int Time_Of(unsigned char const * message)
{
	int time = 0;
	std::memcpy(&time, message + 0x92, sizeof time);
	return time;
}

// The serial port object made again: the old one deleted (slot 0 with 1)
// and a new one (operator new, 0x2088 bytes; 0x774120).
void Renew_Port()
{
	delete WinModemClass::Instance; // 0xB72D20, when there is one
	// Modelling: the executable's null check after operator new (a failed
	// allocation) is left out: C++ new throws.
	WinModemClass::Instance = new WinModemClass;
}

// The serving of `ticks` ticks of the stopwatch (from now).
void Serve_For(NullModemClass & modem, int ticks)
{
	int const start = Now();
	while (static_cast<unsigned>(Now() - start) < static_cast<unsigned>(ticks)) {
		modem.Service(); // 0x5F1C60
	}
}

// Who was heard first over the cable (button 0x655 once the port is open):
// 0 nobody (or not a hello, or given up), 1 this side is the host, 2 the
// other side is, 3 a hello like this side's own (a loopback). See
// Connection_Dialog.
int Cable_Contact(NullModemClass & modem)
{
	int contact = 0;
	bool waiting = true;
	Platform::Set_Comm_Break(WinModemClass::Instance->Get_Port_Handle()); // SetCommBreak 0x7E1118; 0x7754C0
	WinModemClass::Instance->Write_To_Serial_Port("ATH\r", 4); // 0x774C70; 0x831E68 and its strlen
	// A countdown of 120 system clock ticks (a CDTimerClass on
	// SystemTimer, assigned from a fresh one, its time left read in line)
	// waited out. The clock is read once more before, for the timer the
	// fresh one replaces. Quirk kept: a start reading of -1 never ends.
	static_cast<void>(SystemTimer::GetTime()); // 0x6C8C40
	int const started = static_cast<int>(SystemTimer::GetTime());
	while (true) {
		int left = 0x78;
		if (started != -1) {
			int const passed = static_cast<int>(SystemTimer::GetTime()) - started;
			if (passed >= 0x78) {
				break;
			}
			left = 0x78 - passed;
		}
		if (left == 0) {
			break;
		}
	}
	Platform::Clear_Comm_Break(WinModemClass::Instance->Get_Port_Handle()); // ClearCommBreak 0x7E1114
	Platform::Comm->Escape(WinModemClass::Instance->Get_Port_Handle(), 6); // EscapeCommFunction 0x7E1110; CLRDTR

	unsigned char reply[0xFC] = {}; // the executable's is not cleared; only read once filled
	int length = 0;
	// The other side's hello listened for, 80 ticks (the stopwatch read in
	// line).
	int const listening = Now();
	while (static_cast<unsigned>(Now() - listening) < 0x50) {
		modem.Service();
		if (modem.Get_Message(reply, &length) > 0 && Command_Of(reply) == 100) { // 0x5F1C30
			Serve_For(modem, 0x1E);
			waiting = false;
			contact = 2;
			break;
		}
	}
	Hello hello; // zeroed (rep stos of 0xFA bytes); command 100 when sent
	if (!waiting) {
		return contact;
	}
	hello.Time = Now(); // 0x5F1390
	// Quirk kept: the byte is the low byte of an address on the
	// executable's stack (esp+0x444; constant within a run, the same on
	// two machines that got here the same way), not a colour. Here the
	// address of a local of this frame.
	unsigned char stackMark = 0;
	hello.Color = static_cast<unsigned char>(reinterpret_cast<std::uintptr_t>(&stackMark));
	modem.Send_Message(&hello, sizeof hello, 1); // 0x5F1BF0, acknowledged
	// Its answer waited for, 80 ticks: a later hello (or as late with a
	// greater byte) makes the other side the host, one just like it a
	// loopback; an earlier one (or a smaller byte) goes on to the wait.
	int const sent = Now();
	while (static_cast<unsigned>(Now() - sent) < 0x50) {
		modem.Service();
		if (modem.Get_Message(reply, &length) > 0 && Command_Of(reply) == 100) {
			Serve_For(modem, 0x1E);
			int const theirs = Time_Of(reply); // +0x92
			if (theirs > hello.Time) {
				return 2;
			}
			if (theirs == hello.Time) {
				if (reply[0x18] > hello.Color) { // unsigned
					return 2;
				}
				if (reply[0x18] == hello.Color) {
					return 3;
				}
			}
			break;
		}
	}
	// Then behind a status dialog (TXT_WAITING_CONNECT, a TXT_CANCEL
	// button setting Cancelled), until the hello is acknowledged: then
	// nothing heard makes this side the host, anything but a hello ends
	// it, a hello decides as above (after 30 ticks served; an earlier one
	// keeps waiting, the time restarted). Closed, cancelled or 3,600 ticks
	// without a hello: nobody.
	NullModemDialogs::Cancelled = false; // 0xAC1344
	WideChar const * const button = Dialog_Text("TXT_CANCEL", 0x1895);
	WideChar const * const text = Dialog_Text("TXT_WAITING_CONNECT", 0x1895);
	void * const status = UI::BeginStatusDialog(text, button, &NullModemDialogs::Cancelled); // 0x623230
	if (status == nullptr) {
		return contact;
	}
	UI::FocusOnWindow(status); // 0x622800
	int start = Now();
	do {
		if (UI::Updated() || NullModemDialogs::Cancelled) { // 0x623120
			contact = 0;
			break;
		}
		Refresh_Dialog_Frame(false); // 0x532100
		modem.Service();
		if (modem.Num_Send() == 0) { // 0x5F1EA0
			if (modem.Get_Message(reply, &length) <= 0) {
				contact = 1;
				waiting = false;
			} else if (Command_Of(reply) != 100) {
				contact = 0;
				waiting = false;
			} else {
				start = Now();
				while (static_cast<unsigned>(Now() - start) < 0x1E) {
					modem.Service();
				}
				int const theirs = Time_Of(reply);
				if (theirs > hello.Time) {
					waiting = false;
					contact = 2;
				} else if (theirs == hello.Time) {
					if (reply[0x18] > hello.Color) {
						waiting = false;
						contact = 2;
					} else if (reply[0x18] == hello.Color) {
						waiting = false;
						contact = 3;
					}
				}
			}
		}
		if (static_cast<unsigned>(Now() - start) > 0xE10) {
			contact = 0;
			break;
		}
	} while (waiting);
	UI::EndDialog(status); // 0x622720
	return contact;
}

} // namespace

// gamemd 0x5EF4E0 NullModemDialogs::Connection_Dialog() (?)
int NullModemDialogs::Connection_Dialog()
{
	int command = -1; // the button the procedure keeps
	int result = -1;
	void * const dialog = UI::BeginDialog(Template(0xEC), &Connection_Dialog_Proc, 0); // 0x622650; 0x5EFF00
	if (dialog == nullptr) {
		return 0;
	}
	Platform::Set_Window_Long(dialog, 8, reinterpret_cast<std::intptr_t>(&command)); // 0x7E1470
	UI::MoveDialog(dialog, -1, (DSurface::Hidden->GetHeight() - 400) / 2 + 0x93); // 0x623170; 0x88730C slot 32
	UI::FocusOnWindow(dialog); // 0x622800
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	NullModemClass & modem = NullModemClass::Instance; // 0xA8EA70
	SerialSettingsType & defaults = session.SerialDefaults; // +0x2888, 0xA8DAC0
	if (defaults.Port == 0 || defaults.IRQ == -1 || defaults.Baud == -1 || modem.Detect_Port(&defaults) != 0) { // 0x5F19E0
		command = 0x652; // the settings first
	}
	do {
		while (command < 0 && !UI::Updated()) {
			Refresh_Dialog_Frame(false);
		}
		switch (command) { // the table at 0x5EFEE4
		case 0x652: { // the serial settings
			Platform::Show_Window(dialog, 0); // 0x7E1498; SW_HIDE
			Platform::Update_Window(Game::hWnd); // 0x7E146C; 0xB73550
			SerialSettingsDialog editor; // on the stack, not constructed
			if (editor.Run(&defaults)) { // 0x6956D0
				session.Write_Settings(); // 0x6990A0
			}
			Enable_Port_Buttons(dialog); // 0x5EFF70
			Platform::Show_Window(dialog, 5); // SW_SHOW
			break;
		}
		case 0x653: { // dial a number of the phone book
			Platform::Show_Window(dialog, 0);
			Platform::Update_Window(Game::hWnd);
			PhoneBookDialogClass book; // on the stack, not constructed
			if (book.Run()) { // 0x630B90
				// Quirk kept: the entry is read at PhoneIndex unchecked.
				PhoneEntryType * const entry = session.PhoneBook.Items[session.PhoneIndex]; // 0xA8DB38, 0xA8DABC
				SerialSettingsType * settings = &entry->Settings;
				if (settings->Port == 0) {
					settings = &defaults; // an entry without its own port
				}
				Renew_Port();
				if (modem.Init(settings->Port, settings->IRQ, settings->ModemName, settings->Baud, 0, 8, 1) != 0) { // 0x5F16E0
					// The call waiting prefix, then the entry's number (both
					// unbounded, as the executable: past DialNumber lies
					// Settings, 0xAC1234).
					if constexpr (Fixes::Enabled) {
						// FIX NullModemDialNumberBound: the executable copies the
						// prefix and the number into DialNumber unbounded; this
						// cuts them at its end.
						char prefix[0x4C] = {};
						if (settings->CallWaitStringIndex == 3) {
							std::strncpy(prefix, settings->CallWaitString, sizeof prefix - 1);
						} else {
							WideToCharString(prefix, session.WaitTexts.Items[settings->CallWaitStringIndex], static_cast<int>(sizeof prefix) - 1);
						}
						std::snprintf(DialNumber, sizeof DialNumber, "%s%s", prefix, session.PhoneBook.Items[session.PhoneIndex]->Number);
					} else {
						if (settings->CallWaitStringIndex == 3) { // +0x14: the entry's own string
							std::strcpy(DialNumber, settings->CallWaitString); // +0x20
						} else {
							WideToCharString(DialNumber, session.WaitTexts.Items[settings->CallWaitStringIndex], -1); // 0x735090; 0xA8DB68
						}
						std::strcat(DialNumber, session.PhoneBook.Items[session.PhoneIndex]->Number); // +0x9A, read again
					}
					if (Dial_Modem(settings, false)) { // 0x5F0690
						session.unknown_28F8 = 2; // 0xA8DB30
						session.GameMode = 1;     // the modem
						ModemHost host; // on the stack, not constructed
						if (host.Dialog()) { // 0x5B77E0
							result = 1;
							break;
						}
						session.GameMode = 0;
						result = 0;
					}
					modem.Change_Priority(0); // 0x5F3440
					Platform::Show_Window(dialog, 5);
					break;
				}
				Ok_Box("TXT_SELECT_SETTINGS", 0x16A6, false);
			}
			Platform::Show_Window(dialog, 5);
			break;
		}
		case 0x654: { // answer a call
			Platform::Show_Window(dialog, 0);
			Platform::Update_Window(Game::hWnd);
			Renew_Port();
			if (modem.Init(defaults.Port, defaults.IRQ, defaults.ModemName, defaults.Baud, 0, 8, 1) == 0) {
				Ok_Box("TXT_SELECT_SETTINGS", 0x16C9, false);
				Platform::Show_Window(dialog, 5);
				break;
			}
			if (Answer_Modem(&defaults, false)) { // 0x5F0D60
				session.unknown_28F8 = 3;
				session.GameMode = 1;
				ModemGuest guest; // on the stack, not constructed
				if (guest.Dialog()) { // 0x5B49B0
					result = 1;
					break;
				}
				session.GameMode = 0;
				result = 0;
			}
			modem.Change_Priority(0);
			Platform::Show_Window(dialog, 5);
			break;
		}
		case 0x655: { // the null-modem cable
			Platform::Show_Window(dialog, 0);
			Platform::Update_Window(Game::hWnd);
			// The port object is not made again here.
			if (modem.Init(defaults.Port, defaults.IRQ, defaults.ModemName, defaults.Baud, 0, 8, 1) == 0) {
				Ok_Box("TXT_SELECT_SETTINGS", 0x16F5, false);
				Platform::Show_Window(dialog, 5);
				break;
			}
			switch (Cable_Contact(modem)) {
			case 1: { // this side the host
				session.unknown_28F8 = 0;
				session.GameMode = 2; // the null modem
				ModemHost host;
				if (host.Dialog()) {
					result = 2;
				} else {
					session.GameMode = 0;
				}
				break;
			}
			case 2: { // the other side the host
				session.unknown_28F8 = 1;
				session.GameMode = 2;
				ModemGuest guest;
				if (guest.Dialog()) {
					result = 2;
				} else {
					session.GameMode = 0;
				}
				break;
			}
			case 3:
				Ok_Box("TXT_MODEM_OR_LOOPBACK", 0x16EC, false);
				break;
			default:
				break;
			}
			if (result == -1) {
				modem.Change_Priority(0);
				Platform::Show_Window(dialog, 5);
			}
			break;
		}
		default: // 2 (Cancel), or the dialog closed while no button was pressed
			result = 0;
			break;
		}
		command = -1;
	} while (result == -1);
	UI::EndDialog(dialog); // 0x622720
	return result;
}
