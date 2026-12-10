#pragma once

// Game-wide variables the converted functions read. Addresses are the
// executable's; names are YRpp's (Fundamentals.h, Unsorted.h) unless marked
// (?), which are named by behavior.

#include "core/basicstructures.h"
#include "platform/systemcall.h"

class AbstractClass;
class ApplicationClass;
class Surface;
template<class T> class DynamicVectorClass;
struct CDTimerClass;
struct SHPStruct;

namespace Unsorted {

// The logic frame counter.
extern int CurrentFrame; // 0xA8ED84

// YRpp RecordFlag RecordingFlag: 1 while the game is being recorded, 2
// while a recording plays back, 4 when recording was asked for on the
// command line.
extern unsigned RecordingFlag; // 0xA8D5F8

// The height of one cell level in leptons (YRpp Fundamentals.h: 104) and of
// a bridge (four levels); the executable keeps both in variables it fills
// at startup, in two copies each: 0xAC13C8 / 0xAC13BC (set by 0x5F37C0, read
// by ObjectClass) and 0x89E7C0 / 0x89E7B4 (set by 0x47B220 and 0x47B2C0 from
// the same cell geometry, read by CellClass). One variable each here.
extern int LevelHeight;  // 0xAC13C8 and 0x89E7C0
extern int BridgeHeight; // 0xAC13BC and 0x89E7B4

// Set by the audio loader around its reads: a failed read of an audio file
// is given up on quietly instead of being reported through CDCheck.
// RawFileClass::ReadBytes clears it.
extern bool IsReadingAudioFile; // 0xB04BEC

// Non-zero while a scenario is being set up (objects placed from the map
// file rather than by play).
extern int ScenarioInit; // 0xA8E7AC

// The "Armageddon" cheat: building placement ignores the proximity rule.
extern bool ArmageddonMode; // 0xA8ED6B

// (?) One of the byte-sized game options at 0xA8B260 (BridgeDestruction,
// Crates, ShortGame, SWAllowed, ...): when set, a player may place
// buildings next to an ally's BaseNormal buildings. Named by behavior.
extern bool & BuildOffAlly; // 0xA8B264, one object with SessionClass::Instance.Config.BuildOffAlly (wave 23b)

// The game option "MCV redeploys" (YRpp Unsorted::MCVRedeploy, a byte
// of SessionClass::Instance at +0xE8): a human's construction yard may
// pack up again.
extern bool & MCVRedeploy; // 0xA8B320, one object with SessionClass::Instance.Config.MCVRedeploy (wave 23b)

// YRpp Unsorted::bVPLRead: the voxel palette lookup was read. While it is
// set, voxels are drawn through the type's caches (BuildingClass::Draw
// keys them by facing and motion frame).
extern bool VPLRead; // 0x887418

// (?) 28: added to a building's 32-step turret facing before
// BuildingClass::Draw decides whether the turret animation goes behind
// the voxel barrel (at 16 or less) or in front. Named by behavior.
extern int BarrelTurretFacingBias; // 0x818CB0

// (?) 1: BuildingClass::Draw makes the turret animation visible for its
// own draw beside the voxel barrel (and hides it again after). Named by
// behavior.
extern bool ShowTurretAnimWithBarrel; // 0x818CB4

// The game option "superweapons allowed" (YRpp GameOptionsType::SWAllowed,
// the byte before BuildOffAlly in SessionClass::Config).
extern bool & SWAllowed; // 0xA8B263, one object with SessionClass::Instance.Config.SWAllowed (wave 23b)

// The game option "crates" (YRpp GameOptionsType::Crates, +0x11 of
// SessionClass::Config): a crate picked up in a multiplayer game puts
// another one on the map (CellClass::CollectCrate).
extern bool & Crates; // 0xA8B261, one object with SessionClass::Instance.Config.Crates (wave 23b)

// YRpp Unsorted::CurrentSWType: the index of the superweapon type the
// player is aiming, -1 for none: the map object's
// DisplayClass::CurrentSWTypeIndex (+0x11B8) by its address.
extern int & CurrentSWType; // 0x8809A0

// YRpp Unsorted::UserInputLocked: set while the player may not give orders
// (the global twin of ScenarioClass::UserInputLocked; the scripted
// input-lock and pause functions of ScenarioClass set and clear both).
extern bool UserInputLocked; // 0xA8ED9C

// YRpp Unsorted::EnableMPDebug: the multiplayer debug text is drawn over
// the screen (GScreenClass::Render calls DrawMPDebugInfo while it is set).
extern bool EnableMPDebug; // 0xA8B8B4

// YRpp SessionClass::DrawMPDebugStats (the session's +0x67D, beside
// EnableMPDebug): DrawMPDebugInfo draws its panel while it is set.
extern bool DrawMPDebugStats; // 0xA8B8B5

// (?) The multiplayer debug text. While Game::Network::LastEventAge is
// not -1, the age in seconds ("%.2f") at (100, 0) of DSurface::Composite
// within 500 by 15, in the colour scheme ColorScheme::Array.Items holds at
// GadgetClass::GetColorScheme() (one past "Grey", as that answers),
// style 6. Then, with DrawMPDebugStats in any game mode but 0, 1 and 2:
// the mouse hidden (slot 3), the panel (0, 300, 639, 230) filled with
// colour 0 (slot 5), nine lines at the left from y 302 in steps of 10 in
// the scheme "Grey" (style 0x19): the frame, the frame rate, MaxAhead,
// IPXManagerClass::ResponseTime in milliseconds, the requested frame rate,
// the first node's Time, Game::Network::RouteResponse in milliseconds,
// the first word of Game::FrameDelayTimer and Game::FrameDelayLeft; then
// IPXManagerClass::DrawDebugInfo and the mouse shown again (slot 4).
// Named by behavior.
void DrawMPDebugInfo();

// YRpp Unsorted::TacticalActive: whether the battlefield is updated and
// drawn; cleared while a full-screen movie or dialog runs and restored
// afterwards (Game::PlayMovieByIndex 0x5BF260 does).
extern bool TacticalActive; // 0xA8E378

// YRpp Unsorted::VoxelLightSource: the direction the voxels are lit from,
// which the single-light voxel drawers hand to
// Drawing::SetupVoxelSingleLighting. Set at start-up by
// VoxelDraw::SetLightAngle (0x754C00); zero until then.
extern Vector3D<float> VoxelLightSource; // 0x887470

// YRpp Unsorted::TechLevel: the tech level of the game being set up (10
// in the executable's data); ScenarioClass::AssignHouses gives it to every
// player's and computer's house.
extern int TechLevel; // 0x822CF4

// (?) An interface pointer (a COM smart pointer: the exit routine 0x40D220
// calls its slot 2, Release, when it is set) that nothing in the
// executable sets or reads; null from the initializer 0x40D200.
// The exit routine releases it (Release_Unknown_87F7B8). Named by address.
extern void * Unknown_87F7B8; // 0x87F7B8

// (?) The interface the word would hold, as far as the exit routine calls
// it: IUnknown's three slots. Named by behavior.
struct Unknown87F7B8Interface
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                    // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                   // +0x08

protected:
	~Unknown87F7B8Interface() = default;
};

