#pragma once

// The lobby's marks of its players (wave 19a, network pass); the
// executable keeps them with the network dialogs' code (netdlg2.cpp, by
// the path its text lookups name). Named by behavior.
namespace NetShare {

// (?) A player's mark (a __fastcall, `name` in ECX; the session's Handle
// when null): 1 when `name` widened (CharToWideRing) is Game::NetworkText
// (wcscmp: the game is named after its host); else the mark
// (NodeNameType::unknown_int_77) of the last node whose name narrowed
// (WideToCharRing) equals `name` without case (_stricmp); -1 when no node
// has it. Named by behavior.
int Node_Mark(char const * name);

// (?) A guest who has not accepted (this computer's mark, Node_Mark of
// the Handle, not 1) asked to: the top dialog's accept button (control
// 0x59F, STT:GuestButtonAccept) is sent message 0x4DC (wParam 0, lParam
// 1) and the text GUI:HostGameStartJoiner goes to the chat output
// (Print_To_Chat_Output, colour -1, the text as the format). Named
// by behavior.
void Ask_Guest_To_Accept();

// (?) The top dialog's accept button (control 0x59F) sent message 0x4DC
// with wParam 0 and lParam 0 (Ask_Guest_To_Accept's with 1). Wave 20a.
// Named by behavior.
void Clear_Accept_Button();

} // namespace NetShare
