#pragma once

// Game-wide variables the converted functions read. Addresses are the
// executable's; names are YRpp's (Fundamentals.h, Unsorted.h) unless marked
// (?), which are named by behavior.

class AbstractClass;

namespace Unsorted {

// The logic frame counter.
extern int CurrentFrame; // 0xA8ED84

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
extern bool BuildOffAlly; // 0xA8B264

// The game option "MCV redeploys" (YRpp Unsorted::MCVRedeploy, a byte
// of SessionClass::Instance at +0xE8): a human's construction yard may
// pack up again.
extern bool MCVRedeploy; // 0xA8B320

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
extern bool SWAllowed; // 0xA8B263

// YRpp Unsorted::CurrentSWType: the index of the superweapon type the
// player is aiming, -1 for none (uninitialized storage: 0 until set).
extern int CurrentSWType; // 0x8809A0

// YRpp Unsorted::UserInputLocked: set while the player may not give orders
// (the global twin of ScenarioClass::UserInputLocked; the scripted
// input-lock and pause functions of ScenarioClass set and clear both).
extern bool UserInputLocked; // 0xA8ED9C

// YRpp Unsorted::TacticalActive: whether the battlefield is updated and
// drawn; cleared while a full-screen movie or dialog runs and restored
// afterwards (Game::PlayMovieByIndex 0x5BF260 does).
extern bool TacticalActive; // 0xA8E378

} // namespace Unsorted

namespace Game {

// YRpp Game::Network: the frames an order is sent ahead of its execution
// and the frame rate the game asks for.
namespace Network {
extern int MaxAhead;     // 0xA8B550
extern int RequestedFPS; // 0xA8B558
} // namespace Network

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

// (?) The CD the running game wants in the drive: -1 at startup (none
// chosen), -2 when the game runs without CDs, else the disc number
// (0x4790B0 stores it). CCFileClass::CDCheck hands it to the CD prompt.
// Named by behavior.
extern int RequiredCD; // 0x81C1D0

} // namespace Game
