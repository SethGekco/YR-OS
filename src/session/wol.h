#pragma once

#include "core/basicstructures.h"
#include "platform/systemcall.h"
#include "runtime/dictionary.h"
#include "runtime/wstring.h"

// Westwood Online (internet game) state the dialog code asks about (wave
// 14a, dialog pass). Names by behavior unless said: YRpp declares little
// of it.
namespace WOL {

// A player's ladder record (YRpp WOLAPIInterfaces.h: WOL::TLadder, 0x6C
// bytes), as the online service reports it.
struct TLadder
{
	unsigned SKU = 0;            // +0x00
	unsigned team_no = 0;        // +0x04
	unsigned wins = 0;           // +0x08
	unsigned losses = 0;         // +0x0C
	unsigned points = 0;         // +0x10
	unsigned kills = 0;          // +0x14
	unsigned rank = 0;           // +0x18
	unsigned rung = 0;           // +0x1C
	unsigned disconnects = 0;    // +0x20
	unsigned team_rung = 0;      // +0x24
	unsigned provisional = 0;    // +0x28
	unsigned last_game_date = 0; // +0x2C
	unsigned win_streak = 0;     // +0x30
	unsigned reserved1 = 0;      // +0x34
	unsigned reserved2 = 0;      // +0x38
	TLadder * next = nullptr;    // +0x3C
	char login_name[40] = {};    // +0x40
	int Locale = 0;              // +0x68  an ELocale
};

// (YRpp: Game::Network::Tournament, 0xB779C4) The kind of tournament the
// internet game is (MERGE: YRpp's Game::Network, game/globals.h); 2
// makes FindLadder read TournamentLadders. Zero until the internet code
// (not converted) sets it.
extern int Tournament; // 0xB779C4

// (?) The ladder records the internet code keeps, keyed by the lower-case
// login name: Ladders (0xB77D80) normally, TournamentLadders (0xB768C0)
// while Tournament is 2. Empty (128 buckets, NetShare::HashName) until the
// internet code (not converted) fills them. Named by behavior.
extern Dictionary<Wstring, TLadder> Ladders;           // 0xB77D80
extern Dictionary<Wstring, TLadder> TournamentLadders; // 0xB768C0

// (?) A copy of the ladder record of the player called `name`, in a new
// block the caller deletes: the name narrowed (WideToCharRing) and
// lower-cased (Wstring::ToLower) is looked up in Ladders (TournamentLadders
// while Tournament is 2); a zeroed record when there is none. A
// __fastcall in the executable (`name` in ECX). Named by behavior; the
// sidebar's Init_IO calls it for each human player of an internet game.
TLadder * FindLadder(WideChar const * name);

// (?) A word of flags of the internet game being set up (0xB76B30, the
// channel's reserved word: Channel.reserved, wave 21w): bit 0x100 locks
// the teams (the team combos and control 0x794 are hidden). Zero until
// the internet code sets it.
extern unsigned & GameFlags; // 0xB76B30

// (?) Whether the game is an internet one (SessionClass GameMode 4) with
// GameFlags bit 0x100 set. Named by behavior.
bool IsTeamLockedGame();

// (?) The online code's pump (0x77F900, 2051 bytes; session/wol.cpp): up
// to 100 window messages dispatched, the connection's timers and the
// online objects serviced; its answer's low byte is always clear (false).
// The online dialogs' controls call it as their ShouldStop (slot 4, the
// jump 0x77D200). Named by behavior.
bool Pump();

// (?) The tournament kind of the internet game being set up (0xB76B24,
// the channel's tournament word: Channel.tournament, wave 21w); the
// game's start copies it into Tournament (2 when the teams are locked).
// Zero until the internet code sets it. Named by behavior.
extern int & GameTournament; // 0xB76B24

// (?) Whether the game is an internet one (SessionClass GameMode 4) that
// is a tournament (GameTournament not 0) or has its teams locked
// (GameFlags bit 0x100). Named by behavior.
bool IsTournamentGame();

// (?) The login name of the last player who paged this one (narrow; the
// internet code, not converted, copies it from the page at 0x7A9200); the
// chat line's reply command answers to it. The size is not known: 64
// bytes assumed, the room of an online name. Named by behavior.
extern char LastPagerName[64]; // 0xB77E30

// (?) The address translation ("mangler") servers the online server list
// names ("Got mangler server from servserv", 0x7A41C0): up to 64 host
// names of 128 characters and their ports, both cleared by the session's
// constructor (0x6970A0) and by the list's first MGL entry. Named by
// behavior.
extern char ManglerHosts[64][128]; // 0xB73E44
extern int ManglerPorts[64];       // 0xB76338

// A player as the online service knows him (YRpp WOLAPIInterfaces.h:
// WOL::TUser), as the chat object's requests take it. Only the name is
// filled by the converted code.
struct TUser
{
	unsigned flags = 0;      // +0x00
	int group = 0;           // +0x04
	unsigned reserved = 0;   // +0x08
	unsigned reserved2 = 0;  // +0x0C
	unsigned reserved3 = 0;  // +0x10
	unsigned squadID = 0;    // +0x14
	unsigned ipaddr = 0;     // +0x18
	unsigned squad_icon = 0; // +0x1C
	TUser * next = nullptr;  // +0x20
	char name[10] = {};      // +0x24
	char squadname[41] = {}; // +0x2E
	char squadabbrev[10] = {}; // +0x57
	int Locale = 0;          // +0x64  an ELocale
	int team = 0;            // +0x68
};

struct TServer;

// A chat channel (YRpp WOLAPIInterfaces.h: WOL::TChannel, 0x10C bytes):
// a lobby or a game the chat object lists, makes or joins.
struct TChannel
{
	int type = 0;              // +0x00  0x29 (41): this program's games
	int minUsers = 0;          // +0x04
	int maxUsers = 0;          // +0x08
	int currentUsers = 0;      // +0x0C
	unsigned official = 0;     // +0x10
	int tournament = 0;        // +0x14  (YRpp unsigned)
	unsigned ingame = 0;       // +0x18
	unsigned flags = 0;        // +0x1C
	unsigned reserved = 0;     // +0x20  the game's flags (GameFlags)
	unsigned long ipaddr = 0;  // +0x24
	int latency = 0;           // +0x28
	int hidden = 0;            // +0x2C
	TChannel * next = nullptr; // +0x30
	char name[17] = {};        // +0x34
	char topic[81] = {};       // +0x45
	char location[65] = {};    // +0x96
	char key[9] = {};          // +0xD7
	char exInfo[41] = {};      // +0xE0
};

// (?) The channel this player is in (0xB76B10, 0x10C bytes; zero in the
// image): GameTournament and GameFlags are its words +0x14 and +0x20.
// Named by behavior.
extern TChannel Channel; // 0xB76B10

// (?) IsTournamentGame and IsTeamLockedGame of any channel (0x77D910 and
// 0x77D990, each a __fastcall with `channel` in ECX), and the same test of
// the reserved word's bits 0x800 (0x77D9B0: a quick match's game) and
// 0x1000 (0x77D9D0: a tour match's game): false outside an internet game
// (SessionClass GameMode 4; only AL cleared there). No caller in the
// executable. Wave 26 (w26b14); named by behavior.
bool IsTournamentChannel(TChannel const * channel);
bool IsTeamLockedChannel(TChannel const * channel);
bool IsMatchChannel(TChannel const * channel);
bool IsTourChannel(TChannel const * channel);

// (?) A seat of the game channel's table (0x94 bytes, 16 of them at
// 0xB76E40, zero in the image): the player's narrow name, the colour and
// side he chose (SessionClass +0x15C and +0x174 for this player) and
// whether he accepted the options. Named by behavior.
struct GameSeat
{
	char Name[20] = {};                  // +0x00
	int Color = 0;                       // +0x14
	int Side = 0;                        // +0x18
	int unknown_1C = 0;                  // +0x1C
	int Accepted = 0;                    // +0x20
	unsigned char unknown_24[0x70] = {}; // +0x24
};
extern GameSeat GameSeats[16]; // 0xB76E40

// The online chat object (WOLAPI's IChat, a COM interface the WOLAPI
// library implements, not the executable; YRpp WOLAPIInterfaces.h). The
// slots up to RequestUnicodePage are declared, in their order, for the
// converted code calls slots 3, 24 and 62; the methods are __stdcall in
// the executable and here (OPENYR_SYSTEM_CALL: binary COM on 32-bit
// Windows, the library's own objects; HRESULTs: long here). All pure: the library's code, not
// the executable's (tests/w19n_fakechat.h fills them for the tests).
struct IChat
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                    // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                   // +0x08
	virtual long OPENYR_SYSTEM_CALL PumpMessages() = 0;                                       // +0x0C
	virtual long OPENYR_SYSTEM_CALL RequestServerList(unsigned long SKU, unsigned long current_version, char * loginname,
		char * password, int timeout) = 0;                                 // +0x10
	virtual long OPENYR_SYSTEM_CALL RequestConnection(TServer * Server, int timeout, int domangle) = 0; // +0x14
	virtual long OPENYR_SYSTEM_CALL RequestChannelList(int channelType, int autoping) = 0;    // +0x18
	virtual long OPENYR_SYSTEM_CALL RequestChannelCreate(TChannel * Channel) = 0;             // +0x1C
	virtual long OPENYR_SYSTEM_CALL RequestChannelJoin(TChannel * Channel) = 0;               // +0x20
	virtual long OPENYR_SYSTEM_CALL RequestChannelLeave() = 0;                                // +0x24
	virtual long OPENYR_SYSTEM_CALL RequestUserList() = 0;                                    // +0x28
	virtual long OPENYR_SYSTEM_CALL RequestPublicMessage(char * message) = 0;                 // +0x2C
	virtual long OPENYR_SYSTEM_CALL RequestPrivateMessage(TUser * users, char * message) = 0; // +0x30
	virtual long OPENYR_SYSTEM_CALL RequestLogout() = 0;                                      // +0x34
	virtual long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(TUser * users, char * options) = 0; // +0x38
	virtual long OPENYR_SYSTEM_CALL RequestPublicGameOptions(char * options) = 0;             // +0x3C
	virtual long OPENYR_SYSTEM_CALL RequestPublicAction(char * action) = 0;                   // +0x40
	virtual long OPENYR_SYSTEM_CALL RequestPrivateAction(TUser * users, char * action) = 0;   // +0x44
	virtual long OPENYR_SYSTEM_CALL RequestGameStart(TUser * users) = 0;                      // +0x48
	virtual long OPENYR_SYSTEM_CALL RequestChannelTopic(char * topic) = 0;                    // +0x4C
	virtual long OPENYR_SYSTEM_CALL GetVersion(unsigned long * version) = 0;                  // +0x50
	virtual long OPENYR_SYSTEM_CALL RequestUserKick(TUser * User) = 0;                        // +0x54
	virtual long OPENYR_SYSTEM_CALL RequestUserIP(TUser * User) = 0;                          // +0x58
	virtual long OPENYR_SYSTEM_CALL GetGametypeInfo(unsigned gtype, int icon_size, unsigned char ** bitmap, int * bmp_bytes,
		char ** name, char ** URL) = 0;                                    // +0x5C
	virtual long OPENYR_SYSTEM_CALL RequestFind(TUser * User) = 0;                            // +0x60
	virtual long OPENYR_SYSTEM_CALL RequestPage(TUser * User, char * message) = 0;            // +0x64
	virtual long OPENYR_SYSTEM_CALL SetFindPage(int findOn, int pageOn) = 0;                  // +0x68
	virtual long OPENYR_SYSTEM_CALL SetSquelch(TUser * User, int squelch) = 0;                // +0x6C
	virtual long OPENYR_SYSTEM_CALL GetSquelch(TUser * User) = 0;                             // +0x70
	virtual long OPENYR_SYSTEM_CALL SetChannelFilter(int channelType) = 0;                    // +0x74
	virtual long OPENYR_SYSTEM_CALL RequestGameEnd() = 0;                                     // +0x78
	virtual long OPENYR_SYSTEM_CALL SetLangFilter(int onoff) = 0;                             // +0x7C
	virtual long OPENYR_SYSTEM_CALL RequestChannelBan(char * name, int ban) = 0;              // +0x80
	virtual long OPENYR_SYSTEM_CALL GetGametypeList(char ** list) = 0;                        // +0x84
	virtual long OPENYR_SYSTEM_CALL GetHelpURL(char ** URL) = 0;                              // +0x88
	virtual long OPENYR_SYSTEM_CALL SetProductSKU(unsigned long SKU) = 0;                     // +0x8C
	virtual long OPENYR_SYSTEM_CALL GetNick(int num, char ** nick, char ** pass) = 0;         // +0x90
	virtual long OPENYR_SYSTEM_CALL SetNick(int num, char * nick, char * pass, int domangle) = 0; // +0x94
	virtual long OPENYR_SYSTEM_CALL GetLobbyCount(int * count) = 0;                           // +0x98
	virtual long OPENYR_SYSTEM_CALL RequestRawMessage(char * ircmsg) = 0;                     // +0x9C
	virtual long OPENYR_SYSTEM_CALL GetAttributeValue(char * attrib, char ** value) = 0;      // +0xA0
	virtual long OPENYR_SYSTEM_CALL SetAttributeValue(char * attrib, char * value) = 0;       // +0xA4
	virtual long OPENYR_SYSTEM_CALL SetChannelExInfo(char * info) = 0;                        // +0xA8
	virtual long OPENYR_SYSTEM_CALL StopAutoping() = 0;                                       // +0xAC
	virtual long OPENYR_SYSTEM_CALL RequestSquadInfo(unsigned long id) = 0;                   // +0xB0
	virtual long OPENYR_SYSTEM_CALL RequestSetTeam(int team) = 0;                             // +0xB4
	virtual long OPENYR_SYSTEM_CALL RequestSetLocale(int Locale) = 0;                         // +0xB8  an ELocale
	virtual long OPENYR_SYSTEM_CALL RequestUserLocale(TUser * users) = 0;                     // +0xBC
	virtual long OPENYR_SYSTEM_CALL RequestUserTeam(TUser * users) = 0;                       // +0xC0
	virtual long OPENYR_SYSTEM_CALL GetNickLocale(int nicknum, int * Locale) = 0;             // +0xC4
	virtual long OPENYR_SYSTEM_CALL SetNickLocale(int nicknum, int Locale) = 0;               // +0xC8
	virtual long OPENYR_SYSTEM_CALL GetLocaleString(char ** loc_string, int Locale) = 0;      // +0xCC
	virtual long OPENYR_SYSTEM_CALL GetLocaleCount(int * num) = 0;                            // +0xD0
	virtual long OPENYR_SYSTEM_CALL SetClientVersion(unsigned long version) = 0;              // +0xD4
	virtual long OPENYR_SYSTEM_CALL SetCodepageFilter(int filter) = 0;                        // +0xD8
	virtual long OPENYR_SYSTEM_CALL RequestBuddyList() = 0;                                   // +0xDC
	virtual long OPENYR_SYSTEM_CALL RequestBuddyAdd(TUser * newbuddy) = 0;                    // +0xE0
	virtual long OPENYR_SYSTEM_CALL RequestBuddyDelete(TUser * buddy) = 0;                    // +0xE4
	virtual long OPENYR_SYSTEM_CALL RequestPublicUnicodeMessage(WideChar * message) = 0;      // +0xE8
	virtual long OPENYR_SYSTEM_CALL RequestPrivateUnicodeMessage(TUser * users, WideChar * message) = 0; // +0xEC
	virtual long OPENYR_SYSTEM_CALL RequestPublicUnicodeAction(WideChar * action) = 0;        // +0xF0
	virtual long OPENYR_SYSTEM_CALL RequestPrivateUnicodeAction(TUser * users, WideChar * action) = 0; // +0xF4
	virtual long OPENYR_SYSTEM_CALL RequestUnicodePage(TUser * User, WideChar * message) = 0; // +0xF8
	// (?) +0xFC: the channel's player count told to the server (a flag, 1
	// from WOL::Update_Channel_Limit, and the count). Not pure: as the
	// library does with no server to ask, E_FAIL (0x80004005); the earlier
	// test fakes implement only the slots above. Named by behavior.
	virtual long OPENYR_SYSTEM_CALL RequestChannelPlayerCount(int flag, int count)
	{
		(void)flag;
		(void)count;
		return static_cast<long>(0x80004005u);
	}
};

