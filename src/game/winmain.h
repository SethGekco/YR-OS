#pragma once

#include "core/basicstructures.h"

// The program's start (System::WinMain 0x6BB9A0, Startup.CPP: wave 23a,
// foundation) and the pieces only it calls.

class IBlowfish;

namespace System {

// YRpp System::WinMain (SystemData.h names the address only), the
// executable's entry after the C runtime's start: the instance is kept
// (Game::hInstance) and the main thread's id (Game::MainThreadId). No
// launcher running (CopyProtection::IsLauncherRunning) answers 0. The
// game's mutex "29e3bb2a-2f36-11d3-a72c-0090272fa661" is made
// (Game::AppMutex); when it existed already (ERROR_ALREADY_EXISTS, 0xB7)
// the window of that class is brought forward (SetForegroundWindow,
// ShowWindow SW_RESTORE 9) when there is one, the mutex closed, and 0
// answered. The autoplay mutex "01AF9993-3492-11d3-8F6F-0060089C05B1" is
// then taken (Game::AutoPlayMutex): opened when it exists and waited on
// for up to 30 s (a failed wait closes it again), else made; made when it
// exists already it is closed and 2.5 s slept before the next try, until
// one is held. The command line is split at blanks (strtok) into at most
// 19 trimmed words after the program's own path (argv[0], the module's
// file name), the directory changed to the program's (_splitpath,
// _makepath), and the words parsed (Game::Parse_Command_Line): false
// shuts down (below) and answers 1. RA2MD.INI is read into
// CCINIClass::INI_RA2MD ([Video] VideoBackBuffer, AllowModeToggle,
// ScreenWidth and ScreenHeight; [Network] Socket, the IPX socket's offset
// from 0x4000 when 1 to 0x3FFF, and DestNet, four or more hex bytes
// between dots: the session's destination network), the input manager
// made, and with less than 8 MB of disk free (Game::Free_Disk_Space below
// 0x2000) TXT_CRITICALLY_LOW asked (yes/no): No (7) closes the COM
// library and answers 1. The COM library is opened; the class of
// blowfish.dll is made once (registering the DLL with DllRegisterServer
// first when that fails); the automation server written to the registry;
// 78 class objects registered (the automation factory and 77
// TClassFactory, Game::COMClasses keeping their numbers) and the
// Application object put on the running-object table
// (Game::ApplicationRegistration). A Blowfish class that could not be
// made shows TXT_PREPARECOM_FAILED and exits (1). The encryption keys are
// read, LANGMD.MIX and LANGUAGE.MIX opened with no CD required,
// Game::FreeGameData registered with atexit and the mouse thread started.
// No string table ("ra2md.str") shows a fixed message (MessageBoxA) and
// answers 0; no mouse (SM_MOUSEPRESENT, SM_CMOUSEBUTTONS) shows
// TXT_MOUSE_REQUIRED and exits (1); comctl32.dll older than 4.70 shows
// TXT_DLL_INVALID and exits (1). The map object goes on the
// running-object table (Game::ActiveObjectRegistration). With no screen
// size in the settings the size is 800 x 600 on Windows NT 4 or with more
// than 2 MB of video memory, else 640 x 480. The window is made and
// DirectDraw prepared: with AllowModeToggle at 640 x 480, else at the
// shell size; windowed, the window's and render size are set, otherwise
// the display mode (16 or 8 bits) is set (the shell size failing falls
// back to 640 x 480 once): a failure lets DirectDraw go, shows
// TXT_VIDEO_ERROR and exits (1). The session recording or playback
// (-RECORD, -PLAY) is set up, the primary surface made (not 16 bits:
// TXT_INVALIDMODE and Game::ShutDown), the focus waited for, the
// launcher told (failing: exit 1) and the focus waited for again; the
// debug pages, the planning state, the surfaces, the z and alpha buffers
// and the mouse made; the CD drive chosen, the machine rated, the intro
// flag read ([Intro] Play, written back false when set) and the WOL flag
// set; RA2MD.INI's file object deleted. Then the game runs
// (Game::Main_Game) and the unhandled-exception filter is set. Last the
// screen is cleared, the music and sound shut down, the window asked to
// close (WM_DESTROY) and the messages pumped until it did, the start-up's
// objects freed, the map object taken off the running-object table and the
// COM library closed: 0. A __stdcall with the four WinMain arguments.
int WinMain(void * instance, void * previous, char * commandLine, int show);

} // namespace System

