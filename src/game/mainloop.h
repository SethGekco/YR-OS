#pragma once

// The game's main loop (Game::MainLoop, 0x55D360) and the globals it
// keeps. Wave 16b, middle range; the loop itself wave 17a (network pass).

#include "runtime/timer.h"

class TargetClass;

namespace Game {

// YRpp Game::SpecialDialog (Unsorted.h): the dialog the main loop is to
// open (0 none). The movie player does not pause for focus while it is
// set.
extern int SpecialDialog; // 0xA8EDA0

// (?) Set while the main loop runs: MainLoop sets it as it starts and
// clears it on its ways out; 0x55CFD0 clears it too. The dialogs that
// run the main loop themselves (OwnerDraw::FadeDialog 0x608070 and
// others) call it only when it is clear. Named by behavior.
extern bool InMainLoop; // 0xABCD58

// (?) InMainLoop. Named by behavior.
bool IsInMainLoop();

// Not ledger functions: InMainLoop set (0x55CC00) and cleared (0x55CC10).
void EnterMainLoop();
void LeaveMainLoop();

// One frame of the game (YRpp Game::MainLoop). True at once when the game
// is not active (Game::IsActive). Otherwise, in order:
// - while the window has no focus (DSurface::IsFocused) the messages are
//   pumped every 500 ms (Sleep); a network game pumps once after 10 ms
//   and goes on;
// - the session's ProcessTimer set (timeGetTime); unknown_A8ED72 set
//   while the session's unknown_30D0 is;
// - with the battlefield active (Unsorted::TacticalActive 1) and a sound
//   device, the music follows GameOptionsClass::InGameMusic: off, any
//   theme but -3 stops (with a fade) and -3 is queued; on, a theme of -1
//   (LastTheme, or QueuedTheme when that is -1) queues -2;
// - the pace: a campaign runs FrameTimer at speed 2 (GameOptionsClass::
//   GameSpeed set to 2 as well) unless SpeedControl lets the options'
//   speed stand; a skirmish, or a network game not over protocol 2, at
//   the options' speed; a network game over protocol 2 at speed 0 while a
//   recording plays back, else at 60 / RequestedFPS ticks (2 for none)
//   with FrameDelayTimer at 1000 / RequestedFPS ms (33), FrameDelayLeft
//   its time left. An Internet game with a MaxAhead above 30 then adds
//   10 ms to FrameDelayTimer for each quarter, half and three quarters of
//   MaxAhead that the largest Game::Network::PlayerFrames entry reaches;
// - a campaign or skirmish ends a timed pause (the scenario's
//   PauseTimer run out: IsGamePaused cleared, ScenarioClass::EndPause);
//   while the scenario has pauses outstanding (PauseCount) the frame is
//   only the messages, the callback, the chrono screen effect, the
//   tactical view's Update, the map's Render and Frame_Wait: the answer is
//   then whether the game is no longer active;
// - unless a recording plays back, a special dialog is up or the window
//   has no focus: the map's input (GetInputAndUpdate), KeyboardProcess
//   with the key, the multiplayer debug panel (Unsorted::EnableMPDebug),
//   every eighth frame of an Internet game IPXManagerClass::Update_Stats,
//   the movers' cells marked (0x4D2370) and the map's Render;
// - DisplayClass::BandJustEnded cleared; a recording (RecordingFlag 1)
//   gets the view's position, the selection (a checksum and each object
//   packed as a word: the TargetClass kind in the top byte, -1 for none)
//   and the two RecordedWords (cleared after); a playback (2) reads them
//   back the same way, moving the view, and when the checksum differs
//   unselects all and selects the recorded objects (TechnoClass::
//   MoveFeedback off while they are), then the sidebar redrawn and the
//   map's Render;
// - the middle drawing layer sorted (LayerArray[2]); in a campaign the
//   game is saved once (ScenarioClass::WasGameSaved) as the scenario's
//   file name with ".sav" for its extension, described "[<UINameLoaded>]";
// - LogicClass::Update; the scroll keys (ScrollFlags: 0x100 direction 6,
//   0x1000 2, 0x1 0, 0x10 4) move the view by ScrollRate (times
//   ScrollBoost while a force-select key is held, or the map's larger
//   side x 256 while a force-fire key is), really;
// - the planned events cleared (0x637550), the message list managed, and
//   in a LAN or Internet game whose mode's slot 1 says no, a cell the map
//   holds at (7, MapRect.Width + 5) that is not exactly singly shrouded
//   (ShroudCounter 1 without the AltFlags 0x18) draws a number (0..2)
//   from the scenario's generator (quirk kept: the answer is dropped);
// - ProcessTicks gains the frame's milliseconds (at most 1000) and
//   ProcessFrames one; the events processed (Process_Events), the planned
//   events cleared again, the callback.
// With none of PlayerWon, PlayerLost, RestartRequested and ExitRequested
// set the frame counts (Unsorted::CurrentFrame), the input is unlocked
// once InputUnlockFrame is passed, then Frame_Wait, the inactive objects
// removed and the planning upkeep (0x637270): the answer is whether the
// game is no longer active. With one of them set: true. InMainLoop is
// set throughout.
bool MainLoop();

// (?) The end of a frame: the frame timer's time left is added to
// FrameSlack. A network game (not campaign or skirmish) waits out
// FrameDelayTimer: the callback each time round, the map's input and the
// tactical view's Update and Render while more than 10 ms are left (no
// special dialog, window focused), Sleep(0) otherwise. A campaign or
// skirmish whose frame timer has time left waits for the blitter
// (Wait_Blit) and then Sleeps that time left (the ticks of 16 ms passed
// as milliseconds, quirk kept) until it runs out. Then once a second
// (60 ticks of a static SystemTimer countdown) the frame rate is taken:
// FPSCounter::CurrentFrameRate gets the frames counted this second
// (FramesThisSecond, cleared), TotalFramesElapsed adds them and
// TotalTimeElapsed one second (both cleared once the frames pass
// 0x7FFFFFFF). Named by behavior.
void Frame_Wait();

// (?) A packed word as the recordings keep a target (the kind in the top
// byte, the id in the low 24 bits) unpacked into `target` (a __thiscall
// on it), copied into `*result` as well. Named by behavior.
void Unpack_Target(TargetClass * target, TargetClass * result, unsigned packed);

// YRpp Game::KeyboardProcess(DWORD &): the key read for the frame acted
// on. First the chat line has its turn (Message_Input, which may take the
// key: then `input` is 0 and nothing more happens). The command bound to
// the key without its modifiers (CommandClass::Hotkeys, bits 0x1F00
// stripped) is taken when there is one and its PreventCombinationOverride
// (slot 5) answers true for the key less its release bit (0x800); else
// the command bound to the key less its release bit. While the user's
// input is locked (Unsorted::UserInputLocked) only a command of the
// category "Debug" (slot 3, compared without case) counts. A command
// runs (Execute, slot 8) when its ExtraTriggerCondition (slot 6) answers
// true for `input`; when its CheckLoop55E020 (slot 7) does, the same key
// waiting in the input queue (InputManagerClass::Check, low 16 bits) is
// taken off it (Get), at most ten times. Without a command: Escape (0x1B)
// queues the options event (0x647040), Tab (9) asks for the special dialog
// 8 (0x6ABC40), and the arrow keys set (going down) or clear (released,
// 0x800 in `input`) their bit of ScrollFlags: left 0x100, right 0x1000,
// up 0x1, down 0x10.
void KeyboardProcess(unsigned & input);

// (?) The chat line's handling of the key read (thiscall on `input`,
// 3,507 bytes), not converted: a pending seam (runtime/pending.h) whose
// test handler has the signature void(unsigned *). Named by behavior.
void Message_Input(unsigned & input);

// (?) The frame's events: OutList moved over to the events to execute
// (the queue at 0x8B41F8), the recording written, the network's queues
// served and the events due executed (0x6475F0, 0x64C380, ...), the frame
// checksums. Not converted (its callees are not). Named by behavior.
void Process_Events();

// (?) The clock of the timers that run on timeGetTime (the second word of
// FrameDelayTimer: no data of its own). Its constructor asks Windows for 1
// ms timer resolution (timeBeginPeriod(1)), its destructor gives it back
// (timeEndPeriod(1)): nothing to ask on the host. Named by behavior.
struct MillisecondClock
{
	MillisecondClock();
	~MillisecondClock();
	MillisecondClock(MillisecondClock const &) = delete;
	MillisecondClock & operator=(MillisecondClock const &) = delete;
};

// (?) The frame timer (on SystemTimer): MainLoop starts it each frame
// with the game speed in ticks, Frame_Wait waits out what is left of it.
// The executable writes a stack word into its Clock word; left as it is
// here. Named by behavior.
extern CDTimerClass FrameTimer; // 0x887348

// (?) The command line's -SPEEDCONTROL (0x52F620 sets it): a campaign
// keeps the options' game speed instead of 2. Named by behavior.
extern bool SpeedControl; // 0xA8EDDC

// (?) Set by the main loop while the session's unknown_30D0 is not 0;
// nothing converted reads it. Named by behavior.
extern bool unknown_A8ED72; // 0xA8ED72

// (?) The game's end: the player won (0x4F8440), lost (0x4F8440), a
// restart was asked for (Game::ShowSpecialDialog 0x48C8B0) or an exit
// event came (0x4C6CB0); the main loop answers true while one is set and
// 0x55CFD0 clears them. Named by behavior.
extern bool PlayerWon;        // 0xA83D49
extern bool PlayerLost;       // 0xA8ECD0
extern bool RestartRequested; // 0x8B41C0
extern bool ExitRequested;    // 0xA83D48

// (?) The scroll directions held (bits set by KeyboardProcess): 0x100,
// 0x1000, 0x1 and 0x10 scroll the view in directions 6, 2, 0 and 4.
// Named by behavior.
extern unsigned ScrollFlags; // 0xABCE14

// (?) The view's scroll step (21) and its multiplier while a force-select
// key is held (2.5). Named by behavior.
extern int ScrollRate;     // 0x82A030
extern float ScrollBoost;  // 0x82A034

// (?) Two words a recording keeps with each frame after the selection;
// the recorder clears them once written, a playback reads them back.
// What sets them is not converted. Named by behavior.
extern int RecordedWords[2]; // 0xABCDFC, 0xABCE00

// (?) Frame_Wait's sum of the frame timer's time left. Named by behavior.
extern int FrameSlack; // 0xA8E314

// (?) The frames drawn this second: LogicClass::Update (not converted)
// counts them, Frame_Wait turns them into the frame rate once a second.
// Named by behavior.
extern unsigned FramesThisSecond; // 0xABCD40

} // namespace Game
