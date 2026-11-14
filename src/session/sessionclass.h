#pragma once

struct IStream;

#include "core/basicstructures.h"
#include "ipx/ipxaddressclass.h"
#include "runtime/vectorclass.h"

struct AudioLevelsTag;
struct NodeNameType;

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
// SessionClass::Config at +0x18). Only Bases and AIPlayers are declared; the bytes at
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

// The game's options (YRpp GameModeOptionsClass, 0x12C bytes; the
// session's +0x18, 0xA8B250). Names from YRpp.
struct GameOptionsType
{
	// YRpp's name: the index of the multiplayer game mode chosen
	// (MPGameModeClass::Get takes it).
	int MPModeIndex = 0;         // +0x00  0xA8B250
	int ScenarioIndex = 0;       // +0x04
	bool Bases = false;          // +0x08  0xA8B258: players start with a base (an MCV)
	int Money = 0;               // +0x0C
	bool BridgeDestruction = false; // +0x10
	bool Crates = false;         // +0x11
	bool ShortGame = false;      // +0x12
	bool SWAllowed = false;      // +0x13
	bool BuildOffAlly = false;   // +0x14
	int GameSpeed = 0;           // +0x18
	bool MultiEngineer = false;  // +0x1C
	int UnitCount = 0;           // +0x20
	int AIPlayers = 0;           // +0x24  0xA8B274: how many computer players the game adds
	int AIDifficulty = 0;        // +0x28
	AISlotsStruct AISlots;       // +0x2C  (the session's +0x44)
	bool AlliesAllowed = false;  // +0xCC
	bool HarvesterTruce = false; // +0xCD
	bool CaptureTheFlag = false; // +0xCE
	bool FogOfWar = false;       // +0xCF
	bool MCVRedeploy = false;    // +0xD0
	unsigned short MapDescription[45] = {}; // +0xD2  wide characters

	// (?) The options into a saved game (thiscall; the object writer
	// Game::Save_All calls it in skirmish): the size (4 bytes, 0x12C), then
	// the object's 0x12C bytes (Pack_Image). False without a stream or when
	// a write fails; true otherwise. Named by behavior.
	bool Save(IStream * stream) const;

	// (?) Its partner (Game::Load_All calls it in skirmish): the size
	// (4 bytes, read into the slot of the stream argument), then, when it
	// is 0x12C, that many bytes over the object (Unpack_Image) and
	// ScenarioIndex set to -1 whether the read worked or not. False
	// without a stream, when a read fails or for another size (the object
	// untouched then); true otherwise. Named by behavior.
	bool Load(IStream * stream);

	// Not game functions: the object as the executable writes it (its
	// memory, 0x12C bytes), each field at its offset, the padding bytes
	// zero; and the inverse (the padding ignored).
	static int const ImageSize = 0x12C;
	void Pack_Image(unsigned char * image) const;
	void Unpack_Image(unsigned char const * image);
};

// The multiplayer/session state (global instance at 0xA8B238). Only the
// fields the converted functions read are declared; names from YRpp's
// SessionClass.h (MasterPlayerID and MasterPlayerName from its accessors).
// Converted from gamemd 0x69BBE0 / 0x697E70 / 0x6977C0.
class SessionClass
{
public:
	// Non-zero while an in-game frame is running (set by the resume routine
	// at 0x69BAB0, cleared by Pause, 0x69BB40); the owner-draw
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

	// (?) The side SetSide chose: idxSide, or -2 while its mark idxSide2
	// is -2 (random). Named by behavior.
	int GetChosenSide() const;

	// (?) The colour SetColor chose: PlayerColor, or -2 while its mark
	// unknown_160 is -2 (random). Named by behavior.
	int GetChosenColor() const;

	// (?) Whether the scenario file is the random map's, "RandMap.Sed"
	// (case-insensitive). Named by behavior.
	bool IsRandomMap() const;

	// The one session.
	static SessionClass Instance; // 0xA8B238

	// (YRpp: Resume) The game picks up after a dialog: nothing when a
	// frame is running already (InGameFrameActive) or no game is
	// (Game::IsActive). Otherwise InGameFrameActive is set, the game
	// speed saved in SavedGameSpeed unless one is saved, and a campaign
	// played at speed 2. Unless the scenario has the input locked already
	// it is locked (ScenarioClass::LockUserInput) until three frames from
	// now (InputUnlockFrame). The mouse is captured unless it is, and the
	// level set at PausedLevels turned up to full (0x4000, at once).
	void Resume();

