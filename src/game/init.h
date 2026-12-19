#pragma once

// The game's start-up (wave 23a, foundation): the code of the executable's
// Init.CPP ("D:\ra2mdpost\Init.CPP", 0x825FB8) that WinMain and the main
// initialization run before the first menu. Free functions named by
// behavior after their log lines and files.

#include "platform/systemcall.h"
#include <cstdint>

struct AudioController;
class CCFileClass;
class MotLib;
class VoxLib;

namespace Game {

// (?) When the legal screen (Show_Legal_Screen) may end: the audio clock
// (AudioGetTime) when it was shown plus 5,000. The main initialization
// waits for it. Zero in the image. Named by behavior.
extern unsigned long long LegalScreenEnds; // 0xA8F788

// (?) The rules files (log "Failed to load ARTMD.INI!"): every RULEMD*.INI
// of the game's folder (FindFirstFileA; files with the directory, hidden,
// system or temporary attribute, 0x116, are left out; the 8.3 name when it
// has one) is read into a new CCINIClass (no digest, no comments) and kept
// in a list, RULESMD.INI (_stricmp) put first and the others after it in
// the order found; without one RULESMD.INI is read the same way and put
// first. An empty list: false. ARTMD.INI is read into CCINIClass::INI_Art
// (no digest, no comments); false when that fails (0). With one file it
// is the rules INI (CCINIClass::INI_Rules), with more the player picks one
// in dialog 0x93 (RulesChooserProc; -1 counts as the first). The rules
// read from it: Read_Colors, Read_ColorAdd, the art INI's movies
// (Read_Movies), Read_AudioVisual and Read_MultiplayerDialogSettings; the
// session's options take the dialog settings' defaults (Money, UnitCount,
// GameSpeed, AIDifficulty, AIPlayers, the switches; the technology level
// into Unsorted::TechLevel). LANGRULE.INI, when it exists, is read with
// its digest: an answer above 1 (no digest, or one that does not match)
// is false; otherwise the rules read it (Read_File). The files not chosen
// are deleted, AIMD.INI read into CCINIClass::INI_AI (with the digest
// check, its answer dropped): true. Named by behavior.
bool Read_Rules_Files();

// (?) The archives after the bootstrap ones (each a new MixFileClass with
// the public key, its log line dropped): CONQMD.MIX (false when it does
// not exist or cannot be allocated), GENERMD.MIX and GENERIC.MIX (an
// earlier one deleted first; MixFileClass::Stub_5B43F0 after each),
// ISOGENMD.MIX and ISOGEN.MIX (the same, no stub), then CONQUER.MIX,
// CAMEOMD.MIX and CAMEO.MIX (each: false when it does not exist or cannot
// be allocated). The maps: without CDs (Seam::Media_NoCD) the first
// MAPSMD*.MIX found (CDFileClass::FindFirst) is MAPSMD02D and every
// further one joins MixFileClass::Maps; when none is found MAPS*.MIX the
// same way into MAPS02D; with CDs MAPSMD%02d.MIX and MAPS%02d.MIX of the
// disc in the drive plus one (CDDriveManagerClass::GetCurrentCDNumber with
// 0x3C) when they exist. False without MAPSMD02D. MULTIMD.MIX (false
// without it), THEMEMD.MIX or else THEME.MIX (ThemeClass's archive; the
// music found, ThemeClass::Scan). The movies: without CDs the pattern of
// the first of MOVIES01.MIX, MIXFILES\MOVIES01.MIX, MOVMD01.MIX,
// MIXFILES\MOVMD01.MIX, MOVMD03.MIX, MIXFILES\MOVMD03.MIX that exists, the
// last one counting (MOVMD*.MIX when none does): its first match is
// MOVIES02D and the others join MixFileClass::Movies; with CDs
// MOVMD%02d.MIX, else MOVIES%02d.MIX, of the disc plus one. Answers
// whether MOVIES02D is open. Named by behavior.
bool Init_Secondary_Mixfiles();

// (?) The legal screen: GLSMD.PAL (when it exists) loaded, its colours
// made eight-bit (each byte shifted left by two), a ConvertClass made of
// it over TEMPERAT_PAL for DSurface::Primary (one shade), and through it
// GLSSMD.SHP (a 640-wide render) or GLSLMD.SHP drawn centred in the
// window's client area on DSurface::Hidden; the copyright, the brand and
// the "loading" lines and the two trademark lines printed around it
// (TXT_COPYRIGHT and GUI:WWBrand at the bottom right, GUI:LoadingEx at
// the top left, GUI:TradeMarkTop and GUI:TradeMarkBottom at the bottom
// left; colour 0xFFFF, style 0x16), the surface shown
// (GScreenClass::UpdatePrimarySurface with the mouse) and LegalScreenEnds
// set 5,000 audio ticks ahead. The palette, the shape and the
// ConvertClass are freed again. Named by behavior.
void Show_Legal_Screen();

// The rules chooser of Read_Rules_Files (dialog 0x93; not in the ledger,
// converted without a marker): WM_INITDIALOG centres it and lists every
// file's [General] Name in list box 0x4A3, the first selected;
// WM_COMMAND from OK (0x4A4) or Cancel (2) ends it with the selection
// (LB_GETCURSEL) and destroys it; WM_HELP and WM_CONTEXTMENU bring up
// Windows Help; WM_MOVING keeps it on the screen (Game::OnWindowMoving).
// `lParam` of WM_INITDIALOG is the list (a DynamicVectorClass<CCINIClass
// *>). A dialog procedure (__stdcall).
std::intptr_t OPENYR_CALLBACK RulesChooserProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The machine's rating, 1 to 10 (worked out once, then kept in
// MachineRating; -1 there until then): the lowest of four. The processor:
// 1 for a 486, a Pentium or a Pentium Pro (Processor_Kind 0, 1, 2), 5 for
// an unknown one (-1), else its speed (CPU::Speed) / 100 plus 1 (Pentium
// II, Celeron), 2 (Pentium III, AMD) or 3 (Pentium 4); 1 for any other
// kind. The memory (GlobalMemoryStatus, rounded to megabytes after
// 0xA0000 more): 2, 5 from 64, 7 from 128, 9 at 256, 10 above. The video
// memory (DirectDraw GetCaps, the larger of the total and the free,
// rounded up to megabytes): 10 from 32, 9 from 16, 7 from 8, 5 from 3 or
// without DirectDraw (or when GetCaps fails; counted as 4 MB), else 3.
// The blit speed, measured only when DSurface::Sidebar is in video memory
// and DSurface::Alternate is not: both rectangles taken (slot 30, GetRect)
// and the first's size cut to the smaller of both, at most 480 by 400;
// four warm-up pairs of copies (slot 2, CopyFromPart: the sidebar from
// the alternate surface over that rectangle, then back), each followed by
// Sleep(0); then pairs counted while at most 1,000 ms have passed
// (timeGetTime) and no more than 5,000 counted: a quarter of the count,
// at least 1 (5 without the measurement). Quirk kept: the copy back reads
// its source rectangle four bytes early (the processor's rating, the
// first rectangle's X, Y and width). Each part is printed into its text
// (CPUText ... ProfileText; the log lines are compiled out). Named by
// behavior (the wave 23w WOL pass's name; WOL::Request_Match sends it).
int Machine_Rating();

// (?) The index of the "INTRO" theme (ThemeClass::FindIndex on
// ThemeClass::Instance; -1 without one). No caller in the executable
// reaches it. Named by behavior.
int Intro_Theme_Index();

// (?) With the intro asked for (EventClass::SpecialFlags bit 4,
// 0xA8E960) the movie named "INTRO" is played (Movies::FindIndex, then
// PlayMovieByIndex with -1, 0, 1, 1). No caller in the executable
// reaches it. Named by behavior.
void Play_Intro_Movie();

// (?) Machine_Rating's answer once worked out; -1 in the image. Named by
// behavior.
extern int MachineRating; // 0x825C8C

// (?) Machine_Rating's texts: "CPU: %d Mhz %s", "Profile: %d", "VRAM
// reported: %d Mb", "RAM reported: %d Mb" and "%d blits per second\n".
// Each is emptied first. Named by behavior.
extern char CPUText[0x80];      // 0xA8F314
extern char ProfileText[0x8C];  // 0xA8F394
extern char VRAMText[0x80];     // 0xA8F420
extern char RAMText[0x80];      // 0xA8F4A0
extern char BlitText[0x80];     // 0xA8F520


// (?) The keyboard commands made (command/commandinit.cpp), each appended
// to CommandClass::Array (a failed allocation as null): with
// Unsorted::EnableMPDebug the two multiplayer debug commands first, then
// Follow, View1-4, SetView1-4, Options, SidebarUp, SidebarDown,
// CenterREvent, BeaconPlacement, ToggleSell, ToggleRepair, Alliance,
// CenterBase, CenterView, Scatter, Guard, Stop, AllToCheer, Deploy,
// PrevObject, NextObject, PlanningMode, CombatantSelect, TypeSelect,
// HealthNav, VeterancyNav, the four sidebar tabs (structures, defenses,
// units, infantry), the four team commands for teams 1 to 10 each,
// Taunt 1 to 8, ScreenCapture, PageUser, CursorPosition and Delete. The
// hot keys are read (Load_Keyboard_Settings); then Delete (0x2E),
// Escape (0x1B, the options) and Space (0x20, the radar event) are
// bound whatever the file said. Named by behavior.
void Init_Commands();

// (?) The hot keys of KEYBOARDMD.INI: false (with the log line "Unable
// to load KEYBOARDMD.INI") when it does not load. Otherwise
// CommandClass::Hotkeys starts over and each key of [Hotkey] whose name
// is a command's INI name (with case; the first such command) binds the
// key's number to it, unless the number is 0; true. Named by behavior.
bool Load_Keyboard_Settings();

// (?) The command line (game/commandline.cpp; argc in ECX, argv in EDX):
// the scenario's special flags copy reset (ScenarioFlags::Reset on
// EventClass::SpecialFlags) and Armageddon mode off; then each argument
// after the first, upper-cased in place (_strupr), is matched in order,
// the first match ending its turn unless said: -JABBER (Set_Jabber 1),
// -STR / -NOSTR (Set_Show_Strings 1 / 0), -NOAUDIO (Audio::SoundAllowed
// 0), -RECORD / -PLAY (RecordMode 1 / 2), /?, -?, -H, /H (the six help
// lines printed: false at once), an argument whose Command_Line_Code is
// 0xD95C68A2 (SpecialFlags bit 4). Then anywhere in it: -CD (no CDs,
// Seam::Media_NoCD; the search paths from the argument's fourth
// character), -DESTNET (the session's destination network from four or
// more hex parts after its eighth character), -SOCKET (quirk kept: the
// number read after six characters, so 0 for "-SOCKET..."; the IPX
// manager's socket is that plus 0x4000 when its low word is 0x4000 to
// 0x7FFF). Any other argument first clears the winsock interface's drop
// value (Set_Unknown_B780A0(0)); -MPDEBUG sets EnableMPSyncDebug and
// Unsorted::EnableMPDebug (and goes on), -DROP= sets the drop value to
// the number after it (its low word), -SPEEDCONTROL, -DLINK1 and
// -NETGEAR (WOL::RouterKind 1, 2) and -NOROUTER (the session's UseRouter
// cleared) go on, -STEALTH (the session's byte +0x23D4 set), -MESSAGES
// (+0x23D5 cleared), -ATTRACT (Unsorted::RecordingFlag bit 4), a digit
// second (sscanf "-%dX%d" into the options' screen width and height),
// exactly -480 (height 480) and exactly -16 (Switch16; quirk kept: both
// are never reached, the digit test taking them as widths), -WIN
// (DSurface::WindowedMode) and -X followed only by Qs (each:
// ThemeClass::MusicOff; any other character prints TXT_INVALID: false).
// True after the last. Named by behavior.
bool Parse_Command_Line(int argc, char ** argv);

// (?) The command line's -RECORD (1) and -PLAY (2); nothing in the
// executable reads it. Named by behavior.
extern int RecordMode; // 0xA8F784

// (?) The command line's exact -16 (a branch never reached: see
// Parse_Command_Line); read by the theater loader (0x52BA60: no fade to
// black first) and the main initialization (0x52D9A0). Named after its
// switch.
extern bool Switch16; // 0x8175B0

// (?) The main menu (game/mainmenu.cpp): the required disc forgotten
// (CDDriveManagerClass::SetRequiredCD(-1)) and dialog 0xE2 made
// (MainMenuProc; 7 without one). Its answer starts at 0x12; the dialog
// is centred in the game window and focused, the game window given the
// focus back, and the title animation (control 0x71A) put at the centre
// of an 800 by 600 area of the render (0 for a smaller side), started
// (0x4E3 with 1) and given its art (0x4E4: "Ra2ts_s" for a 640-wide
// render, else "Ra2ts_l"). Then until the answer changes: UI::Updated
// (true: the answer 7), the dialog frame redrawn when wanted
// (Refresh_Dialog_Frame(false)) and one key from the input manager when
// it holds one: a pressed letter or digit (not '~') joins CheatKeys in
// upper case (a full buffer of 31: only its first byte restarts, quirk
// kept), any other pressed key empties them; a cheat whose word is now in
// the keys (the first of OriginalCheats) flips its flag, empties the
// keys, plays RulesClass's OptionsChanged sound (panning 0x2000, volume
// 1) and redraws the frame. The dialog ended, the random straw takes
// the low byte of the clock's milliseconds (Seed_Byte); the game window
// gets the focus. The answer: 1 to 6 for the buttons (see MainMenuProc),
// 7 for an ended wait or no dialog. Named by behavior.
int Main_Menu();

// (?) The system information dialog's procedure (dialog 0xD4):
// StandardWndProc's answer when it is not 0. Otherwise WM_COMMAND from
// control 1 or 2 sets the answer (the dword at the dialog's DWL_USER) to
// that id; 0x497 fills the list control 0x5B5: TXT_SHORT_TITLE as its
// title (0x4CD), then one line each (0x4C8): "Version %s" (the product
// version text), "Internal Version %s", "Release Build: %s by %s - %s"
// (the build number, builder and date), CPUText, RAMText, VRAMText,
// BlitText, ProfileText, "MMX %s, Vendor: %s" (Yes or No, "Not
// available") and the video card's description (empty). 0 for
// everything. A dialog procedure (__stdcall). Named by behavior.
std::intptr_t About_Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) Runs the system information dialog: dialog 0xD4 begun with
// About_Dialog_Proc (none made: nothing), its answer word (0 to start)
// handed to it at DWL_USER, the focus given to it; then until it answers
// or UI::Updated says to stop, the dialog frame redrawn and shown
// whenever DialogFrameDirty is set (cleared first). The dialog is ended.
// No caller in the executable reaches it. Named by behavior.
void About_Dialog();

