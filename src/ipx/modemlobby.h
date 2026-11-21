#pragma once

#include "core/basicstructures.h"

// The modem game's two setup dialogs (wave 21b, middle range): the host's
// (ModemHst.cpp in the executable's assertion texts, 0x5B77E0-0x5BB290)
// and the guest's (ModemGst.cpp, 0x5B49B0-0x5B7360). Neither is in YRpp;
// the class names are the executable's trace texts' ("ModemHost::Dialog
// enter", "ModemGuest::ReadDialog enter"), the method names are those
// texts' where one exists, else chosen by behavior (?). Each dialog is an
// object on the stack of its Dialog function (0x5B77E0 / 0x5B49B0, not
// converted): the window first, then the result, the change flags, the
// two send timers, the other player's name, colour and country and the
// three INI CRCs both sides compare. Only the methods below are converted;
// the dialog loops, the init and read functions, the packet decoders and
// the game start are not (see the wave 21b report).
//
// The controls the handlers read (GetDlgItem ids): 0x405 the colour combo,
// 0x667 the side combo, 0x668 the other player's line, 0x53F the chat
// list; the trackbars (TBM_GETPOS, 0x400) 0x669 unit count, 0x550 tech
// level, 0x402 credits, 0x552 computer players, 0x529 game speed (shown
// reversed), 0x553 computer difficulty; the check boxes (BM_GETCHECK,
// 0xF0) 0x66B MCV redeploy, 0x66A bases, 0x54C crates, 0x54D fog of war,
// 0x624 bridge destruction, 0x596 harvester truce, 0x54E and 0x69D short
// game, 0x69A super weapons, 0x551 multi engineer.

// (?) A packet of the modem game's setup (0xFA bytes, packed; command
// 0x65 the options, 0x66 the sign-off, 0x68 a chat line, 0x69 the
// heartbeat). The options' layout; the chat line puts the sender's colour
// at +0x18 and its text (wide, unaligned) at +0x19 instead, the heartbeat
// the response time at +0x9A. Names by behavior.
#pragma pack(push, 1)
struct ModemPacketType
{
	int Command = 0;                    // +0x00
	char Name[0x14] = {};               // +0x04  the sender's handle (strcpy of SessionClass::Handle)
	unsigned char Stamp = 0;            // +0x18  the session's +0x28F8 low byte (a chat line: the colour)
	int Side = 0;                       // +0x19  SessionClass::idxSide
	unsigned char Color = 0;            // +0x1D  SessionClass::PlayerColor
	unsigned MinVersion = 0;            // +0x1E  VersionClass::Min_Version
	unsigned MaxVersion = 0;            // +0x22  VersionClass::Max_Version
	WideChar Description[0x2C] = {};    // +0x26  the map's (MultiMission +0x00), the host's
	int Money = 0;                      // +0x7E  Config.Money
	unsigned Flags1 = 0;                // +0x82  bit 0 Bases, 1 BridgeDestruction, 2 Crates, 4 the map's TournamentMap
	unsigned RulesCRC = 0;              // +0x86
	unsigned char TechLevel = 0;        // +0x8A  Unsorted::TechLevel
	unsigned char UnitCount = 0;        // +0x8B
	unsigned char AIPlayers = 0;        // +0x8C
	unsigned char AIDifficulty = 0;     // +0x8D
	unsigned Flags2 = 0;                // +0x8E  bit 1 HarvesterTruce, 2 MCVRedeploy, 3 FogOfWar, 4 ShortGame,
	                                    //        5 SWAllowed, 6 BuildOffAlly, 7 MultiEngineer
	int Seed = 0;                       // +0x92  Unsorted::Seed
	unsigned SpecialFlags = 0;          // +0x96  EventClass::SpecialFlags
	unsigned ResponseTime = 0;          // +0x9A  the heartbeat's (NullModemClass::Response_Time)
	int FileSize = 0;                   // +0x9E  the map file's size
	unsigned char GameSpeed = 0;        // +0xA2
	char FileName[13] = {};             // +0xA3  strncpy of the map's file name
	char Digest[0x20] = {};             // +0xB0  strncpy of the map's digest
	unsigned AICRC = 0;                 // +0xD0
	unsigned ArtCRC = 0;                // +0xD4
	int BuildNumber = 0;                // +0xD8  BuildInfo::Number_Value
	unsigned char Rest[0x1E] = {};      // +0xDC
};
#pragma pack(pop)

