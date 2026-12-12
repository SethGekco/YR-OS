#pragma once

#include <cstdio>

struct IStream;

#include "core/basicstructures.h"
#include "file/ccfileclass.h"
#include "ipx/ipxaddressclass.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "session/globalpackettype.h"

struct AudioLevelsTag;
struct NodeNameType;

class CellClass;
class HouseClass;
class MPGameModeClass;
class MultiMission;

// The kinds of game (YRpp GameMode); SessionClass::GameMode holds one.
enum class GameMode : int
{
	Campaign = 0,
	LAN = 3,
	Internet = 4,
	Skirmish = 5,
};

// The options a multiplayer game is set up with (YRpp GameOptionsType,
// SessionClass::Config at +0x18). Crates, SWAllowed, BuildOffAlly and
// MCVRedeploy are the same bytes as Unsorted::Crates, SWAllowed,
// BuildOffAlly and MCVRedeploy (game/globals.h binds those names to these
// fields, wave 23b).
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
	// (?) The byte after MultiEngineer, which YRpp leaves as padding; the
	// session's constructor (0x6970A0) clears it. Named after its offset.
	bool unknown_1D = false;     // +0x1D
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

	// (?) No computer players: AIPlayers 0, every slot's country and
	// colour -1 (the difficulties, starts and allies stay). Named by
	// behavior.
	void Clear_AI_Players();
	void Unpack_Image(unsigned char const * image);
};

// (?) A line of the co-operative campaign's score table (0x70 bytes; the
// session's eight at +0x1FC4, filled by CoopCampaignDialog::
// Fill_Score_Table 0x46DA70 and read by the score dialogs). Only the first
// entry of each four-word column is written there. Named by behavior
// after the debug text "Lost", "Kills", "Built", "Score" (0x81B3D8).
struct CampaignScoreType
{
	WideChar Name[20] = {}; // +0x00  the house's UIName (wcscpy)
	int Color = 0;          // +0x28  the house's ColorSchemeIndex
	int Survived = 0;       // +0x2C  1 for a house not defeated (shown "Winner"), else 0 ("Loser")
	int Lost[4] = {};       // +0x30  its units and buildings destroyed (TotalKilledUnits + TotalKilledBuildings)
	int Kills[4] = {};      // +0x40  what it destroyed of every house (KilledUnitsOfHouses and KilledBuildingsOfHouses)
	int Built[4] = {};      // +0x50  Lost and the four active counters' totals
	int Score[4] = {};      // +0x60  PointTotal, when above 0
};
static_assert(sizeof(CampaignScoreType) == 0x70);

class CCINIClass;
class INIClass;

// The settings a kind of multiplayer game was last set up with (YRpp
// SessionOptionsClass; 0x7C bytes; SessionClass's Skirmish, LAN and WOL),
// kept in RA2MD.INI.
struct SessionOptionsClass
{
	// The defaults SessionClass's constructor gives its three sets
	// (0x697050): GameMode 0, ScenIndex 0, GameSpeed 1, Credits 10000,
	// UnitCount 10, the five flags (ShortGame .. CratesAppear) true and
	// the eight slots (three integers each) 0.
	SessionOptionsClass();

	// (?) The options written to `section` of `ini`: GameMode (MPGameMode),
	// ScenIndex, GameSpeed, Credits, UnitCount (integers), ShortGame,
	// SuperWeaponsAllowed, BuildOffAlly, MCVRepacks, CratesAppear (yes or
	// no) and Slot01 .. Slot07 (SlotData 1 .. 7, three integers each; slot
	// 0 is not written). Named by behavior.
	void Write(INIClass * ini, char const * section) const;

	// (?) Write's counterpart: the INI's section lookup reset (INIClass::
	// Reset) and the options read from `section` of `ini`. The defaults:
	// GameMode the first game mode's index (MPGameModeClass::FirstMode;
	// read through null without one; see FIX SessionOptionsNoMode), ScenIndex 0, the rest the rules'
	// (RulesClass::Instance: GameSpeed, Money, UnitCount, ShortGame,
	// SuperWeaponsAllowed, BuildOffAlly, MCVRedeploys, Crates). Slot01 ..
	// Slot07 as three integers each (INIClass::Read3Integers) into
	// SlotData 1 .. 7, defaulting to `firstSlotDefault` (slot 1) or
	// `slotDefault` (the others), -2, -2. Named by behavior.
	void Read(INIClass * ini, char const * section, int slotDefault, int firstSlotDefault);

	int MPGameMode = 0;               // +0x00
	int ScenIndex = 0;                // +0x04
	int GameSpeed = 0;                // +0x08
	int Credits = 0;                  // +0x0C
	int UnitCount = 0;                // +0x10
	bool ShortGame = false;           // +0x14
	bool SuperWeaponsAllowed = false; // +0x15
	bool BuildOffAlly = false;        // +0x16
	bool MCVRepacks = false;          // +0x17
	bool CratesAppear = false;        // +0x18
	int SlotData[8][3] = {};          // +0x1C  (YRpp Vector3D<int>)
};

// (?) A serial port's settings (0x70 bytes): SessionClass's
// SerialDefaults and the head of each phone book entry, under the INI keys
// RA2MD.INI keeps them by. Named by behavior.
struct SerialSettingsType
{
	int Port = 0;                 // +0x00  written in hexadecimal
	int IRQ = 0;                  // +0x04
	int Baud = 0;                 // +0x08
	int DialMethod = 0;           // +0x0C  0 tone ("T"), 1 pulse ("P")
	int InitStringIndex = 0;      // +0x10
	int CallWaitStringIndex = 0;  // +0x14
	int Compression = 0;          // +0x18
	int ErrorCorrection = 0;      // +0x1C
	char CallWaitString[16] = {}; // +0x20
	char ModemName[64] = {};      // +0x30
};
static_assert(sizeof(SerialSettingsType) == 0x70);

// (?) A phone book entry: its serial settings, then the name and the
// number written before them ("%s|%s|%x|...", 0x83F384). 0xB0 bytes: the
// entry is allocated with 0xB0 and copied as 0x2C dwords (Edit_Entry,
// 0x631500), so the number has 0x16 bytes. Named by behavior.
struct PhoneEntryType
{
	SerialSettingsType Settings; // +0x00
	WideChar Name[21] = {};      // +0x70  wide text (0x2A bytes); Write_Settings prints its bytes as narrow
	char Number[0x16] = {};      // +0x9A
};
static_assert(sizeof(PhoneEntryType) == 0xB0);