// The main menu's procedure (not in the ledger: converted without a
// marker): StandardWndProc's answer when it is not 0. Otherwise WM_PAINT
// asks the title animation (0x71A) to draw (0x4F0); 0x497 puts the
// version line, GUI:Version and the version's name (L"%s %s"), into
// control 0x71D (0x4B2); WM_COMMAND from 0x683, 0x684, 0x578, 0x686,
// 0x55C and 0x3EE sets the answer to 1 to 6; 0 for everything. A dialog
// procedure (__stdcall).
std::intptr_t OPENYR_CALLBACK MainMenuProc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// One of the main menu's typed cheats (YRpp CheatData; the field names
// are YRpp's): the flag flipped and the word that flips it.
struct CheatData
{
	bool * Destination;          // +0x00
	char const * TriggerString;  // +0x04
	char const * unknown1;       // +0x08 " PG" and " RS" for the first and third, else null
	unsigned unknown2;           // +0x0C 1 for the fourth, else 0
};

// The four cheats (YRpp OriginalCheats): PENGO (PengoCheat), THETEAM
// (ScenarioClass::ReadSkirmishRules), HIRES (HiResCheat) and TOGGLE
// (Game::AllowModeToggle).
extern CheatData OriginalCheats[4]; // 0x825C28

// (?) The letters typed in the main menu, upper case (31 at most and the
// NUL). Named by behavior.
extern char CheatKeys[0x20]; // 0xA8F7B8