static_assert(sizeof(ModemPacketType) == 0xFA, "ModemPacketType is 0xFA bytes");

// The host's dialog (0x60 bytes).
class ModemHost
{
public:
	// 0x5B9450 Read_Color() (?)
	// The colour combo's selection (CB_GETCURSEL), when there is one, is
	// the player's colour (SessionClass::PlayerColor); both change flags
	// set and the combo's swatch colour (message 0x498) the colour's
	// COLORREF (0x40FFFF outside 0..7).
	void Read_Color();

	// 0x5B9550 Set_Guest(WideChar const *, int, int) (?)
	// The guest's name, colour and country as its options packet says:
	// when any differs from what is kept (the name compared without case,
	// _wcsicmp) they are kept, the guest's line (0x668) shows "name
	// [country's UIName]" in the colour's COLORREF and the options-changed
	// sound plays (RulesClass::OptionsChanged, VocClass::PlayGlobal with
	// 0x2000 and 1.0). The options-changed flag is set either way.
	void Set_Guest(WideChar const * name, int color, int country);

	// The option controls' handlers: each reads its control (when the
	// dialog has it) into the setup's option and sets the options-changed
	// flag. See the ids above.
	void Read_Unit_Count();          // 0x5B9650 Read_Unit_Count() (?)
	void Read_Tech_Level();          // 0x5B9680 Read_Tech_Level() (?)
	void Read_Money();               // 0x5B96B0 Read_Money() (?)
	void Read_AI_Players();          // 0x5B96E0 Read_AI_Players() (?)
	void Read_Game_Speed();          // 0x5B9710 Read_Game_Speed() (?)
	void Read_AI_Difficulty();       // 0x5B9750 Read_AI_Difficulty() (?)
	void Read_MCV_Redeploy();        // 0x5B9780 Read_MCV_Redeploy() (?)
	void Read_Bases();               // 0x5B97C0 Read_Bases() (?)
	void Read_Crates();              // 0x5B9830 Read_Crates() (?)
	void Read_Fog_Of_War();          // 0x5B9870 Read_Fog_Of_War() (?)
	void Read_Bridge_Destruction();  // 0x5B98B0 Read_Bridge_Destruction() (?)
	void Read_Harvester_Truce();     // 0x5B98F0 Read_Harvester_Truce() (?)
	void Read_Short_Game();          // 0x5B9930 Read_Short_Game() (?)
	void Read_Super_Weapons();       // 0x5B99A0 Read_Super_Weapons() (?)
	void Read_Short_Game_Box();      // 0x5B99E0 Read_Short_Game_Box() (?)
	void Read_Multi_Engineer();      // 0x5B9A20 Read_Multi_Engineer() (?)

	// 0x5B9F30 Process(bool) (?)
	// The modem served (NullModemClass::Service); the options sent
	// (Send_Options) when they changed and 31 ticks of the tick stopwatch
	// have passed since the last send, or when `force` is true; a
	// heartbeat (command 0x69 with the response time, not acknowledged)
	// once more than 40 ticks have passed since the last.
	void Process(bool force);

	// 0x5BA660 Send_Options() (?)
	// The trace text "Sending game options packet": the OK button (id 1)
	// disabled, then the options packet (0x65, acknowledged) built from the
	// setup's options, the chosen map (SessionClass::MultiMission at
	// Config.ScenarioIndex: description, file name and size, digest,
	// TournamentMap) and the CRCs.
	void Send_Options();

	// 0x5BA970 Send_Chat(WideChar const *) (?)
	// A chat line (0x68, acknowledged) with the player's colour and
	// `text`, the modem served, then the line shown in the chat list
	// (0x53F) as "[handle] text" in the colour's COLORREF. Nothing for a
	// null text.
	void Send_Chat(WideChar const * text);

