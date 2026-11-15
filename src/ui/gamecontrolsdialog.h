#pragma once

// (?) The in-game "Game Controls" options dialog (its log line, "GameControls:
// GameSpeed ...", names it): an object holding the dialog's window, which
// the dialog run (0x4E1D00, not converted) opens and closes. Named by
// behavior; not in YRpp. Wave 18, lower range.
class GameControlsDialog
{
public:
	// (?) The dialog's controls read back into the options (0x4E1D00 calls
	// it when the dialog closed with OK). Each control is asked only when
	// GetDlgItem finds it:
	// - the speed slider (0x529, TBM_GETPOS 0x400): the game speed becomes
	//   6 less its position. When it changed during a network game in
	//   progress (Game::IsActive, GameMode neither 0 nor 5) an event of
	//   kind 0xD with the new speed for the player's house goes on
	//   EventClass::OutList (nothing when it holds 128) and the speed is
	//   left for the event to change; otherwise it is set at once;
	// - the scroll rate slider (0x52A): 6 less its position;
	// - the detail slider (0x52B): its position, and when that changed the
	//   map's lighting is made again (DisplayClass::ResetAllLighting);
	// - the check boxes (BM_GETCHECK 0xF0, checked when it answers 1):
	//   0x601 the unit action lines (also copied into
	//   TechnoClass::Flag_843108 through Set_843108), 0x604 ShowHidden,
	//   0x602 the tooltips (ToolTipManager::SetState on the game's tooltip
	//   manager when there is one and a game is running);
	// - outside a game the difficulty slider (0x50F): its position becomes
	//   the campaign difficulty.
	// Named by behavior.
	void Apply();

	void * Window = nullptr; // +0x00 HWND
};
