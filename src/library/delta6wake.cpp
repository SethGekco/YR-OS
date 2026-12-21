// Library Delta 6 (Phobos 0.5): which technos make a wake; delta6.h.
//
// - [AudioVisual] WalkLocomotorMakesWake= (no), HoverLocomotorMakesWake=,
//   DriveLocomotorMakesWake= and ShipLocomotorMakesWake= (yes): whether a
//   techno moving on water with that locomotor leaves a wake (gamemd: the
//   hover, drive and ship locomotors do, the walk locomotor does not).
// - [TechnoType] MakesWake= (the switch of the locomotor it moves with):
//   the type's own answer, whatever the locomotor.
// - The walk locomotor's wake, when made: every tenth frame of moving on a
//   water cell, not on a bridge, as the drive locomotor's (modelled: the
//   page says "like ship"; the ship's comes every eighth frame), the
//   type's Wake= (Delta 4) or [General] Wake=.
// - Modelled: only those four locomotors make a wake; MakesWake=yes on a
//   techno moving with another (mech, jumpjet, ...) does nothing.
// - 0.5-alpha3's fix (the hover and ship switches read by the wrong names):
//   the right names are read here from the start.

#include "library/delta6.h"

#include "anim/animclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "runtime/gamenew.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

bool makes[4] = {false, true, true, true}; // Walk, Hover, Drive, Ship
std::unordered_map<TechnoTypeClass const *, bool> ownByType; // MakesWake=, when given

} // namespace

void Read_Wake_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	makes[WakeWalk] = ini->ReadBool("AudioVisual", "WalkLocomotorMakesWake", makes[WakeWalk]);
	makes[WakeHover] = ini->ReadBool("AudioVisual", "HoverLocomotorMakesWake", makes[WakeHover]);
	makes[WakeDrive] = ini->ReadBool("AudioVisual", "DriveLocomotorMakesWake", makes[WakeDrive]);
	makes[WakeShip] = ini->ReadBool("AudioVisual", "ShipLocomotorMakesWake", makes[WakeShip]);
}

void Read_Wake_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "MakesWake")) {
		return;
	}
	auto const found = ownByType.find(type);
	ownByType[type] = ini->ReadBool(type->ID, "MakesWake", found != ownByType.end() && found->second);
}

bool Makes_Wake(TechnoClass const * techno, int locomotor)
{
	if (!In_Series() || techno == nullptr || locomotor < WakeWalk || locomotor > WakeShip) {
		return locomotor != WakeWalk; // gamemd's
	}
	auto const found = ownByType.find(techno->GetTechnoType());
	if (found != ownByType.end()) {
		return found->second;
	}
	return makes[locomotor];
}

AnimTypeClass * Moving_Wake(TechnoClass const * techno, int locomotor)
{
	if (!Makes_Wake(techno, locomotor)) {
		return nullptr;
	}
	return Delta4::Wake_Of(techno, RulesClass::Instance->Wake, Delta4::WakeMoving);
}

void Walk_Wake(FootClass * foot, bool moving)
{
	if (!In_Series() || foot == nullptr || !moving || Unsorted::CurrentFrame % 10 != 0 || foot->OnBridge
		|| foot->GetCell()->Land != LandType::Water) {
		return;
	}
	AnimTypeClass * const wake = Moving_Wake(foot, WakeWalk);
	if (wake != nullptr) {
		GameNew<AnimClass>(wake, foot->Location, 0, 1, 0x600u, 0, false);
	}
}

void Reset_Wake()
{
	makes[WakeWalk] = false;
	makes[WakeHover] = makes[WakeDrive] = makes[WakeShip] = true;
	ownByType.clear();
}

} // namespace Delta6
} // namespace Library