// (?) PENGO's flag: nothing in the executable reads it. Named after its
// word.
extern bool PengoCheat; // 0xA8ED90

// (?) HIRES's flag: with it the options' screen sizes go up to 4096 by
// 4096 (else 1024 by 768) and the 640-wide check is skipped (code at
// 0x56017A and 0x56145B, outside the ledger's functions). Named after its
// word. GameOptionsClass::Instance.AllowHiResModes (+0x35) by its address.
extern bool & HiResCheat; // 0xA8EB95

// (?) The game's start-up (game/initgame.cpp; log "Init Game"): 0 when
// it went through, -1 when something failed, 1 when the CD was not
// found (the player gave up). In order, each failure logged and answered
// at once:
// - a new ScenarioClass::Instance and RulesClass::Instance (-1 each when
//   the allocation fails); "Bootstrap.....";
// - unless Switch16 the palette faded to black (Fade_Palette_To at once);
//   without CDs (Seam::Media_NoCD) no disc required (SetRequiredCD(-2));
//   the input manager checked (Check) until the window has the focus
//   (DSurface::IsFocused); MSEngine::RedrawPending cleared, debug page 4
//   cleared;
// - the bootstrap archives (MixFileClass::Bootstrap; -1);
// - the text printer (BitText::Construct), an empty function (0x60D430),
//   the dialog frame's art (0x72AA40, Seam::OwnerDraw_Load_Frame_Art),
//   the sound (Audio::Start(Audio::SoundAllowed)), the input pumped
//   (DoSomething);
// - the palettes: UNITSNO.PAL into UnitPalette, TEMPERAT.PAL into
//   TEMPERAT_PAL (copied to TEMPERAT_PAL_Copy and the font's palette),
//   WhitePalette's first entry from BlackPalette's, WAYPOINT.PAL into
//   WAYPOINT_PAL: each file's 0x300 bytes from the archives
//   (MixFileClass::Retrieve) and every byte times four; VOXELS.VPL read
//   (VoxelDraw::LoadPalette) and its colours copied to VOXELS_PAL as they
//   are; Unknown_88741C 0.96 (the float at 0x7E1E6C), VPLRead set, the
//   voxel transform the identity, the voxel light turned by 0.785375
//   (SetLightAngle), UseShades 1, UseBuffer 0, Init_Voxel_Tables;
// - the drawers, each a new ConvertClass to TEMPERAT_PAL on the primary
//   surface with 0x35 shades: x_PAL from TEMPERAT_PAL itself, then
//   ANIM.PAL, PALETTE.PAL, UNITSNO.PAL, CAMEO.PAL (times four, as above)
//   for ParticleClass::AnimPalette, ShapeButtonClass::PalettePal,
//   FileSystem::UNITx_PAL and CAMEO_PAL, MOUSEPAL.PAL for
//   WWMouseClass::MousePalette with one shade; TerrainClass::
//   TiberiumPalette the units' drawer; GRFXTXT.PAL, when it exists, read
//   whole into FileSystem::GRFXTXT_PAL (times four) with its drawer
//   GRFXTXT_Convert (one shade); GRFXTXT.SHP, when it exists, read whole
//   into GRFXTXT_SHP; the cache archives (Init_Cache_Mixfiles);
// - "Init Mouse": MOUSE.SHA (FileSystem::LoadWholeFileEx into MouseShape
//   and MouseShapeAllocated); with it the mouse hidden once (slot 3) and
//   given frame 0 of it with the hot spot 0, 0 (slot 1); the map's cursor
//   0 (DisplayClass::SetCursor), Game::CallBack;
// - "Init CDROM": with search paths already set (the command line's -CD)
//   no disc is required (SetRequiredCD(-2)). Otherwise any disc is asked
//   for (CD::ForceAvailable(-1); false: 1); then, until a drive holds the
//   disc, the search paths are set to every CD drive's root ("X:\", ';'
//   between): when none had it the disc is asked for again
//   (ForceAvailable(RequiredCD); false: 1), the palette faded to
//   TEMPERAT_PAL and TXT_CD_DIALOG_1 shown with OK and Cancel (the
//   answer 1: 1); when one had it the disc is asked for once (false: 1)
//   and the loop ends; then any disc (SetRequiredCD(-1));
// - Init_Secondary_Mixfiles (-1); the EA_WWLOGO movie (PlayMovie(-1, 1,
//   1, 1, 0)), Show_Legal_Screen, Init_Campaigns, the settings
//   (GameOptionsClass::Instance.Load_Settings), the movie options cleared
//   (VQAClass::ClearOptions, SetOption(0)), GadgetClass::ColorSchemeName
//   "Grey";
// - "Creating TacticalMap": the old TacticalClass::Instance deleted and a
//   new one made (-1 when that fails); DSurface::Temp becomes
//   DSurface::Hidden;
// - SOUNDMD.INI (VocClass::DeleteAll, ReadSoundList), EVAMD.INI
//   (VoxClass::DeleteAll, ReadDialogList) and THEMEMD.INI (ThemeClass's
//   Clear, Init and Scan), each a CCINIClass read without digest or
//   comments: -1 when the file does not exist or does not load;
// - Init_Bulk_Data (-1), Read_Rules_Files (-1); the rules' animations
//   read (Read_Animations) and every animation type's art
//   (LoadFromINI(INI_Art)); the building types read and each one's rules
//   (LoadFromINI(INI_Rules));
// - a wait until the audio clock reaches LegalScreenEnds; the intro
//   movie and frame (Show_Intro_Frame); the session's MPlayerMax becomes
//   the rules' Players, ColorSchemeName "Grey" again, the session's
//   unknown_2344, ScoreCount and ScoreColumn 0, its eight score lines
//   emptied (Name's first character 0, Survived 0, every Lost, Kills,
//   Built and Score -1), every ChatRecipients entry set; InitRandom,
//   Init_Commands ("Init Commands"), "Game Init Completed.", and the
//   multiplayer modes (MPGameModeClass::Init_Modes): 0.
// Kept: a palette file the archives do not hold is copied from null
// (FIX InitGamePaletteNull: the palette left as it was before the bytes
// are multiplied); GRFXTXT.PAL read as nothing is multiplied through null
// (FIX InitGameGrfxtxtNull: not multiplied); the input manager, debug
// page 4 and the mouse are called unchecked (FIX InitGameInputNull,
// InitGameDebugPageNull, InitGameMouseNull). Named by behavior after its
// log line.
int Init_Game();