// The multiplayer/session state (global instance at 0xA8B238). Only the
// fields the converted functions read are declared; names from YRpp's
// SessionClass.h (MasterPlayerID and MasterPlayerName from its accessors).
// Converted from gamemd 0x69BBE0 / 0x697E70 / 0x6977C0.
class SessionClass
{
public:
	// The session's defaults (the static Instance's; the executable makes
	// it before main). See sessionclass.cpp for each field's value. The
	// message list (+0xA28) and the lobby's node list (+0x283C) are
	// MessageListClass::Instance and NodeNameType::Array here, statics of
	// their own whose constructors run by themselves; MaxAhead (+0x318),
	// FrameSendRate (+0x31C), EnableMultiplayerDebug (+0x67C),
	// DrawMPDebugStats (+0x67D), the record bits (+0x23C0), the network
	// text (+0x23D8), LatencyFudge (+0x2964), the route server's flag
	// (+0x2968), address (+0x296C), own port (+0x2984) and response
	// (+0x309C) and the loopback address (+0x2978) are globals here
	// (Game::Network::MaxAhead, FrameSendRate, LatencyFudge, UseRouteServer
	// and RouteResponse, Unsorted::EnableMPDebug, DrawMPDebugStats and
	// RecordingFlag, Game::NetworkText, RouteServer::Address and OwnPort,
	// UDPInterfaceClass::LoopbackAddress), which the constructor sets or
	// whose own constructors run (MERGE: these members).
	SessionClass();

	// (?) The session written to `file` as text (fprintf): the scenario
	// (a bad index, below 0, is reported as "BOGUS scenario index!?!" and
	// becomes 0), the handle, each player's address of the lobby list
	// (NodeNameType::Array, the first MPlayerCount of them: four network
	// bytes, ":", six node bytes, "%02X" each), the router's address
	// (SessionClass::Instance's, whatever `this` is), then MaxAhead,
	// LoadGame, PrefColor, ColorIdx, House, NumPlayers, the options
	// (Bases, Credits, BridgeDestruction, Goodies, Ghosts, UnitCount,
	// AIPlayers, AIDifficulty), ObiWan and the type (IPX for GameMode 3,
	// INTERNET for 4, !!Unknown!! otherwise). Quirk kept: the scenario
	// is the mission's wide description printed with "%s" (its first
	// character for a plain one). True. No caller in the executable.
	// Named by behavior.
	bool Dump(std::FILE * file);

	// The session's teardown: every string in InitStrings is
	// freed (operator delete) and taken out from the front, then every
	// text in WaitTexts (the runtime's free, as LoadWaitTexts took them
	// with _wcsdup); then the members' destructors (inlined in the
	// executable, last member first): the vectors at +0x292C, +0x2914,
	// +0x28FC, +0x283C, +0x2824 and +0x280C, RecordFile (CCFileClass,
	// +0x2354), the message list (+0xA28, MessageListClass::~
	// MessageListClass 0x5D3A40), the vector at +0x8F0 and MultiMission
	// (+0x690). Here the vector at +0x283C is NodeNameType::Array and the
	// message list MessageListClass::Instance, statics of their own that
	// the language destroys by themselves (MERGE: these objects).
	~SessionClass();

	SessionClass(SessionClass const &) = delete;
	SessionClass & operator=(SessionClass const &) = delete;

	// (?) The session's lists emptied at shutdown (Game::FreeGameData):
	// every map of MultiMission deleted (its destructor inlined in the
	// executable: Modes cleared, 0x69CB00, then Players' storage freed)
	// and the vector cleared (slot 3); every string of InitStrings freed
	// (operator delete, unchecked: null is harmless there) and the vector
	// cleared; every entry of PhoneBook that is not null freed (operator
	// delete) and the vector cleared. Named by behavior.
	void Free_Lists();

	// Non-zero while an in-game frame is running (set by the resume routine
	// at 0x69BAB0, cleared by Pause, 0x69BB40); the owner-draw
	// painter uses it to pick the dialog backdrop.
	bool IsInGameFrameActive() const;

	// Whether `who` (the player at this computer when null) is the game's
	// master: on the internet the house with MasterPlayerID, or named
	// MasterPlayerName when no id is set; otherwise the first human house
	// that is not defeated.
	bool Am_I_Master(HouseClass * who) const;

	// (?) The clan game's squads allied (a thiscall; Read_Scenario calls
	// it on the Internet): field_688 cleared; on the Internet the
	// scenario's FixedAlliance flag cleared and, when both squad strings
	// (WOL::Squad1, Squad2) are given, each one's comma-separated names
	// matched (case-blind) to the human houses' PlainName, each house
	// made an ally (MakeAlly, not announced) of every other house of its
	// squad, field_688 set and FixedAlliance set again. Named by behavior.
	void Ally_Tournament_Squads();

	// The connections of a network game made (YRpp's name): false at once
	// outside a LAN or Internet game (GameMode 3, 4). For each lobby player
	// (NodeNameType::Array, its count read anew each turn): false (with the
	// connections made so far kept) unless the player's Name is the
	// UIName of the house its HouseIndex names (_wcsicmp, the house not
	// checked); the player named MasterPlayerName becomes MasterPlayerID
	// and its address, port 0, RouteServer::Address, IPXManagerClass's
	// second address; the house gets the player's Clan as
	// TournamentTeamID, the first four node bytes of its address (high
	// byte first) as IPAddress and LostConnection cleared; every player
	// but the first gets a connection (IPXManagerClass::Create_Connection
	// with its house index, Name and address) and Time -1. Then the eight
	// PortProbeTimes are the TickStopwatch's reading. In an Internet game
	// with UseRouter the loopback address is cleared (port 0),
	// UseRouteServer set, unknown_308C 0, RouteResponse 20, unknown_3094
	// -1, the multicast connection made and the router's player list
	// built (OwnerTalkClass::Build_Player_List); when this computer is the
	// master (Am_I_Master(null)) and the router does not start
	// (Start_Router(null)) or the list is not sent, UseRouteServer is
	// cleared again. Outside that case UseRouteServer is cleared. True.
	// The log lines (entering, each player, each house's address, the
	// router's flag, leaving) go to the compiled-out log.
	bool CreateConnections();

