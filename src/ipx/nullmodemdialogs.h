#pragma once

struct SerialSettingsType;

// The null-modem and modem connection's dialogs the game runs while it
// plays (the executable's NullDlg.CPP, by the path its strings name; wave
// 20b, middle range). Named by behavior.
namespace NullModemDialogs {

// (?) The settings the modem was last dialled or answered with (Dial_Modem
// and Answer_Modem keep their argument here). Named by behavior.
extern SerialSettingsType * Settings; // 0xAC1234

// (?) Set when the reconnection dialog's Cancel is pressed
// (UI::BeginStatusDialog's flag). Named by behavior.
extern bool Cancelled; // 0xAC1344

// (?) The link brought back after it was lost, by the session's link kind
// (SessionClass +0x28F8): 0 and 1 (a cable) through Reconnect_Cable; 2
// and 3 (a modem that dialled, or answered) through Reconnect_Cable too
// while the modem's status has bit 0x80 (the carrier), otherwise by
// dialling (Dial_Modem) or answering (Answer_Modem) again with Settings,
// `reconnect` set; any other kind false. Whether the link is back.
// NetQueue::Can_Continue (0x64B410) calls it.
bool Reconnect();

// (?) The other computer waited for over the cable behind a status dialog
// (TXT_NULL_CONNERR_CHECK_CABLES with a TXT_CANCEL button): Cancelled
// cleared; then, while the dialog is not closed (UI::Updated) or
// cancelled, the connection is serviced, every 31 ticks of the stopwatch
// a hello (command 100, the player's colour at +0x18, 0xFA bytes) sent,
// and each message received counts as heard: a hello carrying the
// player's own colour shows TXT_SYSTEM_NOT_RESPONDING (button TXT_OK, an
// empty caption) and fails; any other hello is answered with the same
// hello, acknowledged this time, the connection serviced 60 more ticks,
// and the link is back. Nothing heard for 900 ticks fails too. The status
// dialog is ended either way. False when it could not be made.
bool Reconnect_Cable();

// (?) The modem dialled (0x5F0690, 1,706 bytes) or the call answered
// (0x5F0D60, 1,480 bytes) with `settings`, kept in Settings; `reconnect`
// asks to keep a line that is up. Pending (a __fastcall: `settings` in
// ECX, `reconnect` in DL). Named by behavior.
bool Dial_Modem(SerialSettingsType * settings, bool reconnect);
bool Answer_Modem(SerialSettingsType * settings, bool reconnect);

} // namespace NullModemDialogs
