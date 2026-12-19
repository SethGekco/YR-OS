#pragma once

#include "platform/systemcall.h"
#include <cstdint>

class NullModemClass;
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

// (?) The number the modem dials (the call-waiting prefix and the phone
// book entry's number, written by the modem connection code 0x5EF5xx; the
// space up to Settings). Named by behavior.
extern char DialNumber[0x4C]; // 0xAC11E8

// (?) The modem's connect message ("CONNECT 28800", up to 0x4F
// characters), kept by the dial and the answer; "Connected" when the line
// came up without one. Named by behavior.
extern char ConnectText[0x50]; // 0xAC1288

// (?) The modem dialled (Dial_Modem) or the call answered (Answer_Modem)
// with `settings` (a __fastcall: `settings` in ECX, `reconnect` in DL),
// kept in Settings. Bit 0 of SessionClass::ModemFlags is cleared while
// the modem is talked to. The modem's lines are read
// (NullModemClass::Get_Modem_Status): with the carrier up a reconnection
// answers true at once (the flag set again); otherwise a line that is up
// is hung up first. The echo function (Echo) is set and the modem found
// (Detect_Modem); when it does not answer, its echo is marked and emptied
// and, at 14,400 or 28,800 baud only, the port opened again one speed up
// (19,200, 38,400; Settings' Baud changed), the modem hung up first
// unless a recording plays back in a modem game, the echo set and the
// modem looked for again. A modem not found shows TXT_UNABLE_FIND_MODEM
// (an OK box) and answers false. Then the call (Modem_Dial with
// DialNumber and Settings' DialMethod, or Modem_Answer) and its result:
// 0 true; otherwise a box naming it and false (see the definitions).
// After a dial with `reconnect` the sidebar is redrawn (RedrawSidebar(2))
// and the map drawn. At the end the echo is marked and emptied and the
// flag set again. Named by behavior.
bool Dial_Modem(SerialSettingsType * settings, bool reconnect);
bool Answer_Modem(SerialSettingsType * settings, bool reconnect);

// Wave 21a (lobby pass): NullModemClass's modem dialogs, converted here
// (MERGE: they are thiscall members of NullModemClass, 0xA8EA70 in every
// call; the class's file is another agent's). `modem` is the manager.

// (?) The modem found and set up (NullModemClass 0x5F1FA0) behind a status
// dialog (TXT_INITIALIZING_MODEM, no button): the port in failsafe mode
// (WinModemClass::Enter_Failsafe_Mode; false when it cannot be), echo on,
// quiet off, verbal answers on ("ATE1", "ATQ0", "ATV1"), unknown_1C and
// unknown_20 set, then "AT" must answer OK. The init string chosen
// (InitStringIndex; -1 sends an empty command) sent token by token
// (split at '|'); a token not answered OK asks (TXT_ERROR_NO_INIT:
// Ignore, Cancel) whether to go on without the rest. For a modem by name
// (Port 1) with a registry description (unknown_34): "AT" and its flow
// control, compression on or off, error control on or off strings, each
// answered by a box (Ignore, Cancel) when the answer is not OK or "0" -
// quirk kept: the compression and error control checks look at the flow
// control's answer (or the init string's), not their own. "ATS0=0" (no
// auto answer): not OK asks again (TXT_ERROR_NO_DISABLE). Cancel ends the
// dialog, leaves failsafe mode and answers false; otherwise the dialog is
// ended, failsafe mode left and "AT" decides. `reconnect` is not read.
bool Detect_Modem(NullModemClass & modem, SerialSettingsType * settings, bool reconnect);

// (?) `number` dialled (NullModemClass 0x5F2950) behind a status dialog
// (TXT_DIALING, or TXT_MODEM_CONNERR_REDIALING with `reconnect`; a
// TXT_CANCEL button setting Cancelled): the dial method set, the modem's
// talk read off, the number dialled and the abort function (Abort) set;
// then the modem's answers are read (up to unknown_24 ticks) until one
// starts "BUSY" (2), "NO C" (1, no carrier), "NO D" (4, no dial tone) or
// "ERRO" (3), or has "CON" in it (0, kept in ConnectText). The dialog
// closed, Cancel or the abort function's -1000: 6, a carriage return
// written. Time up: 5 and a carriage return - quirk kept: also when the
// last answer had decided. 3 when the dialog cannot be made. The abort
// function is cleared, Cancelled too, and the dialog ended.
int Modem_Dial(NullModemClass & modem, char const * number, int dialMethod, bool reconnect);

// (?) A call waited for and answered (NullModemClass 0x5F2CE0) behind a
// status dialog (TXT_WAITING_FOR_CALL, or TXT_MODEM_CONNERR_WAITING with
// `reconnect`; Cancel as for the dial). The abort function set; answers
// read 3,600 ticks at a time (the time restarted while no call came):
// "RING" turns the status to TXT_ANSWERING, writes "ATA" and a carriage
// return and gives the modem unknown_24 ticks; "CONNECT" anywhere answers
// 0 (ConnectText); "BUSY" 2, "NO C" 1, "ERRO" 3 with a TXT_ERROR_ERROR
// box. Time up after the ring: the carrier (the port's slot 3, bit 0x80)
// answers 0 with ConnectText "Connected", else a TXT_ERROR_TIMEOUT box and
// 5. Closed, cancelled or aborted: 6 and a carriage return written. 3 when
// the dialog cannot be made. Ends as the dial does.
int Modem_Answer(NullModemClass & modem, bool reconnect);