	// (?) The game stops for a dialog, Resume's counterpart: nothing
	// unless a frame is running (InGameFrameActive), which is cleared.
	// The game speed saved in SavedGameSpeed is put back (and forgotten);
	// then the empty Game::PauseStub, the in-game movies stopped
	// (Game::StopInGameMovies), the sound effects (Audio::StopEffects),
	// the tracked sounds, the announcer and its second stream; the level
	// set at PausedLevels set to full (0x4000, at once), the game's
	// tooltips switched off (ToolTipManager::GameInstance, when there is
	// one), the mouse released when it is captured and its cursor hidden,
	// and the input unlock frame cleared. Named by behavior.
	void Pause();

	// (?) The game speed Resume saved, -1 when none is (Pause
	// 0x69BB40 puts it back). Named by behavior.
	static int SavedGameSpeed; // 0x83ED20

	// (?) The level set Resume turns up to full and Pause
	// sets again (the pointer at 0x87E758, one of the eight sets the
	// sound system's start 0x406B10 makes; null until then). Named by
	// behavior; it lives here until the audio code declares it (MERGE).
	static AudioLevelsTag * PausedLevels; // 0x87E758

	// (?) The four texts of the connection wait choices, TXT_CWAIT_STAR70,
	// TXT_CWAIT_70NUM, TXT_CWAIT_1170 and TXT_CUSTOM (the pointers at
	// 0x83ED04), each looked up in the string table and copied with the
	// runtime's _wcsdup (malloc) onto WaitTexts; a copy the list cannot
	// take (full and unable to grow) is lost (quirk kept). Named by
	// behavior; StringTable::LoadFile calls it.
	void LoadWaitTexts();

	int GameMode;                 // +0x00    a GameMode value; 0 is Campaign, which the house functions test
	MPGameModeClass * MPGameMode; // +0x04    the multiplayer game mode being played, null without one
	int unknown_08 = 0;           // +0x08
	int unknown_0C = 0;           // +0x0C    (?) the owner-drawn match dialog's back button says WOL:WDTMatchBack at 3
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
	// YRpp's name: the player at this computer watches the game (a BOOL;
	// RadarClass::SetMode keeps a defeated observer's radar on).
	int MultiplayerObserver = 0;  // +0x300  0xA8B538
	char ScenarioFilename[0x202] = {}; // +0x6A8  0xA8B8E0 (YRpp)
	// (?) Whether a new chat line types itself out in a LAN game
	// (GameMode 3) and in an Internet game (4): two bytes YRpp does not
	// name (inside its unknown_8AA), read by MessageListClass::AddMessage.
	// Named by behavior.
	bool AnimateLanMessages;      // +0x1FC0  0xA8D1F8
	bool AnimateInternetMessages; // +0x1FC1  0xA8D1F9
	// (?) The player node shown in each of the eight player rows of the
	// multiplayer setup dialog (one of NodeNameType::Array's, or a
	// placeholder such as NodeNameType::OpenObserverSlot); the dialog
	// support code (GDlgSupp) reads it unchecked by row. Inside YRpp's
	// unknown_2854 run. Named by behavior.
	NodeNameType * PlayerRowNodes[8] = {}; // +0x2858  0xA8DA90
	DynamicVectorClass<WideChar *> WaitTexts; // +0x292C (?) malloc'd; the destructor (0x697840, not converted) frees them with free
	WideChar MasterPlayerName[21]; // +0x3020  the host's name
	bool InGameFrameActive;       // +0x30D8
	int MasterPlayerID;           // +0x3074  the host's house index, -1 when none

	// One connection's network statistics (YRpp's MPStats entry; 0x68
	// bytes), filled by IPXManagerClass::Update_Stats.
	struct MPStatsType
	{
		char Name[64] = {};          // +0x00
		int MaxRoundTrip = 0;        // +0x40  ms
		int Resends = 0;             // +0x44
		int Lost = 0;                // +0x48
		int PercentLost = 0;         // +0x4C
		int MaxAvgRoundTrip = 0;     // +0x50  ms
		int FrameSyncStalls = 0;     // +0x54
		int CommandCoundStalls = 0;  // +0x58  (YRpp's spelling)
		IPXAddressClass Address;     // +0x5C
	};
	MPStatsType MPStats[8];          // +0x33C  0xA8B574, by connection slot

	// (?) A port per node, by the node's place in NodeNameType::Array:
	// where a message to that player goes (IPXManagerClass's
	// Send_Named_Message, Port_Of_House). Named by behavior.
	unsigned short Ports[8] = {};    // +0x307A  0xA8E2B2

	// (?) The port (Ports) of the node whose HouseIndex is `house`; 0 when
	// no node has it. Named by behavior.
	unsigned short Port_Of_House(int house) const;

	// (?) The port of node slot `index` taken out: the ports after it move
	// down one, the last (the eighth) keeps its value. Nothing for an index
	// of 7 or more. Named by behavior.
	void Remove_Port(int index);
};