	// YRpp's name: the multiplayer maps the session offers, read again.
	// MultiMission is emptied (slot 3; the old records are not deleted, a
	// leak kept). Then, as MultiMission records (the INI overload of
	// the constructor) appended to it: every map named under [MultiMaps]
	// of MISSIONSMD.PKT when that file exists; of every other *.PKT found
	// (the INI is not emptied between these files, so a later file's
	// count takes in the earlier files' keys again, a quirk kept); and of
	// the PKT of the same name inside every *.YRO archive but MISSIONS.YRO
	// (the archive opened with MixFileClass::ArchiveKey and appended to
	// MixFileClass::Array_Alt; the required CD -2 meanwhile, its old value
	// set back after; "Can't see .pkt inside .yro!" logged when the PKT is
	// not found), each of these with " (min-max)" ("(n)" for one count)
	// added to its description. Last a record of its own (the other
	// constructor) for every *.YRM: Name, Digest and Official read first
	// from the emptied INI (so "No Name", "No Digest" and false, the
	// defaults), then MultiMission::Read_Map_Header with 2 and 4 players.
	// The names found are the short (8.3) ones when there are any;
	// directories and hidden, system or temporary files (attributes
	// 0x116) are passed over, the names compared without regard to case.
	// A record that cannot be allocated is appended as null in the PKT
	// and YRM passes (not in the YRO pass), as in the original.
	void ReadScenarioDescriptions();

	// (?) The session's start-up (0x697AD0; wave 22u): the scenario
	// descriptions read (ReadScenarioDescriptions), then UniqueID (+0x144)
	// made from the millisecond clock (timeGetTime) with the free disk
	// space (Game::Free_Disk_Space) and each character of the PATH
	// variable (sign-extended; none when it is unset) stepped into it by
	// Game::Add_CRC, and logged ("Session one time init. UniqueID is
	// %08x"). Named by behavior (the log's words).
	void One_Time();

	// (?) A lone ret placed after One_Time (0x697B60); nothing calls it
	// (wave 25b). Named by behavior.
	static void DoNothing();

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

	// (?) unknown_164, or -2 while its mark (unknown_168) is -2 (0x69B740,
	// as GetChosenSide and GetChosenColor). No caller in the executable.
	// Named by behavior.
	int GetChosen_164() const;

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
	// The fields only the constructor (0x6970A0) is known to write; names
	// from YRpp where it has them, otherwise after their offsets (YRpp's
	// style). The constructor's values are on each.
	// (?) unknown_10: the online screen to go back to; WOL::Main (wol/wolmain.h)
	// takes it as unknown_0C when the ladder screen (5) ends and clears it
	// when the online code ends.
	int unknown_10 = 0;               // +0x10    0
	// YRpp's name (CommProtocolType): the main loop paces a LAN or Internet
	// game by FrameDelayTimer only while it is 2.
	int CommProtocol = 0;          // +0x14   0xA8B24C
	GameOptionsType Config;       // +0x18
	int UniqueID = 0;                 // +0x144   0 (YRpp)
	char Handle[20] = {};             // +0x148  YRpp's name: the player's name
	int PlayerColor = 0;          // +0x15C
	int unknown_160 = 0;          // +0x160  the colour's mark (Color2 copied)
	int unknown_164 = 0;          // +0x164  (?) read by GetChosen_164 only
	int unknown_168 = 0;          // +0x168  (?) its mark: -2 hides it
	int idxSide = 0;              // +0x174
	int idxSide2 = 0;             // +0x178  the side's mark (Side2 copied)
	int Color = 0;                // +0x17C
	int Color2 = 0;               // +0x180  -2 for a random colour, -1 for a chosen one
	int Side = 0;                 // +0x184
	int Side2 = 0;                // +0x188  -2 for a random side, -1 for a chosen one
	SessionOptionsClass Skirmish;     // +0x18C  (YRpp)
	SessionOptionsClass LAN;          // +0x208  (YRpp)
	SessionOptionsClass WOL;          // +0x284  (YRpp)
	// YRpp's name: the player at this computer watches the game (a BOOL;
	// RadarClass::SetMode keeps a defeated observer's radar on).
	int MultiplayerObserver = 0;  // +0x300  0xA8B538
	int Unknown_304 = 0;              // +0x304   0 (YRpp)
	bool WOLLimitResolution = false;  // +0x308  (YRpp)
	int LastNickSlot = 0;             // +0x30C  (YRpp)
	// YRpp's name: the most players the game takes; the game's setup
	// (0x52BA60) copies RulesClass::Players ([Maximums]) into it, and
	// MPGameModeClass::CreateMPTeams makes one team per player.
	int MPlayerMax = 0;           // +0x310  0xA8B548
	int MPlayerCount = 0;             // +0x314   0 (YRpp)
	// YRpp's names: the main loop's frame bookkeeping. ProcessTimer is
	// timeGetTime() as a frame starts; ProcessTicks sums each frame's
	// milliseconds (at most 1000 a frame), ProcessFrames counts them.
	unsigned ProcessTimer = 0;     // +0x324  0xA8B55C
	int ProcessTicks = 0;          // +0x328  0xA8B560
	int ProcessFrames = 0;         // +0x32C  0xA8B564
	// YRpp's name (wave 18a): the highest MaxAhead of the game, which the
	// sync files print ("Max MaxAhead"); its writers are not converted.
	int MaxMaxAhead = 0;           // +0x330  0xA8B568
	int PrecalcMaxAhead = 0;          // +0x334   0 (YRpp)
	int PrecalcDesiredFrameRate = 0;  // +0x338   0 (YRpp)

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

	// YRpp's names (wave 18a): the network game's load and save requests
	// (a full event list clears both, 0x652230), set when the game's end
	// was seen, and the out-of-sync mark (YRpp Game::Network::OutOfSync).
	int LoadGame = 0;              // +0x680  0xA8B8B8

	// (?) The port (Ports) of the node whose HouseIndex is `house`; 0 when
	// no node has it. Named by behavior.
	unsigned short Port_Of_House(int house) const;

	// (?) The port of node slot `index` taken out: the ports after it move
	// down one, the last (the eighth) keeps its value. Nothing for an index
	// of 7 or more. Named by behavior.
	void Remove_Port(int index);