// (?) The modem's echo (0x5F1350, a __fastcall: the character in CL): kept
// in the game's manager's echo buffer (unknown_0C, its size unknown_10, its
// count unknown_14) while there is room for it and a terminating zero.
// Named by behavior.
void Echo(char character);

// (?) The abort function the dial and the answer give the port (0x5F33B0):
// the game's callback and the message pump run; a key waiting (the input
// manager's Check) is taken (DoSomething) and Escape sets Cancelled and
// answers -1000; otherwise -1000 while Cancelled is set, else 0. Named by
// behavior.
int Abort();

// (?) The connection dialog's three port buttons (0x653, 0x654, 0x655)
// enabled when the session's serial settings (SerialDefaults) name a port,
// an IRQ and a baud rate (Port not 0, IRQ and Baud not -1) and that port
// can be used (NullModemClass::Detect_Port answers 0); disabled otherwise
// (0x5EFF70, the dialog in ECX; wave 22a). Each only when the dialog has
// it. Named by behavior.
void Enable_Port_Buttons(void * dialog);

// ---- Wave 26 (w26a13). Named by behavior.

// (?) The connection dialog's procedure (0x5EFF00; dialog 0xEC, which
// Connection_Dialog begins with it): the standard procedure first
// (its answer when not 0). WM_COMMAND with a wParam (the whole word) of 2
// or 0x652 to 0x655 stores it in the int the dialog's window long 8
// points to (read whatever the wParam); message 0x497 enables the port
// buttons (Enable_Port_Buttons). Answers 0.
std::intptr_t OPENYR_CALLBACK Connection_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The port of `settings` (ECX) opened (0x5F0010, no caller reaches
// it): NullModemClass::Instance.Init with its Port, IRQ, ModemName and
// Baud, no parity, 8 bits, one stop bit. Whether Init answered nonzero.
bool Open_Port(SerialSettingsType const * settings);

// (?) The serial port object's abort function set to Abort (0x5F3400) or
// cleared (0x5F3420), Cancelled cleared either way (no caller reaches
// them; the dial and answer have them in line). WinModemClass::Instance
// is read unchecked.
void Set_Abort();
void Clear_Abort();

// ---- Wave 26 (w26c04). Named by behavior.

// (?) The modem and null-modem connection dialog (0x5EF4E0, no caller
// reaches it): dialog 0xEC (Connection_Dialog_Proc; none: 0) with its
// button word (-1 to start) in its window long 8, moved down to
// (DSurface::Hidden's height - 400) / 2 + 0x93 and focused. When the
// session's SerialDefaults name no port, IRQ or baud rate, or their port
// cannot be used (NullModemClass::Detect_Port), the settings come first
// (0x652). Then each round, the dialog frame refreshed until a button is
// pressed or UI::Updated is true; the dialog hidden (shown again, SW_SHOW,
// on every way that does not end it) and the game's window updated:
// - 0x652: the serial settings editor (SerialSettingsDialog::Run) on
//   SerialDefaults, the settings written (SessionClass::Write_Settings) on
//   OK, the port buttons enabled again (Enable_Port_Buttons).
// - 0x653: the phone book (PhoneBookDialogClass::Run); on OK the entry at
//   PhoneIndex (unchecked) gives the settings (SerialDefaults when its Port
//   is 0), the serial port object is made again and the port opened
//   (NullModemClass::Init, no parity, 8 bits, 1 stop bit; failing:
//   TXT_SELECT_SETTINGS). DialNumber is the call waiting prefix (the
//   entry's own string for index 3, else the session's WaitTexts) and the
//   entry's number; dialled (Dial_Modem): the session's link kind
//   (unknown_28F8) 2, GameMode 1 and the host's setup (ModemHost::Dialog):
//   1 when it began, else GameMode 0 and 0. Not dialled: the port's
//   priority changed (Change_Priority(0)) and the next round.
// - 0x654: the same with SerialDefaults, answering (Answer_Modem): link
//   kind 3 and the guest's setup (ModemGuest::Dialog).
// - 0x655: SerialDefaults' port opened (the port object kept). Over the
//   cable: the break set, "ATH\r" written, 120 system clock ticks waited,
//   the break cleared and DTR lowered; 80 ticks listened for the other
//   side's hello (command 100); heard: 30 ticks served and the other side
//   is the host. Else this side's hello (its stopwatch time at +0x92 and
//   a byte at +0x18, acknowledged) sent and 80 ticks waited for an answer,
//   then a status dialog (TXT_WAITING_CONNECT, Cancel) until it is
//   acknowledged; see Cable_Contact in the .cpp. This side the host: link
//   kind 0, GameMode 2 and ModemHost::Dialog; the other: link kind 1 and
//   ModemGuest::Dialog; either begun answers 2, else GameMode 0. A
//   loopback shows TXT_MODEM_OR_LOOPBACK. Not begun: Change_Priority(0)
//   and the next round.
// - Anything else (2, Cancel, or no button when UI::Updated ended the
//   wait): 0.
// The dialog is ended (UI::EndDialog) with any answer but -1.
int Connection_Dialog();

} // namespace NullModemDialogs
