// Library Delta 6 (Phobos 0.5): "Reverse engineer warhead"; delta6.h.
//
// [Warhead] ReverseEngineer=yes: each techno the warhead's per-target
// effects reach (with the other per-target effects, Delta 2's Detonated
// or, with ApplyPerTargetEffectsOnDetonate=no, Damage_Effects) is reverse
// engineered for the attacking house, as Ares' grinders do (Gamma 2's
// Reverse_Engineer_By: a soldier or vehicle type the house could not
// build becomes buildable, its EVA lines played). The notes say it needs
// Ares 3.0 or higher: only with Gamma 12 chosen too.
//
// Modelled: on every techno hit, killed or not, any house's (the type
// only when the house cannot build it, as the grinders); no building, so
// no spy's
// SpyEffect.UndoReverseEngineer= takes it back and no trigger events
// 79/80 fire.

#include "library/delta6.h"

#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<WarheadTypeClass const *, bool> warheads; // ReverseEngineer=

} // namespace

void Read_Reverse_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "ReverseEngineer")) {
		return;
	}
	auto const found = warheads.find(warhead);
	warheads[warhead] = ini->ReadBool(warhead->ID, "ReverseEngineer", found != warheads.end() && found->second);
}

bool Reverses(WarheadTypeClass const * warhead)
{
	if (warheads.empty() || !In_Series() || Gamma_Series() < 12 || warhead == nullptr) {
		return false;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() && found->second;
}

void Reverse_Hit(WarheadTypeClass const * warhead, TechnoClass * techno, HouseClass * house)
{
	if (Reverses(warhead) && techno != nullptr && house != nullptr) {
		Gamma2::Reverse_Engineer_By(house, techno);
	}
}

void Reset_Reverse()
{
	warheads.clear();
}

} // namespace Delta6
} // namespace Library
