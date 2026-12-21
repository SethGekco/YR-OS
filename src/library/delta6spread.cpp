// Library Delta 6 (Phobos 0.5): CellSpread enhancements; delta6.h.
//
// [WarheadType] CellSpread.Cylinder= (no): MapClass::DamageArea measures
// its reach and fall-off across the ground only (the height between the
// blast and each target is left out, for aircraft the tracker lists too),
// so the blast is a cylinder; a building in the blast's own cell is at
// distance 0 however high the blast (gamemd: the distance less two levels
// once more than two levels above).
// [WarheadType] AffectsAir= (yes), AffectsGround= (yes): with no, the
// warhead does no damage to what is more than 208 leptons above the ground
// under it (ObjectClass::GetHeight), or to what is at 208 or less.
// Phobos' warhead effects (Delta 2's Reached) take the same filters. Ares'
// DamageAirThreshold= (Gamma 7) still decides whether a blast reaches the
// air at all, as the docs' note says.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool Cylinder = false; // CellSpread.Cylinder=
	bool Air = true;       // AffectsAir=
	bool Ground = true;    // AffectsGround=
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;

Keys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || warheads.empty()) {
		return nullptr;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() ? &found->second : nullptr;
}

} // namespace

void Read_Spread_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "CellSpread.Cylinder") && !ini->Exists(section, "AffectsAir")
		&& !ini->Exists(section, "AffectsGround") && warheads.find(warhead) == warheads.end()) {
		return;
	}
	Keys & keys = warheads[warhead];
	keys.Cylinder = ini->ReadBool(section, "CellSpread.Cylinder", keys.Cylinder);
	keys.Air = ini->ReadBool(section, "AffectsAir", keys.Air);
	keys.Ground = ini->ReadBool(section, "AffectsGround", keys.Ground);
	if (!keys.Cylinder && keys.Air && keys.Ground) {
		warheads.erase(warhead);
	}
}

bool Spread_Flat(WarheadTypeClass const * warhead)
{
	Keys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->Cylinder;
}

int Spread_Height(WarheadTypeClass const * warhead, int height)
{
	return Spread_Flat(warhead) ? 0 : height;
}

bool Spread_Spares(WarheadTypeClass const * warhead, ObjectClass const * target)
{
	Keys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || target == nullptr || (keys->Air && keys->Ground)) {
		return false;
	}
	return target->GetHeight() > 208 ? !keys->Air : !keys->Ground;
}

void Reset_Spread()
{
	warheads.clear();
}

} // namespace Delta6
} // namespace Library
