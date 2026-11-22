#pragma once

// (?) The in-game options dialog's helpers (GOptions.CPP; wave 22b, lower
// range). Its procedure (0x4F10E0) is not converted; it calls Set_Controls
// twice. Names by behavior.
namespace GameOptionsDialog {

// (?) The options dialog's controls brought up to date (a __fastcall,
// `dialog` in ECX). In a campaign or a skirmish (SessionClass::GameMode 0
// or 5) the controls 0x51E and 0x520 (each when GetDlgItem finds it) are
// enabled when a saved game can be loaded and disabled otherwise: a local
// LoadOptionsClass built (0x558740), asked (HasLoadableFile, 0x559C20) and
// destroyed (0x558790). In mode 4 while the player is no observer
// (SessionClass::MultiplayerObserver 0): the slider 0x3EF, when found, gets
// the range 0 to 3 (TBM_SETRANGE 0x406, redrawn) and the position 3 less
// Game::Network::LatencyFudge (TBM_SETPOS 0x405, redrawn); then the slider
// 0x529, when found, the range 0 to 6 and the position 6 less
// GameOptionsClass::GameSpeed. Any other mode: nothing.
void Set_Controls(void * dialog);

} // namespace GameOptionsDialog
