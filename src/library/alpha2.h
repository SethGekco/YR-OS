#pragma once

// Not a game function: library Alpha 2, RockPatch 1.05 to 1.05c (series
// RP-2; docs/LIBRARIES.md), what the series added to Alpha 1's changes
// (src/library/alpha1.h, which it kept). Written from RockPatch's own help
// pages (the 1.06 help, the earliest; the 1.05 changes as it gives them).

class INIClass;
class ObjectTypeClass;

namespace Library {
namespace Alpha2 {

// The infantry's own keys (1.05): IsCow= gives the type the cow's idle
// ways (the executable's by the name COW: wandering off half the time),
// IsDesolator= the Desolator's deploy (the executable's by the name DESO:
// an area-fire deploy weapon waits out the deploy frames instead of aiming
// at its own cell). Kept by the type's ID; a key missing keeps its value.
void Read_Infantry_Type(ObjectTypeClass const * type, INIClass * ini);

// The vehicles' own keys (1.05): IsIFV= gives the type the IFV's ways (the
// executable's by the name FV: the turret keys NormalTurretIndex= and the
// rest, read right after this; its repair voice), VoiceIFVRepair= its own
// repair voice (the rules' by default). Read before the turret keys.
void Read_Unit_Type(ObjectTypeClass const * type, INIClass * ini);

// Whether a type has IsCow=, IsDesolator=, IsIFV= set: false without the
// series (2 or later) or for a type of another kind.
bool Is_Cow(ObjectTypeClass const * type);
bool Is_Desolator(ObjectTypeClass const * type);
bool Is_IFV(ObjectTypeClass const * type);

// An IFV's repair voice: its VoiceIFVRepair=, else `rules` (the rules'
// [General] one).
int IFV_Repair_Voice(ObjectTypeClass const * type, int rules);

// Everything back to the defaults (Library::Clear).
void Reset();

} // namespace Alpha2
} // namespace Library
