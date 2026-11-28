#pragma once

#include "runtime/wstring.h"

// Names the online code makes and checks (wave 21w, WOL pass): the World
// Domination Tour's channel names, a locale's shown name and a buddy's
// name checked before it is added.
namespace WOL {

// (?) The name of a World Domination Tour channel (a __fastcall: `side`
// in ECX, `number` in EDX, `name` on the stack; ret 4). Wave 24w: its
// callers are the tour announcer's (WorldDominationTour::Voices::Say,
// wol/wdtvoices.h), which speak the name as a VoxClass sound: side 3
// "WWD-Soviet", any other "WWD_Allied" (quirk kept: a hyphen in one, an
// underscore in the other), then `number` in at least two digits
// (Wstring::FromInteger with 2). Always true. Named by behavior.
bool WDT_Channel_Name(int side, int number, Wstring & name);

// (?) The shown name of locale `locale` (a __fastcall: the result object
// in ECX, `locale` in EDX): the string table's "WOL:Locale<nn>" (the
// number in at least two digits) as wonline.cpp line 0xB5D asks for it.
// Named by behavior.
WideWstring Locale_Name(int locale);

// (?) The shown description of the map in file `file` (a __fastcall:
// the result object in ECX, `file` in EDX): "RandMap.Sed" (without case)
// is TXT_RANDOM_MAP_DESCRIPTION (wonline.cpp line 0xB9A); else the first
// of the session's maps (MultiMission) whose file name matches without
// case gives its description; none matching "". Named by behavior.
WideWstring Map_Description(Wstring const & file);

// (?) Whether `name` may be added as a buddy (ECX = `name`): not empty,
// not the player's own nick (InitialValues::g_b73e40) and no buddy's
// already (both compared lowercased), and none of ' ', ',' and ';' in it.
// Named by behavior.
bool Can_Add_Buddy(Wstring const & name);

} // namespace WOL