// (?) The body of the exit routine 0x40D220: Release (slot 2) of the
// interface in Unknown_87F7B8 when the word is set; the word is left as it
// is. Run once at process exit (globals.cpp).
void Release_Unknown_87F7B8();

// (?) A timer on the system clock (started at start-up by the initializer
// 0x683280 with no time left) that nothing in the executable reads or
// starts again. Named by address.
extern CDTimerClass Unknown_B05478; // 0xB05478

} // namespace Unsorted

namespace Game {

// (?) A wide text of the online code (20 characters up to 0xA8D638; the
// lobby code copies names into it, wcscpy, and compares with it);
// FreeNetworkInterface (0x5DA720) empties it. Named by behavior.
extern WideChar NetworkText[20]; // 0xA8D610

// YRpp Game::Network: the frames an order is sent ahead of its execution
// and the frame rate the game asks for.
namespace Network {
extern int MaxAhead;     // 0xA8B550
extern int RequestedFPS; // 0xA8B558
// YRpp's name (wave 18a): the frames between two sends of a network game's
// events; under CommProtocol 2 the events are executed on its multiples
// only (0 until the session sets it).
extern int FrameSendRate; // 0xA8B554

// (?) Whether the network debug view is on (an int the network event code
// reads, 0x6475F0, 0x64C380): a full event list then hides the debug pages
// (DebugPages::Hide) as it ends the game. Named by behavior.
extern int DebugView; // 0xB04874

// (?) Set when an Internet game ends on a network failure (a full event
// list, a lost connection: 0x652230, 0x6475F0); the code at 0x48CE46 and
// 0x64B2FF writes it too. Nothing converted reads it. Named by behavior.
extern bool AbnormalEnd; // 0xB0BD78

// The values below are named by behavior (?) after the multiplayer debug
// text's labels; their writers (the network event code around 0x64A0C0,
// 0x652110 and 0x64C380) are not converted.

// (?) "Lat Fudge": a latency allowance of the frame-rate code.
extern int LatencyFudge; // 0xA8DB9C

// (?) Set in an Internet game played through a route server: the debug
// text then shows the multicast and route response times.
extern bool UseRouteServer; // 0xA8DBA0

// (?) "Rout resp": the route server's response time (1/60 s steps).
extern unsigned RouteResponse; // 0xA8E2D4

// (?) "Frame", per connection (the debug text shows it negated): the
// frames that player is reckoned behind (0x652110 writes it).
extern int PlayerFrames[8]; // 0xA8DB7C

// (?) "Rout resp", per connection (1/60 s steps).
extern unsigned ConnectionRouteResponse[8]; // 0xAC5210

// (?) The milliseconds between the last network event received and its
// sending (0x64C380 stores timeGetTime() minus the event's time);
// 0xFFFFFFFF (the executable's initial value) before any.
extern unsigned LastEventAge; // 0x8373A0

// (?) "FSPS": frame-sync packets counted since FrameSyncStart (0x649CA0
// and 0x64A000 count them).
extern int FrameSyncCount; // 0xB0487C

// (?) The system clock (SystemTimer::GetTime) when the frame-sync count
// started: the first word of a stopwatch object (its clock at +4 carries
// no data); its static initializer (0x646D90) stores the clock at
// startup, 0 here.
extern int FrameSyncStart; // 0xAC6648
} // namespace Network

// (?) "NFT": the timer the main loop (0x55D360) paces frames with, on the
// system clock (its static initializer, 0x40EB90, starts it at
// timeGetTime(); not here). A CDTimerClass in layout.
extern CDTimerClass FrameDelayTimer; // 0x887328

// (?) "LNFT": the time that timer had left when the main loop last
// looked.
extern int FrameDelayLeft; // 0xABCE04

// Set while a game is in progress (as opposed to the menus).
extern bool IsActive; // 0xA8E9A0

// Set once the scenario has started playing (YRpp Unsorted.h:
// ScenarioStarted).
extern bool ScenarioStarted; // 0xA8ED5C

// (?) The particle system the scenario start (0x684C30) creates at the
// map's corner and the scenario clear (0x6851F0) deletes; a
// ParticleSystemClass, not declared yet. AbstractClass::
// AnnounceExpiredPointer forgets it when it expires. Named by behavior.
extern AbstractClass * ScenarioParticleSystem; // 0xA8ED78

// (?) The audio driver's clock, installed by the sound system; null when
// no sound is running. Named by behavior (Game::AudioGetTime calls it).
extern unsigned long long (*AudioGetTimeCallback)(); // 0x87E848

// The game's window (YRpp Unsorted.h: Game::hWnd), an HWND in the
// executable; null here until a window exists.
extern void * hWnd; // 0xB73550

// The game's module (YRpp Unsorted.h: Game::hInstance), an HINSTANCE in
// the executable (WinMain's first argument); null here. The dialogs are
// made from it (UI::BeginDialog).
extern void * hInstance; // 0xB732F0

// (?) The id of the game's main thread (GetCurrentThreadId), kept by the
// start-up code; the exception filter brings up its dialog only on that
// thread. Zero until then (no initializer). Named by behavior.
extern unsigned MainThreadId; // 0xB730E8

// The version stamp of saved games (YRpp Unsorted.h: Game::Savegame_Magic),
// 0x2B898 in the executable's data: ScenarioClass::SaveGame writes it as
// the save's internal version, and LoadOptionsClass::GetFileEntry marks a
// save with another one as of the wrong version.
extern unsigned Savegame_Magic; // 0x83D560

// (?) The CD the running game wants in the drive: -1 at startup (none
// chosen), -2 when the game runs without CDs, else the disc number
// (0x4790B0 stores it). CCFileClass::CDCheck hands it to the CD prompt.
// Named by behavior.
extern int RequiredCD; // 0x81C1D0

// (?) Where the shutdown of the main window stands: 0 while the game runs,
// 1 once a shutdown asked the window to close (Game::ShutDown, WinMain),
// 2 once the window procedure saw WM_DESTROY (0x777818; it leaves 0
// alone). Game::ShutDown pumps messages while it is 1. Named by behavior.
extern int ShutdownState; // 0xA8EDD8

// (?) The number the game's automation object (Application, 0x89A29C) got
// from RegisterActiveObject in WinMain; 0xFFFFFFFF (-1) for none.
// Game::ShutDown revokes it. Named by behavior.
extern unsigned long ActiveObjectRegistration; // 0x840A74

// (?) The game's automation object (game/applicationclass.h). Named by
// behavior.
extern ApplicationClass Application; // 0x89A29C

// (?) The mouse cursor shapes, MOUSE.SHA loaded whole by the game's init
// (0x52BA60, FileSystem::LoadWholeFileEx), and whether that allocated it.
// Named by behavior.
extern SHPStruct * MouseShape;   // 0xB0BCF0
extern bool MouseShapeAllocated; // 0xB0BCF4

// (?) The tile surface (log "TileSurface"), made by Allocate_Surfaces
// (0x533FD0) as wide as the battlefield and deleted by
// Game::ChangeVideoMode before the surfaces are made again; null until
// then. Named after its log lines; declared here as DSurface's neighbours
// are in graphics/surface.h (MERGE: DSurface::Tile there).
extern Surface * TileSurface; // 0x8872FC

// The class objects WinMain registers with the COM library
// (CoRegisterClassObject), their registration numbers (YRpp
// Game::COMClasses; its static constructor is generated,
// src/game/initialvalues.*). Game::FreeGameData revokes each and empties
// it.
extern DynamicVectorClass<unsigned long> & COMClasses; // 0xB0BC88

// (?) The second number of the game's automation object on the
// running-object table: WinMain registers Application again under
// another class id (0x7E9520, RegisterActiveObject flags 1) and keeps the
// number here; Game::FreeGameData revokes it unchecked. Zero until then.
// Named by behavior.
extern unsigned long ApplicationRegistration; // 0xB0BCEC

// The mutex that marks the game as running (YRpp Game::AppMutex, a
// HANDLE), made by the start-up code; Game::FreeGameData closes it. Null
// until then.
extern void * AppMutex; // 0xB0BCE4

// (?) The autoplay mutex ("01AF9993-3492-11d3-8F6F-0060089C05B1", the
// log lines' AutoPlayMutex): opened and waited on, else made, by the
// start-up code (0x6BBED6); Game::FreeGameData closes it. Null until then.
// Named after its log lines.
extern void * AutoPlayMutex; // 0xB0BCE8

// (?) A pointer nothing in the executable sets: Game::FreeGameData
// deletes it when not null (slot 0 with 1). It lies among DSurface's
// pointers (0x8872FC .. 0x88731C) and is taken for a surface. Null always;
// named by behavior. (Its neighbour in that function, Game::UnusedBuffer,
// is declared with Buffer in runtime/buffer.h.)
extern Surface * UnusedSurface; // 0x887320

} // namespace Game
