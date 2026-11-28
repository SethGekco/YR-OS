#pragma once

#include "runtime/structures.h"
#include "runtime/timer.h"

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

// (?) Frees the game's data at the end (Game::ShutDown's last call): the
// game marked inactive, then in the executable's order the loaded files,
// shapes, drawers and palettes deleted and their pointers cleared, the
// object, colour-scheme, movie, command and light vectors emptied (the
// colour schemes and movies from the front), the INIs cleared, the map's
// cells, zones and radar pictures freed, the screen's surfaces disposed of
// (DirectDrawWrap::DisposeOfStuff), every archive closed (MixFileClass::
// Array and Array_Alt from the front), the many subsystems' own frees, the
// rules, the scenario (its destructor inlined) and the COM class objects
// let go, the automation object's second registration revoked, the
// resource module freed and the two mutexes closed, then the session's
// IPB, the theme, the audio, the string table and the copy protection shut
// down, and the mouse thread stopped last. Named by behavior.
void FreeGameData();

// (?) An empty routine (a lone `ret`) in the dialog code's range,
// FreeGameData's counterpart of the start-up loader's 0x60D430 (also a
// lone `ret`); whatever it once freed is compiled out. Named by behavior.
void FreeDataStub();

// (?) WinMain's "Init Encryption Keys" step (0x6BD71D .. 0x6BD7C5 inside
// WinMain 0x6BB9A0, not a function of its own; System::WinMain,
// game/winmain.h, calls it there):
// the key text built into the game (0x7E1A80, a [PublicKey] block) is read
// through a RAMFileClass into an INIClass (Load without comments), and
// MixFileClass::ArchiveKey becomes its GetPKey(true): the exponent 65537
// and a 319-bit modulus. The log lines around it are compiled out. Named
// by behavior.
void InitEncryptionKeys();

// The game's idle work while something waits on the clock (YRpp's name;
// wave 19a, network pass): the sound is serviced (Audio::Service), the
// first in-game movie asked whether it waits (InGameMovies, slot 2, the
// answer dropped, when the list has one and it is not null); a LAN or
// internet game (GameMode 3 or 4) services its global channel
// (Service_Global_Channel). A modem game (GameMode 1 with ModemFlags bit
// 1, or GameMode 2; GameMode 1 without the bit ends here) services the
// null-modem connection (NullModemClass::Instance.Service) and, while the
// scenario's byte +0x3598 is set (the loading screen of a modem game),
// reads every message waiting there (Get_Message): a progress message
// (its first word 0x6C) of another player (its byte +0x18 not the
// session's +0x28F8) puts that player's percentage (the int at +0x19) on
// the loading screen as player 1 (ProgressScreenClass::SetPlayerProgress,
// position -1, -1; quirk kept: the player's number is not used). An
// internet game (GameMode 4) without WOL::PumpHeld lets the online
// objects pump their messages (WOL::Chat slot 3 while WOL::ChatHeld is
// clear, WOL::NetUtil slot 7) once a second: when the clock in seconds
// (the C runtime's time) differs from WOL::LastPumpTime, which then
// becomes it. Fade_Palette_To gets its address from NukeStrikeAt
// (0x4251F0).
void CallBack();

// (?) CallBack, then false: a callback with a byte answer (no caller in
// the call graph; its address is taken). Named by behavior.
bool CallBack_False();

// (?) CallBack's modem part alone: in a GameMode 2 game, or with the
// session's ModemFlags bit 1 (whatever the mode), the null-modem
// connection is serviced and the loading screen's progress messages read
// as CallBack does. No caller in the call graph (its address is taken).
// Named by behavior.
void Service_Modem_Progress();