	void * Window = nullptr;        // +0x00  the dialog
	int Result = -1;                // +0x04  -1 while it runs, 1 start, 2 cancel (the Dialog loop)
	bool SettingsChanged = false;   // +0x08  (?) the colour changed: the Dialog writes the settings on its way out
	bool OptionsChanged = false;    // +0x09  (?) the options must be sent again
	int OptionsSentAt = 0;          // +0x0C  (?) the tick stopwatch at the last options packet
	int unknown_10 = 0;             // +0x10  10000 (Dialog)
	int unknown_14 = 0;             // +0x14  the tick stopwatch (Dialog)
	int unknown_18 = 0;             // +0x18  0x4B0 (Dialog)
	int HeartbeatAt = 0;            // +0x1C  (?) the tick stopwatch at the last heartbeat
	char unknown_20 = 0;            // +0x20
	WideChar GuestName[0x15] = {};  // +0x22  (?) the guest's name (wcscpy, unaligned in the executable)
	int GuestColor = -1;            // +0x4C  (?)
	int GuestCountry = -1;          // +0x50  (?)
	unsigned RulesCRC = 0;          // +0x54  Rules_INI_CRC (Dialog)
	unsigned ArtCRC = 0;            // +0x58  Art_INI_CRC
	unsigned AICRC = 0;             // +0x5C  AI_INI_CRC
};

// The guest's dialog (0x5C bytes).
class ModemGuest
{
public:
	// 0x5B56F0 ReadDialog()
	// The handle typed in the name box (0x5C1, message 0x4B3 for 20
	// characters) narrowed into SessionClass::Handle, the colour combo's
	// selection the player's colour, the side combo's selected item data
	// the player's side (idxSide). Each step only when its control is
	// there.
	void ReadDialog();

	// 0x5B5960 Read_Side() (?)
	// The side combo's selected item's data, when there is a selection,
	// is the player's side (idxSide); both change flags set.
	void Read_Side();

	// 0x5B59B0 Read_Color() (?)
	// The colour combo's selection, when there is one, is the player's
	// colour; a selection equal to the host's colour is moved on to the
	// next (7 wraps to 0) and the combo selects it. Both change flags set
	// and the swatch colour shown as Read_Color of the host does.
	void Read_Color();

	// 0x5B5AD0 Set_Host(WideChar const *, int, int) (?)
	// The host's name, colour and country kept (no comparison); when the
	// colour combo selects the host's colour, Read_Color moves it; the
	// host's line (0x668) shows "name [country's UIName]" in its colour.
	void Set_Host(WideChar const * name, int color, int country);

	// 0x5B6CD0 Send_Options() (?)
	// The guest's choices (command 0x65, acknowledged): the handle, side,
	// colour, the versions, the build number and the three CRCs.
	void Send_Options();

	// 0x5B6EB0 Show_Chat(WideChar const *, int, WideChar const *) (?)
	// A chat line `text` from `name` shown in the chat list (0x53F) as
	// "[name] text" in `color`'s COLORREF. Nothing for a null text.
	void Show_Chat(WideChar const * name, int color, WideChar const * text);

	void * Window = nullptr;        // +0x00
	int Result = -1;                // +0x04
	bool SettingsChanged = false;   // +0x08  (?)
	bool OptionsChanged = false;    // +0x09  (?)
	int OptionsSentAt = 0;          // +0x0C  (?)
	int unknown_10 = 0;             // +0x10
	int unknown_14 = 0;             // +0x14
	int unknown_18 = 0;             // +0x18
	int unknown_1C = 0;             // +0x1C
	WideChar HostName[0x14] = {};   // +0x20  (?) the host's name (wcscpy)
	int HostColor = -1;             // +0x48  (?)
	int HostCountry = -1;           // +0x4C  (?)
	unsigned RulesCRC = 0;          // +0x50
	unsigned ArtCRC = 0;            // +0x54
	unsigned AICRC = 0;             // +0x58
};