// The online utility object (WOLAPI's INetUtil, as IChat). The slots up
// to PumpMessages are pure; the ones behind it (wave 21w) answer as the
// library does with no server to ask (E_FAIL 0x80004005, nothing written):
// the earlier test fakes fill only the first eight.
struct INetUtil
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                    // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                   // +0x08
	virtual long OPENYR_SYSTEM_CALL RequestGameresSend(char const * host, int port, unsigned char * data, int length) = 0; // +0x0C
	virtual long OPENYR_SYSTEM_CALL RequestLadderSearch(char const * host, int port, char const * key, unsigned long sku, int team,
		int cond, int sort, int number, int leading) = 0;                  // +0x10
	virtual long OPENYR_SYSTEM_CALL RequestLadderList(char const * host, int port, char const * keys, unsigned long sku, int team,
		int cond, int sort) = 0;                                           // +0x14
	virtual long OPENYR_SYSTEM_CALL RequestPing(char const * host, int timeout, int * handle) = 0; // +0x18
	virtual long OPENYR_SYSTEM_CALL PumpMessages() = 0;                                       // +0x1C
	virtual long OPENYR_SYSTEM_CALL GetAvgPing(unsigned long ip, int * avg);                  // +0x20
	virtual long OPENYR_SYSTEM_CALL RequestNewNick(char * nick, char * pass, char * email, char * parentEmail, int newsletter,
		int shareinfo);                                                    // +0x24
	virtual long OPENYR_SYSTEM_CALL RequestAgeCheck(int month, int day, int year, char * email); // +0x28
	virtual long OPENYR_SYSTEM_CALL RequestWDTState(char * host, int port, unsigned char request); // +0x2C
	virtual long OPENYR_SYSTEM_CALL RequestLocaleLadderList(char * host, int port, char * keys, unsigned long SKU, int team, int cond,
		int sort, int Locale);                                             // +0x30
	virtual long OPENYR_SYSTEM_CALL RequestLocaleLadderSearch(char * host, int port, char * key, unsigned long SKU, int team, int cond,
		int sort, int number, int leading, int Locale);                    // +0x34
	virtual long OPENYR_SYSTEM_CALL RequestHighscore(char * host, int port, char * keys, unsigned long SKU); // +0x38
};