// (?) The data loaded once (log "Init Bulk Data"): false unless the
// archives CONQMD, CONQUER, CAMEOMD and CAMEO are open (each asked
// MixFileClass::Stub_5B43F0(0), always true). Then Game::CallBack twice,
// the map's mouse (MapClass::MouseOneTime), the options' and the
// session's One_Time, the pip shapes (FileSystem::Load_Pip_Shapes, six
// times in the places of the type classes' one-time loaders, with
// BuildingTypeClass::One_Time after the first and UnitClass::One_Time
// after the fourth), the rotors (AircraftTypeClass::Load_Rotors), an
// empty function (0x4F6EB0), the spotlight pictures
// (SpotlightClass::Build_Cache) and the ion ripples
// (IonBlastClass::Init_Ripples). The drop pod's voxels: DPOD.VXL into a
// new VoxLib (DropPodVoxels; the palette not read) and DPOD.HVA into a
// new MotLib (DropPodMotion): false with a log line when either
// allocation fails; true. Named by behavior after its log line.
bool Init_Bulk_Data();

// (?) The cache archives: every ECACHE*.MIX and then every ELOCAL*.MIX
// of the game's folder (FindFirstFileA; hidden, system, directory and
// temporary files, 0x116, passed over) opened with the public key and
// appended to MixFileClass::Array (an archive that cannot be allocated
// is skipped; one the full vector will not take stays open, unlisted);
// each ECACHE archive is then asked MixFileClass::Stub_5B43F0(0). True.
// Named by behavior.
bool Init_Cache_Mixfiles();

