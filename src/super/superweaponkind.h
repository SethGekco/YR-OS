#pragma once

// (?) The superweapon kind `name` names (a __fastcall, the name in ECX):
// the index of the first of the twelve kind names (0x8425C0:
// "MultiMissile" to "PsychicReveal") equal to it without regard to case
// (_stricmp), -1 for none. Nothing calls it; SuperWeaponTypeClass's INI
// reader has the same loop in line. Named by behavior.
int SuperWeapon_Kind_From_Name(char const * name);