// The download object (WOLAPI's IDownload, as IChat; YRpp
// WOLAPIInterfaces.h): all pure.
struct IDownload
{
	virtual long OPENYR_SYSTEM_CALL QueryInterface(void const * interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                    // +0x04
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                   // +0x08
	virtual long OPENYR_SYSTEM_CALL DownloadFile(char * server, char * login, char * password, char * file, char * localfile,
		char * regkey) = 0;                                                // +0x0C
	virtual long OPENYR_SYSTEM_CALL Abort() = 0;                                              // +0x10
	virtual long OPENYR_SYSTEM_CALL PumpMessages() = 0;                                       // +0x14
};

// (?) The online objects (0xAC116C, 0xAC1170): null until the internet
// code (not converted) makes them. Named by behavior.
extern IChat * Chat;       // 0xAC116C
extern INetUtil * NetUtil; // 0xAC1170
// (?) The download object (0xAC1174), null until the internet code makes
// it. Named by behavior.
extern IDownload * Download; // 0xAC1174

// (?) Bytes the internet code (not converted) sets: PumpHeld (0xB77DC2)
// stops Game::CallBack's once-a-second pumping of both objects, ChatHeld
// (the int at 0xB77DCC) only the chat object's. Named by behavior.
extern bool PumpHeld; // 0xB77DC2
extern int ChatHeld;  // 0xB77DCC

// (?) The pings of the abort box (wave 19b): how many it asked the
// NetUtil object for (RequestPing, at most five; 0xB77780) and a count
// the online code (not converted) keeps of their answers (0xB77CE0); the
// box's procedure (0x64AE50) reads them, NetQueue::Wait_For_Players
// clears both when a wait with connections ends well. Named by behavior.
extern int PingsAsked;    // 0xB77780
extern int PingsAnswered; // 0xB77CE0

// Wave 19b, for Game::SendStatisticsPacket (0x6C6F50) and the kept
// results (game/gametime.h): what the internet code (not converted) sets
// when a game starts (0x7A7B60) and when it reads the servers list
// (0x7A41C0). Zero / empty until it does.
// YRpp's names (Unsorted.h; MERGE: YRpp keeps them with the game's
// globals): the game's number on the service, the time it started (the C
// runtime's time) and the product number of the game (0x2300).
extern unsigned WOLGameID;              // 0xB779D4
extern int PlanetWestwoodStartTime;     // 0xB77788
extern int GameStockKeepingUnit;        // 0xB73814
// (?) The product number the results carry (the constant at 0x84A234
// copied); a world domination game played from this program with the flag
// clear carries GameStockKeepingUnit instead. Named by behavior.
extern int ResultsSKU;                  // 0xB77D6C
// (?) This player's name on the service (narrow), and the name of the
// game's first player (its host) (+0x24 of the channel's first entry).
// Sizes not known: 16 bytes each, up to the next global the code uses.
// Named by behavior.
extern char PlayerName[16];             // 0xB77830
extern char HostName[16];               // 0xB779E0
// (?) The game results servers: the address and port the results go to
// (and are sent again to, Send_First_Results), and a second pair the
// results go to when SendStatisticsPacket's flag is set (no converted
// caller sets it). Sizes not known: 128 bytes each, up to the next global
// the code uses. Named by behavior.
extern char GameresHost[128];           // 0xB77930
extern int GameresPort;                 // 0xB76184
extern char AltGameresHost[128];        // 0xB77CE8
extern int AltGameresPort;              // 0xB75F5C

// (?) The clock in seconds (the C runtime's time) when Game::CallBack
// last pumped the online objects (0x89E9B0, zero in the image). Named by
// behavior.
extern int LastPumpTime; // 0x89E9B0

// (?) The name of the last player the online command looked for (narrow;
// 0xB76E28): the online code (not converted) answers the find with it.
// The size is not known: 64 bytes assumed, as LastPagerName. Named by
// behavior.
extern char FindName[64]; // 0xB76E28

// (?) The chat line's online command (TXT_ONLINE_COMMAND, compared case
// sensitively; the string table line 0x2E58 of wonline.cpp): 0 when
// `text` does not start with it. Otherwise the name behind it and its
// spaces (at most 10 characters, up to the next space) is looked for:
// narrowed into a player's name and FindName, the chat object asked to
// find him (RequestFind). With no name, TXT_NO_NAME (0x2E6C, used as a
// format with no arguments) goes to the top dialog's chat lists (controls
// 0x53F and 0x5B5, colour -1: NetShare::Print_To_Chat_Output and
// Print_To_Chat_Output_5B5, which format it again) and,
// with the in-game frame up, to the message list (colour 0, style 0x16).
// 1 either way. A __fastcall (`text` in ECX). Named by behavior.
int Online_Command(WideChar const * text);

// (?) The chat line's page command (TXT_PAGE_COMMAND, case insensitively;
// line 0x2E8E): 0 when `text` does not start with it (or the copy it
// works on cannot be made). The name behind it and its spaces is read up
// to the next space, at most 11 characters; then the spaces before the
// message. 1 for a name of 11 characters or none (nothing sent). An
// observer (SessionClass MultiplayerObserver) whose name is one of the
// game's nodes (_wcsicmp) is told TXT_OBSERVER_CANT_PAGE (line 0x2ECA) on
// the message list: 2. Otherwise a message, when there is one, is paged
// to the name (RequestUnicodePage): 1. A __fastcall. Named by behavior.
int Page_Command(WideChar const * text);

// (?) The chat line's reply command: TXT_REPLY_COMMAND (case
// insensitively, line 0x2EDE) or TXT_REPLY_COMMAND_SHORT (case sensitively,
// line 0x2EDF); 0 for neither. The message starts behind the long command
// when `text` starts with it case sensitively, else behind the short one
// (quirk: a long command in other letter cases is cut at the short one's
// length); then its spaces. An observer whose last pager (LastPagerName)
// is one of the game's nodes is told TXT_OBSERVER_CANT_PAGE (line 0x2F2A):
// 2. With no pager, TXT_NO_ONE_WHOM_TO_REPLY (0x2F12) goes where the
// online command's TXT_NO_NAME goes: 2. Otherwise a message, when there is
// one, is paged to the pager: 1. A __fastcall. Named by behavior.
int Reply_Command(WideChar const * text);

// Not game functions: what the online code shares. Wonline_Text is the
// string table's text of `label` as wonline.cpp asks for it (its file name
// 0x84A430 and `line`; 0x734E60); Chat_List_Message puts `text` on the
// message list as the online code does (no name, colour 0, the gadgets'
// colour scheme, style 0x16, MessageDelay * 900 frames chopped).
WideChar const * Wonline_Text(char const * label, int line);
void Chat_List_Message(WideChar const * text);

// (?) The two squads of a clan (tournament) game: house names joined by
// commas, built by the internet code when the game starts (0x794BA0, not
// converted) and emptied with the session's options (0x5C46E0).
// SessionClass::Ally_Tournament_Squads reads them. Sizes not known: up to
// the next global the code uses (0xB77A88, 0xB765F0). Named by behavior.
extern char Squad1[0x84];               // 0xB77A04
extern char Squad2[0x88];               // 0xB76568

// Wave 21w: the state the pump (Pump) and the game start read. Zero in the
// image unless said; names by behavior.

// (?) The quick match (world domination) state machine: its state
// (0xB73A20; 0, 1 and 11 (0xB) are idle, 5 waits, 2 to 4 and 9 run), the
// time (the C runtime's, seconds) it entered it (0xB77A88), the seconds it
// may stay there (0xB77D70, -1: forever) and the result it ended with
// (0xB77E14; 2 after a time-out in states 2 to 4).
extern int MatchState;     // 0xB73A20
extern int MatchStateTime; // 0xB77A88
extern int MatchTimeout;   // 0xB77D70
extern int MatchResult;    // 0xB77E14

// (?) The internet code's eighteen events (0xB73684): the waiting loops
// wait on all of them at once (WaitForMultipleObjects of 0x12) and reset
// the one that came. Named after the executable's log texts where it
// gives them (EV_ABORT, EV_ERROR, EV_EXIT, EV_STARTGAME, EV_CHAN_JOIN_FAIL),
// else by behavior. Null until the internet code opens them.
enum
{
	EventAbort = 0,         // 0xB73684  EV_ABORT
	EventChannelList = 3,   // 0xB73690  the channel list came (set by the chat sink's 0x7AA870)
	EventError = 5,         // 0xB73698  EV_ERROR (also a quick match state's end)
	EventExit = 6,          // 0xB7369C  EV_EXIT (the start failed)
	EventStartGame = 7,     // 0xB736A0  EV_STARTGAME
	EventChannelJoinFail = 10, // 0xB736AC  EV_CHAN_JOIN_FAIL
	EventMatchStart = 16,   // 0xB736C4  the quick match server's "Start "
	EventMatchFail = 17,    // 0xB736C8  the quick match server's failures
};
extern void * Events[18]; // 0xB73684

// (?) The time the pump next asks the world domination state (0xB7646C).
extern int NextWDTStateTime; // 0xB7646C

// (?) Whether this player hosts the game channel he is in (0xB77E4C).
extern int HostingGame; // 0xB77E4C

// (?) The times the pump last sent the channel's extra information
// (0xB77E6C) and last asked the users' pings (0xB77E70).
extern int LastExInfoTime; // 0xB77E6C
extern int LastPingTime;   // 0xB77E70

// (?) The game channel's phase (0xB77E28; 2: starting), whether the start
// was asked for (0xB77E27), whether Start_Game_Now runs (0xB77E26) and
// whether the chat object was asked to start the game (0xB77DEC).
extern int GamePhase;       // 0xB77E28
extern bool StartRequested; // 0xB77E27
extern bool StartingGame;   // 0xB77E26
extern bool GameStartSent;  // 0xB77DEC

// (?) The rules, art and AI files' checks (RulesClass::Rules_INI_CRC,
// Art_INI_CRC and AI_INI_CRC as 0x780110 reads them); their exclusive or
// goes into the channel's extra information.
extern unsigned RulesCRC; // 0xB77E00
extern unsigned ArtCRC;   // 0xB77E04
extern unsigned AICRC;    // 0xB77E08

// (?) The three files' checks exclusive-ored (0x77E780: ArtCRC ^ AICRC ^
// RulesCRC), as Build_ExInfo puts them in line. No caller in the
// executable. Wave 26 (w26b14); named by behavior.
unsigned Files_CRC();

// (?) The player's own clan (squad) number as the chat sink's squad
// answer (0x7A4EC0, not converted) last set it; zeroed by 0x780110 (not
// converted). Below 1: no clan (Can_Join_Game refuses clan games).
// Named by behavior.
extern int PlayerSquadID; // 0xB77DE4

// (?) The world domination server (narrow host name of 128 bytes, port)
// and the product number's low byte (a word at 0xB77E50) as
// Get_WDT_State_Silent read it from the registry.
extern char WDTHost[0x80]; // 0xB73B34
extern int WDTPort;        // 0xB76B0C
extern unsigned SKUByte;   // 0xB77E50

// (?) The other players' average pings in milliseconds (0xB7790C, index
// 1 to 7 by SessionClass MPlayerCount; [0] stays as it was), as
// User_List_To_Session_Players asks them.
extern int PingTimes[8]; // 0xB7790C

// (?) Set while the host's map preview downloads (0xB77E2C).
extern bool PreviewDownloading; // 0xB77E2C

// (?) Each node's connection result as the start's verification leaves
// it (0xB73BB4; -1 before it, 0 to 3 failures reported by
// Report_Connection_Failures).
extern int ConnectResults[8]; // 0xB73BB4

// (?) The channel's extra information (0x77E7A0, a __fastcall: `buffer` in
// ECX): sprintf "%d,%d,%d,%d,%d,%s" of the build number, the three files'
// checks exclusive-ored, the AI rows, whether an observer row is taken,
// whether an observer row is open and the scenario's file name. Named by
// behavior.
void Build_ExInfo(char * buffer);

// (?) The world domination state asked without a word to the player
// (0x786270): the product number read from the registry (HKLM
// "SOFTWARE\Westwood\Yuri's Revenge", value "SKU"; 0 without it), its low
// byte kept (SKUByte) and given to the chat object (SetProductSKU); with
// the utility object, RequestWDTState(WDTHost, WDTPort, 3): true; false
// without it. Named by behavior (its log says Get_WDT_State_Silent).
bool Get_WDT_State_Silent();

// (?) inet_ntoa (WSOCK32 ordinal 11, 0x7C8986): the dotted text of an
// address in network order, in one static buffer. Not a game function.
char const * Address_Text(unsigned long address);

// (Wave 23w, fork C1: the login's servers and answers.)

// A server the chat object lists (YRpp WOLAPIInterfaces.h: WOL::TServer,
// 0xF8 bytes in the executable): the login copies the nick and the
// password into it before RequestConnection.
struct TServer
{
	int gametype = 0;          // +0x00
	int chattype = 0;          // +0x04
	int timezone = 0;          // +0x08
	float longitude = 0;       // +0x0C
	float lattitude = 0;       // +0x10
	TServer * next = nullptr;  // +0x14
	char name[71] = {};        // +0x18  "<label>:<host>"; the part after ':' compared with the preferred server
	char connlabel[5] = {};    // +0x5F
	char conndata[128] = {};   // +0x64
	char login[10] = {};       // +0xE4
	char password[10] = {};    // +0xEE
};

// (?) Set while the login waits for the chat server's answers
// (0xB77DC0): the chat sink's server error (0x7AA6D0, not converted) then
// sets event 9 and keeps its result in ConnectError instead of showing
// it. Named by behavior.
extern bool AwaitingConnection; // 0xB77DC0

// (?) The result the chat sink's server error (0x7AA6D0) kept while
// AwaitingConnection is set (0xB77DE8). Named by behavior.
extern int ConnectError; // 0xB77DE8

// (?) The login's result as the chat sink's 0x7A5290 (not converted)
// reports it (0xB77DF8, zeroed before each login): the 0x8004007x
// account errors make the login offer a support page. Named by behavior.
extern int LoginResult; // 0xB77DF8

// (?) The server the player chose in the server list (0xB76468, an index
// into Servers; -1 none) and the next global (0xB779CC, zeroed with it).
// Named by behavior.
extern int ServerIndex;   // 0xB76468
extern int ServerIndex2;  // 0xB779CC

// (?) Whether the login stores the nick in the chat object's nick list
// (0xB77E68; the login dialog's "save nick" check box, 0x79A6A8, sets
// it). Named by behavior.
extern bool SaveNick; // 0xB77E68

// (?) Whether the nick's password is mangled when stored (the byte at
// 0x84A238; 1 at start, the login dialog sets it). Named by behavior.
extern unsigned char MangleNick; // 0x84A238

} // namespace WOL
