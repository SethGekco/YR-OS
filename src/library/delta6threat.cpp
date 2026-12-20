// Library Delta 6 (Phobos 0.5): "Extra threat"; delta6.h.
//
// TechnoClass::ThreatCoeffients, the worth of a target to a techno picking
// its own (the higher the likelier), gets more terms, each its TechnoType's
// value ([General]'s of the same name when not given; all 0.0):
// - ExtraThreat.IsThreat=: added when the target threatens the techno: its
//   type says AlwaysConsideredThreat= (no), or the weapon it would use on
//   the techno has a warhead that hurts the techno's armor (Verses above
//   0; modelled: "the target can fire at it").
// - ExtraThreat.InRange=: added when the target is in range: its distance
//   in cells (from the coordinates asked about, else from the techno) at
//   most the range gamemd's sum counts (the weapon's, else GuardRange).
// - ExtraThreatCoefficient.InRangeDistance= times that distance in cells,
//   in range only (gamemd's TargetDistanceCoefficient counts the cells
//   beyond it).
// - ExtraThreatCoefficient.Facing= times how far the techno's firing facing
//   (slot 170: the turret's, or the body's) is turned from the target, on
//   the game's 65536 to a circle (0 to 32768); not for infantry, which
//   fire without facing.
// - ExtraThreatCoefficient.DistanceToLastTarget= times the distance in
//   cells from the target to the techno's last target. TechnoClass::Update
//   notes where its target is every frame (Note_Last_Target); once it has
//   none, the last place is kept 15 frames. None: no term. (Modelled: the
//   place, not the object, is kept, so a dead target is never read.)

#include "library/delta6.h"

#include "abstract/abstractclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha8.h"
#include "object/objectclass.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Threat_Values
{
	double IsThreat = 0.0;     // ExtraThreat.IsThreat=
	double InRange = 0.0;      // ExtraThreat.InRange=
	double InRangeDistance = 0.0; // ExtraThreatCoefficient.InRangeDistance=
	double Facing = 0.0;       // ExtraThreatCoefficient.Facing=
	double LastTarget = 0.0;   // ExtraThreatCoefficient.DistanceToLastTarget=

	bool Any() const
	{
		return IsThreat != 0.0 || InRange != 0.0 || InRangeDistance != 0.0 || Facing != 0.0 || LastTarget != 0.0;
	}
};

struct Type_Threat
{
	bool HasValues = false;
	Threat_Values Values;
	bool Always = false; // AlwaysConsideredThreat=
};

struct Last_Place
{
	CoordStruct Where{0, 0, 0};
	int Frame = 0; // the frame it was last noted
};

Threat_Values threatGeneral;
std::unordered_map<TechnoTypeClass const *, Type_Threat> threatTypes;
std::unordered_map<TechnoClass const *, Last_Place> lastPlaces;
bool anyLastTarget = false; // some DistanceToLastTarget= not 0: the places are noted

char const * const Keys[] = {"ExtraThreat.IsThreat", "ExtraThreat.InRange", "ExtraThreatCoefficient.InRangeDistance",
	"ExtraThreatCoefficient.Facing", "ExtraThreatCoefficient.DistanceToLastTarget"};

double * Field(Threat_Values & values, int index)
{
	double * const fields[] = {&values.IsThreat, &values.InRange, &values.InRangeDistance, &values.Facing, &values.LastTarget};
	return fields[index];
}

void Read_Values(INIClass * ini, char const * section, Threat_Values & values)
{
	for (int i = 0; i < 5; ++i) {
		*Field(values, i) = ini->ReadDouble(section, Keys[i], *Field(values, i));
	}
}

Threat_Values const & Values_Of(TechnoTypeClass const * type)
{
	auto const found = threatTypes.find(type);
	return found != threatTypes.end() && found->second.HasValues ? found->second.Values : threatGeneral;
}

int Cells_Between(CoordStruct const & from, CoordStruct const & to)
{
	double const x = static_cast<double>(to.X - from.X);
	double const y = static_cast<double>(to.Y - from.Y);
	double const z = static_cast<double>(to.Z - from.Z);
	return static_cast<int>(Math::sqrt(x * x + y * y + z * z)) / 256;
}