// (?) The global channel of a LAN or internet game serviced; CallBack
// calls it in GameMode 3 and 4. The port probes' countdown (PortProbeTimer)
// is made the first time (1,200 system clock ticks, the word at
// 0x81D4E4). Then the message pump (Message_Pump) and the IPX manager's
// Service run. An internet game (GameMode 4) does nothing more while the
// lobby runs (SessionClass::InLobby); otherwise, once the countdown has
// run out (or with the session's unknown_306C set) and while there are
// nodes, after another pump and Service and with nothing waiting to go
// out on the global channel (Global_Num_Send 0), it probes the other
// players' ports (NET_PORT_PROBE, by the debug texts): a 0x5B-byte packet
// of command 0x29 with the first node's name (narrowed) at +4; the route
// off (NetQueue::Route_Off_Online); to each node from the second on with
// a port (SessionClass::Ports, not 0) the packet without an
// acknowledgement to its address and port, a pump and Service; when the
// node is in a player row (PlayerRowNodes, by the narrowed names compared
// without case) and its row's last probe answer (PortProbeTimes, on
// TickStopwatch) is more than 2,400 ticks old (40 seconds), the packet
// again to its "mangled port from pserver" (the word at the node's +0x83)
// when that is not the port and at least 0x400. Then up to 120 ticks
// while the global channel has packets to send, a pump and Service each
// round; the countdown restarts (1,200), unknown_306C is cleared and the
// route on again (Global_Route_On). Unless the lobby runs, every packet
// waiting on the global channel (Get_Global_Message into the session's
// GlobalReceivePacket, GlobalReceiveLength, GlobalReceiveAddress and
// GlobalReceiveProductID) of this game's product (0xAA04) is handled by
// its command, a pump and Service after each (whatever its product):
// - 10: every connection whose address equals the sender's
//   (IPXAddressClass::operator==) is destroyed (SessionClass::
//   Destroy_Connection, error 0; quirk kept: the connection after a
//   destroyed one is passed over);
// - 0xC (a chat): with the session's unknown_23D5 clear or the packet's
//   NameCRC Game::NetworkText's (Name_CRC), and through the route server
//   (Network::UseRouteServer) only when its channels (ChatMask) include
//   the first node's house's (OwnerTalkClass::GetChannel): the line on
//   the message list (the sender's name widened, its colour as the id and
//   the scheme, style 0x4046, ChatTimeout), the incoming message sound
//   (RulesClass::IncomingMessage, panning 0x2000, full volume), the
//   sidebar redrawn (2) and the text copied to SessionClass::LastMessage;
// - 0xF (NET_PROGRESS_REPORT): the first node of the sender's computer
//   (IPXAddressClass::IsSameNode) and name (without case) gets the
//   packet's int at +0x2F on the loading screen (ProgressScreenClass::
//   SetPlayerProgress, that node's index, position -1, -1);
// - 0x10, 0x13: nothing;
// - 0x1C: the packet kept (NetQueue::Keep_Packet);
// - 0x1D (a taunt): checked as a chat (its CRC at +0x35), then played
//   (VoxClass::PlayTaunt with the byte at +0x30) with LANTaunts in a LAN
//   game (3) or WOLTaunts in an internet game (4);
// - 0x20, 0x21, 0x22: a beacon placed (BeaconManagerClass::PlaceBeacon:
//   the house the byte at +0x3C, the position at +0x2F, the slot the byte
//   at +0x3B), deleted (the same house and slot) or given its text (the
//   text at +0x31, the house the byte at +0x30, the slot the byte at
//   +0x2F, not sent on); the bytes read as signed;
// - 0x27 (NET_IM_STILL_HERE): in an internet game through the route
//   server, the first connection whose id is the int at +0x2F is marked
//   heard (NetQueue::Mark_Heard with its index);
// - 0x29 (NET_PORT_PROBE): every node of the sender's computer and name
//   gets its row's PortProbeTimes set to the stopwatch's reading (when it
//   is in a row), and when the sender's port (the address's first word)
//   is not both the node's address's and its Ports entry, that port (1234
//   for 0) becomes its Ports entry and its address's port;
// - 0x2F (NET_PORT_UNREACHABLE): in an internet game with a network
//   interface, the address OwnerTalkClass::Address_Of gives for the
//   sender's name is marked unreachable (UDPInterfaceClass slot 30);
// - any other command: the network dialogs' query answer
//   (NetShare::Answer_Query, with the sender's address).
// The debug prints are compiled out. Named by behavior.
void Service_Global_Channel();

// (?) Service_Global_Channel's countdown to its next port probes (its
// function-local static at 0x89E920, on the system clock; made the first
// time, PortProbeTimerMade, bit 0 of 0x89E950, its destructor registered
// with atexit, nothing to undo here). Named by behavior.
extern CDTimerClass PortProbeTimer; // 0x89E920
extern bool PortProbeTimerMade;

// (?) The placeholder nodes deleted (NetShare::DeletePlaceholders), then
// FreeNetworkInterface's work in line: NetworkText emptied and the
// network interface deleted (slot 0), its pointer cleared. Named by
// behavior.
void FreeNetworkAndPlaceholders();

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
// shown (slot 4) and the answer is true. Kept: the mouse is hidden and
// shown through its pointer unchecked, as the executable does (a missing
// mouse, or one that could not be made, faults) (FIX VideoModeMouseNull:
// nothing asked of a missing one; the body in videomode.cpp).
bool ChangeVideoMode(int width, int height);

// (?) The free space of the current directory's disk in KB
// (0x48DD50): GetDiskFreeSpaceExA's bytes free to the caller when
// kernel32 has it and it answers (only the answer's low byte is tested),
// worked out as (high * 2^32 + low) / 1024 in chopped doubles with the low
// dword added as a SIGNED number (quirk kept: 4 GB short when its top bit
// is set) and truncated to its low 32 bits (_ftol). Otherwise
// GetDiskFreeSpaceA's ((sectors per cluster * bytes per sector) >> 10) *
// free clusters in unsigned 32-bit arithmetic; 0 when that fails too. The
// prints ("Free disk space is %d Mb") are dropped. Named by behavior.
unsigned Free_Disk_Space();

// (?) A fixed random seed for the next game (0xA8ED98): nonzero, it is the
// seed InitRandom takes for a campaign or skirmish game instead of the
// tick count. Nothing in the executable writes it (0 in the image). Named
// by behavior.
extern unsigned FixedSeed;

// YRpp's name (game/gamerandom.cpp): seeds the game's random numbers. A
// new game (no saved game being loaded, SessionClass::LoadGame; no
// recording playing back, RecordingFlag bit 2; the IPB mode 0) of a
// campaign or a skirmish (GameMode 0 or 5) first stirs the time into the
// random straw (RandomStraw::CryptRandom): the milliseconds' low byte
// (Seed_Byte), then bit by bit the second and its four right shifts, the
// minute and its four shifts, the hour, day, weekday, month and year
// (Seed_Bit, GetSystemTime); its seed is FixedSeed when set, else the
// tick count (GetTickCount; quirk kept: the four bytes the straw gives
// into Unsorted::Seed first are overwritten). Every other game keeps
// Unsorted::Seed. Both generators, ScenarioClass::Instance->Random and
// Randomizer::Global, are then made anew from the seed (Randomizer's
// constructor, copied in). The logs ("Init random number", "Seed is
// %08x") are dropped.
void InitRandom();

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
