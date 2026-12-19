#pragma once

#include "platform/systemcall.h"
#include "core/basicstructures.h"

#include <cstdint>

// The modem game's two setup dialogs (wave 21b, middle range): the host's
// (ModemHst.cpp in the executable's assertion texts, 0x5B77E0-0x5BB290)
// and the guest's (ModemGst.cpp, 0x5B49B0-0x5B7360). Neither is in YRpp;
// the class names are the executable's trace texts' ("ModemHost::Dialog
// enter", "ModemGuest::ReadDialog enter"), the method names are those
// texts' where one exists, else chosen by behavior (?). Each dialog is an
// object on the stack of its Dialog function (0x5B77E0 / 0x5B49B0,
// converted in wave 22b): the window first, then the result, the change flags, the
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

	// The dialog procedure's handlers out of line (w26a11; no caller in
	// the executable reaches them). Named by behavior.
	// (?) The chat box's line (0x540) sent and shown (0x5B9250): the line
	// (cleared first, up to 0x100 characters) read and the box emptied;
	// an empty line or a lone carriage return goes nowhere; otherwise
	// trimmed, sent as the chat packet (0x68) with the handle and colour
	// (the line copied into the packet runs on into the line itself when
	// longer than the packet: FIX ModemChatLineOverlap), the modem served
	// and the line shown in the chat list as "[handle] text".
	void Send_Line();
	// (?) The side combo's item data into SessionClass::idxSide unless the
	// combo has no selection or the item no data (-1); then both flags set
	// (0x5B93F0).
	void Read_Side();
	// (?) The name box read (20 characters), trimmed, written back unless
	// `changing` (EN_CHANGE), narrowed through the ring into the Handle
	// (strcpy); both flags set (0x5B94C0).
	void Read_Name(bool changing);
	// (?) A chat line `text` from `name` shown in the chat list (0x53F) as
	// "[name] text" in `color`'s COLORREF; nothing for a null text
	// (0x5BAA80, the guest's Show_Chat).
	void Show_Chat(WideChar const * name, int color, WideChar const * text);

	// 0x5BAB00 Sign_Off() (?) (wave 22a)
	// The host leaves: a sign-off (command 0x66, acknowledged, the
	// session's +0x28F8 low byte at +0x18 and the player's colour at +0x1D)
	// sent, a status dialog TXT_SIGNING_OFF (no button) opened and brought
	// to the front when it is made; then, while packets wait to be sent
	// (NullModemClass::Num_Send) and fewer than 300 ticks of the tick
	// stopwatch passed, the game's callback, the message pump and the modem
	// served - until a sign-off comes back whose +0x18 word, low byte, is
	// the session's whole +0x28F8 word. Then the modem closed
	// (NullModemClass::Close_Modem) and the dialog ended. A free function
	// (no object). The same as ModemGuest::Sign_Off but for the source
	// file's name.
	static void Sign_Off();

	// 0x5BA060 Handle_Message(bool) (?) (wave 22a)
	// One packet taken from the modem (NullModemClass::Get_Message), if
	// any: the guest is heard (HeardAt now, Timeout 0x4B0). A packet of a
	// command 100..0x6C but 0x68 whose +0x18 low byte is the session's
	// whole +0x28F8 word is our own come back: true (TXT_SYSTEM_NOT_
	// RESPONDING shown first unless `quiet`). Then by command: 0x65 the
	// guest's options: the versions clipped (VersionClass::Clip_Version;
	// 0 TXT_DESTGAME_OUTDATED, -1 TXT_YOURGAME_OUTDATED) and the three
	// CRCs compared (any other TXT_MISMATCH): on a failure the box (unless
	// `quiet`), HeardAt now and true; else the protocol of the clipped
	// version (CommProtocol), the guest set (Set_Guest with the packet's
	// name, colour as a signed byte, side) and GuestJoined. 0x66 the guest
	// left: 60 ticks of the game's callback and the modem served,
	// TXT_USER_SIGNED_OFF (unless `quiet`), HeardAt now, the modem closed
	// (Close_Modem), true. 0x68 a chat line shown in the chat list (0x53F)
	// as "[name] text" in the colour at +0x18 and, unless `quiet`, the
	// RulesClass IncomingMessage sound. 0x69 the heartbeat: its response
	// time kept (GuestResponseTime) and, before the guest joined, the
	// options marked for sending. 0x74 the guest accepted the options: the
	// OK button (1) enabled. 0x77 the preview asked for: Send_Preview and
	// HeardAt now. Others (0x6A included) nothing. Last, more than Timeout
	// ticks without the guest: TXT_SYSTEM_NOT_RESPONDING (unless `quiet`)
	// and true. False otherwise. Every box has an empty caption and TXT_OK.
	bool Handle_Message(bool quiet);

	// 0x5BB290 Send_Preview() (?) (wave 22a)
	// Nothing unless the map is the random map (ScenarioFilename
	// "RandMap.Sed", without case; the guest has no other way to see it).
	// Then the preview offered (command 0x75, acknowledged) and
	// up to 600 ticks of the game's callback while packets wait to be sent;
	// then, for up to 1,800 ticks, the game's callback and a packet taken
	// each turn until the answer (0x76) comes: the lobby's preview
	// (ModemLobby::Preview) made paletted (CreatePalettedPreview of 0x40
	// colours), packed (LZOPipe, blocks of 0x2000) into a block of four
	// times its size and written to Preview.bin (deleted first when it
	// exists): its size (4 bytes), then the packed bytes. The file sent
	// (Send_Remote_File with game mode 1, to the other player, no
	// progress). Quirk kept: the paletted block is never freed. A thiscall
	// that does not use its object; static here.
	static void Send_Preview();

	// 0x5BAC60 Start_Game(bool) (?) (wave 22a)
	// False at once for a loaded game (`load`). Otherwise the scenario's
	// TechLevel word the setup's ScenarioIndex and its FileName the chosen
	// map's (SessionClass::MultiMission, read unchecked), both difficulty
	// words 1, MPlayerCount 0; the two players made (NodeNameType::Array):
	// this one (the handle, side, colour) and the guest (GuestName,
	// GuestCountry, GuestColor), Time -1 each. Without exactly two in the
	// list, false. The go (0x67, acknowledged) sent with the larger of the
	// modem's and the guest's response time (the guest's while it is not
	// 10000) and the session's +0x28F8 low byte; GameOptionsClass's
	// GameSpeed the setup's, FrameSendRate 5, LatencyFudge and the
	// session's precalculated MaxAhead and frame rate 0, MaxAhead from the
	// response time (protocol 2: it over 8, plus 4, rounded down to a
	// multiple of 5, at least 10; else it over 8, at least 5). A status
	// dialog TXT_SENDING_GO waits as Start_Game of the guest; then reads
	// TXT_WAITING_GO while, for 1,200 ticks, the game's callback, the
	// message pump and the modem run and a packet is taken each turn: 0x72
	// (the guest's go) and 0x6E (the guest asks for the map: the scenario's
	// FileName sent, Send_Remote_File game mode 1) end the wait; 0x73 (the
	// guest lacks the map) shows TXT_NO_EXPANSION_SCENARIO (TXT_CANCEL),
	// HeardAt now and false (quirk kept: the status dialog is not ended).
	// Then the dialog ended and the start as the guest's (send queue,
	// InLobby, TechLevel, MPlayerCount, special flags, frame, protocol 2),
	// also the scenario's FixedAlliance cleared and AlliesAllowed set. True.
	bool Start_Game(bool load);

	// 0x5B8CE0 ReadDialog() (?) (wave 22a)
	// The setup read from the dialog, when the chosen map
	// (NetShare::MapPlayerCount of the setup's ScenarioIndex) takes the two
	// players and the computer players (the 0x552 bar's position, when the
	// dialog has it): the handle (0x5C1, 20 characters, narrowed), the
	// colour (0x405's selection), the side (0x667's selected item's data),
	// UnitCount (0x669), the tech level (0x550), Money (0x402), AIPlayers
	// (0x552), GameSpeed (6 less 0x529's position), AIDifficulty (0x553)
	// and the boxes MCVRedeploy (0x66B), Bases (0x66A), Crates (0x54C),
	// FogOfWar (0x54D), BridgeDestruction (0x624), HarvesterTruce (0x596),
	// ShortGame (0x54E), SWAllowed (0x69A), BuildOffAlly (0x69D; the
	// handler Read_Short_Game_Box puts that box in ShortGame - both kept)
	// and MultiEngineer (0x551): each only when its control is there. True.
	// A map too small shows TXT_SCENARIO_TOO_SMALL with its player count
	// (an empty caption, TXT_OK) and answers false, nothing read.
	bool ReadDialog();

	// 0x5B77E0 Dialog() (?) (wave 22b)
	// The host's setup run: Result -1, the dialog 0xF1 opened (Dialog_Proc,
	// UI::BeginDialog; none: false) with this object in its window long 8,
	// filled (InitDialog) and focused; the flags, timers (GuestResponseTime
	// 10000, Timeout 0x4B0), the guest (none: colour and country -1) and the
	// three INI CRCs (the art INI read first) set up; Active this object.
	// Then, from Result -1 each time: until the game's UI asks to stop
	// (UI::Updated), a message ends the wait (Handle_Message) or a Result is
	// set: Process, the dialog frame refreshed. A start (Result 1) hides the
	// dialog and starts the game (Start_Game(false)): true when it started,
	// else the dialog shown again (SW_SHOW) and the wait run again. At the
	// end the dialog ended, Active null, the settings written when they
	// changed and a cancel (Result 2) signs off.
	bool Dialog();

	// 0x5B82F0 InitDialog() (?) (wave 22b)
	// The host's dialog filled. The first time only (the flag at 0x82C938)
	// the options take the rules' multiplayer defaults (Money, Bases,
	// BridgeDestruction, Crates, UnitCount, SWAllowed, BuildOffAlly; no
	// computer players, short game or multi engineer; the speed the game
	// options'). Then as ModemGuest::InitDialog (the source file
	// ModemHst.cpp, lines 0x197..0x19E for the colour names): the name box,
	// the colour and side combos, the six trackbars (the speed bar 6 less
	// the game options' speed; the money bar also gets message 0x4AB with
	// 0xFA) and the ten boxes in this order: 0x66B, 0x66A, 0x54C, 0x54D,
	// 0x624, 0x596, 0x54E, 0x69A, 0x69D, 0x551. Then the version clipping
	// reset, the C library's generator seeded from the global one
	// (RandomRanged(1, 0x7FFF)) and Unsorted::Seed its first number, the
	// special flags' bit 4 (CaptureTheFlag) from the rules, the lobby's
	// preview deleted, the players deleted, the first map chosen
	// (Choose_Scenario(0), ScenarioIndex 0) and its description shown
	// (0x5A8, not checked), the lobby entered; when the map file is there
	// (CCFileClass::Exists) a new preview read from it (ReadPreview) and the
	// dialog told to paint (WM_PAINT posted). The connect message shown as
	// the guest's InitDialog shows it; the OK button disabled; the modem's
	// response times reset.
	void InitDialog();

	// 0x5B9A60 Select_Map() (?) (wave 22b)
	// The map list run over the hidden dialog (NetShare::Map_Dialog on the
	// game's window). Cancelled (2): the kept ScenarioIndex chosen again
	// (Choose_Scenario) and its preview fetched, the dialog shown; the
	// random map (the chosen map's file RandMap.Sed) gets a new preview
	// read from RandMap.img (ReadPCXPreview; fetched when it has no
	// picture) and the dialog repainted twice; any other map its preview
	// fetched again and one repaint. Otherwise the dialog shown; when the
	// map is chosen (Choose_Scenario of ScenarioIndex) its description
	// shown (0x5A8, not checked) and the random map's preview made as
	// above (one repaint) or another map's fetched (no repaint); when it
	// is not, the kept ScenarioIndex back. OptionsChanged in every case.
	void Select_Map();

	// 0x5B9C90 Select_Random_Map() (?) (wave 26, w26a13; the trace texts
	// "ModemHost.SelectRandomMap(enter)" and, on the way out,
	// "ModemHost.SelectMultiMap(exit)"; no caller reaches it). The modem's
	// NetShare::Choose_Random_Map: PreviewReady cleared while the random
	// map dialog runs (Random_Map_Dialog with Lobby_Service); when it
	// answers 1, PreviewReady set, the settings saved to RandMap.Sed, the
	// lobby's preview deleted (null), the seed's description shown (0x5A8,
	// not checked), the random map's mission found (its FileName
	// RandMap.Sed, without case) and given the settings' hash
	// (Set_Digest) and the description, else a new one added (the
	// executable's in-line AddItem); the hash freed either way. When the
	// map is chosen (NetShare::Choose_Scenario of that index; a new
	// mission's index the old count) ScenarioIndex, ScenarioFilename
	// (RandMap.Sed) and the scenario's FileName set and, when the file is
	// there (CCFileClass::Exists), a new preview read from RandMap.img
	// (ReadPCXPreview) and WM_PAINT posted. OptionsChanged set. PreviewReady
	// set at the end whatever the dialog answered.
	void Select_Random_Map();

	// (?) The host's dialog procedure (0x5B7970; wave 25b): the standard
	// procedure first. The trackbars (WM_HSCROLL, WM_VSCROLL, by the
	// control in lParam) read the unit count, tech level, money, computer
	// players, their difficulty and the game speed; WM_DESTROY deletes the
	// preview; WM_PAINT draws its start points and validates. WM_COMMAND:
	// OK (when ReadDialog accepts) sends the options and answers 1, cancel
	// reads the dialog and answers 2; the colour, chat line (sent), name
	// (0x14 characters into Handle) and side; the option boxes (one each,
	// short game clearing the bases box and the bases box the short game,
	// 0x69D into ShortGame as Read_Short_Game_Box does) and the map button
	// (Select_Map). Answers 0. Named by behavior.
	static std::intptr_t OPENYR_CALLBACK Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) The host's idle work while a lobby box or the map list is up
	// (0x5BB260; marked in wave 25b): with an Active dialog, its
	// Process(false) and Handle_Message(true); then the game's callback.
	// False (the box goes on). Named by behavior.
	static bool Lobby_Service();

	// (?) The host's dialog while its Dialog runs (0xABF10C), null
	// otherwise; Lobby_Service serves it. Named by behavior.
	static ModemHost * Active;

	// (?) Whether the host's dialog was never filled (0x82C938, 1 at the
	// start): InitDialog then takes the rules' defaults and clears it.
	// Named by behavior.
	static bool FirstInit;

	void * Window = nullptr;        // +0x00  the dialog
	int Result = -1;                // +0x04  -1 while it runs, 1 start, 2 cancel (the Dialog loop)
	bool SettingsChanged = false;   // +0x08  (?) the colour changed: the Dialog writes the settings on its way out
	bool OptionsChanged = false;    // +0x09  (?) the options must be sent again
	int OptionsSentAt = 0;          // +0x0C  (?) the tick stopwatch at the last options packet
	int GuestResponseTime = 0;      // +0x10  (?) the guest's heartbeat's response time (Handle_Message); 10000 (Dialog)
	int HeardAt = 0;                // +0x14  (?) the tick stopwatch when the guest was last heard (Dialog, Handle_Message)
	int Timeout = 0;                // +0x18  (?) the ticks without a word before the guest is gone: 0x4B0 (Dialog, Handle_Message)
	int HeartbeatAt = 0;            // +0x1C  (?) the tick stopwatch at the last heartbeat
	bool GuestJoined = false;       // +0x20  (?) the guest's options were accepted (Handle_Message)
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

	// The dialog procedure's handlers out of line (w26a11; no caller in
	// the executable reaches them). Named by behavior.
	// (?) The chat box's line sent and shown as ModemHost::Send_Line does,
	// the line not cleared first (0x5B57D0).
	void Send_Line();
	// (?) The name box read (21 characters), trimmed, written back unless
	// `changing` (EN_CHANGE), narrowed into the Handle with no limit (FIX
	// ModemGuestHandleBound); both flags set (0x5B5A50).
	void Read_Name(bool changing);
	// (?) The OK button disabled and the options accepted (0x74,
	// acknowledged) (0x5B5E90).
	void Accept_Options();
	// (?) A chat line (0x68, acknowledged) with the player's colour and
	// `text`, the modem served, the line shown in the chat list as
	// "[handle] text"; nothing for a null text (0x5B6DA0, the host's
	// Send_Chat).
	void Send_Chat(WideChar const * text);

	// 0x5B6F30 Sign_Off() (?) (wave 22a)
	// The guest leaves: as ModemHost::Sign_Off (the source file
	// ModemGst.cpp in the string lookup).
	static void Sign_Off();

	// 0x5B5EF0 Process(bool) (?) (wave 22a)
	// As ModemHost::Process: the modem served; the guest's choices sent
	// (Send_Options) when they changed and more than 30 ticks passed since
	// the last send, or when `force` is true; a heartbeat (0x69 with the
	// response time and the session's +0x28F8 low byte, not acknowledged)
	// once more than 40 ticks passed since the last (HeartbeatAt).
	void Process(bool force);

	// 0x5B67F0 Read_Options(ModemPacketType const &) (?) (wave 22a)
	// The host's options packet taken into the setup. False (nothing
	// written) when every option already agrees: Bases, MCVRedeploy,
	// HarvesterTruce, BridgeDestruction, Crates, FogOfWar, AIPlayers,
	// AIDifficulty, the tech level, Money, UnitCount, the seed, the special
	// flags (ScenarioFlags::Same, bits 0..18), GameSpeed, ShortGame,
	// SWAllowed, BuildOffAlly, MultiEngineer, the map's file name (without
	// case), its digest (with case) and its file size. Otherwise every
	// option is written (EventClass::SpecialFlags the packet's with
	// TiberiumGrows and TiberiumSpreads, GameOptionsClass's GameSpeed too),
	// the scenario's FixedAlliance cleared and AlliesAllowed set; and when
	// the map's file name or digest (both without case), its TournamentMap,
	// its file size differ or the setup has no map description, the map is
	// taken: name, digest, size, TournamentMap, the description of the
	// setup's map of that file name (RandMap.Sed with TournamentMap set
	// takes the packet's own), and the lobby's preview deleted. True. A
	// thiscall that does not use its object.
	bool Read_Options(ModemPacketType const & packet);

	// 0x5B7090 Start_Game(bool) (?) (wave 22a)
	// False at once when `cancelled`. Otherwise the dialog read
	// (ReadDialog) and the two players made (NodeNameType::Array): this
	// one (the handle, side and colour) and the host (HostName,
	// HostCountry, HostColor), Time -1 each; the session's MPlayerCount
	// counts them. With two, the status dialog TXT_SENDING_GO_ACK (no
	// button) waits while packets wait to be sent (NullModemClass::
	// Num_Send) and fewer than 1,800 ticks passed, then until 60 ticks
	// passed in all (the game's callback, the message pump and the modem
	// served each turn). Then the dialog ended, the send queue emptied
	// (Init_Send_Queue), the lobby left (InLobby), the scenario's
	// TechLevel word the setup's ScenarioIndex, MPlayerCount the players
	// listed, the special flags given DestroyableBridges from
	// BridgeDestruction, HarvesterImmune from HarvesterTruce, TiberiumGrows
	// and TiberiumSpreads, the frame 0 and the protocol 2. True.
	bool Start_Game(bool cancelled);

	// 0x5B4EE0 InitDialog() (?) (wave 22a)
	// The guest's dialog filled from the setup (each control only when it
	// is there): the name box limited to 19 characters and given the
	// handle; the colour combo emptied and given the eight colour names
	// (TXT_GOLD .. TXT_PINK) and their swatches, the player's colour
	// (PlayerColor) taken from Color and selected; the side combo emptied
	// and given each multiplayer country's UIName with its index as item
	// data, the item of idxSide selected (ComboData::Find from -1); the
	// six trackbars given their ranges and positions (UnitCount and Money
	// between Rules' minimum and maximum, the tech level 1..10, AIPlayers
	// 0..6, the speed 6 - GameSpeed on 0..6, AIDifficulty 0..2); the ten
	// option boxes checked from the setup. Then the version clipping
	// reset, the lobby's preview deleted, the modem's connect message
	// (ConnectText, cut to 79 characters) shown in the chat list as
	// "[text] " in the no-colour value and cleared, the modem's response
	// times reset, the lobby entered (InLobby), the players deleted
	// (NetShare::DeleteNodes) and the map description emptied.
	void InitDialog();

	// 0x5B49B0 Dialog() (?) (wave 22b)
	// The guest's setup run: Result -1, the dialog 0xF2 opened (Dialog_Proc,
	// UI::BeginDialog; none: false) with this object in its window long 8,
	// filled (InitDialog) and focused; the flags, timers (unknown_10 10000,
	// Timeout 0x4B0), the host (none: colour and country -1) and the three
	// INI CRCs (the art INI read first) set up. While Result is negative:
	// until the game's UI asks to stop (UI::Updated) or a message ends the
	// wait (Handle_Message): Process(false), the dialog frame refreshed.
	// Then the dialog ended and the settings written when they changed;
	// true for a start (Result 1), a cancel (2) signs off; false otherwise.
	bool Dialog();

	// 0x5B5BC0 Show_Options() (?) (wave 22b)
	// The setup's options shown (each control only when it is there): the
	// six trackbars' positions (TBM_SETPOS with redraw: UnitCount, the tech
	// level, Money, AIPlayers, 6 less GameSpeed, AIDifficulty), the ten
	// boxes checked (0x66B, 0x66A, 0x551, 0x54E, 0x69A, 0x69D, 0x54C,
	// 0x54D, 0x624, 0x596, in that order) and the map's description
	// (0x5A8). Without a preview picture (no preview, or one
	// without its surface) the preview fetched (NetShare::Fetch_Preview).
	// The OK button enabled and the options sound played
	// (RulesClass::OptionsChanged).
	void Show_Options();

	// 0x5B6020 Handle_Message() (?) (wave 22b)
	// As ModemHost::Handle_Message (never quiet; the source file
	// ModemGst.cpp): one packet, if any: the host heard (HeardAt now,
	// Timeout 0x4B0); our own come back (the stamp against the session's
	// +0x28F8, commands 100..0x6C but 0x68): TXT_SYSTEM_NOT_RESPONDING
	// (line 0x499), true. 0x65 the host's options: the versions clipped (0
	// TXT_DESTGAME_OUTDATED, -1 TXT_YOURGAME_OUTDATED) and the CRCs
	// compared (TXT_MISMATCH): the box, HeardAt now, true; else the
	// protocol taken (Version_Protocol), the host set (Set_Host with the
	// name, the colour as a signed byte, the side) and, when the options
	// changed (Read_Options), shown (Show_Options). 0x66 the sign-off (60
	// ticks of callbacks, TXT_USER_SIGNED_OFF, HeardAt now, the modem
	// closed): true. 0x67 (go) and 0x6B (go, cancelled): a map that is
	// here (Find_Scenario_File) acknowledged (0x72, acknowledged); else a
	// tournament map that is not the random map refused (0x73, the
	// callback and the modem served, TXT_UNABLE_PLAY_WAAUGH, HeardAt now):
	// true; else fetched from the host (Get_Scenario_From_Host, game mode
	// 1; false: true at once) and HeardAt now. Then the scenario's
	// FileName the map's, the network timing set as the host's Start_Game
	// sets it from the packet's response time, and Result 1 when the game
	// starts (Start_Game of "cancelled" for 0x6B), else 2. 0x68 a chat
	// line shown (0x53F, "[name] text" in the stamp's colour) and the
	// incoming message sound played. 0x6A the options marked to be sent
	// again (OptionsSentAt now). 0x75 the preview received
	// (Receive_Preview), HeardAt now. Others (0x69 too) nothing. Last, more
	// than Timeout ticks without the host: TXT_SYSTEM_NOT_RESPONDING (line
	// 0x56F), true; else false.
	bool Handle_Message();

	// 0x5B7360 Receive_Preview() (?) (wave 22b)
	// The host's preview offer answered (0x76, acknowledged) and the send
	// queue waited for (600 ticks of the system clock at most, the game's
	// callback meanwhile); the file fetched (Get_Scenario_From_Host, game
	// mode 1, its name filled in): nothing more when it did not come.
	// Otherwise as NetShare::Download_Preview: its first word the
	// picture's size, the rest an LZO stream unpacked into a new preview's
	// surface (the old one deleted) and this dialog repainted.
	void Receive_Preview();

	// (?) The guest's dialog procedure (0x5B4B10; wave 25b): the standard
	// procedure first, this object from window long 8 (unchecked).
	// WM_DESTROY deletes the preview, WM_PAINT draws its start points and
	// validates. WM_COMMAND: OK sends command 0x74 (acknowledged) with OK
	// disabled; cancel reads the dialog and makes Result 2; the colour
	// combo reads the colour; an entered chat line (0x501) goes out as
	// command 0x68 and into the chat list; the name box (0x501/0x300) is
	// trimmed, put back and narrowed into Handle; the side combo. Answers
	// 0. Named by behavior.
	static std::intptr_t OPENYR_CALLBACK Dialog_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	void * Window = nullptr;        // +0x00
	int Result = -1;                // +0x04
	bool SettingsChanged = false;   // +0x08  (?)
	bool OptionsChanged = false;    // +0x09  (?)
	int OptionsSentAt = 0;          // +0x0C  (?)
	int unknown_10 = 0;             // +0x10  10000 (Dialog); nothing converted reads it
	int HeardAt = 0;                // +0x14  (?) the tick stopwatch when the host was last heard (Dialog, Handle_Message)
	int Timeout = 0;                // +0x18  (?) the ticks without a word before the host is gone: 0x4B0
	int HeartbeatAt = 0;            // +0x1C  (?) the tick stopwatch at the last heartbeat (Process)
	WideChar HostName[0x14] = {};   // +0x20  (?) the host's name (wcscpy)
	int HostColor = -1;             // +0x48  (?)
	int HostCountry = -1;           // +0x4C  (?)
	unsigned RulesCRC = 0;          // +0x50
	unsigned ArtCRC = 0;            // +0x54
	unsigned AICRC = 0;             // +0x58
};

class PreviewClass;

namespace ModemLobby {

// (?) The lobby's map preview picture (a PreviewClass *, 0xAC1154): the
// guest's Read_Options deletes it when the map changes. MERGE: the lobby
// pass's own dialogs (0x5E74E0, 0x5E7920, 0x5ED370) use the same global;
// one declaration should stay (NEEDS, wave 22a). Named by behavior.
extern PreviewClass * Preview;

} // namespace ModemLobby
