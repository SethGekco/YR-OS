#pragma once

// The internet lobby's accept marks (wave 22w, WOL pass): the online
// code's own copies of NetShare's (session/netsharemarks.h), over Wstring
// instead of narrow text; and two small lobby helpers the lobby's option
// decoder (0x5E3D10) calls. Named by behavior.

class Wstring;

namespace WOL {

// (?) A player's accept mark (0x77EBA0, a __fastcall: `name` in ECX; this
// player's nickname, InitialValues::g_b73e40, when `name` is empty): 1
// when the name lower-cased and widened is the game's name
// (Game::NetworkText) lower-cased (the game is named after its host);
// else the mark (NodeNameType::unknown_int_77, +0x77) of the last node
// whose name narrowed and lower-cased equals it; -1 when no node has it.
// Named by behavior.
int Node_Mark(Wstring const & name);

// (?) A guest who has not accepted (Node_Mark of an empty name, not 1)
// asked to: the top dialog's accept button (control 0x59F) is sent 0x4DC
// (wParam 0, lParam 1) and GUI:HostGameStartJoiner goes to the chat output
// (colour -1, the text as the format; looked up for wonline.cpp line
// 0x7212). The button is looked up first either way. Named by behavior.
void Ask_Guest_To_Accept();

// (?) The top dialog's accept button (control 0x59F) sent 0x4DC with
// wParam 0 and lParam 0. Named by behavior.
void Clear_Accept_Button();

// (?) Whether the session's game is a quick match (0x77CF40): its kind
// (SessionClass::unknown_0C, 0xA8B244) 3, 1 or 2. The online pump tests
// the same in line. Named by behavior.
bool Is_Quick_Match();

// (?) Whether the session's game kind (SessionClass::unknown_0C,
// 0xA8B244) is 2 (0x77CF60), the kind the quick match screen gives the
// Lob_39_ prefix. No caller in the executable reaches it. Wave 26
// (w26b13); named by behavior.
bool Is_Game_Kind_2();

// (?) The session's game kind as one of three (0x77B280): 0 for kind 0 or
// 6, 2 for kind 3, 1 for any other. No caller in the executable reaches
// it. Wave 26 (w26b13); named by behavior.
char Game_Kind_Class();

// (?) No room for this player in the game channel (0x791AA0, a
// __fastcall: `dialog` in ECX): nothing without a dialog; else
// TXT_CHANNEL_FULL (TXT_OBSERVER_FULL in observer mode, Game::ObserverMode)
// shown in NetShare's message box (kind 0, the online pump as its service)
// and the channel left (IChat slot 9, RequestChannelLeave); when that
// fails (a negative answer) `dialog` closed with 2. Named by behavior.
void Leave_Full_Channel(void * dialog);

} // namespace WOL
