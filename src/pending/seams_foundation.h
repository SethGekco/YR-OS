#pragma once

// Not game functions: the forwarding seams of the foundation pass (wave
// 13a; AGENTS.md, runtime/pending.h).
//
// A callee that belongs to another agent's class and was not converted yet
// was reached through a free function here: Seam::Class_Method(self,
// args...) whose whole body was Pending::Call<R>(0xADDRESS, self, args...).
// The call aborted unless a test had installed a handler of that exact
// signature (a reference parameter travelled as a pointer). When the owner
// converted the function, the forwarder's callers called the real member
// and the forwarder went.
//
// No forwarder is open here: every callee is converted (the ledger lists no
// pending seams).

#include "runtime/structures.h"

class MPScore;
class ScenarioClass;
class Surface;

namespace Seam {

// (0x4BA770 DSurface::Create_Primary was a seam here; converted in wave
// 17a, graphics/surface.cpp; Game::ChangeVideoMode calls it.)

// (0x6D03A0 TabClass::sub_6D03A0 was a seam here; converted in wave 16a
// as TabClass::Init_IO, sidebar/sidebarclass.h; its caller
// Game::ChangeVideoMode, 0x560BF0, calls it.)

// (0x608070 OwnerDraw::FadeDialog was a seam here; converted in wave 17a
// by the shell pass, ui/ownerdrawdrawmode.cpp; UI::EndDialog and
// UI::CloseDialog call it.)

// (0x67E440 ScenarioClass::LoadGame was a seam here; converted in wave
// 16b, LoadOptionsClass::LoadMission calls it.)

// (0x67CEF0 ScenarioClass::SaveGame was a seam here; converted in wave
// 16a, LoadOptionsClass::SaveMission calls it.)

// (0x69B560 GameOptionsType::Save was a seam here; converted in wave 16b,
// session/sessionclass.h; Game::Save_All calls it.)

// (0x5410F0 IPXManagerClass::Send_Global_Message was a seam here this
// wave; converted by the network pass, BeaconManagerClass::PlaceBeacon
// calls it.)

// (0x75E950 WaveClass::WaveClass(CoordStruct const &, CoordStruct const &,
// TechnoClass *, WaveType, AbstractClass *) was a seam here; converted in
// wave 13b, its caller TechnoClass::Fire (0x6FDD50) makes the wave with
// GameNew.)

// The scenario's end (0x685670 Do_Win, 0x685DC0 Do_Lose; wave 23a,
// scenario/scenarioend.cpp): its callees outside any class this pass
// declared had forwarders here; all are converted and called directly.

// The network game's leaving (0x648350) is converted in wave 23b:
// NetQueue::Wait_To_Exit_Game (event/exitwait.h).

// The credits (0x4C3E30): closed in wave 24a; ::Show_Who_Was_Responsible
// (ego/credits.h) is called directly.

// (?) The campaign's map selection (0x5ADD10, a thiscall on the
// scenario): the next mission's name, null when none was had (a message
// box then said so). Named by behavior. Converted in wave 23b
// (MapSelect::Map_Selection, shell/mapselect.h): a plain call now.
char const * Map_Selection(ScenarioClass * scenario);

// (?) The next mission `name` taken without the map selection (0x5ADE20,
// a __fastcall: the scenario in ECX, the name in EDX): the name, or null
// (a message box said so). Named by behavior. Converted in wave 23b
// (MapSelect::Next_Mission, shell/mapselect.h): a plain call now.
char const * Next_Mission(ScenarioClass * scenario, char const * name);

// (?) The multiplayer score screen (0x5C9720, a thiscall on the object
// the constructor 0x5C9700 makes on the caller's stack). Named by
// behavior. Converted in wave 23b (MPScore::Presentation,
// mpgamemode/mpscore.h, static): a plain call now.
void MPScore_Presentation(MPScore * score);

// The campaign score screen (0x6C8E80) is converted (wave 24a,
// ScoreClass::Presentation, score/scoreclass.h): no longer a seam.

// The start-up (0x52BA60 Game::Init_Game; wave 23a, game/initgame.cpp).

// (?) The dialog frame's art loaded (0x72AA40; OwnerDraw, the dialogs
// pass's): ten frame shapes (FileSystem::LoadWholeFileEx), three
// palettes and their drawers (ConvertClass::CreateFromFile), the neutral
// archive (MixFileClass::LoadNeutral), the frame laid out for the screen
// (OwnerDraw::LayoutFrame) and the byte at 0xB0FBE0 set. No arguments,
// nothing answered. Named by behavior. Converted in wave 23b
// (OwnerDraw::LoadAllArt, ui/ownerdraw.h): a plain call now; its caller
// Game::Init_Game is another range's file.
void OwnerDraw_Load_Frame_Art();

// The game's choice (0x52D9A0 Game::Select_Game; wave 23a,
// game/selectgame.cpp).

// (?) The options menu run from the main menu (0x55FC80, 292 bytes; the
// dialogs pass's, beside Apply_Options_Dialog 0x55FAA0): the options
// copied aside (0xABCE70), the options dialog run and applied, a
// sub-dialog for each of its buttons 0x5CD and 0x5CE, the settings saved
// (Save_Settings); Game::IsActive cleared meanwhile and restored. No arguments, nothing answered. Named
// by behavior. Converted in wave 23b (::Options_Dialog,
// game/optionsdialog.h): a plain call now.
void Options_Dialog();

// (?) The campaign menu's art loaded (0x72D9A0; OwnerDraw, the dialogs
// pass's): four shapes (FileSystem::LoadWholeFileEx; their names depend on
// a 640-wide render) and four palettes with their drawers
// (ConvertClass::CreateFromFile). No arguments, nothing answered. Named by
// behavior. Converted in wave 23b (OwnerDraw::LoadFSArt, ui/ownerdraw.h):
// a plain call now; its caller Game::Select_Game is another range's file.
void OwnerDraw_Load_Campaign_Art();

// (?) That art freed again (0x72DAA0: 0x72DC20 then 0x72DCF0). No
// arguments, nothing answered. Named by behavior. Converted in wave 23b
// (OwnerDraw::UnloadFSArt), as above.
void OwnerDraw_Unload_Campaign_Art();

// (?) The online (WOL) menus run (0x77B2A0, 857 bytes; a __fastcall with
// `resumed` in CL: true when Select_Game comes back to them from an
// internet game, choice 0x11): -2 or 0 back to the main menu, -1 quit the
// game, 1 a game to play, 2 the skirmish menu. Named by behavior.
int WOL_Main(bool resumed);

} // namespace Seam
