#pragma once

#include "core/basicstructures.h"
#include "session/wol.h"

// The online service's event sinks (wave 20a, WOL pass): the objects the
// game hands the WOLAPI library's chat, net-util and download objects
// (connection points, 0x785370, not converted) so that the library can
// tell it what happened. Each is an ATL object (ATL::CComObject<T>, RTTI
// names): the IUnknown slots are the CComObject's, the events the sink
// class's. The interfaces' slot order and parameter names are YRpp's
// (WOLAPIInterfaces.h); the methods are __stdcall in the executable, the
// HRESULTs 32-bit: `long` answers here, the `res` parameters `int` (so
// that a failure is negative on the host as in the game). An event slot
// not converted yet is pure (`= 0`); the tests' sinks (tests/w20w_sinks.h)
// fill them.
namespace WOL {

struct TUpdate;
struct TSquad;
struct THighscore;

// The event interfaces' ids (read from the executable's data).
// IChatEvent {4DD3BAF6-7579-11D1-B1C6-006097176556} (0x84A900).
inline constexpr ClassID IID_IChatEvent{0x4DD3BAF6u, 0x7579, 0x11D1, {0xB1, 0xC6, 0x00, 0x60, 0x97, 0x17, 0x65, 0x56}};
// INetUtilEvent {B832B0AC-A7D3-11D1-97C3-00609706FA0C} (0x84A920).
inline constexpr ClassID IID_INetUtilEvent{0xB832B0ACu, 0xA7D3, 0x11D1, {0x97, 0xC3, 0x00, 0x60, 0x97, 0x06, 0xFA, 0x0C}};
// IDownloadEvent {6869E99D-9FB4-11D1-9DC8-006097C54321} (0x84A910).
inline constexpr ClassID IID_IDownloadEvent{0x6869E99Du, 0x9FB4, 0x11D1, {0x9D, 0xC8, 0x00, 0x60, 0x97, 0xC5, 0x43, 0x21}};
// IUnknown {00000000-0000-0000-C000-000000000046} (compared field by field
// in the code, not read from data).
inline constexpr ClassID IID_IUnknown{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

// (?) The ATL module's lock count (0xB7649C; YRpp does not name it): one
// more for each sink made (InterlockedIncrement; for the chat and net-util
// sinks in 0x785370, not converted, for the download sink in its
// constructor), one less as each is freed. No threads here: plain
// arithmetic. Named by behavior.
extern int SinkModuleLocks; // 0xB7649C

// The chat object's events (WOLAPI's IChatEvent): slot 3 + their order.
struct IChatEvent
{
	virtual long QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long AddRef() = 0;                                       // +0x04
	virtual unsigned long Release() = 0;                                      // +0x08
	virtual long OnServerList(int res, TServer * servers) = 0;                // +0x0C
	virtual long OnUpdateList(int res, TUpdate * updates) = 0;                // +0x10
	virtual long OnServerError(int res, char * ircmsg) = 0;                   // +0x14
	virtual long OnConnection(int res, char * motd) = 0;                      // +0x18
	virtual long OnMessageOfTheDay(int res, char * motd) = 0;                 // +0x1C
	virtual long OnChannelList(int res, TChannel * channels) = 0;             // +0x20
	virtual long OnChannelCreate(int res, TChannel * Channel) = 0;            // +0x24
	virtual long OnChannelJoin(int res, TChannel * Channel, TUser * User) = 0; // +0x28
	virtual long OnChannelLeave(int res, TChannel * Channel, TUser * User) = 0; // +0x2C
	virtual long OnChannelTopic(int res, TChannel * Channel, char * topic) = 0; // +0x30
	virtual long OnPrivateAction(int res, TUser * User, char * action) = 0;   // +0x34
	virtual long OnPublicAction(int res, TChannel * Channel, TUser * User, char * action) = 0; // +0x38
	virtual long OnUserList(int res, TChannel * Channel, TUser * users) = 0;  // +0x3C
	virtual long OnPublicMessage(int res, TChannel * Channel, TUser * User, char * message) = 0; // +0x40
	virtual long OnPrivateMessage(int res, TUser * User, char * message) = 0; // +0x44
	virtual long OnSystemMessage(int res, char * message) = 0;                // +0x48
	virtual long OnNetStatus(int res) = 0;                                    // +0x4C
	virtual long OnLogout(int status, TUser * User) = 0;                      // +0x50
	virtual long OnPrivateGameOptions(int res, TUser * User, char * options) = 0; // +0x54
	virtual long OnPublicGameOptions(int res, TChannel * Channel, TUser * User, char * options) = 0; // +0x58
	virtual long OnGameStart(int res, TChannel * Channel, TUser * users, int gameid) = 0; // +0x5C
	virtual long OnUserKick(int res, TChannel * Channel, TUser * kicked, TUser * kicker) = 0; // +0x60
	virtual long OnUserIP(int res, TUser * User) = 0;                         // +0x64
	virtual long OnFind(int res, TChannel * chan) = 0;                        // +0x68
	virtual long OnPageSend(int res) = 0;                                     // +0x6C
	virtual long OnPaged(int res, TUser * User, char * message) = 0;          // +0x70
	virtual long OnServerBannedYou(int res, int bannedTill) = 0;              // +0x74
	virtual long OnUserFlags(int res, char * name, unsigned flags, unsigned mask) = 0; // +0x78
	virtual long OnChannelBan(int res, char * name, int banned) = 0;          // +0x7C
	virtual long OnSquadInfo(int res, unsigned id, TSquad * Squad) = 0;       // +0x80
	virtual long OnUserLocale(int res, TUser * users) = 0;                    // +0x84
	virtual long OnUserTeam(int res, TUser * users) = 0;                      // +0x88
	virtual long OnSetLocale(int res, int newlocale) = 0;                     // +0x8C  an ELocale
	virtual long OnSetTeam(int res, int newteam) = 0;                         // +0x90
	virtual long OnBuddyList(int res, TUser * buddy_list) = 0;                // +0x94
	virtual long OnBuddyAdd(int res, TUser * buddy_added) = 0;                // +0x98
	virtual long OnBuddyDelete(int res, TUser * buddy_deleted) = 0;           // +0x9C
	virtual long OnPublicUnicodeMessage(int res, TChannel * Channel, TUser * User, WideChar * message) = 0; // +0xA0
	virtual long OnPrivateUnicodeMessage(int res, TUser * User, WideChar * message) = 0; // +0xA4
	virtual long OnPrivateUnicodeAction(int res, TUser * User, WideChar * action) = 0;  // +0xA8
	virtual long OnPublicUnicodeAction(int res, TChannel * Channel, TUser * User, WideChar * action) = 0; // +0xAC
	virtual long OnPagedUnicode(int res, TUser * User, WideChar * message) = 0; // +0xB0
	virtual long OnServerTime(int res, int stime) = 0;                        // +0xB4
	virtual long OnInsiderStatus(int res, TUser * users) = 0;                 // +0xB8
	virtual long OnSetLocalIP(int res, char * message) = 0;                   // +0xBC

protected:
	~IChatEvent() = default;
};

// The net-util object's events (WOLAPI's INetUtilEvent).
struct INetUtilEvent
{
	virtual long QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long AddRef() = 0;                                       // +0x04
	virtual unsigned long Release() = 0;                                      // +0x08
	virtual long OnPing(int res, int time, unsigned ip, int handle) = 0;      // +0x0C
	virtual long OnLadderList(int res, TLadder * list, int totalCount, int timeStamp, int keyRung) = 0; // +0x10
	virtual long OnGameresSent(int res) = 0;                                  // +0x14
	virtual long OnNewNick(int res, char * message, char * nick, char * pass) = 0; // +0x18
	virtual long OnAgeCheck(int res, int years, int consent) = 0;             // +0x1C
	virtual long OnWDTState(int res, unsigned char * state, int length) = 0;  // +0x20
	virtual long OnHighscore(int res, THighscore * list, int totalCount, int timeStamp, int keyRung) = 0; // +0x24

protected:
	~INetUtilEvent() = default;
};

// The download object's events (WOLAPI's IDownloadEvent).
struct IDownloadEvent
{
	virtual long QueryInterface(ClassID const & interfaceId, void ** out) = 0; // +0x00
	virtual unsigned long AddRef() = 0;                                       // +0x04
	virtual unsigned long Release() = 0;                                      // +0x08
	virtual long OnEnd() = 0;                                                 // +0x0C
	virtual long OnError(int error) = 0;                                      // +0x10
	virtual long OnProgressUpdate(int bytesread, int totalsize, int timetaken, int timeleft) = 0; // +0x14
	virtual long OnQueryResume() = 0;                                         // +0x18
	virtual long OnStatusUpdate(int status) = 0;                              // +0x1C

protected:
	~IDownloadEvent() = default;
};

// (?) The 0x18 bytes of a CRITICAL_SECTION. The sinks initialize one in
// their constructors and delete it when freed; nothing here enters it and
// there are no threads, so both calls are left out. Named by behavior.
struct SinkLock
{
	unsigned char Bytes[0x18] = {};
};

// CChatEventSink (RTTI name; vtable 0x7F77A4, 48 slots, its IUnknown
// slots the stub 0x4C9150): the chat object's sink, 0x20 bytes.
class CChatEventSink : public IChatEvent
{
public:
	// No references; the lock initialized (InitializeCriticalSection,
	// left out).
	CChatEventSink();

	// Slot 5: unless ChatMuted, TXT_SERVER_ERROR (wonline.cpp line
	// 0x1617) printed through "%s" (swprintf into 512 characters) and that
	// text given to the chat output (colour -1; used as a format there).
	// `ircmsg` is not read. 0.
	long OnServerError(int res, char * ircmsg) override;

	// Slot 7: on success (`res` not negative) each line of `motd` (a copy,
	// strtok on "\n") widened and given to the chat output as the format
	// (colour -1), then a line of "\n" (an empty line). 0 either way.
	long OnMessageOfTheDay(int res, char * motd) override;

	// Slot 9 (wave 21w): on failure (`res` negative) TXT_CHANCREATE_FAILED
	// to the chat output (colour -1), not hosting, the channel's name
	// emptied. Otherwise a chat channel (type 0) told (TXT_CREATED_CHAN
	// with its name widened); a game channel's seats cleared and the
	// first one this player's (the nick, the session's PlayerColor and
	// idxSide, accepted). The channel kept (all 0x10C bytes), hosting,
	// ChannelJoinPending one more, "Created channel" logged and, for a game
	// channel with a chat object, the extra information sent (Build_ExInfo,
	// cut at 40). Either way bit 4 of AwaitedAnswers cleared (the dialog
	// of value 0xC4 closed when none is left) and the keyboard focus to
	// control 0x540 of the top dialog. 0.
	long OnChannelCreate(int res, TChannel * Channel) override;

	// Slot 10 (wave 23w, wol/sinkjoin.cpp): 0x8004006C does nothing. The
	// channel's shown name made first (with a channel: widened, a quick
	// lobby's "Lob_41_<n>" as LobbyNames[n % 8], " n / 8 + 1" past the
	// first eight). On failure (`res` negative): 0x80040070 (game closed)
	// drops the channel asked for (JoiningChannel, by name) from
	// LobbyChannels and Channels; it, 0x80040071 (bad password) and
	// 0x8004006E (full) go to the chat output in a quick match (EventError
	// set) or NetShare's message box (EventError set only for a full chat
	// channel); 0x80040072 (banned) to the message box, EventError set,
	// LobbyNumber one more; any other TXT_CANT_JOINCHAN with `res` to the
	// chat output, EventError set. Then JoinLobbyNow (whether a game
	// channel was asked for), JoiningChannel zeroed, not hosting, the
	// channel's name emptied, bit 2 of AwaitedAnswers answered (the 0xC4
	// dialog, the focus), the channel list and lobby's lists refreshed,
	// EventChannelJoinFail set and the lobby dialog (0x113) shown again.
	// On success: this player (flags 0x8000) has the channel kept,
	// JoiningChannel zeroed, bit 2 answered, ChannelJoinPending one more,
	// TXT_JOINED_S outside a quick match; a chat channel sets LobbyNumber
	// from its name and enables the lobby's controls; a game channel
	// begins the setup (the first game mode, eight players, the observer
	// row 7, the nodes replaced by his, the setup dialog 0xC9 opened
	// outside a quick match). Another user: the join sound in a game
	// channel; kicked when a game is starting (nothing more); his clan,
	// team (in a tour), locale, ladder and high score asked for when not
	// known; in a game channel the seats' Accepted cleared. Then the user
	// put in Users (a chat channel by UserSortMode, a game channel by
	// group and name), queued for a match ping in a quick lobby, and in a
	// game channel given a seat: the host gives him a colour and a node
	// (or kicks him when the rows are full), sets up a quick match's game,
	// sends the observer slot, slot list, options and pings; a guest adds
	// another user's node. Event 4 set and the lobby's lists refreshed. 0.
	long OnChannelJoin(int res, TChannel * Channel, TUser * User) override;

	// Slot 11 (wave 20b): on failure (`res` negative) "OnChannelLeave with
	// error!" logged; otherwise the user has left (User_Left). 0.
	long OnChannelLeave(int res, TChannel * Channel, TUser * User) override;

	// Slot 12: nothing. 0.
	long OnChannelTopic(int res, TChannel * Channel, char * topic) override;

	// Slots 13 and 14 (wave 20b): unless ChatMuted or on failure, an
	// action of a user shown at all (Talk_Shown: flagged, or the dialog of
	// value 0xC2 or 0xC9 up, or DisplayLatin) and whose talk shows
	// (Shows_Talk_From), unless it is the player's own (the session's
	// Handle, _stricmp), goes to the chat output as "%hs %s" with the
	// user's name and the action widened: colour 0xFF00FF private,
	// 0x3050FF public. 0.
	long OnPrivateAction(int res, TUser * User, char * action) override;
	long OnPublicAction(int res, TChannel * Channel, TUser * User, char * action) override;

	// Slot 15 (wave 23w, wol/sinkoptions.cpp): the channel's users. Nothing
	// while ChatMuted; LadderBatch emptied; nothing more on failure (`res`
	// negative). The top dialog's list 0x53E emptied (LB_RESETCONTENT) and
	// Users' count zeroed; then each user (through next): a clan without
	// its abbreviation asked for (SquadRequests one more), else a clan
	// abbreviation not in TournamentLadders asked for as a ladder (product
	// 0x802100); the user listed (a chat channel by UserSortMode, a game
	// channel at the end); in a tour his team, and his locale, asked for
	// when not known; a user without a ladder record among the first 99
	// batched by his lower-cased name and ':', the batch's ladders and high
	// scores asked for at 21 names and at the end; a guest of a game
	// channel gives each user a seat and another user's node (-2 options,
	// his address; the first one's name the NetworkText). Then in a game
	// channel: this player leaves (User_Left) when no user is flagged;
	// QuietColorInUse set, a guest's own row enabled, the other marks
	// reset, the session's side and colour from the profile (an observer's
	// -3 and -2; an observer's side left over the first node's), and
	// "R<side>,<colour>,-2,-2,<address>,<firewall>,<port>" (the last three
	// hexadecimal) sent privately to the first user. A quick match's chat
	// channel whose match cannot be asked for (Request_Match) sets
	// EventError. The lobby's lists refreshed. `Channel` is not read. 0.
	long OnUserList(int res, TChannel * Channel, TUser * users) override;

	// Slots 16 and 17 (wave 21w): unless ChatMuted or on failure. In a
	// quick match mode (the session's unknown_0C 1, 2 or 3) a flagged
	// user's (flags bit 0) message is the match server's
	// (Match_Server_Message, private for slot 17); slot 17 logs any other
	// ("Received message from non-channel owner %s: %s"). Otherwise as
	// slots 13 and 14 (a copy made and dropped around the test): a message
	// goes out as "[%hs] : %s" public (colour 0xF0F0) or "%hs : %s" private
	// (0xFF8080), a flagged user's in 0xFFFF00. 0.
	long OnPublicMessage(int res, TChannel * Channel, TUser * User, char * message) override;
	long OnPrivateMessage(int res, TUser * User, char * message) override;

	// Slot 18: unless ChatMuted, on success ">>> " and the (narrow)
	// message to the chat output (colour -1). 0.
	long OnSystemMessage(int res, char * message) override;

	// Slot 20 (wave 20b): unless `status` is negative, the user has left
	// (User_Left). 0.
	long OnLogout(int status, TUser * User) override;

	// Slot 21 (wave 23w, wol/sinkoptions.cpp): a user's private options.
	// Nothing while ChatMuted, or (but for the 'Z' kind) once GamePhase is
	// not 0 or in a quick match, or from a user not in Users. 'P' (the
	// host, flagged in Users, asked by a guest for the map preview, in a
	// game channel in phase 0 with a picture and PreviewReady): the users
	// moved into the session and the preview sent (Send_Preview) with
	// ChatHeld 1. 'Z4<port>': the port (its low word) kept as the
	// SendPorts word of the user's player row. 'R' (as OnUserList sends,
	// for the user's player row; none: nothing): the row's address (when
	// not 0), firewall and port kept; the host moves a user out of the
	// observer row (his node placed in an open row, the address copied
	// there; no open row: the row opened as the observer slot, nothing
	// more) or into it (his row opened, the observer row his, its combos
	// refilled, the address copied, nothing more; no open observer row:
	// his row opened, nothing more; not his own row 0 when the game mode's
	// slot 47 says no). Then the country (the old one or the mode's slot
	// 10 when the mode's slot 7 turns it down), colour (-2 when taken),
	// start (-2 when taken) and team (the mode's slot 11 when slot 13
	// turns it down) set where they differ, and on any change the options
	// sent and the lobby's lists refreshed. `res` is not read. 0.
	long OnPrivateGameOptions(int res, TUser * User, char * options) override;

	// Slot 25: nothing. 0.
	long OnUserIP(int res, TUser * User) override;

	// Slot 26 (wave 23w, src/wol/sinkfind.cpp): where a looked-for user is.
	// While a buddy is being looked for (the Wstring 0xB73ACC not empty):
	// his state found (BuddyStates, 0 for none), then with no channel his
	// channel record dropped (BuddyChannels) and the state by `res`
	// (0x40131 online 3, 0x40130 offline 2, 0x40132 find disabled 1, any
	// other kept); in a chat channel 7 for "Lob_40_", 8 for "Lob_35_", else
	// 4; in a game channel 5 (in a tour, the game of that name in Channels
	// with flag 0x1000 8, else 0x800 7) and the channel kept for him. The
	// state stored (both tables add a node, a key already there shadowed),
	// the name emptied, the buddy list (dialog 0x116) refreshed; then the
	// next of BuddyFinds taken and asked for (RequestFind), LastFindTime
	// the clock. Otherwise the find page's answer (the name in FindName
	// 0xB76E28): with the find dialog (0xCF) up and on top, its field
	// 0x5C8 told the channel or the TXT_FINDPAGE_* reason; without it the
	// TXT_USER_* line to the top dialog's chat output (0x53F, then 0x5B5)
	// or, in a game frame, the message list, FindName then emptied. 0.
	long OnFind(int res, TChannel * chan) override;

	// Slot 27: `res` 0 (sent): TXT_PAGESENT (line 0x1FFD) to the chat
	// output of control 0x5B5 (colour -1). Otherwise TXT_PAGEDISABLED
	// (0x40134, line 0x2001), TXT_PAGEUSERGONE (0x40133, line 0x2003) or
	// TXT_PAGEFAILED (line 0x2005), formatted with no arguments into 128
	// characters, goes to the top dialog's chat output: control 0x53F
	// when it has one, else control 0x5B5; with neither (or no dialog)
	// to the message list while the in-game frame is up (as the online
	// command's). 0.
	long OnPageSend(int res) override;

	// Slot 24 (wave 21w): unless ChatMuted or failed (`res` negative),
	// KickedChannelName made (a quick lobby's shown name, else the
	// channel's). The player kicked (flags bit 0x8000): TXT_CHANNEL_FULL
	// (line 0x22D0) in a game channel that is full, else TXT_YOURE_KICKED
	// (line 0x22D4, into 1,024 characters) with the channel's and the
	// kicker's names widened; in a chat channel (the channel's type 0)
	// shown in NetShare's message box (the online pump as its service) and
	// LobbyNumber one more, else added to the lobby's (0x113) chat output
	// (0x53F; colour -1). Another user: TXT_USER_KICKED (line 0x22EC) with
	// the kicked user's, the channel's and the kicker's names to the chat
	// output (colour -1) unless the rows are full. Then User_Left of the
	// kicked user and the lobby's lists and the channel list refreshed. 0.
	long OnUserKick(int res, TChannel * Channel, TUser * kicked, TUser * kicker) override;

	// Slot 29 (wave 21w): unless ChatMuted, on success (`res` 0)
	// TXT_BANNEDTILL (line 0x2269) formatted with the time `bannedTill`
	// as ctime writes it (local time) into 200 characters and shown in
	// NetShare's message box (kind 0, the online pump as its service). 0.
	long OnServerBannedYou(int res, int bannedTill) override;

	// Slot 31: unless ChatMuted, TXT_CHAN_BAN (line 0x2276) when `banned`,
	// else TXT_CHAN_UNBAN (line 0x2279), formatted with the widened `name`,
	// to the chat output (colour -1). 0.
	long OnChannelBan(int res, char * name, int banned) override;

	// Slot 35: the player's locale kept: the session's handle (copied into
	// 64 characters, set into a Wstring, lower-cased) keyed in Locales with
	// `newlocale`, an entry it had removed first (the template's Find,
	// Remove and Insert inline; the out-of-line Shrink_Table and Expand
	// copies). `res` is not read. 0.
	long OnSetLocale(int res, int newlocale) override;

	// Slot 36: on failure (`res` not 0) "OnSetTeam FAILED: %d" logged with
	// `newteam` (quirk kept: the team, not the result). Otherwise the
	// session's idxSide set to `newteam` and the team kept in Teams as
	// OnSetLocale keeps the locale. 0.
	long OnSetTeam(int res, int newteam) override;

	// Slots 40 to 43 (wave 20b): as slots 13 and 14 for wide text, shown
	// at all by DisplayLatin when it is narrowable, else DisplayAsian. A
	// message goes out as "[%hs] : %s" public (colour 0xF0F0) or "%hs : %s"
	// private (0xFF8080), a flagged user's in 0xFFFF00; an action as "%hs
	// %s" (0x3050FF public, 0xFF00FF private). 0.
	long OnPublicUnicodeMessage(int res, TChannel * Channel, TUser * User, WideChar * message) override;
	long OnPrivateUnicodeMessage(int res, TUser * User, WideChar * message) override;
	long OnPrivateUnicodeAction(int res, TUser * User, WideChar * action) override;
	long OnPublicUnicodeAction(int res, TChannel * Channel, TUser * User, WideChar * action) override;

	// Slots 38, 39, 45, 46 and 47: nothing. 0.
	long OnBuddyAdd(int res, TUser * buddy_added) override;
	long OnBuddyDelete(int res, TUser * buddy_deleted) override;
	long OnServerTime(int res, int stime) override;
	long OnInsiderStatus(int res, TUser * users) override;
	long OnSetLocalIP(int res, char * message) override;

	long RefCount; // +0x04
	SinkLock Lock; // +0x08

protected:
	~CChatEventSink() = default;
};

// ATL::CComObject<CChatEventSink> (RTTI name; vtable 0x7F76B4): the chat
// sink as the game makes it (operator new of 0x20 bytes in 0x785370).
class ChatEventSinkObject : public CChatEventSink
{
public:
	// The sink's constructor, then the module lock count one more (both
	// inline in 0x785370, not converted; no marker).
	ChatEventSinkObject();

	// Slot 0 (ATL's interface map at 0x7F7698: IChatEvent at offset 0):
	// 0x80004003 (E_POINTER) without `out`; `*out` cleared; IUnknown or
	// IChatEvent: one more reference (through the AddRef slot), `*out` this
	// object, 0; anything else 0x80004002 (E_NOINTERFACE).
	long QueryInterface(ClassID const & interfaceId, void ** out) override;

	// Slot 1: one more reference (InterlockedIncrement), the new count.
	unsigned long AddRef() override;

	// Slot 2: one reference less (InterlockedDecrement); at none the object
	// goes (the CComObject destructor inline: the count set to 1, the
	// module lock count one less, the lock deleted, operator delete without
	// a destructor call). The new count.
	unsigned long Release() override;

protected:
	~ChatEventSinkObject() = default;
};

// CNetUtilEventSink (RTTI name; vtable 0x7F7778, 10 slots): the net-util
// object's sink, 0x20 bytes.
class CNetUtilEventSink : public INetUtilEvent
{
public:
	// No references; the lock initialized (left out).
	CNetUtilEventSink();

	// Slot 5: logged ("OnGameresSent %d"); a 0 `res` (sent) drops the
	// first kept results (Game::Drop_First_Results); then the kept
	// results are sent again (Game::Send_First_Results). 0.
	long OnGameresSent(int res) override;

	// Slot 7: logged ("OnAgeCheck"); `res` kept in AgeCheckResult, and on 0
	// `years` and `consent` in AgeCheckYears and AgeCheckConsent. With the
	// dialog of value 0xC4 open, bit 8 of AwaitedAnswers cleared, and with
	// none left the dialog closed (UI::CloseDialog, result 0). The keyboard
	// focus then goes to control 0x540 of the top dialog when it has one.
	// 0.
	long OnAgeCheck(int res, int years, int consent) override;

	// Slot 9: on failure (`res` not 0) "There was a problem with getting a
	// high score." logged. Otherwise each record of `list` (through next)
	// keyed by its login name lower-cased, logged ("Hey, I just got %s's
	// high score, ..." with the key, the points and the rank) and kept in
	// Highscores, an entry the key had removed first. `totalCount`,
	// `timeStamp` and `keyRung` are not read. 0.
	long OnHighscore(int res, THighscore * list, int totalCount, int timeStamp, int keyRung) override;

	long RefCount; // +0x04
	SinkLock Lock; // +0x08

protected:
	~CNetUtilEventSink() = default;
};

// ATL::CComObject<CNetUtilEventSink> (RTTI name; vtable 0x7F766C): as
// ChatEventSinkObject, for INetUtilEvent (interface map 0x7F7650).
class NetUtilEventSinkObject : public CNetUtilEventSink
{
public:
	NetUtilEventSinkObject();
	long QueryInterface(ClassID const & interfaceId, void ** out) override;
	unsigned long AddRef() override;
	unsigned long Release() override;

protected:
	~NetUtilEventSinkObject() = default;
};

// ATL::CComObject<CDownloadEventSink> (RTTI name; vtable 0x7F78E4, 8
// slots; the sink class's own constructor is inline): the download
// object's sink, 0x20 bytes. Its events drive the top dialog (the
// download box: the progress bar 0x5C6, the status line 0x5C8).
class DownloadEventSinkObject final : public IDownloadEvent
{
public:
	// No references, the lock initialized (left out), the module lock count
	// one more.
	DownloadEventSinkObject();

	// Slots 0 to 2: as ChatEventSinkObject's, for IDownloadEvent
	// (interface map 0x7F7638).
	long QueryInterface(ClassID const & interfaceId, void ** out) override;
	unsigned long AddRef() override;
	unsigned long Release() override;

	// Slot 3: the top dialog sent 0x5F4 (0, 0). 0.
	long OnEnd() override;

	// Slot 4: the top dialog sent 0x5F5 (0, `error`). 0.
	long OnError(int error) override;

	// Slot 5: the top dialog's progress bar (0x5C6) set to bytesread * 100
	// / totalsize (unsigned, 32 bits; PBM_SETPOS); the status text
	// TXT_BYTES_W_TIME (line 0x142F; bytesread, totalsize, timeleft) when
	// `timeleft` is above 0, else TXT_BYTES_WO_TIME (line 0x1434;
	// bytesread, totalsize), formatted into 200 characters; when the clock
	// (the C runtime's time, seconds) is not LastProgressTime the text goes
	// to the status line (message 0x4B2) and LastProgressTime is the clock.
	// 0.
	long OnProgressUpdate(int bytesread, int totalsize, int timetaken, int timeleft) override;

	// Slot 6: nothing. 0.
	long OnQueryResume() override;

	// Slot 7: the status line (0x5C8) told TXT_CONNECTING (status 2, line
	// 0x1447) or TXT_FINDING_PATCH (status 4, line 0x144B), each used as a
	// format; an empty text for any other status. 0.
	long OnStatusUpdate(int status) override;

	long RefCount; // +0x04
	SinkLock Lock; // +0x08

private:
	~DownloadEventSinkObject() = default;
};

// (?) While set the chat sink prints nothing of server errors, system
// messages and channel bans (0xB77DC1; the online code, not converted,
// sets and clears it). Named by behavior.
extern bool ChatMuted; // 0xB77DC1

// (?) The answers the online code waits for, a bit each (0xB77DC8): the
// wait dialog (value 0xC4) closes when the last is cleared. Bit 8: the age
// check. Named by behavior.
extern unsigned AwaitedAnswers; // 0xB77DC8

// (?) The age check's answer (0xB77DF4) and, when it is 0, the years and
// the consent it gave (0xB77E60, 0xB77E64). Named by behavior.
extern int AgeCheckResult;  // 0xB77DF4
extern int AgeCheckYears;   // 0xB77E60
extern int AgeCheckConsent; // 0xB77E64

// (?) The clock (seconds) the download box's status line was last written
// (0xB77EA8). Named by behavior.
extern int LastProgressTime; // 0xB77EA8

} // namespace WOL