	// YRpp's name (a static __fastcall: `id` in ECX, `error` in EDX): the
	// player of house `id` leaves the network game. Nothing unless the
	// house (HouseClass::Array's entry, the index unchecked) exists and is
	// human. A message for `error` 1 (TXT_CONNECTION_LOST) or 0
	// (TXT_LEFT_GAME), with the house's name, goes to the message list in
	// the colour of the house's country (style 0x4046, for the rules'
	// MessageDelay x 900 frames) and the sidebar is redrawn; then the
	// connection is deleted (IPXManagerClass::Instance.Delete_Connection).
	// A lost connection (`error` not 0): on frame 0 the house is out at
	// once (HouseClass::MarkGameOver), later a RemovePlayer event of the
	// player's house for `id` is queued on EventClass::OutList (dropped
	// when it holds 128). A player who left (0) in an Internet game: a
	// tournament marks the house out; then with the route server
	// (Game::Network::UseRouteServer) the route server is told
	// (OwnerTalkClass::Remove_Player). After either (but not after a player
	// who left without the route server, or in another kind of game): in
	// an Internet game with the route server whose master was this house
	// (Am_I_Master), ChoosingHost is set and a new host chosen
	// (OwnerTalkClass::Choose_Host); for a house that exists, with more
	// than two lobby nodes, the route server's port (RouteServer::OwnPort's
	// low word) becomes the host node's Ports entry and RouteServer::Address
	// the host node's address (port 0), given to the second global
	// connection (IPXManagerClass::Set_Second_Address); MasterPlayerName
	// takes the host's name, MasterPlayerID its id, and when this computer
	// is now the master the player list goes to the route server
	// (Send_Player_List). Last the lobby node of house `id`, when there is
	// one: its player row (PlayerRowNodes) shows NetShare::OpenSlot, the
	// node is deleted and taken out of NodeNameType::Array, its port taken
	// out (Remove_Port) and, in an Internet game with the route server, the
	// route server told again (Remove_Player). MPlayerCount one less
	// (whenever the house was a human one).
	static void Destroy_Connection(int id, int error);

	// (?) The modem game's Destroy_Connection (0x5F0180, from the null-modem
	// dialog code; a __fastcall: `id` in ECX, `error` in EDX): nothing
	// while MPlayerCount is 1, nor for a house that is missing or not a
	// human player's. Error -1 shuts the null-modem connection down
	// (NullModemClass::Shutdown); 0 and 1 put "TXT_LEFT_GAME" and
	// "TXT_CONNECTION_LOST" with the player's name into the message list
	// (in the house type's colour, RulesClass::MessageDelay minutes) and
	// redraw the sidebar. The lobby node named as the house (compared
	// without regard to case) is deleted and taken out of
	// NodeNameType::Array, the house is handed to the computer (0x50A5C0,
	// a seam), MPlayerCount drops by one and, when one player is left,
	// "TXT_JUST_YOU_AND_ME" is put up the same way. Named by behavior.
	static void Destroy_Null_Connection(int id, int error);

	// (?) A seed from the system clock (timeGetTime), the free disk space
	// and every character of the PATH variable (getenv; the characters
	// signed), each added with Game::Add_CRC (0x69A340; no `this`). No
	// caller in the executable. Named by behavior.
	static unsigned Random_Seed();

	// (?) The player row (Instance.PlayerRowNodes) whose node has the name
	// `name` (both through _stricmp after the node's is narrowed by the
	// text ring); 0 when none has (0x69BCC0; no `this`). An empty row
	// hands _stricmp a null text (a fault; FIX RowOfNameEmptyRow). No
	// caller in the executable. Named by behavior.
	static int Row_Of_Name(char const * name);

	// (?) The node of NodeNameType::Array (its count read each round) whose
	// name is that of player row `row`'s node, both narrowed by the text
	// ring, the array's first; 0 when none (0x69BD00; no `this`). The
	// row's node is read unchecked (an empty row: FIX NodeOfRowEmptyRow,
	// as Row_Of_Node). No caller in the executable. Named by behavior.
	static int Node_Of_Row(int row);

	// (?) The player row (PlayerRowNodes) whose node has the name of node
	// `node` of NodeNameType::Array (compared without regard to case after
	// both are narrowed through the text ring, WideToCharRing); 0 when
	// none has. Named by behavior.
	int Row_Of_Node(int node) const;

	// (?) The internet game's ports allocated before the connection paths
	// are checked ("Allocating port numbers and local addresses";
	// WOL::Verify_Connection_Paths calls it). Nothing with fewer than two
	// lobby nodes (NodeNameType::Array). Otherwise SameNatNames is
	// emptied, unknown_3018 set, and:
	// - each node's port (its address's SetPort) is the unknown_2FF8 word
	//   of the player row showing its name (Row_Of_Node's search; row 0
	//   when none does, quirk kept);
	// - the nodes ordered by Color (+0x53), smallest first, the first of
	//   equals; each pair (in that order, a node not yet moved) on the same
	//   computer (IsSameNode) whose rows have the same port base: the later
	//   one's port becomes that base plus 1, 2, ... (one count over the
	//   whole run) and it is moved, so it is passed over from then on.
	//   Either way, when one of the pair is this player (its name the WOL
	//   nickname, InitialValues::g_b73e40, case-blind), the other's name
	//   goes to the next SameNatNames slot (unbounded strcpy, quirk kept;
	//   a player can be added twice);
	// - with a local port (unknown_301C, not 0) the first node's port and
	//   the port of the row showing its name (row 0 when none) take it;
	// - Ports takes each node's port word (1234 for 0);
	// - each other node on this computer's IP (the first node's
	//   IsSameNode) gets, for every row showing its name, that row's local
	//   address (unknown_2994) as its node, its port kept;
	// - a UDP interface (WinsockInterfaceClass::Instance) closes its spare
	//   sockets, reopens its socket on the first port and listens again.
	// The prints are compiled out. Named by behavior.
	void Allocate_Ports();

	// Wave 17a (network pass): the fields the main loop and the network
	// service read.

