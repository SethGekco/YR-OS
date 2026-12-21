// Library Delta 6 (Phobos 0.5): the player's visual effects toggles;
// delta6.h.
//
// RA2MD.INI [Phobos] HideShakeEffects= (no): yes, a warhead's ShakeXlo= to
// ShakeYhi= do not shake the screen (BulletClass::Detonate).
// RA2MD.INI [Phobos] HideLaserTrailEffects= (no): yes, Phobos' laser trails
// are not drawn, except those of a LaserTrailType (art) with IsHideable=no
// (yes; read in Delta 3's trail types from Delta 6). A hidden trail keeps
// its place, so it goes on from where its techno is when drawn again.
//
// Modelled: read with the rules (Read_General), like the other RA2MD.INI
// [Phobos] options; the shakes of other extensions' keys are their own.
// HideLightFlashEffects= (the same docs section) has no changelog entry of
// its own in these docs and is not built here.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "library/library.h"

namespace Library {
namespace Delta6 {

namespace {

bool hideShake = false;  // RA2MD.INI [Phobos] HideShakeEffects=
bool hideTrails = false; // RA2MD.INI [Phobos] HideLaserTrailEffects=

} // namespace

void Read_Hide_Options()
{
	if (!In_Series()) {
		return;
	}
	hideShake = CCINIClass::INI_RA2MD.ReadBool("Phobos", "HideShakeEffects", false);
	hideTrails = CCINIClass::INI_RA2MD.ReadBool("Phobos", "HideLaserTrailEffects", false);
}

bool Shake_Hidden()
{
	return hideShake && In_Series();
}

bool Trail_Hidden(bool hideable)
{
	return hideTrails && hideable && In_Series();
}

void Reset_Hide()
{
	hideShake = false;
	hideTrails = false;
}

} // namespace Delta6
} // namespace Library