// (?) With the special flag bit 4 (EventClass::SpecialFlags) the movie
// A00_F00E (PlayMovie(-1, 1, 1, 1, 0)); then the dialog frame drawn and
// shown (Draw_Dialog_Frame(null, true)) and Game::CallBack. Named by
// behavior.
void Show_Intro_Frame();

// (?) Empty functions the start-up calls (0x60D430 in Init_Game,
// 0x4F6EB0 in Init_Bulk_Data). Named after their addresses.
void Stub_60D430();
void Stub_4F6EB0();

// (?) A float the start-up sets to 0.9599028 (the float at 0x7E1E6C)
// beside VPLRead; nothing in the ledger reads it. Named after its
// address.
extern float Unknown_88741C; // 0x88741C

// (?) The drop pod's voxel and its motion (DPOD.VXL, DPOD.HVA), made by
// Init_Bulk_Data; read by 0x4E7DF0 (not converted). Named by behavior.
extern VoxLib * DropPodVoxels; // 0xA8ECD8
extern MotLib * DropPodMotion; // 0xA8ECDC
// (?) The body of the exit routine 0x4E7E10: the pair released as
// VoxelStruct::Release (0x5F61A0) does, run once at process exit.
void Release_DropPodVoxels();

// (?) The game chosen in the menus and started (game/selectgame.cpp):
// false to quit, true once a game is running. The intro theme plays
// (ThemeClass::Play of "INTRO"); then, from the top again whenever a
// scenario fails to start (outside Armageddon mode):
// - the game active, no current player, the event queues (DoList,
//   OutList) and the frame emptied, the scenario's mission timer stopped
//   (StartTime -1, TimeLeft 0) and both its difficulties 1, the end flags
//   (PlayerWon, PlayerLost, RestartRequested, ExitRequested) and
//   HouseClass::MuteSWLaunches cleared, no building being placed (the
//   display's foundation, CurrentBuilding, its type, owner -1), the
//   session's ProcessTicks and ProcessFrames 0, RequestedFPS 30, the
//   timing frames 0, the Kills of the score lines 0 to 3 in ScoreColumn
//   -1, the cursor 0, the tool tips off; the first choice 0x12 (the main
//   menu) in a campaign, 0x11 after an internet game, else 0x10;
// - in Armageddon mode, or with the playback bit (RecordingFlag 2) and a
//   recording that opens, the recorded values are read (TechLevel, Seed,
//   the scenario's TechLevel and FileName, Unknown_A8EC90,
//   EventClass::SpecialFlags, the options' 0xB8 bytes; "Loaded recording
//   values ..." logged, the music stopped) and the game starts. A
//   recording that does not open clears the bit;
// - otherwise the menus: each round the network interface, when there is
//   one, is deleted (after the route server's shutdown, OwnerTalkClass::
//   Send_Shutdown, when it is used and the manager has its second global
//   connection) and the network set up again (NetShare::Init_Network);
//   the main menu asked (Main_Menu) on choice 0x12, choice 8 forced by
//   DisplayClass::unknown_A8ED5D, the intro theme played again (unless
//   the choice is 7), Game::CallBack, and the choice carried out:
//   -1 playback of a recording (RecordingFlag 4); 1 the single player
//   menu (dialog 0x100); 2 and 3 the internet and LAN (GameMode 4 or 3,
//   IPX protocol 2 or 1, choice 0x10); 4 the extras menu (0x101); 5 the
//   options (Seam::Options_Dialog); 6 the quit question (GUI:
//   ExitAreYouSure; yes: the options saved, choice 7); 7 the music
//   stopped (a wait of up to 3,000 ticks of the message list's stopwatch
//   while it still plays and EVA speaks), a fade to black unless
//   Switch16: false; 8 the campaign menu (dialog 0x94, its art, the
//   hovered button's sound after half a second; the campaign chosen and
//   the difficulty, Campaign::Difficulty 0 to 4, turned into the
//   scenario's two: (2, 0), (2, 1), (1, 1), (0, 1), (0, 2); none: the
//   single player menu again) - a campaign game starts at once; 9 a saved
//   game loaded (LoadOptionsClass::LoadDialog); 10 the single player
//   menu; 11 the skirmish (GameMode 5); 13 the movie RENEGADE.BIK; 14
//   the movie list (dialog 0x129) and the chosen movie when its disc is
//   at hand; 15 the credits; 16 and 17 a network game: the session's
//   settings read and every house type's rules, then by GameMode the
//   modem lobbies (1 and 2: ModemHost or ModemGuest), the LAN lobby (3: a
//   new IPXInterfaceClass, NetShare::Init_Lobby_Network and LAN_Lobby),
//   the online menus (4: Seam::WOL_Main) or the skirmish dialog (5);
//   any failure goes back to the main menu;
// - the start: in an internet game the player is away (WOL::Set_Away,
//   TXT_AWAY_LOADING); the input cleared, InitRandom, the planning tokens
//   cleared; unless a saved game was loaded, "About to load a %d player
//   game." is logged, the screen faded and cleared (not for a campaign),
//   in an internet game the port probe times set to the stopwatch, and
//   the scenario started (StartScenario: the campaign's first scenario
//   for a campaign game, else the scenario's FileName, briefing on); a
//   recording (RecordingFlag 1) gets the values written; the special flag
//   4 cleared. A network game makes its connections and sets the timing
//   (LAN: retry max(15, response + 2), global max(60, response + 2); an
//   internet game without a precalculated frame rate: max(60, response +
//   2); 600 timeout); the screen faded, cleared and shown, the cursor
//   reset, the sidebar's tab activated (not in Armageddon mode) and
//   redrawn, the player back (WOL::Set_Away(false)). Kept: the input
//   manager and the mouse asked unchecked (FIX SelectGameInputNull,
//   SelectGameMouseNull); an IPXInterfaceClass that cannot be allocated
//   initialized through null (FIX SelectGameIPXAllocNull). Modelling: a
//   movie answer that is none of the movie tables' entries plays nothing
//   (see the body).
// Named by behavior.
bool Select_Game();