	int SaveGame = 0;              // +0x684  0xA8B8BC
	bool field_688 = false;           // +0x688   0 (YRpp); set once the squads are allied (Ally_Tournament_Squads)
	bool SawCompletion = false;    // +0x689  0xA8B8C1
	bool OutOfSync = false;        // +0x68A  0xA8B8C2
	// YRpp's name (wave 22u): the version the network game is played at.
	// The LAN lobby's packet loop (0x5E00B0) sets it from the host's
	// options (0x74FD60) and the game's start (0x5DC350) from 0x74F760;
	// the constructor (0x6970A0) does not write it (0 in the executable's
	// BSS).
	int GameVersion = 0;           // +0x68C  0xA8B8C4
	// YRpp's name: the multiplayer maps the session offers (vtable 0x7F11F4,
	// DynamicVectorClass<MultiMission *>; Items 0xA8B8CC, Count 0xA8B8D8).
	// The member has its class's name, so within SessionClass the class is
	// ::MultiMission (wave 18a).
	DynamicVectorClass< ::MultiMission *> MultiMission; // +0x690  0xA8B8C8
	char ScenarioFilename[0x202] = {}; // +0x6A8  0xA8B8E0 (YRpp)
	// (?) A name of 0x21 bytes just after ScenarioFilename, where YRpp's
	// unknown_8AA run begins: the lobby's code copies it with
	// strncpy(0x21) (0x5E50E0) and compares the names it sent with it
	// (wave 21a, for the lobby pass's NetShare code).
	char unknown_8AA[0x21] = {};       // +0x8AA  0xA8BAE2
	int unknown_8CC = 0;              // +0x8CC   0
	bool unknown_8D0 = false;         // +0x8D0   0
	// (?) The most players the chosen scenario takes: the executable's
	// debug text calls it Session.ScenarioMaxPlayers (in YRpp's
	// unknown_8AA). Named after that text (wave 18a).
	int ScenarioMaxPlayers = 0;   // +0x8D4   0xA8BB0C
	// (?) The players a file goes to when it is not sent to every other
	// node (Send_Remote_File, 0x694760, wave 21b): their places in
	// NodeNameType::Array (a signed byte each) and how many. Nothing
	// converted fills them yet. Named after their offsets.
	signed char unknown_8D8[8] = {}; // +0x8D8  0xA8BB10
	int unknown_8E0 = 0;            // +0x8E0  0xA8BB18
	// (?) The route server's address as this computer knows it (in
	// YRpp's unknown_8AA): IPXManagerClass::Service writes the address a
	// packet came from when the route server has moved (NAT). Named by
	// behavior.
	IPXAddressClass RouterAddress; // +0x8E4   0xA8BB1C
	// Three more lists the constructor makes and the destructor frees, in
	// YRpp's unknown runs (named after their offsets, YRpp's style): the
	// global packets (vtable 0x7F11D4), the phone entries (0x7F11B4) and
	// strings whose entries the destructor deletes (0x7E5BC4,
	// DynamicVectorClass<char *>). Nothing converted fills them yet.
	// (PhoneBook and InitStrings, below, are the other two.)
	DynamicVectorClass<GlobalPacketType *> unknown_vector_8F0; // +0x8F0   0xA8BB28
	int unknown_908[8] = {};          // +0x908   0 each
	int unknown_928[64] = {};         // +0x928   -1 each
	IPXAddressClass unknown_1EC4;     // +0x1EC4  the broadcast address
	// (?) The players a chat to chosen players goes to (Game::ChatAudience
	// 1), by HouseClass::Array index; the lobby's code (not converted)
	// sets them. Named by behavior.
	bool ChatRecipients[8] = {};   // +0x1ED0  0xA8D108
	// (?) Whether the taunts are on in a LAN game and in an Internet game
	// (in YRpp's unknown_8AA), by their RA2MD.INI keys LANTaunts and
	// WOLTaunts. Named by behavior.
	bool LANTaunts = false;        // +0x1ED8  0xA8D110
	bool WOLTaunts = false;        // +0x1ED9  0xA8D111
	// (?) The text of the last chat sent (the chat line copies each one
	// here); the room up to unknown_1FBC (113 characters; the longest text
	// copied in is a packet's 112). Named by behavior.
	WideChar LastMessage[113] = {}; // +0x1EDA  0xA8D112
	// (?) A word of flags after LastMessage whose bit 0 the constructor
	// clears; nothing converted reads it. Named after its offset.
	unsigned unknown_1FBC = 0;     // +0x1FBC  0xA8D1F4
	// (?) Whether a new chat line types itself out in a LAN game
	// (GameMode 3) and in an Internet game (4): two bytes YRpp does not
	// name (inside its unknown_8AA), read by MessageListClass::AddMessage.
	// Named by behavior.
	bool AnimateLanMessages;      // +0x1FC0  0xA8D1F8
	bool AnimateInternetMessages; // +0x1FC1  0xA8D1F9
	// (?) The co-operative campaign's score table (0x70 bytes a line; the
	// pseudocode steps 0x38 two-byte words), how many lines it holds and
	// the last line whose house was not defeated (left as it was when
	// every house was). Named by behavior.
	CampaignScoreType Scores[8];   // +0x1FC4  0xA8D1FC
	// (?) Counted up when a network or skirmish game ends without
	// playing a recording back (Do_Win 0x685670, Do_Lose 0x685DC0);
	// nothing converted reads it. Named after its offset.
	int unknown_2344 = 0;          // +0x2344  0xA8D57C
	int ScoreCount = 0;            // +0x2348  0xA8D580
	int ScoreSurvivor = 0;         // +0x234C  0xA8D584
	// (?) The column of the score table's four-word columns (Lost, Kills,
	// Built, Score of each line) the current mission writes: 0 to 3.
	// The scenario's start moves it on (0x685670, 0x685DC0); the main
	// menu (0x52D9A0) and MPCooperativeClass slot 40 set that column of
	// the first four lines' Kills to -1. Named by behavior.
	int ScoreColumn = 0;           // +0x2350  0xA8D588
	// YRpp's name: the file a recorded game is written to and played back
	// from (the main loop's view and selection records).
	CCFileClass RecordFile;        // +0x2354  0xA8D58C
	// (?) The command line's -DESTNET (0x52F620): when it names a network
	// number of four bytes, the flag is set and the number is kept as an
	// address (node FF FF FF FF FF FF, socket 0); Game::Network::Init
	// (0x5DA6C0) then turns the global channel's translation off. In
	// YRpp's unknown_23C4. Named by behavior.
	int HasDestNet = 0;            // +0x23C4  0xA8D5FC
	IPXAddressClass DestNet;       // +0x23C8  0xA8D600
	bool unknown_23D4 = false;        // +0x23D4  0
	// Game::Service_Global_Channel takes a chat or a taunt only with the
	// CRC of Game::NetworkText while this is set.
	bool unknown_23D5 = false;        // +0x23D5  1
	// (?) Set while the multiplayer set-up runs (the WOL lobby 0x52D9A0,
	// the LAN lobby 0x5DC350; in YRpp's unknown_23C4): the network service
	// then does not follow a player's new port, and the fade dialog keeps
	// the game's callback running. Named by behavior.
	bool InLobby = false;          // +0x23D6  0xA8D60E
	// The global channel's packet buffer (YRpp: SessionClass::
	// GlobalReceivePacket, a static reference there): the received packet
	// (IPXManagerClass::Get_Global_Message, not converted) and the chat line's
	// outgoing chat (Game::Message_Input).
	GlobalPacketType GlobalReceivePacket; // +0x2400  0xA8D638
	// (?) Per player row the port to send that row's player to (wave 22u:
	// eight words; WOL::Set_Player_Send_Port and Start_Talking_To write
	// it, Start_Game_Now reads it). The int view is the one
	// NetShare::Init_Network's reset loop (session/netsharesetup.cpp,
	// middle range) still clears (MERGE: that loop over the words, then
	// the view goes). Named by behavior.
	union {
		int unknown_2E18[4] = {};      // +0x2E18  0xA8E050  0 each
		unsigned short SendPorts[8];   // +0x2E18  0xA8E050  a word per row
	};
	// (?) The length of the packet in GlobalReceivePacket (0xA8D800; the
	// constructor does not write it): CampaignScoreClass::Show receives
	// into it. Named by behavior.
	int GlobalReceiveLength = 0;      // +0x25C8
	// YRpp's name (a static reference there, 0xA8D804): where the packet in
	// GlobalReceivePacket came from.
	IPXAddressClass GlobalReceiveAddress; // +0x25CC  the broadcast address

