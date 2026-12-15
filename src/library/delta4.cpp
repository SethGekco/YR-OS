// Library Delta 4 (Phobos 0.4 and 0.4.0.1): what the series' changes to
// Delta 1 to 3 share; delta4.h.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "game/globals.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <unordered_set>

namespace Library {
namespace Delta4 {

namespace {

// Warheads with EffectsRequireVerses=no.
std::unordered_set<WarheadTypeClass const *> versesFree;
// Animations with ExtraShadow=no.
std::unordered_set<AnimTypeClass const *> shadowless;

int Distance(CoordStruct const & a, CoordStruct const & b)
{
	double const dx = static_cast<double>(a.X - b.X);
	double const dy = static_cast<double>(a.Y - b.Y);
	double const dz = static_cast<double>(a.Z - b.Z);
	return static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

} // namespace

bool In_Series()
{
	return Delta_Series() >= 4;
}

bool Effects_Reach(WarheadTypeClass const * warhead, TechnoClass const * techno)
{
	if (!In_Series() || warhead == nullptr || techno == nullptr || versesFree.count(warhead) != 0) {
		return true;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return true;
	}
	// Verses through the armor as the damage goes (Ares' armors too):
	// none of 100 points through it is a Verses of 0.
	int const armor = Delta2::Armor_Of(techno, type->Armor, warhead);
	return MapClass::GetTotalDamage(100, warhead, armor, 0) != 0;
}

namespace {

// The projectile's detonation that applied the effects (Effects_Applied).
WarheadTypeClass const * appliedWarhead = nullptr;
CoordStruct appliedAt{0, 0, 0};
int appliedFrame = -1;
int held = 0;

} // namespace

void Effects_Applied(WarheadTypeClass const * warhead, CoordStruct const & coords)
{
	if (!In_Series()) {
		return;
	}
	appliedWarhead = warhead;
	appliedAt = coords;
	appliedFrame = Unsorted::CurrentFrame;
}

void Hold_Area_Effects(bool hold)
{
	held += hold ? 1 : -1;
	if (held < 0) {
		held = 0;
	}
}

void Area_Effects(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * source, HouseClass * house)
{
	if (!In_Series() || warhead == nullptr || held > 0) {
		return;
	}
	if (appliedWarhead == warhead && appliedFrame == Unsorted::CurrentFrame && appliedAt.X == coords.X
		&& appliedAt.Y == coords.Y && appliedAt.Z == coords.Z) {
		appliedWarhead = nullptr; // the projectile's own damage area
		return;
	}
	++held;
	Delta3::Warhead_Effects(warhead, coords, source, house, nullptr);
	--held;
}

bool Spread_Reaches(TechnoClass const * techno, CoordStruct const & centre, int reach)
{
	CoordStruct at;
	techno->GetCoords(&at);
	if (Distance(centre, at) <= reach) {
		return true;
	}
	if (!In_Series() || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	CellStruct buffer;
	CellStruct const here = *techno->GetMapCoords(&buffer);
	for (CellStruct const * offset = static_cast<BuildingClass const *>(techno)->GetFoundationData(false);
		 offset != nullptr && (offset->X != 0x7FFF || offset->Y != 0x7FFF); ++offset) {
		CoordStruct const cell{(here.X + offset->X) * 256 + 128, (here.Y + offset->Y) * 256 + 128, at.Z};
		if (Distance(centre, cell) <= reach) {
			return true;
		}
	}
	return false;
}

LightConvertClass * Alt_Palette(AnimClass const * anim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr || !anim->Type->AltPalette || anim->Owner == nullptr) {
		return nullptr;
	}
	int const index = anim->Owner->ColorSchemeIndex;
	if (index < 0 || index >= ColorScheme::Array.Count || ColorScheme::Array.Items[index] == nullptr) {
		return nullptr;
	}
	return ColorScheme::Array.Items[index]->LightConvert;
}

bool Extra_Shadow(AnimTypeClass const * type)
{
	return type == nullptr || shadowless.count(type) == 0;
}

bool Grounded_Facing()
{
	return In_Series();
}

bool Jumpjet_Faces(UnitClass const * unit)
{
	if (unit == nullptr || unit->Type == nullptr || unit->Type->TurretSpins || unit->Target == nullptr) {
		return false;
	}
	UnitClass * const self = const_cast<UnitClass *>(unit);
	WeaponStruct const * const weapon = self->GetWeapon(self->SelectWeapon(unit->Target));
	return weapon != nullptr && weapon->WeaponType != nullptr && !weapon->WeaponType->OmniFire;
}

void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	Read_Damage_Keys(warhead, ini);
	Read_Detonation_Keys(warhead, ini);
	Read_Revenge_Warhead(warhead, ini);
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "EffectsRequireVerses")) {
		return;
	}
	if (ini->ReadBool(warhead->ID, "EffectsRequireVerses", versesFree.count(warhead) == 0)) {
		versesFree.erase(warhead);
	} else {
		versesFree.insert(warhead);
	}
}

void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini)
{
	Read_Anim_Sounds(type, ini);
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "ExtraShadow")) {
		return;
	}
	if (ini->ReadBool(type->ID, "ExtraShadow", shadowless.count(type) == 0)) {
		shadowless.erase(type);
	} else {
		shadowless.insert(type);
	}
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (type->WhatAmI() == AbstractType::BuildingType) {
		Read_Building_Damage(static_cast<BuildingTypeClass const *>(type), ini);
	}
	Read_Techno_Weapons(type, ini);
	Read_Techno_Sounds(type, ini);
	Read_Crush_Keys(type, ini);
	Read_Building_Keys(type, ini);
	Read_Repair_Keys(type, ini);
	Read_Fix_Keys(type, ini);
	Read_Curtain_Keys(type, ini);
	Read_Revenge_Keys(type, ini);
	Read_Death_Keys(type, ini);
	Read_Looks_Keys(type, ini);
	Read_Spawn_Keys(type, ini);
	Read_Landing_Keys(type, ini);
	Read_Wake_Keys(type, ini);
	Read_Building_Type_Keys(type, ini);
	Read_Deploy_Ammo_Keys(type, ini);
	Read_Build_Limit_Keys(type, ini);
	Read_Flh_Keys(type, ini);
}

void Reset()
{
	versesFree.clear();
	shadowless.clear();
	Reset_Damage();
	Reset_Detonation();
	Reset_Weapons();
	Reset_Technos();
	Reset_Toggles();
	Reset_Production();
	Reset_Repair();
	Reset_Particles();
	Reset_Fixes();
	Reset_Curtain();
	Reset_Surface();
	Reset_Revenge();
	Reset_Death();
	Reset_Looks();
	Reset_Super_Launch();
	Reset_Build_Limits();
	Reset_Skirmish();
	Reset_Spawns();
	Reset_Landing();
	Reset_Anims();
	Reset_Building_Type_Keys();
	Reset_Deploy_Ammo();
	Reset_Flh();
}

} // namespace Delta4
} // namespace Library
