// The connection dialogs the game runs while it plays
// (ipx/nullmodemdialogs.h), wave 20b.

#include "ipx/nullmodemdialogs.h"

#include "ipx/nullmodemclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

#include <cstring>

SerialSettingsType * NullModemDialogs::Settings = nullptr; // 0xAC1234
bool NullModemDialogs::Cancelled = false;                  // 0xAC1344

namespace {

char const SourceFile[] = "D:\\ra2mdpost\\NullDlg.CPP"; // 0x831E84

// The hello both sides send while they wait for each other (0xFA bytes,
// zero but for these). Field names by behavior.
#pragma pack(push, 1)
struct Hello
{
	int Command = 100;                // +0x00
	unsigned char Gap[0x14] = {};     // +0x04
	unsigned char Color = 0;          // +0x18  the sender's SessionClass::PlayerColor
	unsigned char Rest[0xE1] = {};    // +0x19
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

// pending 0x5F0690 NullModemDialogs::Dial_Modem(SerialSettingsType *, bool) (?)
bool NullModemDialogs::Dial_Modem(SerialSettingsType * settings, bool reconnect)
{
	return Pending::Call<bool>(0x5F0690, settings, reconnect);
}

// pending 0x5F0D60 NullModemDialogs::Answer_Modem(SerialSettingsType *, bool) (?)
bool NullModemDialogs::Answer_Modem(SerialSettingsType * settings, bool reconnect)
{
	return Pending::Call<bool>(0x5F0D60, settings, reconnect);
}