	// YRpp's Game::SetProgress (0x69AE90 with ECX the session; "actually is
	// SessionClass::Callback", YRpp says). The loading screen's own share
	// (ProgressScreenClass::Instance, player 0) is raised to `percent`
	// (halved, toward zero, on a random map: ScenarioClass::IsRandom) when
	// it is below it (ProgressScreenClass::SetPlayerProgress). Unless this computer is the
	// only node (NodeNameType::Array.Count 1) the share (x 100, truncated)
	// is sent to the other players and waited on for up to 240 ticks, 20 ms
	// a round:
	// - a modem or null-modem game (GameMode 1, 2): a 250-byte packet of
	//   kind 0x6C (its first dword) with unknown_28F8's low byte at +0x18
	//   and the share at +0x19, through NullModemClass::Instance's
	//   Send_Message (no acknowledgement), its Service run; the wait lasts
	//   while more than 5 packets are queued (Num_Send), the input checked
	//   (InputManagerClass::Check) and the port served each round;
	// - a LAN or Internet game (3, 4): a packet of kind 0x0F with the first
	//   node's name (narrowed) at +4 and the share at +0x2F, its first 0x33
	//   bytes broadcast on the global channel without acknowledgement, or
	//   from 99.95 on sent to each other node by name with one
	//   (Send_Named_Message); then the callback (Game::CallBack) and the
	//   wait while the global channel has more than 5 queued, the messages
	//   pumped and the callback run each round.
	// The callback ends it (any game mode). Nothing at all in Armageddon
	// mode (Unsorted::ArmageddonMode).
	void SetProgress(int percent);

	// (?) The multiplayer settings saved to RA2MD.INI (the RA2MD INI object,
	// CCINIClass::INI_RA2MD at 0x8870C0, written to a RawFileClass of
	// "RA2MD.INI" by CCINIClass::WriteCCFile, 0x474430, not converted): see
	// Write_Settings_To. Named by behavior.
	void Write_Settings();

	// (?) The session's settings read from RA2MD.INI (the RA2MD INI object,
	// CCINIClass::INI_RA2MD, already loaded; a CCFileClass of "RA2MD.INI"
	// is made and destroyed unread), Write_Settings' counterpart. First the
	// countries of the rules INI are read (RulesClass::Read_Countries of
	// CCINIClass::INI_Rules), the old InitStrings and PhoneBook entries
	// freed and both lists cleared. Then, the first time only
	// (PortSettingsRead), [MultiPlayer] PortBase (unknown_2FF0, 1250),
	// ForcePortBase (unknown_2FF4, 0) and PortPool (FirewallHelperClass's,
	// by default 4096 above a draw 0 to 32768 of Randomizer::Global, made
	// whether or not the key is there) and FirewallHelperClass::
	// Read_Settings. Each time: SendDelay (unknown_2F48), PortNumberOverride
	// (unknown_301C), PhoneIndex (-1), CheckHeap (unknown_30D0),
	// WOLLimitResolution, LastNickSlot (-1), Handle (Unicode, TXT_NONAME
	// by default, narrowed), Color, ColorEx, Side (a house type), SideEx,
	// WOLTaunts, LANTaunts, WOLScrollText and LANScrollText (by default as
	// they are); idxSide the side (0 for random, -2) and idxSide2 SideEx;
	// GameMode (1) the mode of that index, the first mode when none has it;
	// [Skirmish], [LAN] and [WonlinePref] into Skirmish, LAN and WOL. Under
	// [SerialDefaults] ModemName, Port (0), IRQ (-1), Baud (-1),
	// Compression (0), ErrorCorrection (0), DialMethod (T or P, case-blind;
	// 0 for any other), InitStringIndex (-1), CallWaitStringIndex (3) and
	// CallWaitString (""): an IRQ or Baud of 0 gives Port 0, IRQ and Baud
	// -1. Every [InitStrings] value (upper-cased, 40 characters) onto
	// InitStrings; InitStringIndex then 0 when there are any, else -1
	// (whatever was read, quirk kept). Every [PhoneBook] line
	// ("name|number|port (hex)|IRQ|baud|compression|error
	// correction|dial method|init string index|call wait index|call wait
	// string", strtok's fields, so empty ones are skipped) onto PhoneBook;
	// a missing field gives "", 0, -1, -1, -1, 0, 0, -1, 3, "". The name is
	// kept widened and upper-cased in the entry's Name bytes (quirk kept:
	// Write_Settings prints it as narrow text, its first letter only), the
	// number upper-cased. When a recording plays back (RecordingFlag bit
	// 1), [SyncBug] Frame (unknown_30AC, 0x7FFFFFFF), Type (unknown_30B0:
	// AIRCRAFT 2, ANIM 4, BUILDING 6, BULLET 8, INFANTRY 15, UNIT 1, else
	// 0; "NONE"), Coord (three numbers read and not kept), Target
	// (unknown_30C4 and unknown_30C8, -1), Cell (unknown_30CC, the map's
	// cell, set only for a cell other than 0,0; a number Cell leaves out
	// is Coord's) and PrintCRC (PrintCRCFrame, 0x7FFFFFFF). Named by
	// behavior.
	void Read_Settings();

	// (?) Whether Read_Settings has read the port settings, which it does
	// once. Named by behavior.
	static bool PortSettingsRead; // 0xB07788

