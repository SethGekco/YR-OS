#pragma once

#include "audio/audiocontroller.h"

#include <cstdint>

// (?) The campaign's score screen (YRpp ScoreClass). The object has no
// fields: its constructor (0x6C8E70) is mov eax, ecx, and the caller
// makes it on its stack only to call Presentation on it. Named by behavior.
class ScoreClass
{
public:
	// `mov eax, ecx`: nothing to set.
	ScoreClass();

	// (?) The screen: the score art loaded for the player's side
	// (ScenarioClass::PlayerSideIndex), the background frame drawn on the
	// hidden surface over the whole render size and shown, the dialog 0x103
	// run with Dialog_Procedure (no movie; its answer unused), the frame
	// drawn and shown again, the art unloaded. A thiscall on the empty
	// object, which it does not read: static here.
	static void Presentation();

	// The score dialog's procedure (0x6C8FF0, not in the ledger; wave 24a).
	// UI::StandardWndProc first: its answer when not 0. Then, after the
	// dialog's value (GetWindowLongA index 8, the answer's address) is
	// read:
	// - 0x497 (the dialog's start): Sound made anew in place (SoundMade
	//   set); the par time of the scenario's Difficulty1 (ParTimeEasy,
	//   ParTimeMedium, ParTimeDifficult; 0 for any other) and the elapsed
	//   time (ElapsedTimer: TimeLeft plus the system timer's ticks since
	//   StartTime unless it stands at -1), both counted in sixtieths of a
	//   second, as "%02d:%02d:%02d" (hours, minutes, seconds) into the
	//   controls 0x6F1 and 0x6F2 (message 0x4B2, the text in lParam); the
	//   string table's texts of UnderParTitle and UnderParMessage when the
	//   elapsed seconds are not above the par seconds, else of OverParTitle
	//   and OverParMessage, into 0x6F3 and 0x6F4; 0x4D7 posted to the
	//   control 0x72B with the dialog in lParam; the kills of every house in
	//   the player's control (IsInPlayerControl; the count read once, the
	//   houses not checked for null) summed over its four killed-type
	//   trackers (aircraft, infantry, vehicles, buildings) as "%d" into
	//   0x6F6; the theme "SCORE" played. 0.
	// - WM_DESTROY (2): with SoundMade, the sound ended (End), Sound
	//   destroyed and SoundMade cleared. 0.
	// - WM_COMMAND (0x111) from the control 0x423 (the low word): the
	//   answer set to 1, the sound ended. 0.
	// - 0x4D8 with wParam 0: 0x4D5 (wParam 0, lParam 0x1D) sent to the
	//   control 0x72B. 0.
	// - 0x4EC: the sound stopped, the rules' ScoreAnimSound played (full
	//   volume, centred) and given to Sound, 0x4D3 (0, 0) sent to 0x72B. 0.
	// Anything else: 0.
	static std::intptr_t Dialog_Procedure(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) A time of `seconds` as "%02d:%02d:%02d" (hours, minutes, seconds)
	// into the dialog's control `id` (0x4B2). 0x6C8F10, a __fastcall with
	// the dialog in ECX and the id in EDX; not in the ledger, and nothing in
	// the executable calls it. Named by behavior.
	static void Show_Time(void * dialog, int id, int seconds);

	// (?) `value` as "%d" into the dialog's control `id` (0x4B2). 0x6C8FA0,
	// the same kind; not in the ledger, never called either. Named by
	// behavior.
	static void Show_Number(void * dialog, int id, int value);

	// (?) The handle on the score's ticking sound (0xB0BF28): zero in the
	// executable until the dialog's start makes it in place, destroyed
	// when the dialog goes. Modelling: constructed at start-up here, which
	// nothing can tell apart (it holds no event until the dialog plays one).
	// Named by behavior.
	static AudioController Sound;

	// (?) Whether Sound has been made (0xB0BF64, a dword). Named by
	// behavior.
	static int SoundMade;
};
