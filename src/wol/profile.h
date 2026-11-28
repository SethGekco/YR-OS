#pragma once

// The player's online profile on the persona pages (wave 24w, WOL pass,
// fork L1): PlayerProfile's small setters and its update stamp, the
// profile shown in and cleared from a dialog, and the server and locale
// lists the log-in and information pages fill.
//
// PlayerProfile's members are free functions here: session/playerprofile.h
// is not this pass's (MERGE: each becomes the PlayerProfile member its
// comment names, a __thiscall on the profile in the executable).

#include "runtime/wstring.h"

class PlayerProfile;

namespace WOL {

struct TLadder;
struct TServer;

// (?) The profile's update stamp (0x77A4D0, a __thiscall on the profile):
// the local time now (time, localtime): UpdateDate (+0x40) freed, then the
// month's name (TXT_JANUARY to TXT_DECEMBER, WOLPersonaInformation.cpp
// lines 0x261 to 0x277; any other month TXT_JANUARY at line 0x279), a
// space, the day ("%d", two digits), a space and the year ("%Y");
// UpdateTime (+0x3C) "%H:%M:%S"; Changed set. MERGE:
// PlayerProfile::Stamp_Update. Named by behavior.
void Stamp_Profile(PlayerProfile & profile);

// (?) A profile's MatchByRes (0x77A760, +0x38), Country (0x77A780, +0x1C)
// and Color (0x77A7A0, +0x20) set: unless it already holds the value, the
// value stored and Changed set (__thiscalls on the profile, ret 4).
// MERGE: PlayerProfile::Set_Match_By_Res, Set_Country, Set_Color. Named by
// behavior.
void Set_Profile_Match_By_Res(PlayerProfile & profile, bool matchByRes);
void Set_Profile_Country(PlayerProfile & profile, int country);
void Set_Profile_Color(PlayerProfile & profile, int color);

// (?) A ladder record taken into the profile (0x77A7C0, a __thiscall on
// the profile, ret 4): Rank (+0x24) from the rung (+0x1C), Points (+0x28)
// from the points (+0x10), Wins (+0x2C) from +0x08, Losses (+0x30) from
// +0x0C and Disconnects (+0x34) from +0x20, each that differs stored with
// Changed set; when any differed the profile is stamped (Stamp_Profile).
// MERGE: PlayerProfile::Set_Ladder. Named by behavior.
void Set_Profile_Ladder(PlayerProfile & profile, TLadder const & ladder);

// (?) Whether a ladder record's rung (+0x1C) or points (+0x10) differ from
// the profile's Rank or Points (0x77A840, a __thiscall on the profile, ret
// 4). MERGE: PlayerProfile::Ladder_Differs. Named by behavior.
bool Profile_Ladder_Differs(PlayerProfile const & profile, TLadder const & ladder);

// (?) A persona page's profile fields emptied (0x77A8D0, __fastcall: the
// dialog, `nick`): with `nick` the empty narrow string added to the nick
// combo box 0x628 (message 0x4B4) and the box invalidated (whole, no
// erase); 0x6EF gets the empty text (0x4B2) and 0x6F0, 0x6F1, 0x701, 0x6F4
// and 0x6F5 GUI:UnknownStats (line 0x37C). Named by behavior.
void Clear_Profile_Fields(void * dialog, bool nick);

// (?) A profile shown on a persona page (0x77A9F0, a __thiscall on the
// profile, ret 0xC). With `showNick`: the nick combo box 0x628 asked 0x4CE;
// a nick when that answers 0 is looked for (0x4B9), selected (CB_SETCURSEL)
// and added (0x4B4) when missing; else the widened nick (or, for none or
// one the box lacks, GUI:Default, line 0x399) is looked for with 0x4BF,
// selected, and added with 0x4B2 when missing. Then 0x629 selects the
// profile's Server (0x4B9); 0x62A, 0x6A1 and 0x6A2 (when present) the row
// whose item data is the Locale, Country and Color; the check box 0x773
// (when present) checked by MatchByRes; 0x6F4, 0x6F5, 0x6F0, 0x6F1 and
// 0x701 get Rank, Points, Wins, Losses and Disconnects in decimal, or
// GUI:UnknownStats (line 0x3DB) for -1; 0x6EF GUI:UserProfileLabel (line
// 0x3E3) formatted with the narrow nick, or the empty text for none; 0x797
// GUI:WelcomeUpdate (lines 0x3ED, 0x3EF) formatted with UpdateDate and
// UpdateTime when both are set, else GUI:Blank (line 0x3F2). Named by
// behavior.
void Show_Profile(PlayerProfile const & profile, void * dialog, Wstring const & nick, bool showNick);

// (?) A listed server's host (0x789630, __fastcall: the result, the
// server): its name (+0x18) without the part up to the first ':'
// (Wstring::GetToken, TrimRange of the token's end plus one, so a name
// without ':' comes back empty). Named by behavior.
Wstring Server_Host(TServer const & server);

// (?) The listed server whose host (the name after its ':') equals `host`
// (0x786E70, __fastcall on `host`): from index 1, Servers' index, -1 for
// an empty host or none. Named by behavior.
int Find_Server(Wstring const & host);

// (?) A server list filled (0x7896A0, __fastcall: the list or combo box,
// `combo`): emptied (UI::ClearComboBox or UI::ClearListBox); with Servers
// holding one record GUI:NoServersAvailable added (0x4BC for a combo box,
// 0x4C8 for a list box), the control disabled, false. Else the preferred
// server is the profile's (the file's for the nick when bit 1 of the
// online options is clear, else HeldProfile), the control enabled, and
// every server from index 1 logged ("Server found %s\n") and its host
// (Server_Host, inline) added with its index as item data; the one equal
// to the preferred server, ignoring case, sets ServerIndex and
// ServerIndex2 and is selected (else row 0; a list box also scrolls to
// it): true. Named by behavior.
bool Fill_Server_List(void * control, bool combo);

// (?) The locale combo box filled (0x798F50, __fastcall on the box):
// emptied, then for every locale the chat object counts (GetLocaleCount,
// slot +0xD0), last first, its name (Locale_Name) added (0x4C1 for 0 and
// 1, 0x4C2 for the others) with the locale as item data, and selected
// when it is the profile's (the file's or HeldProfile, as
// Fill_Server_List takes it) Locale. Named by behavior.
void Fill_Locale_List(void * combo);

} // namespace WOL