	// Not a game function: Write_Settings' entries into `ini`. Under
	// [MultiPlayer] PhoneIndex, WOLLimitResolution, LastNickSlot, Handle
	// (widened), Color, ColorEx, Side (a house type), SideEx and GameMode
	// (the game mode's index, +0x28, or 0 without one); the Skirmish, LAN
	// and WOL options under [Skirmish], [LAN] and [WonlinePref];
	// [SerialDefaults] emptied and written from SerialDefaults (the dial
	// method by its letter); [InitStrings] emptied and written as 000, 001,
	// ...; [PhoneBook] emptied and written from the last entry back, each
	// as "name|number|port (hex)|IRQ|baud|compression|error
	// correction|dial method|init string index|call wait index|call wait
	// string" under its index.
	void Write_Settings_To(CCINIClass & ini) const;

	// (?) The chat settings saved to RA2MD.INI as Write_Settings saves its
	// own: see Write_Chat_Settings_To. Named by behavior.
	void Write_Chat_Settings();

	// Not a game function: Write_Chat_Settings' entries into `ini`: under
	// [MultiPlayer] WOLTaunts, LANTaunts, WOLScrollText
	// (AnimateInternetMessages) and LANScrollText (AnimateLanMessages), as
	// yes or no.
	void Write_Chat_Settings_To(CCINIClass & ini) const;

	// (?) The random choices of the lobby made ("Processing Random
	// Assignments"). Each node of NodeNameType::Array (the count read
	// once): an observer (InitialCountry or Country -3) gets Country -3,
	// InitialCountry -1, Color 8, InitialColor -1; otherwise a random side
	// (InitialCountry -2) becomes the game mode's RandomHumanCountryIndex
	// (slot 27; without a mode the scenario's generator 0 to 9) with
	// InitialCountry -1, and a random colour (InitialColor -2) one from the
	// generator 0 to 7 drawn again while Is_Color_Taken (Color and
	// InitialColor -1 meanwhile). The first node's Color becomes
	// PlayerColor. Then each computer slot (Config.AISlots): a side of -2
	// from RandomAICountryIndex (slot 28; the generator without a mode), a
	// colour of -2 as Random_Color draws it (inline). The prints are
	// compiled out. Named by behavior.
	void Process_Random_Assignments();

	// (?) Whether a colour is taken: by a lobby player (NodeNameType::
	// Array's GetPickedColor) or a computer player (Config.AISlots.Colors).
	// -2 (random) never is. Named by behavior.
	bool Is_Color_Taken(int color) const;

	// (?) A side from the scenario's generator, 0 to 9. Named by behavior;
	// SetSide draws the same way inline.
	static int Random_Side();

	// (?) A colour 0 to 7 from the scenario's generator that no lobby
	// player and no computer player has, drawn again while it is taken
	// (quirk kept: with all eight taken this never ends). Named by
	// behavior; SetColor draws the same way inline.
	int Random_Color() const;

	// (?) The product id the packet in GlobalReceivePacket came with
	// (0xA8D810; 0xAA04 for this game's): CampaignScoreClass::Show reads
	// it. Named by behavior.
	unsigned short GlobalReceiveProductID = 0; // +0x25D8  0
	// (?) The packet buffer of a LAN or Internet game's events and its
	// length (the constructor: 0x22E, the buffer's size):
	// Game::Process_Network_Events sends and waits with them. Named by
	// behavior.
	char PacketBuffer[0x22E] = {};    // +0x25DA
	int PacketBufferLength = 0;       // +0x2808  0x22E
	// YRpp's names: two lists of lobby nodes (vtable 0x7EE370,
	// DynamicVectorClass<NodeNameType *>; the third, YRpp's StartSpots at
	// +0x283C, is NodeNameType::Array here). Nothing converted fills them
	// yet.
	DynamicVectorClass<NodeNameType *> unknown_vector_280C; // +0x280C  0xA8DA44
	DynamicVectorClass<NodeNameType *> unknown_vector_2824; // +0x2824  0xA8DA5C
	// (?) The player row of this computer's player in the multiplayer
	// setup (NetShare::SetOwnRow puts the first node of
	// NodeNameType::Array there), -1 for none (NetShare::ResetRowsAndAI);
	// the combo handlers compare a combo's row with it. The word just
	// before PlayerRowNodes, in YRpp's unknown_2854 run. Named by behavior
	// (wave 18a).
	int OwnRow = 0;               // +0x2854  0xA8DA8C
	// (?) The player node shown in each of the eight player rows of the
	// multiplayer setup dialog (one of NodeNameType::Array's, or a
	// placeholder such as NodeNameType::OpenObserverSlot); the dialog
	// support code (GDlgSupp) reads it unchecked by row. Inside YRpp's
	// unknown_2854 run. Named by behavior.
	NodeNameType * PlayerRowNodes[8] = {}; // +0x2858  0xA8DA90
	bool unknown_2878 = false;        // +0x2878  0
	// YRpp's name (an int there): set while the session is suspended; the
	// owner-draw fade (0x608070) then keeps the game's callback running
	// instead of the main loop. In YRpp's unknown_2854 run.
	int Suspended = 0;             // +0x287C  0xA8DAB4
	// (?) Bit 0: the callback (0x48D080) serves the serial port in a modem
	// game (GameMode 1) only while it is set; the modem's commands
	// (NullModemClass::Hangup_Modem, the modem dialogs) clear it while they
	// talk to the modem. In YRpp's unknown_2854 run. Named by behavior.
	unsigned ModemFlags = 0;       // +0x2880  0xA8DAB8

