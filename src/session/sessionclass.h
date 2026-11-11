#pragma once

#include "core/basicstructures.h"

class HouseClass;
class MPGameModeClass;

// The kinds of game (YRpp GameMode); SessionClass::GameMode holds one.
enum class GameMode : int
{
	Campaign = 0,
	LAN = 3,
	Internet = 4,
	Skirmish = 5,
};

// The options a multiplayer game is set up with (YRpp GameOptionsType,
// SessionClass::Config at +0x18). Only Bases is declared; the bytes at
// +0x10 .. +0x14 (BridgeDestruction, Crates, ShortGame, SWAllowed,
// BuildOffAlly) are read through Unsorted::SWAllowed and
// Unsorted::BuildOffAlly (game/globals.h) until the struct is completed
// (MERGE).
struct GameOptionsType
{
	bool Bases = false;  // +0x08  0xA8B258: players start with a base (an MCV)
};

// The multiplayer/session state (global instance at 0xA8B238). Only the
// fields the converted functions read are declared; names from YRpp's
// SessionClass.h (MasterPlayerID and MasterPlayerName from its accessors).
// Converted from gamemd 0x69BBE0 / 0x697E70.
class SessionClass
{
public:
	// Non-zero while an in-game frame is running (set by the resume routine
	// at 0x69BAB0, cleared by the pause routine at 0x69BB40); the owner-draw
	// painter uses it to pick the dialog backdrop.
	bool IsInGameFrameActive() const;

	// Whether `who` (the player at this computer when null) is the game's
	// master: on the internet the house with MasterPlayerID, or named
	// MasterPlayerName when no id is set; otherwise the first human house
	// that is not defeated.
	bool Am_I_Master(HouseClass * who) const;

	// The one session.
	static SessionClass Instance; // 0xA8B238

	int GameMode;                 // +0x00    a GameMode value; 0 is Campaign, which the house functions test
	MPGameModeClass * MPGameMode; // +0x04    the multiplayer game mode being played, null without one
	GameOptionsType Config;       // +0x18
	// (?) Whether a new chat line types itself out in a LAN game
	// (GameMode 3) and in an Internet game (4): two bytes YRpp does not
	// name (inside its unknown_8AA), read by MessageListClass::AddMessage.
	// Named by behavior.
	bool AnimateLanMessages;      // +0x1FC0  0xA8D1F8
	bool AnimateInternetMessages; // +0x1FC1  0xA8D1F9
	WideChar MasterPlayerName[21]; // +0x3020  the host's name
	bool InGameFrameActive;       // +0x30D8
	int MasterPlayerID;           // +0x3074  the host's house index, -1 when none
};