bool Threatens(TechnoClass const * self, ObjectClass const * target)
{
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	TechnoClass * const techno = const_cast<TechnoClass *>(static_cast<TechnoClass const *>(target));
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type != nullptr) {
		auto const found = threatTypes.find(type);
		if (found != threatTypes.end() && found->second.Always) {
			return true;
		}
	}
	TechnoClass * const me = const_cast<TechnoClass *>(self);
	WeaponStruct const * const slot = techno->GetWeapon(techno->SelectWeapon(me));
	WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
	return weapon != nullptr && weapon->Warhead != nullptr && self->GetTechnoType() != nullptr
		&& Alpha8::Verse(weapon->Warhead, self->GetTechnoType()->Armor) > 0.0;
}

} // namespace

void Read_Threat_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Values(ini, "General", threatGeneral);
	anyLastTarget = anyLastTarget || threatGeneral.LastTarget != 0.0;
}

void Read_Threat_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	bool given = ini->Exists(section, "AlwaysConsideredThreat");
	for (char const * key : Keys) {
		given = given || ini->Exists(section, key);
	}
	if (!given) {
		return;
	}
	auto const found = threatTypes.find(type);
	Type_Threat keys = found != threatTypes.end() ? found->second : Type_Threat{};
	if (!keys.HasValues) {
		keys.Values = threatGeneral;
	}
	keys.HasValues = true;
	Read_Values(ini, section, keys.Values);
	keys.Always = ini->ReadBool(section, "AlwaysConsideredThreat", keys.Always);
	threatTypes[type] = keys;
	anyLastTarget = anyLastTarget || keys.Values.LastTarget != 0.0;
}

double Extra_Threat(TechnoClass const * self, ObjectClass const * target, Vector3D<int> const * coords, int range)
{
	if (!In_Series() || self == nullptr || target == nullptr) {
		return 0.0;
	}
	Threat_Values const & values = Values_Of(self->GetTechnoType());
	if (!values.Any()) {
		return 0.0;
	}
	double extra = 0.0;
	if (values.IsThreat != 0.0 && Threatens(self, target)) {
		extra += values.IsThreat;
	}
	CoordStruct buffer;
	CoordStruct const there = *target->GetCoords(&buffer);
	if (values.InRange != 0.0 || values.InRangeDistance != 0.0) {
		CoordStruct from;
		if (coords != nullptr && (coords->X != 0 || coords->Y != 0 || coords->Z != 0)) {
			from = *coords;
		} else {
			self->GetCoords(&from);
		}
		int const cells = Cells_Between(from, there);
		if (cells <= range) {
			extra += values.InRange + values.InRangeDistance * cells;
		}
	}
	if (values.Facing != 0.0 && self->WhatAmI() != AbstractType::Infantry) {
		DirStruct facing;
		self->TurretFacing(&facing);
		DirStruct toward;
		self->GetTargetDirection(&toward, const_cast<ObjectClass *>(target));
		int turn = static_cast<short>(static_cast<unsigned short>(toward.Raw - facing.Raw));
		turn = turn < 0 ? -turn : turn;
		extra += values.Facing * turn;
	}
	if (values.LastTarget != 0.0) {
		auto const found = lastPlaces.find(self);
		if (found != lastPlaces.end() && Unsorted::CurrentFrame - found->second.Frame <= 15) {
			extra += values.LastTarget * Cells_Between(found->second.Where, there);
		}
	}
	return extra;
}

void Note_Last_Target(TechnoClass const * techno)
{
	if (!anyLastTarget || !In_Series() || techno == nullptr || techno->Target == nullptr) {
		return;
	}
	CoordStruct buffer;
	Last_Place & place = lastPlaces[techno];
	place.Where = *techno->Target->GetCoords(&buffer);
	place.Frame = Unsorted::CurrentFrame;
}

void Reset_Threat()
{
	threatGeneral = Threat_Values{};
	threatTypes.clear();
	lastPlaces.clear();
	anyLastTarget = false;
}

} // namespace Delta6
} // namespace Library
