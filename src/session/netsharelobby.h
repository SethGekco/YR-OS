#pragma once

class MPGameModeClass;
class PreviewClass;

// The lobby dialogs' small helpers and the public game options' send
// (wave 19a, network pass); the executable keeps them with the network
// dialogs' code (netdlg2.cpp). Named by behavior.
namespace NetShare {

// (?) The open lobby dialog: the first of the dialogs 0xC2, 0xC9, 0xBC and
// 0xBD that UI::FindDialog finds; null when none is open. Named by
// behavior.
void * Lobby_Dialog();

// (?) The mode's name shown (a __fastcall: the dialog in ECX, the mode in
// EDX): with a mode, the dialog's control 0x6EC is sent message 0x4B2
// (WM_USER + 0xB2, the game's set-text) with the mode's UIName
// (WideWstring::PeekBuffer, the non-const one); nothing without one.
// Named by behavior.
void Show_Mode_Name(void * dialog, MPGameModeClass * mode);

// (?) The map's description shown (the dialog in ECX): the dialog's
// control 0x5A8 is sent message 0x4B2 with the session's
// Config.MapDescription. Named by behavior.
void Show_Map_Description(void * dialog);

// (?) Map `index`'s description shown (the dialog in ECX, the index in
// EDX; 0x5E2F20, no caller reaches it): for an index within
// SessionClass::MultiMission whose entry is not null, control 0x5A8 (not
// checked for) is sent 0x4B2 with the entry's Description (+0x00).
// Named by behavior.
void Show_Mission_Description(void * dialog, int index);

// (?) A mode's slot 37 (MPGameModeClass::vt_entry_94) run: with dialog
// 0x6B on top, the mode its list (control 0x6EB) has selected (LB_GETCURSEL,
// then the entry's LB_GETITEMDATA as the mode); nothing when none is
// selected (LB_ERR) or the entry has no mode. With another dialog on top,
// the session's MPGameMode, when there is one. Named by behavior.
void Run_Mode_Slot_37();

// (?) The game's options sent to the other players (a __fastcall,
// `options` in ECX). Online (WOL::Chat set): the first 1,023 characters
// through the chat object's RequestPublicGameOptions (slot 15). Otherwise
// a global packet (0x1C7 bytes, zero but for its fields) of command 0x17:
// the session's Handle at +0x04, the options at +0x2F (400 bytes:
// strcpy in the original, see the .cpp), the session's PlayerColor at
// +0x1BF and Game::NetworkText's CRC (Game::Name_CRC) at +0x1C3; sent to
// each node but the first (NodeNameType::Array, its count read each
// round) at its address with an acknowledgement asked for
// (IPXManagerClass::Send_Global_Message), each send followed by
// Game::CallBack. Named by behavior.
void Send_Public_Game_Options(char const * options);

// (?) The random map's preview sent to the other players of a network
// game (0x5E7EB0, a thiscall on the preview; src/session/netsharepreview.cpp;
// nothing without a preview or with no other player): the scenario's
// map settings and the eight starts sent as public game options
// (Send_Public_Game_Options); on the internet (GameMode 4) with a
// firewall in the way (this machine's, or a player's NAT or different
// local and external addresses) "Z3" told to the chat object instead and
// nothing sent; otherwise every other player asked (command 0x19, the
// player's Handle) to get ready, the sends waited for (1,200 ticks), the
// players' ready answers (command 0x1A) waited for (1,800 ticks), and
// when all answered the preview made with 64 colours
// (PreviewClass::CreatePalettedPreview), LZO-packed (blocks of 0x2000)
// into Preview.bin after its size, and the file sent
// (Send_Remote_File). Named by behavior (ledger: PreviewClass::
// SendPreview).
void Send_Preview(PreviewClass * preview);

} // namespace NetShare
