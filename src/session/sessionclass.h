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
// The computer players' settings, one entry per AI slot (YRpp
// AISlotsStruct, 0xA0 bytes).
struct AISlotsStruct
{
	int Difficulties[8] = {}; // +0x00
	int Countries[8] = {};    // +0x20
	int Colors[8] = {};       // +0x40
	int Starts[8] = {};       // +0x60
	int Allies[8] = {};       // +0x80
};

struct GameOptionsType
{
	bool Bases = false;  // +0x08  0xA8B258: players start with a base (an MCV)
	AISlotsStruct AISlots; // +0x2C  (the session's +0x44)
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

	// (?) The player's side for the next game: `side` (Side2 -1), or for
	// -2, random, a side 0 to 9 from the scenario's generator (0 when
	// `random` is false; Side2 -2 either way); idxSide and idxSide2 then
	// take the pair. Named by behavior.
	void SetSide(int side, bool random);

	// (?) The player's colour for the next game: `color` (Color2 -1), or
	// for -2, random, a colour 0 to 7 from the scenario's generator that
	// no lobby player (NodeNameType::Array; a player whose InitialColor is
	// -2 and Color -1 counts as -2) and no computer player
	// (Config.AISlots.Colors) has: a taken one is drawn again (quirk kept:
	// with all eight taken this never ends). 0 when `random` is false;
	// Color2 -2 either way. PlayerColor and unknown_160 then take the
	// pair. Named by behavior.
	void SetColor(int color, bool random);

	// The one session.
	static SessionClass Instance; // 0xA8B238

	int GameMode;                 // +0x00    a GameMode value; 0 is Campaign, which the house functions test
	MPGameModeClass * MPGameMode; // +0x04    the multiplayer game mode being played, null without one
	GameOptionsType Config;       // +0x18
	int PlayerColor = 0;          // +0x15C
	int unknown_160 = 0;          // +0x160  the colour's mark (Color2 copied)
	int idxSide = 0;              // +0x174
	int idxSide2 = 0;             // +0x178  the side's mark (Side2 copied)
	int Color = 0;                // +0x17C
	int Color2 = 0;               // +0x180  -2 for a random colour, -1 for a chosen one
	int Side = 0;                 // +0x184
	int Side2 = 0;                // +0x188  -2 for a random side, -1 for a chosen one
	// YRpp's name: the most players the game takes; the game's setup
	// (0x52BA60) copies RulesClass::Players ([Maximums]) into it, and
	// MPGameModeClass::CreateMPTeams makes one team per player.
	int MPlayerMax = 0;           // +0x310  0xA8B548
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
