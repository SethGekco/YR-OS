#pragma once

// The online login's flow (wave 23w, WOL pass, fork C1): the auto-login
// settings of wolinfoMD.ini, the server list asked for, the account
// errors' support pages.

#include "runtime/wstring.h"

class PlayerProfile;

namespace WOL {

// (?) Whether the player is asked about logging in automatically
// ([Ask] AutoLogin of wolinfoMD.ini, ReadBool with true as the default;
// false when the file is not there: it is not made). Named by behavior.
bool Ask_Auto_Login();

// (?) The persona the login uses without asking ([DefaultPersona]
// AutoLogin of wolinfoMD.ini, ReadString with an empty default); a null
// Wstring when the file is not there (it is not made). The executable
// returns the Wstring through a hidden pointer. Named by behavior.
Wstring Auto_Login_Persona();

// (?) `persona` written as [DefaultPersona] AutoLogin of wolinfoMD.ini
// and the file saved; the file made first when it is not there (created,
// closed and opened for reading, as the profile's code makes it: the
// handle stays open for reading, so a file just made gets nothing). A
// __thiscall-like call: `persona` in ECX. Named by behavior.
void Set_Auto_Login_Persona(Wstring & persona);

// (?) `persona` written as [DefaultPersona] LastValid of wolinfoMD.ini,
// as Set_Auto_Login_Persona writes its own (the same quirk for a file
// just made). Named by behavior.
void Set_Last_Valid_Persona(Wstring & persona);

// (?) The persona that last logged in ([DefaultPersona] LastValid of
// wolinfoMD.ini), as Auto_Login_Persona reads its own. Named by behavior.
Wstring Last_Valid_Persona();

// (?) The server list asked for and waited for: AwaitingConnection set
// (its earlier value given back at the end), Servers' Count, ServerIndex
// and ServerIndex2 zeroed; the chat object's RequestServerList (+0x10:
// SKUByte or `skuBits`, the version 0x10001, "TibSun", "TibPass99", 30
// seconds) and SetProductSKU (+0x8C: ProductSKU). Then the eighteen
// events waited on 50 ms at a time (the online pump run after each
// time-out, for ever), the one that came reset: the abort (0) answers 1;
// event 8 answers 2; event 1 (the list) and event 9 with ConnectError
// 0x4012F (the message of the day) each mark their half, and both halves
// answer 0; event 9 with ConnectError in 0x80040067..0x8004006A or
// 0x8004006C..0x8004006D shows TXT_CANT_CONNECT (NetShare's message box,
// kind 0) and answers 1; any other is waited past. On the way out the
// waiting dialog (0xC4) closed with AwaitedAnswers zeroed when it is
// open, and the top dialog's input field (0x540) given the focus. A
// __fastcall (`skuBits` in ECX). Named by behavior.
int Request_Server_List(unsigned skuBits);

// (?) The login's failure shown (LoginResult): for the account errors
// 0x80040072 and 0x80040074 to 0x80040078 ErrorText asked as a question
// (NetShare's message box, kind 4, the online pump as its service) and,
// answered yes (6), the matching apiregister.westwood.com support page
// (with SKUByte) shown in the browser (Launch_Browser, confirmed); true.
// Any other result: ErrorText shown (kind 0), false. Named by behavior.
bool Show_Login_Error();

// (?) A profile's server set (0x77A4A0, a __thiscall on the profile):
// unless it already equals `server` (Wstring::operator== 0x7B4780) the
// profile's Server becomes a copy of it and Changed is set. MERGE:
// PlayerProfile::Set_Server (session/playerprofile.h is not this pass's).
// Named by behavior.
void Set_Profile_Server(PlayerProfile & profile, Wstring const & server);

// (?) A profile's locale offered with how sure it is (0x77A700, a
// __thiscall on the profile, ret 8): the same locale with `state` 2
// verifies it (LocaleVerified and Changed set, once); another locale
// (not 0) is taken when the profile has none or `state` is at least the
// profile's State: LocaleVerified cleared for `state` 3, Locale and State
// set, Changed set. MERGE: PlayerProfile::Set_Locale. Named by behavior.
void Set_Profile_Locale(PlayerProfile & profile, int locale, int state);

} // namespace WOL