	int PhoneIndex = 0;               // +0x2884 (?) by its INI key
	SerialSettingsType SerialDefaults; // +0x2888 (?) by its INI section
	// (?) A serial game's side (in YRpp's unknown_2854 run): its low byte
	// goes into the progress packets (SetProgress); the callback (0x48D080)
	// ignores packets carrying its own.
	int unknown_28F8 = 0;          // +0x28F8  0xA8DB30
	// The executable's vector is DynamicVectorClass<PhoneEntryClass *> (its
	// RTTI name); the entries are PhoneEntryType here (MERGE: one name).
	DynamicVectorClass<PhoneEntryType *> PhoneBook; // +0x28FC  0xA8DB34 (?) vtable 0x7F11B4
	// The destructor frees each entry with operator delete.
	DynamicVectorClass<char *> InitStrings;          // +0x2914  0xA8DB4C (?) vtable 0x7E5BC4
	DynamicVectorClass<WideChar *> WaitTexts; // +0x292C (?) malloc'd; the destructor frees them with free
	IPXAddressClass unknown_2988;     // +0x2988  the broadcast address
	IPXAddressClass unknown_2994[8];  // +0x2994  the broadcast address each (0xC apart)
	// (?) Per player row the firewall behaviour the player reported
	// (FirewallHelperClass's bit flags; 0 not known). Named by behavior.
	unsigned PlayerFirewall[8] = {};  // +0x29F4  0xA8DC2C
	// Wave 21b (middle range): the tables the internet game's network
	// set-up (NetShare::Init_Network, 0x52F3F0) resets; the constructor
	// does not write them (0 in the executable's BSS). Their readers are
	// the WOL code (unknown_2FF8: wol/options.cpp, a word per player row).
	// Named after their offsets.
	int unknown_2A14[0x80] = {};   // +0x2A14  0xA8DC4C  0 each
	int unknown_2C14[0x80] = {};   // +0x2C14  0xA8DE4C  -1 each (0 before the first set-up)
	int unknown_2E14 = 0;          // +0x2E14  0xA8E04C  0
	// (?) Wave 22u: the names (narrowed, 0x24 bytes each) of the players
	// Allocate_Ports found behind the same NAT as this player, from the
	// first slot on, the rest zero; WOL::Start_Talking_To (0x793D20)
	// talks to them by the local address. Named by behavior.
	char SameNatNames[8][0x24] = {}; // +0x2E28  0xA8E060
	bool unknown_2F48 = false;        // +0x2F48  0
	// (?) Wave 22u: the internet game's connection set-up (WOL::
	// Verify_Connection_Paths clears them; WOL::Start_Talking_To fills
	// them): per player row the send port its NET_PORT_PROBE answer was
	// found on (a word kept in an int), the rows of the players a
	// keepalive goes to (WOL::Send_Keepalives) and how many of them there
	// are. The constructor does not write them (0 in the executable's
	// BSS). Named after their offsets (YRpp's unknown_2854 run).
	int unknown_2F4C[8] = {};         // +0x2F4C  0xA8E184
	int unknown_2F6C[8] = {};         // +0x2F6C  0xA8E1A4
	// Eight countdowns on the system clock (0xC apart): StartTime the
	// clock's time as the session is made (SystemTimer::GetTime), TimeLeft
	// 0 (the Clock words are not written).
	CDTimerClass unknown_2F8C[8];     // +0x2F8C
	int unknown_2FEC = 0;             // +0x2FEC  0xA8E224  (see unknown_2F4C)
	int unknown_2FF0 = 0;             // +0x2FF0  0x4E2 (1250)
	int unknown_2FF4 = 0;             // +0x2FF4  0
	int unknown_2FF8[8] = {};      // +0x2FF8  0xA8E230  0 each
	bool unknown_3018 = false;        // +0x3018  1
	int unknown_301C = 0;             // +0x301C  0
	WideChar MasterPlayerName[21]; // +0x3020  the host's name
	// (?) Per player row (PlayerRowNodes) the time of the row's player's
	// last port probe (command 0x29), on TickStopwatch (Game::
	// Service_Global_Channel); not written by the constructor. Named by
	// behavior.
	int PortProbeTimes[8] = {};       // +0x304C  0xA8E284
	// Game::Service_Global_Channel probes the ports at its next run while
	// this is set (and clears it then), the countdown run out or not.
	bool unknown_306C = false;        // +0x306C  0
	unsigned short unknown_306E = 0;  // +0x306E  0
	unsigned short unknown_3070 = 0;  // +0x3070  0
	int MasterPlayerID;           // +0x3074  the host's house index, -1 when none
	bool unknown_3078 = false;        // +0x3078  0
	// (?) A port per node, by the node's place in NodeNameType::Array:
	// where a message to that player goes (IPXManagerClass's
	// Send_Named_Message, Port_Of_House). Named by behavior.
	unsigned short Ports[8] = {};    // +0x307A  0xA8E2B2
	int unknown_308C = 0;             // +0x308C  0
	// (?) The internet game may go through the route server: cleared by
	// the command line's -NOROUTER (0x52F620); MaxAhead is 20 frames more
	// with it (0x794BA0) and the network service watches for players whose
	// port the NAT changed (in YRpp's unknown_2854). Named by behavior.
	bool UseRouter = false;        // +0x3090  0xA8E2C8
	int unknown_3094 = 0;             // +0x3094  -1
	// (?) Set while a fallback host is being chosen (the FALLBACKHOST
	// handling 0x4C6CB0, Destroy_Connection 0x5DA750): the network service
	// then leaves the route server's messages (OwnerTalkClass::Service)
	// alone. Named by behavior.
	bool ChoosingHost = false;     // +0x3098  0xA8E2D0
	int unknown_30A0 = 0;             // +0x30A0  0
	int unknown_30A4 = 0;             // +0x30A4  0
	int unknown_30A8 = 0;             // +0x30A8  -1
	// (?) The main loop compares the frame with it before an empty
	// function of this class (0x69A300, dropped). Named by behavior.
	int unknown_30AC = 0;          // +0x30AC  0xA8E2E4
	int unknown_30B0 = 0;             // +0x30B0  0
	int unknown_30B4 = 0;             // +0x30B4  0
	int unknown_30B8[3] = {};         // +0x30B8  copied from the three words at 0xB07740 (0 each)
	// (?) Wave 22u: a played-back recording's [SyncBug] Target (Read_Settings):
	// the low 24 bits here, the top byte (shifted down, signed) in
	// unknown_30C8; [SyncBug] Cell's cell in unknown_30CC (an int before
	// wave 22u, now the pointer it holds). The constructor does not write
	// unknown_30C4. Named after its offset.
	int unknown_30C4 = 0;             // +0x30C4  0xA8E2FC
	signed char unknown_30C8 = 0;     // +0x30C8  0 (a byte; a bool before wave 22u)
	CellClass * unknown_30CC = nullptr; // +0x30CC  0
	// (?) While it is not 0 the main loop sets Game::unknown_A8ED72.
	int unknown_30D0 = 0;          // +0x30D0  0xA8E308
	// (?) The frame from which a recording's playback prints the CRCs and
	// quits (Process_Events, 0x647260): RA2MD.INI's [SyncBug] PrintCRC=,
	// 0x7FFFFFFF without it (0x6980C0 reads it); the constructor (0x6970A0)
	// sets 0. Named by behavior (wave 18a).
	int PrintCRCFrame = 0;         // +0x30D4  0xA8E30C
	bool InGameFrameActive;       // +0x30D8
};
