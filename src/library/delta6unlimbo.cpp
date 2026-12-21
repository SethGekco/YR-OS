// Library Delta 6 (Phobos 0.5): "Unlimbo detonate warhead"; delta6.h.
//
// gamemd's LimboLaunch= weapon takes its firer off the map when it fires
// (TechnoClass::Fire): the firer rides the projectile, and outside the
// parasite case nothing ever puts it back. From Delta 6 a [Warhead] with
// UnlimboDetonate=yes brings such a firer back where it detonates
// (Unlimbo_Hit, from the detonation): with
// UnlimboDetonate.ForceLocation=yes at the detonation point itself,
// otherwise at a free place near it (TechnoClass::NearbyLocation from the
// cell there). UnlimboDetonate.KeepTarget= (yes) keeps the projectile's
// target as its own; UnlimboDetonate.KeepSelected= (yes) selects it again
// when it was selected as it fired (Limbo_Launch, from TechnoClass::Fire).
// As gamemd's parasite does on coming out of a victim, it rejoins the team
// it left (OldTeam) and reveals the map around it; without the target it
// drops its target and destination and goes idle.
//
// Modelled: a parasite warhead's firer is left to gamemd; with no free
// place near the detonation the firer comes out at the point itself; the
// facing is the one it had.

#include "library/delta6.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>
#include <unordered_set>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool Unlimbo = false;      // UnlimboDetonate=
	bool Force = false;        // UnlimboDetonate.ForceLocation=
	bool KeepTarget = true;    // UnlimboDetonate.KeepTarget=
	bool KeepSelected = true;  // UnlimboDetonate.KeepSelected=
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;
std::unordered_set<TechnoClass const *> selected; // selected as it fired

Keys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (warheads.empty() || !In_Series() || warhead == nullptr) {
		return nullptr;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() && found->second.Unlimbo ? &found->second : nullptr;
}

bool Listed(TechnoClass const * techno)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		if (TechnoClass::Array.Items[i] == techno) {
			return true;
		}
	}
	return false;
}

} // namespace

void Read_Unlimbo_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "UnlimboDetonate") && !ini->Exists(section, "UnlimboDetonate.ForceLocation")
		&& !ini->Exists(section, "UnlimboDetonate.KeepTarget") && !ini->Exists(section, "UnlimboDetonate.KeepSelected")) {
		return;
	}
	Keys & keys = warheads[warhead];
	keys.Unlimbo = ini->ReadBool(section, "UnlimboDetonate", keys.Unlimbo);
	keys.Force = ini->ReadBool(section, "UnlimboDetonate.ForceLocation", keys.Force);
	keys.KeepTarget = ini->ReadBool(section, "UnlimboDetonate.KeepTarget", keys.KeepTarget);
	keys.KeepSelected = ini->ReadBool(section, "UnlimboDetonate.KeepSelected", keys.KeepSelected);
}

bool Unlimbos(WarheadTypeClass const * warhead)
{
	return Keys_Of(warhead) != nullptr;
}

void Limbo_Launch(TechnoClass const * firer, WeaponTypeClass const * weapon)
{
	if (firer == nullptr || weapon == nullptr || Keys_Of(weapon->Warhead) == nullptr) {
		return;
	}
	if (firer->IsSelected) {
		selected.insert(firer);
	} else {
		selected.erase(firer);
	}
}

void Unlimbo_Hit(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass * firer, AbstractClass * target)
{
	Keys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || firer == nullptr || warhead->Parasite || !Listed(firer) || !firer->IsAlive
		|| firer->Health <= 0 || !firer->InLimbo) {
		return;
	}
	bool const wasSelected = selected.erase(firer) != 0;
	CoordStruct at = coords;
	if (!keys->Force) {
		CellStruct const cell{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
		if (MapClass::Instance.CoordinatesLegal(cell)) {
			CellStruct found{};
			firer->NearbyLocation(&found, MapClass::Instance.GetCellAt(cell));
			if ((found.X != 0 || found.Y != 0) && MapClass::Instance.CoordinatesLegal(found)) {
				MapClass::Instance.GetCellAt(found)->GetCoords(&at);
			}
		}
	}
	unsigned const turned = firer->PrimaryFacing.Current().Raw;
	DirType const facing = static_cast<DirType>((((turned >> 7) + 1) >> 1) & 0xFF);
	if (!firer->Unlimbo(at, facing)) { // slot 54
		return;
	}
	if (keys->KeepSelected && (wasSelected || firer->ShouldBeReselectOnUnlimbo) && firer->Owner != nullptr
		&& firer->Owner->IsControlledByCurrentPlayer()) {
		firer->Select(); // slot 83
	}
	firer->ShouldBeReselectOnUnlimbo = false;
	if (firer->OldTeam != nullptr && (firer->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		firer->OldTeam->AddMember(static_cast<FootClass *>(firer), false);
	}
	if (keys->KeepTarget && target != nullptr) {
		firer->SetTarget(target); // slot 242
	} else {
		firer->SetArchiveTarget(nullptr);
		firer->SetTarget(nullptr);
		firer->SetDestination(nullptr, true); // slot 288
		firer->EnterIdleMode(false, true);    // slot 289
	}
	firer->UpdateSight(false, false, false, nullptr, 0); // slot 290
}

void Reset_Unlimbo()
{
	warheads.clear();
	selected.clear();
}

} // namespace Delta6
} // namespace Library