// (?) The values a recording carries read back from `file` (ECX, its
// slot 9, in their order): Unsorted::TechLevel and Seed (4 bytes each),
// the scenario's TechLevel (4) and FileName (0x104), Unknown_A8EC90 and
// EventClass::SpecialFlags (4 each), then GameOptionsClass::Instance's
// 0xB8 bytes; "Loaded recording values for scenario : %s" logged with
// the file name. True always. Select_Game holds the same steps inline
// (and stops the theme after them); nothing calls this copy. Wave 23b.
bool Load_Recording_Values(CCFileClass & file);

// (?) Load_Recording_Values' twin: "Saving recording values for scenario
// : %s" logged with the scenario's file name, then the same seven values
// written through `file` (ECX, its slot 12) in the same order. True
// always. Named by behavior; nothing in the executable calls it.
bool Save_Recording_Values(CCFileClass & file);

// (?) A dialog procedure (__stdcall) that ends its dialog on WM_COMMAND:
// with 0 for IDCANCEL (2), 1 for the button 0x53A, 2 for 0x53B (the whole
// wParam compared). 0 for every message. Named by behavior; nothing in
// the executable refers to it.
std::intptr_t OPENYR_CALLBACK Three_Button_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) The movie player's options reset: VQAClass::ClearOptions, then
// SetOption(0). Named by behavior; nothing in the executable calls it.
void Reset_Movie_Options();