namespace Game {

// (?) The game itself (0x48CCC0; wave 23b, game/maingame.cpp). WinMain
// passes argc in ECX and argv in EDX; neither is read. Init_Game first: a
// negative answer shows TXT_INITGAME_FAILED (caption TXT_SHORT_TITLE,
// narrowed to 0x1400 and 0x800 bytes) in an indirect message box over the
// game window (MB_ICONERROR | MB_SETFOREGROUND | MB_TOPMOST, language
// 0x400) and returns; a positive one returns. On 0 the rounds: while
// Select_Game answers true, ScenarioInit cleared and SelectGameFlag set,
// the screen faded to the temperate palette (15 steps), the input manager
// told (DoSomething); a playback (RecordingFlag 2) hides the mouse and
// clears the two RecordedWords; an internet game (GameMode 4) registers
// its start time and clears StatisticsSent, InternetRoundWord and
// AbnormalEnd; the tool tips set as the options say; the scenario's
// UserInputLocked copied to the global, SpecialDialog cleared,
// SpecialDialogsAllowed set, the session resumed. Then MainLoop runs:
// when it answers true and the round's end handling (0x55CFD0) says the
// game is over the loop ends; otherwise ShowSpecialDialog and the end
// handling again, until it says so. After it the frame art reloaded
// (0x72DFB0), the session paused, ScenarioStarted and TacticalActive
// cleared, the statistics written (Write_MP_Stats), the screen faded to
// black unless Switch16 (30 steps), the dialog frame refreshed, a
// recording or playback's file closed (RecordingFlag 1 or 2); a modem
// game (GameMode 1, 2) signs off and a LAN game (3) frees its network
// interface, unless a playback; any network game (1 to 4) then writes the
// chat settings, unless a playback; a playback ends: its bit cleared,
// GameMode 0, the mouse shown. Last, after the rounds, the mouse's slot 5
// (ReleaseMouse). Named by behavior.
void Main_Game(int argc, char ** argv);

// (?) The network statistics written (0x48E0B0; wave 23b): only in an
// internet game (GameMode 4), into "mpstats.txt" (fopen "wt"; nothing
// when it cannot be opened): the frame, the average frame rate (frames
// over seconds, 0 without seconds), the session's MaxMaxAhead, the
// latency fudge, the game speed; each local address of the network
// interface (when there is one) as four decimal bytes; then for each of
// the eight MPStats entries with a name: the name, the address
// (IPXAddressClass::AsString of the entry's own address), the maximum
// average and maximum round trips, the resends, the frame sync and
// command count stalls, the lost packets and the percent lost. Named by
// behavior.
void Write_MP_Stats();

// (?) A byte Main_Game sets after each Select_Game and hands it in CL
// (0x81D4E0, true at start); Select_Game never reads it. Named by
// behavior.
extern bool SelectGameFlag; // 0x81D4E0

// (?) A word Main_Game clears as an internet game starts (0xB0BDB8);
// nothing in the ledger reads it. Named by behavior.
extern int InternetRoundWord; // 0xB0BDB8

// (0x6BB390 and 0x777C30 are MainWindow::Register_Server and MainWindow::Create, shell/mainwindow.h; wave 23b.)

// (?) A message box with 16-bit texts (0x734FE0): `text` narrowed into
// 0x1400 bytes and `caption` into 0x800 (WideCharToMultiByte, CP_ACP),
// shown over `window` in style `type` (MessageBoxA); the button pressed.
// A __fastcall (`window` in ECX, `text` in EDX). A text that does not fit
// is left unended (see FIX MessageBoxTextEnded, which cuts and ends it).
// Named by behavior.
int Wide_Message_Box(void * window, WideChar const * text, WideChar const * caption, unsigned type);

// (?) The filter WinMain hands SetUnhandledExceptionFilter (0x6BB990, a
// ledger function since wave 25b): Exceptions::Exception_Handler with the exception's
// code and the pointers. Quirk noted: the body reads the pointers from ECX
// (a __fastcall body) while Windows calls a filter __stdcall, so what it
// reads is whatever ECX holds; here it takes them as its argument. Named
// by behavior.
int Unhandled_Exception_Filter(void const * pointers);

// (?) The filter of WinMain's exception frame around Main_Game (0x6BE068):
// Exceptions::Exception_Handler with the exception's code and the
// pointers (GetExceptionInformation; a jump to 0x4C8FE0). Modelling: the
// host has no structured exceptions, so WinMain calls Main_Game plainly
// and nothing calls this. Named by behavior.
int WinMain_Exception_Filter(void const * pointers);

// (?) The handler of the same frame (0x6BE075): the stack put back, then
// what WinMain does after the game, unchecked as there: the unhandled
// exception filter set (Unhandled_Exception_Filter), the mouse hidden
// (slot 3), the hidden surface filled with 0 (slot 6) and shown
// (DisplayClass::UpdatePrimarySurface), ShutdownState 1, the music
// cleared, the sound shut down, WM_DESTROY posted to the game window and
// the messages pumped while ShutdownState stays 1; then the shared
// shutdown (0x6BE0EB) and WinMain's answer 0. Modelling: as for the
// filter, nothing calls it on the host. Named by behavior.
int WinMain_Exception_Handler();

} // namespace Game

// (?) The COM smart pointer WinMain holds its DLL check's object in (a
// _com_ptr_t of IUnknown, IID 0x817BC0, on its stack: the interface
// pointer only). The one class it is used for is the Blowfish cipher's,
// whose objects are IBlowfish (IUnknown's three slots first), so the
// pointer is held as one. Named by behavior.
struct UnknownPointer
{
	// (?) A new object of `classId` (0x6BEDB0, a __thiscall): the one held
	// is released first (slot 2; the pointer is left as it was). With
	// CLSCTX_LOCAL_SERVER or CLSCTX_REMOTE_SERVER in `context` (0x14) it is
	// made as IUnknown into a temporary (CoCreateInstance), run (OleRun),
	// asked for IUnknown into this pointer (slot 0) and the temporary
	// released (slot 2); otherwise made straight into this pointer. The
	// first failing HRESULT, else the last call's.
	long CreateInstance(ClassID const & classId, void * outer, unsigned context);

	// (?) The object held released (0x6C61C0, slot 2) when there is one;
	// the pointer is left as it was.
	void Release();

	IBlowfish * Pointer = nullptr; // +0x00
};
