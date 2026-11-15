#pragma once

#include "runtime/structures.h"

// Free functions of the game that YRpp lists under Game:: (Unsorted.h). The
// variables are in game/globals.h.
namespace Game {

// Half of [AudioVisual] Gravity: the rate floating things (parachutes,
// debris) fall at. The executable leaves the product on the x87 stack;
// halving is exact, so a double carries it.
double GetFloaterGravity();

// (?) What is added to the depth of an explosion animation at `coords`: -15
// wherever it is (the position is not looked at). Named by behavior: every
// caller hands the answer to the AnimClass constructor as its ZAdjust.
int GetExplosionZAdjust(CoordStruct coords);

// The audio clock: what the installed AudioGetTimeCallback (globals.h)
// answers, 0 while none is installed.
unsigned long long AudioGetTime();

// (?) Asks about the processor: runs the two tests of platform/cpu.h
// (CPU::DetectMMX, then CPU::DetectCMOV), stores whether MMX is there in
// `*hasMMX` and the processor family (CPU::Family, read as a signed byte)
// in `*family`, and, when `vendor` is not null, copies up to `size`
// characters of the vendor text into it (strncpy: zero-filled, not
// terminated when the text is as long as the buffer). The family's address
// arrives in ECX and the flag's in EDX; neither is checked for null. Named
// by behavior.
void IdentifyProcessor(int * family, bool * hasMMX, char * vendor, int size);

// (?) The processor's kind as the sync files name it (wave 18a): the two
// tests run (CPU::DetectMMX, CPU::DetectCMOV); -1 when the family or the
// model is 0; 7 or 8 when the vendor text (a copy of at most 64
// characters) equals "AuthenticAMD" or "CyrixInstead" ignoring case (quirk
// kept: once CPUID answered the text has a space behind its twelve
// characters, so neither ever matches); else by the family (read as a
// signed byte): 4 gives 0, 5 gives 1, 6 goes by the model (3 and 5: 3; 6:
// 5; 7, 8 and 10: 4; any other, a negative one included, 2), any other
// family 6. Named by behavior.
int Processor_Kind();

// (?) The name of Processor_Kind's answer: "486", "Pentium", "Pentium
// Pro", "Pentium II", "Pentium III", "Celeron", "Pentium 4", "AMD",
// "Cyrix" (the table at 0x822C54); "Unknown" outside 0..8. Named by
// behavior.
char const * Processor_Name();

// (?) A predicate that always answers no (`xor al, al; ret`); whatever it
// once asked is compiled out. The map's cell allocation calls it and drops
// the answer; the light sources' update chooses its next pause by it (50
// rather than 1). Named by behavior.
bool AlwaysFalse();

// (?) An empty routine (a lone `ret`) the session's pause
// (SessionClass::Pause) calls before it stops the movies and the sounds;
// whatever it once did is compiled out. Named by behavior.
void PauseStub();

// (?) Ends the program with exit code `code` (the C runtime's exit,
// 0x7CBDDC: atexit functions and static destructors run). A __fastcall
// function (the code in ECX). Named by behavior.
[[noreturn]] void Exit(int code);

// (?) The shutdown before an emergency exit: ShutdownState becomes 1 and
// WM_DESTROY (2) is posted to the main window; while the window exists
// the message pump (0x5D4D50) runs until ShutdownState is no longer 1.
// Then the automation object's registration is revoked (once; it becomes
// -1), the object is disconnected and OLE closed; the mouse is released
// (slot 5) and deleted, the pointer cleared; an allocated MouseShape is
// freed (see the body) and no longer allocated; WM_QUIT is posted (code
// 0), and the network interface (0x5DA720) and the game's data (0x6BE1C0)
// are freed. Named by behavior.
void ShutDown();

// (?) Empties NetworkText (its first character) and deletes the network
// interface (WinsockInterfaceClass::Instance, slot 0), clearing the
// pointer. Named by behavior.
void FreeNetworkInterface();

// (?) Frees the game's data at the end (2,697 bytes, 42 callees, among
// them 0x5DA720). Not converted: a pending seam whose test handler has
// the signature void(). Named by behavior.
void FreeGameData();

// (?) WinMain's "Init Encryption Keys" step (0x6BD71D .. 0x6BD7C5 inside
// WinMain 0x6BB9A0, not a function of its own; WinMain is not converted):
// the key text built into the game (0x7E1A80, a [PublicKey] block) is read
// through a RAMFileClass into an INIClass (Load without comments), and
// MixFileClass::ArchiveKey becomes its GetPKey(true): the exponent 65537
// and a 319-bit modulus. The log lines around it are compiled out. Named
// by behavior.
void InitEncryptionKeys();

// The game's idle work while something waits on the clock (YRpp's name):
// the sound and the network sessions are serviced (323 bytes, with the
// 2,352 bytes of 0x48D1E0 for an internet game). Not converted: a pending
// seam (runtime/pending.h) whose test handler has the signature void().
// Fade_Palette_To gets its address from NukeStrikeAt (0x4251F0).
void CallBack();

// (?) Switches the game's window and display to `width` x `height` (a
// __fastcall: width in ECX, height in EDX); named by behavior after its log
// lines ("About to set video mode", "Mode change complete"). The old
// render size (Drawing::RenderWidth / RenderHeight) and the six Drawing
// shifts are kept, the mouse hidden (slot 3) and the blits waited for
// (Wait_Blit). Windowed (DSurface::WindowedMode): WindowBounds becomes
// {0, 0, width, height} and so does the render size. Full screen: the
// mouse (slot 0) and DSurface::Primary are deleted and the mode set
// (Set_Video_Mode, 16 bits); when that fails the primary surface is made
// again (DSurface::Create_Primary), a new mouse is made on it with the
// cursor shapes (MOUSE.SHA) at frame 0, the map's cursor is reset
// (SetCursor and UpdateCursor, 0 and false), the mouse shown (slot 4) and
// the answer is false; else WindowBounds becomes {0, 0, width, height}.
// Then DSurface::Alternate, Hidden, the tile surface, Sidebar and Composite
// are deleted; full screen the window is sized (SetWindowPos, no move) and
// the primary made again, windowed the window is sized to fit that client
// area (AdjustWindowRectEx with its styles and menu, MoveWindow at the
// origin, repainted). The surfaces are made again (Allocate_Surfaces:
// WindowBounds; the battlefield's width (TacticalClass::ViewBounds) twice
// and the sidebar's 168 pixels, all of WindowBounds' height; false);
// DSurface::Temp becomes Hidden; the converts are repacked for the new
// shifts (ConvertClass::RepackAll with the old ones). Without a mouse one
// is made as above, else its ConfiningRect is recalculated. The view is
// set to TacticalClass::ViewBounds (Set_View_Dimensions), the shell frame
// laid out for the new render size, the tab layer laid out (0x6D03A0),
// shown (TabClass::Activate(1)) and laid out again (SidebarClass::InitGUI)
// and the sidebar redrawn (2). Every dialog on the dialog stack, top
// first, frees its picture (OwnerDraw::FreeCacheSurface) and is laid out
// for the new size from the old (UpdateControlPosition). The mouse is
// shown (slot 4) and the answer is true. Deliberate guards: a missing mouse
// is neither hidden nor shown (the original calls through null).
bool ChangeVideoMode(int width, int height);

namespace Network {

// YRpp's name: the network set up for a game. False when the IPX manager
// cannot be started (IPXManagerClass::Init, 0x540A80). Otherwise, in a
// game other than an Internet one (GameMode 4) with a -DESTNET address
// (SessionClass::HasDestNet), its network number is read out
// (IPXAddressClass::Get) and the global channel's translation turned off
// (IPXManagerClass::Clear_Global_Translation, which does not look at the
// number). True.
bool Init();

} // namespace Network

} // namespace Game