// The menus' procedures Select_Game runs (each under its marker in
// game/selectgame.cpp). Each writes the menu's answer through the dialog's DWL_USER:
// - the single player menu (0x52D640, dialog 0x100): StandardWndProc's
//   answer when it is not 0; WM_PAINT sends 0x4F0 to the title picture
//   (0x71A); WM_COMMAND from 0x688 answers 8 (a new campaign), 0x689 9
//   (load), 0x68A 10, 0x579 11 (skirmish), 0x686 0x12 (back), whatever
//   the notification; 0x497 (the start) enables load (0x689) only when
//   a LoadOptionsClass finds a game to load (HasLoadableFile). 0 always
//   otherwise; the answer pointer is not checked;
// - the extras menu (0x52D790, dialog 0x101): the same paint; 0x68D
//   answers 13 (the intro movie), 0x68E 14 (the movies), 0x68F 15 (the
//   credits), 0x686 0x12 (back);
// - the movie list (0x52D870, dialog 0x129): 0x497 fills the list 0x744
//   (GameOptionsClass::Fill_Movie_List) and selects MovieListSelection
//   (the first entry when that fails), or answers -1 without a list;
//   0x686 answers -1 (back); 0x745, or 0x744 with notification 0, keeps
//   the selection in MovieListSelection and answers the entry's item
//   data (an entry of the movie tables) when it is not 0. The answer
//   pointer is checked here;
// - the campaign menu (0x52EC00, dialog 0x94: a CampaignChoice, its
//   Selection and Done). 0x497 (the start): the three buttons' sounds
//   found by name (CampaignMenuSovietSound, ...AlliedSound,
//   ...BootCampSound); while CampaignMenuShowsList is set (never: nothing
//   writes it) the list 0x455 gets each campaign's Description (0x4CD)
//   and its first entry selected, otherwise it is hidden, and OK (0x40E)
//   hidden and disabled; the labels 0x7A7 and 0x7A8 the texts of
//   STT:AlliedCampaignIcon and STT:SovietCampaignIcon (0x4B2); the
//   difficulty slider 0x50F posted 0x4AC, the range 0..2 and
//   Campaign::Difficulty; the buttons 0x6EA (allied), 0x6EC (soviet) and
//   0x6EB (boot camp) each sent 0x4D5 and 0x4D4, 0x6EA and 0x6EC posted
//   0x4D7 with the dialog. WM_NCHITTEST, while no button is pressed
//   (CampaignMenuPressed): the control under the point (the window's
//   corner taken off; ChildWindowFromPointEx skipping hidden ones); a
//   change of control puts the hovered one (CampaignMenuHover) out (0x4D5,
//   0x4D4), forgets the sound to play and sets its clock
//   (CampaignMenuSoundTime) 500 ms on; a button newly hovered is lit
//   (0x4D3) and its sound asked for (CampaignMenuSoundIndex; the boot
//   camp button is lit again on every hit-test); over nothing the hovered
//   one is put out but stays hovered. WM_LBUTTONDOWN over a button: Rules'
//   GUIMainButtonSound played, the button pressed and the mouse captured.
//   WM_LBUTTONUP over the pressed button: its campaign (all1, sov1, tut1:
//   CampaignClass::FindIndex) chosen, the menu done, WasGameSaved cleared,
//   the hovered one put out, the difficulty read (TBM_GETPOS) and the
//   sound asked for played (CampaignMenuSound); over another button the
//   hover moves to it, over nothing else it goes; then the capture is
//   released (when the dialog has it) and nothing is pressed. WM_COMMAND:
//   0x686 (back) answers -1, done; 0x40E (notification 0) the list's
//   selection, done, then the difficulty read. WM_HSCROLL from the slider:
//   the label 0x670 the difficulty's name (TXT_EASY, TXT_NORMAL,
//   TXT_HARD) at the thumb (wParam's high word). 0x4D8 with wParam 0: the
//   hovered button sent 0x4D4. 0 always (after StandardWndProc's answer).
//   Converted in wave 24a.
// Dialog procedures (__stdcall). The first three converted in wave 23b
// (middle range), named by behavior.
std::intptr_t OPENYR_CALLBACK Single_Player_Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
std::intptr_t OPENYR_CALLBACK Extras_Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
std::intptr_t OPENYR_CALLBACK Movie_List_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
std::intptr_t Campaign_Menu_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// (?) What the campaign menu's DWL_USER points at (Select_Game's stack):
// the campaign chosen (-1 none) and whether the menu is done. Named by
// behavior.
struct CampaignChoice
{
	int Selection = -1;  // +0x00
	bool Done = false;   // +0x04
};

