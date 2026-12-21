#pragma once

// Library Performance: YR OS's own plugin, from Udo's Revenge (its local
// speed controls, desktop build 33: src/udo/performance.h and .cpp and
// their calls in the main loop, the options and the surfaces). With it
// chosen, a skirmish or campaign game:
// - has 21 speeds in place of the original's 7. Speed 1 to 20 run 4, 6,
//   8, 10, 12, 15, 20, 24, 30, 40, 45, 60, 75, 90, 120, 150, 200, 300,
//   450 and 600 game ticks a second; speed 21 runs as fast as the
//   machine can. The original's seven are speeds 4 (10 a second), 5
//   (12), 6 (15), 7 (20), 9 (30), 12 (60) and 21 (its fastest, no wait).
// - paces its ticks on a nanosecond clock (sleeping, then yielding the
//   last 1.5 ms) instead of the original's 60 Hz frame timer.
// - draws the map at most RenderFPS times a second (120) when the ticks
//   come faster, BusyRenderFPS (60) once 1,500 objects or more are in
//   play. The mouse, the keys and the interface keep answering every
//   tick; a key, a band box ending or a draw due draws at once.
// - clears 16-bit surfaces with SSE2 or AVX2 stores where the processor
//   has them.
// Animations take the 30-a-second speed's steps at every speed, so how
// many ticks an animation lasts does not change with the speed.
// Network games keep the original's speeds and timer (every player must
// run the same ticks). The settings live in RA2MD.INI, [Performance]:
// SpeedLevel= (1 to 21), RenderFPS= and BusyRenderFPS= (0: no cap;
// otherwise 30 to 1000), written with the game's options.

class INIClass;

namespace Library {
namespace Performance {

// The speed and settings back to their defaults (Library::Clear).
void Reset();

// Whether the plugin is chosen.
bool Chosen();

// Whether this game runs on the plugin's speeds: chosen, and a campaign
// or skirmish game.
bool Local();

// Whether the options dialog shows the 21 speeds: chosen, and in the
// menus or a local game.
bool Slider();

// The speed, 1 to 21.
int Level();

// Sets the speed (clamped to 1 to 21) and answers the original's speed
// setting nearest to it (0 fastest to 6 slowest), the one the options
// keep for the original's code.
int Select(int level);

// The speed an original speed setting (0 to 6) is.
int From_Original(int speed);

// Ticks a second at the speed; 0 for speed 21 (no wait).
int Rate();

// The draws a second allowed with `objects` in play (0: no cap).
int Draw_Limit(int objects);

// RA2MD.INI [Performance] (GameOptionsClass::Load_Settings, after the
// original's GameSpeed= was read as `speed`).
void Load_Settings(INIClass & ini, int speed);

// The same written (GameOptionsClass::Save_Settings).
void Save_Settings(INIClass & ini);

// The column of GameOptionsClass::GetAnimSpeed's table: the 30-a-second
// one (2) in a local game, `speed` otherwise.
int Anim_Column(int speed);

// The main loop: the tick's time slot taken (Game::MainLoop, where the
// original starts its frame timer).
void Start_Frame();

// Whether the map is drawn this tick (`force`: a key or a band box
// ended). Always true unless Local().
bool Draw_Due(int frame, int objects, bool force);

// Whether the interface is updated this tick: a draw due, input waiting,
// the mouse moved, a button held or a control holding the input.
bool Interface_Due(bool draw);

// The mouse position the interface saw last (after its update).
void Interface_Done(int x, int y);

// Whether the tick's slot has time left (Game::Frame_Wait).
bool Pending();

// Waits out the tick's slot.
void Finish_Frame();

// Fills `height` rows of `width` 16-bit pixels from `row` (`pitch` bytes
// apart) with `color` and answers true; false (nothing done) unless the
// plugin is chosen, the colour fits 16 bits and the rows are 32 pixels
// or wider (XSurface::FillRectEx keeps its own loops then).
bool Fill16(char * row, int width, int height, int pitch, unsigned color);

// The stores Fill16 uses: "AVX2", "SSE2" or "portable".
char const * Fill_Kind();

// The options dialog's speed label for slider position `position` (0 to
// 20): "1" to "21 MAX".
char16_t const * Level_Label(int position);

// More units at once (performanceunits.cpp): RA2MD.INI [Performance]
// UnitLimit= (4,096; 0: the original's) read by Load_Settings, back to
// its default with Reset. In a skirmish or campaign game Selectable_Limit
// is the objects on screen TacticalClass::AddSelectable keeps (500
// otherwise), Mega_Mission_Limit the MegaMission orders a house carries
// out in one frame (EventClass::Execute_DoList; 256 otherwise), and
// Out_List_Full (EventQueue::Add finding `queue` full) hands
// EventClass::OutList's events to DoList, as Game::Process_Events does,
// and answers whether there is room now (false for another queue, a
// network game or a recording played back); Hand_Over_Out_List that
// hand-over alone (Delta 6's order limit too). With Delta 6 chosen
// Mega_Mission_Limit is the room, in any game (delta6orders.cpp).
void Read_Unit_Limit(INIClass & ini);
void Reset_Units();
int Unit_Limit();
int Selectable_Limit();
int Mega_Mission_Limit();
bool Out_List_Full(void const * queue);
bool Hand_Over_Out_List();
// Tests: the clock in nanoseconds (null: the system's steady clock).
extern long long (*ClockHandler)();

} // namespace Performance
} // namespace Library
