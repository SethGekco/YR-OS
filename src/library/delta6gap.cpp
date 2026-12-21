// Library Delta 6 (Phobos 0.5): the reveal and gap warheads by range;
// delta6.h.
//
// [Warhead] Reveal= (0, cells) and CreateGap= (0, cells), read by Delta 1's
// detonation (BulletClass::Detonate and the library's own detonations):
//   Reveal= above 0 uncovers the cells within that many cells of the
//   impact for the firer's house (as gamemd's one-time reveals do:
//   MapClass::RevealArea2 twice up to its ten cells, each cell's
//   RevealFogShroud twice past that, for the player at this computer or
//   one revealing for it);
//   below 0 the whole map (MapClass::Reveal, Delta 1's SpySat=).
//   CreateGap= above 0 covers the cells within that many cells of the
//   impact again for the player at this computer when it is an enemy of
//   the firer's house (MapClass::ReshroudArea and ApplyReshroud, as the
//   map action does), unless the player has a spy satellite; below 0 the
//   whole map for every enemy house (HouseClass::ReshroudMap, Delta 1's
//   BigGap=).
//
// Modelled: Delta 1's SpySat= and BigGap= are still read (the 0.5 docs no
// longer name them and give no migration); a warhead with both reveals
// both. The "fixed positive value of Reveal" (0.5) is this file's range.
//
// Before Delta 6 the keys are not read and Delta 1's rules hold.

#include "library/delta6.h"

#include "display/displayclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	int Reveal = 0; // Reveal=
	int Gap = 0;    // CreateGap=
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;

// The house a reveal shows the player at this computer through: the
// player, or a house revealing for it (RevealArea2's own test); null for
// none.
HouseClass * Seen_By_Player(HouseClass * house)
{
	HouseClass * const player = HouseClass::CurrentPlayer;
	if (house == nullptr || player == nullptr) {
		return nullptr;
	}
	if (house == player) {
		return player;
	}
	if (player->Type != nullptr && (house->RadarVisibleTo & (1u << (player->Type->ArrayIndex & 0x1F))) != 0) {
		return player;
	}
	if (RulesClass::Instance != nullptr && RulesClass::Instance->AllyReveal && house->IsAlliedWith(player)) {
		return player;
	}
	return nullptr;
}

void Reveal_Range(CoordStruct const & coords, int radius, HouseClass * house)
{
	MapClass & map = MapClass::Instance;
	// Twice, as gamemd's one-time reveals (a building unlimboed, the
	// trigger actions, the drop zone) call it: the last argument off, then
	// on.
	if (radius <= 10) {
		map.RevealArea2(&coords, radius, house, false, false, false, true, false);
		map.RevealArea2(&coords, radius, house, false, false, false, true, true);
		return;
	}
	HouseClass * const player = Seen_By_Player(house);
	if (player == nullptr) {
		return;
	}
	// RevealArea2's centre: the cell drawn at the point.
	int const x = coords.X + (TacticalClass::AdjustForZ(coords.Z) / -30) * 256;
	int const y = coords.Y + (TacticalClass::AdjustForZ(coords.Z) / -30) * 256;
	CellStruct const centre{static_cast<short>(x / 256), static_cast<short>(y / 256)};
	if (!map.CoordinatesLegal(centre)) {
		return;
	}
	long long const reach = static_cast<long long>(radius) * radius;
	for (int pass = 0; pass < 2; ++pass) {
		for (int dy = -radius; dy <= radius; ++dy) {
			for (int dx = -radius; dx <= radius; ++dx) {
				if (static_cast<long long>(dx) * dx + static_cast<long long>(dy) * dy > reach) {
					continue;
				}
				int const cx = centre.X + dx;
				int const cy = centre.Y + dy;
				if (cx < 0 || cy < 0 || cx > 0x7FFF || cy > 0x7FFF) {
					continue;
				}
				CellStruct cell{static_cast<short>(cx), static_cast<short>(cy)};
				if (map.CoordinatesLegal(cell)) {
					RadarClass::Instance.RevealFogShroud(&cell, player, pass == 1);
				}
			}
		}
	}
	map.RevealArea3(&coords, 0, 11, false);
}

} // namespace

void Read_Gap_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	bool const reveal = ini->Exists(section, "Reveal");
	bool const gap = ini->Exists(section, "CreateGap");
	if (!reveal && !gap) {
		return;
	}
	Keys & keys = warheads[warhead];
	if (reveal) {
		keys.Reveal = ini->ReadInteger(section, "Reveal", keys.Reveal);
	}
	if (gap) {
		keys.Gap = ini->ReadInteger(section, "CreateGap", keys.Gap);
	}
}

void Gap_Detonated(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer)
{
	if (warheads.empty() || !In_Series() || warhead == nullptr || firer == nullptr || firer->Owner == nullptr) {
		return;
	}
	auto const found = warheads.find(warhead);
	if (found == warheads.end()) {
		return;
	}
	Keys const & keys = found->second;
	HouseClass * const house = firer->Owner;
	if (keys.Reveal < 0) {
		MapClass::Instance.Reveal(house);
	} else if (keys.Reveal > 0) {
		Reveal_Range(coords, keys.Reveal, house);
	}
	if (keys.Gap < 0) {
		for (int i = 0; i < HouseClass::Array.Count; ++i) {
			HouseClass * const other = HouseClass::Array.Items[i];
			if (other != nullptr && other != house && !house->IsAlliedWith(other)) {
				other->ReshroudMap();
			}
		}
	} else if (keys.Gap > 0) {
		HouseClass * const player = HouseClass::CurrentPlayer;
		if (player != nullptr && player != house && !house->IsAlliedWith(player) && !player->SpySatActive) {
			MapClass::Instance.ReshroudArea(&coords, keys.Gap);
			MapClass::Instance.ApplyReshroud();
		}
	}
}

void Reset_Gap()
{
	warheads.clear();
}

} // namespace Delta6
} // namespace Library
