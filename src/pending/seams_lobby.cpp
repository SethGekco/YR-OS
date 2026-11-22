// The lobby pass's forwarding seams (pending/seams_lobby.h).

#include "pending/seams_lobby.h"

#include "wol/packedtext.h"
#include "wol/playerrows.h"
#include "wol/wdt.h"

// ---- Wave 22a: the lobby dialog procedures' callees of other classes.

// Not a seam any more: the wave 22w WOL pass converted it
// (WOL::Set_User_Accepted, wol/playerrows.cpp).
void Seam::WOL_Set_User_Accepted(Wstring const * name, int accepted)
{
	WOL::Set_User_Accepted(name, accepted); // 0x77E900
}

// Not a seam any more: wave 22u converted it (WOL::Ladder_Rules,
// wol/wdt.cpp).
RefCountPtr * Seam::WOL_Ladder_Rules(RefCountPtr * result, int key)
{
	return WOL::Ladder_Rules(result, key); // 0x7B0390
}

// ---- Wave 22a: the modem dialogs' callees of other classes.

// ---- Wave 22a: the options decoder's callees of other classes.

#include "runtime/wstring.h"

// Not a seam any more: the wave 22w WOL pass converted it
// (WOL::Apply_Player_Options, wol/playerrows.cpp).
bool Seam::WOL_Apply_Player_Options(Wstring const * name, int country, int color, int start, int team)
{
	return WOL::Apply_Player_Options(name, country, color, start, team); // 0x77ED00
}

// Not a seam any more: the wave 22w WOL pass converted it
// (WOL::Wide_From_Packed, wol/packedtext.cpp).
WideWstring Seam::WideWstring_From_Packed(Wstring const * packed)
{
	return WOL::Wide_From_Packed(*packed); // 0x7B83E0
}
