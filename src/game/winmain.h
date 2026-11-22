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

// (?) The game itself (0x48CCC0, 780 bytes; not converted): Init_Game,
// then rounds of Select_Game and the main loop until the player quits,
// with the exception text written on the way out. A __fastcall (argc in
// ECX, argv in EDX). Named by behavior.
void Main_Game(int argc, char ** argv);

// (?) The automation server written to the registry (0x6BB390, 961 bytes;
// not converted): HKEY_CLASSES_ROOT\WW.TiberianSun.1 and its CLSID, the
// class id's key and its LocalServer32 path (the module's file name).
// Named by behavior.
void Register_Server();

// (?) The game window's class registered and the window made (0x777C30,
// 461 bytes; not converted): "Yuri's Revenge", full screen as a popup or,
// windowed, sized to `width` x `height` with its frame; Game::hWnd. A
// __fastcall (`instance` in ECX, `show` in EDX). Named by behavior.
void Create_Main_Window(void * instance, int show, int width, int height);

// (?) A message box with 16-bit texts (0x734FE0): `text` narrowed into
// 0x1400 bytes and `caption` into 0x800 (WideCharToMultiByte, CP_ACP),
// shown over `window` in style `type` (MessageBoxA); the button pressed.
// A __fastcall (`window` in ECX, `text` in EDX). Deliberate change: a text
// that does not fit is cut and ended (the original leaves it unended).
// Named by behavior.
int Wide_Message_Box(void * window, WideChar const * text, WideChar const * caption, unsigned type);

// (?) The filter WinMain hands SetUnhandledExceptionFilter (0x6BB990, not
// a ledger function): Exceptions::Exception_Handler with the exception's
// code and the pointers. Quirk noted: the body reads the pointers from ECX
// (a __fastcall body) while Windows calls a filter __stdcall, so what it
// reads is whatever ECX holds; here it takes them as its argument. Named
// by behavior.
int Unhandled_Exception_Filter(void const * pointers);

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
