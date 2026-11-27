#pragma once

#include <cstdint>

// The random map generator's dialog (wave 23b, middle range): the dialog
// run (0x595BC0), its procedure (0x596300) and the map made for a tour
// match without it (0x595FB0). The settings live in MapSeedClass::
// Instance (mapseed/mapseedclass.h), whose members the procedure calls.

namespace RMG {

// (?) Whether the dialog's settings changed since the map was last drawn
// for them (0xABE2D8, a byte): MapSeedClass::Read_Dialog sets it for a
// control that changed and, when it is set, draws the map type's ranges
// again and clears it. Named by behavior.
extern bool SettingsChanged;
// (?) Whether generating counts as a change (0x82B030, a byte, 1 in the
// image): the dialog's start sets it; a file loaded clears it, so the
// next generate keeps the loaded settings (and sets it again). Named by
// behavior.
extern bool ChangeOnGenerate;
// (?) A word the dialog's start sets to -1 (0x82B02C, -1 in the image);
// nothing reads it.
extern int unknown_82B02C;

} // namespace RMG

// (?) The random map dialog run (0x595BC0; a __fastcall, `service` in
// ECX): the generator's rules read (MapSeedClass::ReadGeneratorRules),
// dialog 0x105 begun with Random_Map_Dialog_Proc; when there is one,
// `service` becomes the generator's idle call (RMG::IdleCallBack) and
// the settings' Callback, the answer word (0) its value (SetWindowLongA
// 8), 0x4A9 sent to it (wParam 0, lParam 1), the focus given, and until
// the answer is set or UI::Updated says so `service` (when not null) and
// Refresh_Dialog_Frame(false) run; the dialog ended. Then the idle call
// is Game::CallBack_False again and the Callback null; a preview with a
// picture is written to RandMap.img (Write_PCX_File, the temperate
// palette) and deleted, and the settings' copy (LastSettings) deleted.
// The answer: 1 done, 2 cancelled, 0 when the dialog did not come up.
// NetShare::Choose_Random_Map calls it. Named by behavior.
int Random_Map_Dialog(bool (*service)());

// (?) The map made for a World Domination Tour match (0x595FB0; a
// __fastcall, `dialog` in ECX, `service` in EDX): in an internet tour
// game (GameMode 4, unknown_0C 3) with a ladder territory (WOL::
// Ladder_Rules) NumPlayers becomes 4. The settings' hash (NetShare::
// Settings_Hash_Text) names the cache file "rmcache\<hash>.mmp"; when it
// exists its picture is read into Instance's preview (made when there is
// none): read, the picture is written to RandMap.img, the preview
// deleted and nothing more (the scenario loaded from the cache is the
// caller's); not read, the preview is deleted. Otherwise `service` is the
// generator's idle call and the settings' Callback, a Seed of -1 drawn
// (0 .. 0xFFFF), the map generated (Generate(true, dialog)), the preview
// drawn (and sent in an internet tour game), a copy of the settings made
// (LastSettings: a new MapSeedClass with the first 0x178 bytes of
// Instance's), the scenario's file name "RandomMap", the dialog frame
// refreshed; a preview with a picture is written to RandMap.img, the
// rmcache directory made when FindFirstFileA does not find it, RandMap.img
// copied to the cache file (over an old one) and the cache pruned
// (RMG::PruneMapCache); the preview and the copy deleted. Named by
// behavior.
void Generate_Random_Map(void * dialog, bool (*service)());

// (?) The random map dialog's procedure (0x596300, a __stdcall DLGPROC):
// UI::StandardWndProc's answer when it is not 0. Otherwise, with the
// answer word the dialog's value (GetWindowLongA 8):
//   WM_HSCROLL (0x114) from the players' slider (0x3EB): done (0x6C5) and
//     save (0x6C3) disabled, the settings read back (Read_Dialog), the
//     dialog invalidated.
//   WM_PAINT (0xF): the preview's start points drawn (unless control
//     0x468 skips drawing) when there is a preview; the progress screen
//     drawn when it has a window; validated.
//   WM_COMMAND (0x111): 0x621 randomize (Read_Dialog, Init_Dialog,
//     Randomize in line, Init_Dialog, the preview deleted, done and save
//     disabled, invalidated); 0x5C0 cancel (answer 2, 1); a list's
//     selection change (0x3EA, 0x405 .. 0x408 with notification 1): as the
//     slider; 0x620 generate (below); 0x6C2 load (Read_Dialog,
//     LoadOptionsClass::LoadDialog, on a load ChangeOnGenerate cleared
//     and 0x620 posted; the mouse shown until its count is 0; Init_Dialog);
//     0x6C3 save (Read_Dialog, SaveDialog with the description) and 0x6C4
//     delete (Read_Dialog, DeleteDialog), then load (0x6C2) and delete
//     enabled as HasLoadableFile says; 0x6C5 done (Read_Dialog; in an
//     Armageddon game Generate(false, dialog), else Generate(true, dialog)
//     when there is no preview picture yet; in an Armageddon game then
//     the scenario's file name "Random Map" and the scenario written to
//     "RandMap.Map" with its preview; answer 1, 1).
//     Generate: the mouse hidden; SettingsChanged set when
//     ChangeOnGenerate is (else cleared, and ChangeOnGenerate set);
//     Read_Dialog; the starts forgotten (the cells NoCell, the count 0,
//     the tiles and the tile box 0) and given to the scenario
//     (StartsToScenario's body, in line); the thirteen controls disabled;
//     the description TXT_RANDOM_MAP_DESCRIPTION's text again;
//     Generate(true, dialog); the preview drawn; the controls enabled; the
//     settings' copy made again (as Generate_Random_Map); the mouse shown;
//     InputManagerClass::DoSomething; WM_PAINT posted.
//   0x497 (the dialog's start): unknown_82B02C -1; generate (0x620)
//     enabled unless in an Armageddon game; a Seed of -1 drawn from the
//     scenario's generator (and SettingsChanged set); ChangeOnGenerate
//     set; Init_Dialog; load and delete enabled as HasLoadableFile says,
//     done and save disabled.
// Everything else 0. Named by behavior.
std::intptr_t Random_Map_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
