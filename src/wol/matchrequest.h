#pragma once

// The quick match request to the match server and the match pings (wave
// 23w, WOL pass, fork A). Other WOL files include this header: the buddy
// and lobby code (0x79FC40) calls Request_Match and Request_Match_Pings,
// the chat sink's OnUserList (0x7A7110) calls Request_Match.

#include "runtime/refcountptr.h"
#include "runtime/wstring.h"
#include "wol/lists.h"

class RefCounted;
template<class T>
class rc_ptr;
namespace WorldDominationTour {
class Campaign;
}

namespace WOL {

// (?) The names of the users pinged and not yet answered, oldest first
// (0xB76970; zeroed by the start-up initializer 0x77CEB0):
// Request_Match_Pings moves a name here from PingQueue once its ping was
// asked, at most ten at a time. Named after the executable's log text
// ("pending list").
extern GlobalList<Wstring> PendingPings; // 0xB76970

// (?) How many of PendingPings have answered (0xB736F4): Request_Match
// clears it, the net-util sink's OnPing (0x7A40F0, not converted) counts
// it up to PendingPings' count. Named by behavior.
extern int PendingPingsAnswered; // 0xB736F4

// (?) The player's profile the online code holds (0xB75E48, an
// rc_ptr<PlayerProfile>: vtable 0x7F3F44, its pointer at 0xB75E4C; built
// by the start-up initializer 0x77D120, assigned by 0x780110). The code
// takes it instead of the file's (PlayerProfile::Load) when bit 1 of the
// Westwood Online options is set. Named by behavior.
extern RefCountPtr HeldProfile; // 0xB75E48

// (?) The address of CurrentCampaign (wol/wdt.h). MERGE: belongs with
// Current_WDT_State in wol/wdt (the World Domination Tour fork's file this
// wave). Named by behavior.
rc_ptr<WorldDominationTour::Campaign> * Current_Campaign();

// (?) The match pings asked: nothing while GamePhase is not 0. Logged
// ("Requesting match pings, ..." with PingQueue's and PendingPings'
// counts); then, while PingQueue has names, PendingPings has fewer than
// ten and no ping request failed: the oldest name (a copy, the empty text
// for an empty queue) is looked for in Users without regard to case. Not
// there: taken from the queue ("%s not found in info"). There with an
// address of 0: taken from the queue ("%s ipaddr is zero"). Otherwise
// pinged ("Pinging %s"; RequestPing of the dotted address, 1,000 ms): an
// accepted request (0 with a handle not below 0) appends the name to
// PendingPings and takes it from the queue ("Removing %s from request
// list"); a refused one ends the loop. The address is that of the last
// user found (a copy of the record kept across names, zero at the start).
// Named after the executable's log text.
void Request_Match_Pings();

// (?) The quick match asked of the match server (the channel's flagged
// user): its request text, a private message. The string 0xB76AC4
// released, the dialog of value 0x11F closed (0), GamePhase 0 and the
// network set up (NetShare::Init_Network). With fewer than two users, or
// no flagged user (flags bit 0, the last one counts): false with
// MatchResult 1, MatchState 0, MatchTimeout -1 and MatchStateTime now.
// Otherwise PingQueue and PendingPings emptied, PendingPingsAnswered 0,
// every user queued for a ping (Queue_User_Pings), and the text built:
// "Match " (in a World Domination Tour match, the session's unknown_0C 3,
// "MatchWDT " and behind it ", WDS=0" without a campaign or for a campaign
// of state 2, ", WDS=1" for state 3, then ", WDT=" and the session's
// unknown_08; any other state answers false with MatchResult 0, MatchState
// 0, MatchTimeout -1, MatchStateTime now), "COU=" the profile's Country
// (in a tour match -1 when above 4, or for state 3 also when negative),
// ", COL=" its Color, ", MBR=" 1 or 0 by MatchByRes, ", LOC=" the
// player's locale as Locales keeps it under the lower-case nick (left out
// when the nick's bucket has no entry; the value is looked up again with
// Find, 0 when that finds none), ", RAT=" the
// machine's rating (0x5355D0), ", RES=" the screen width, ", ADR=" the
// first four bytes of the session's broadcast node, ", NAT=" the firewall
// helper's behaviour's low word, ", PRT=" the session's unknown_2FF0, then
// the tour part. WOL:RequestingMatch goes to the chat output (colour
// 0xFF8080) before the text is built; the text goes to the match server
// (RequestPrivateMessage), MatchResult 0, MatchState 4, MatchTimeout 180,
// MatchStateTime now, the match pings asked (Request_Match_Pings): true.
// The profile is the file's (PlayerProfile::Load of the nick) when bit 1
// of the Westwood Online options is clear, else HeldProfile. Named by
// behavior.
bool Request_Match();

// (?) The match pings' answers sent to the match server (wave 24w):
// nothing while GamePhase is not 0. Logged ("Sending ping list, ..." with
// PendingPings' count); then, newest first, each pending name taken from
// PendingPings ("Removed %s from ping pending list") and looked for in
// Users without regard to case: not there ("%s not found in info") or
// with an address of 0 ("%s ipaddr is zero") it is dropped; otherwise its
// average ping asked of the net-util object (GetAvgPing, -1 first): -1
// still is "Error measuring %s/'s ping", else ("%s avg ping is %d") the
// text "name,ping;" appended to "Pings ". The address is that of the last
// user found (a copy of the record kept across names, zero at the start).
// PendingPingsAnswered 0; with at least one ping in the text, the text
// goes to the first flagged user (First_Flagged_User, inline in the
// executable: FlaggedUser is left the last user tested) as a private
// message and is logged ("Sending ping list : %s"). Named after the
// executable's log text.
void Send_Ping_List();

// Not game functions: the tour campaign's state word (+0x44,
// Campaign::unknown_44 of wol/wdt.h) that Request_Match reads, read and
// set (the tests set it through Set_Campaign_State).
int Campaign_State(WorldDominationTour::Campaign const * campaign);
void Set_Campaign_State(WorldDominationTour::Campaign * campaign, int state);


// (?) The match machine put in `state` with `timeout` seconds (-1:
// forever) and `result`: MatchResult, MatchState, MatchTimeout set and
// MatchStateTime the clock (time(), seconds) (0x79FC10, a __fastcall:
// `state` in ECX, `timeout` in EDX, `result` on the stack; a function of
// the gap run after Buddy_List_Screen's jump table, no caller: the match
// code sets the four words in line). Named by behavior.
void Put_Match_State(int state, int timeout, int result);

} // namespace WOL