// (?) A word the recordings carry (Select_Game and the playback 0x531960
// read it, Select_Game writes it); nothing in the ledger uses it
// otherwise. Zero in the image. Named after its address.
extern int Unknown_A8EC90; // 0xA8EC90

// (?) The campaign menu's sound: the handle (made in place by Select_Game
// each time the menu opens; zero in the image), the audio clock after
// which the hovered button's sound plays, the hovered button (the
// procedure's) and the sound to play (-1 none; the procedure sets it).
// Named by behavior.
extern AudioController CampaignMenuSound;            // 0xA8F300
extern unsigned long long CampaignMenuSoundTime;     // 0xA8F7A0
extern int CampaignMenuHover;                        // 0xA8F7A8
extern int CampaignMenuSoundIndex;                   // 0x825C20

// (?) The campaign menu's own: the three buttons' sounds (found by name
// at the menu's start; -1 in the image), the campaigns they choose ("all1",
// "sov1", "tut1": pointers in the image's data), whether the campaign list
// is shown (never set: nothing writes it) and the button the mouse went
// down on (null: none). Named by behavior.
extern int CampaignMenuSovietSound;            // 0x825C74
extern int CampaignMenuAlliedSound;            // 0x825C78
extern int CampaignMenuBootCampSound;          // 0x825C7C
extern char const * CampaignMenuCampaigns[3];  // 0x825C68
extern bool CampaignMenuShowsList;             // 0xA8F7AD
extern void * CampaignMenuPressed;             // 0xA8F7B0

// (?) Set by Select_Game to 2 when it comes back from the online menus to
// play a game, -1 when the network then failed; nothing in the ledger
// reads it. -1 in the image. Named after its address.
extern int Unknown_825C84; // 0x825C84

// (?) The movie list's last selection (LB_GETCURSEL, -1 none), selected
// again when the list opens. -1 in the image. Named by behavior.
extern int MovieListSelection; // 0x825C80

} // namespace Game
