// Library Gamma 2 (Ares 0.2): the superweapon kinds' own keys. Type=
// IronCurtain and Type=ForceShield (Protect.*), Type=GeneticConverter
// (Mutate.*), the per-type animation (docs/LIBRARIES.md, "Gamma 2"; see
// gamma2.h).

#include "library/gamma2.h"

#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma12.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <algorithm>
#include <climits>
#include <cstdlib>
#include <string>
#include <vector>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

int const Unset = INT_MIN;

struct KindKeys
{
	int Duration = Unset; // Protect.Duration=
	int Outage = Unset;   // Protect.PowerOutage=
	int Fade = Unset;     // Protect.PlayFadeSoundTime=
	// The genetic mutator's.
	int Explosion = -1;             // Mutate.Explosion= (-1: [General] MutateExplosion)
	bool IgnoreCyborg = false;      // Mutate.IgnoreCyborg=
	bool IgnoreNotHuman = false;    // Mutate.IgnoreNotHuman=
	bool KillNatural = true;        // Mutate.KillNatural=
	int Damage = Unset;             // SW.Damage= (10000)
	WarheadTypeClass * Warhead = nullptr; // SW.Warhead=
	// The chronosphere's.
	AnimTypeClass * Placement = nullptr; // SW.Animation=
	int Lift = Unset;                    // SW.AnimationHeight=
	AnimTypeClass * BlastSrc = nullptr;  // Chronosphere.BlastSrc=
	AnimTypeClass * BlastDest = nullptr; // Chronosphere.BlastDest=
	bool ReconsiderBuildings = true;     // Chronosphere.ReconsiderBuildings=
	bool KillOrganic = true;             // Chronosphere.KillOrganic=
	bool KillTeleporters = false;        // Chronosphere.KillTeleporters=
	bool AffectsIronCurtain = false;     // Chronosphere.AffectsIronCurtain=
	bool AffectsUnwarpable = true;       // Chronosphere.AffectsUnwarpable=
	bool AffectsUndeployable = false;    // Chronosphere.AffectsUndeployable=
	bool BlowUnplaceable = true;         // Chronosphere.BlowUnplaceable=
};

std::unordered_map<std::string, KindKeys> Keys; // by the weapon's ID, upper case

std::string Upper(char const * text)
{
	std::string out = text != nullptr ? text : "";
	for (char & c : out) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return out;
}

KindKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Keys.find(Upper(type->ID));
	return found != Keys.end() ? &found->second : nullptr;
}

int Pick(int given, int fallback)
{
	return given != Unset ? given : fallback;
}

// The kinds whose animation a launch places (the iron curtain, the genetic
// mutator, the force shield).
bool Animating(int kind)
{
	return kind == 1 || kind == 9 || kind == 10;
}

} // namespace

void Read_Super_Kind_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	KindKeys & keys = Keys[Upper(section)];
	char value[0x40];
	auto const number = [&](char const * key, int & field) {
		if (ini->ReadString(section, key, "", value, sizeof value) > 0) {
			field = ini->ReadInteger(section, key, 0);
		}
	};
	number("Protect.Duration", keys.Duration);
	number("Protect.PowerOutage", keys.Outage);
	number("Protect.PlayFadeSoundTime", keys.Fade);
	if (type->Type == 3) {
		auto const anim = [&](char const * key, AnimTypeClass * & field) {
			if (ini->ReadString(section, key, "", value, sizeof value) > 0) {
				field = AnimTypeClass::FindOrAllocate(value);
			}
		};
		anim("SW.Animation", keys.Placement);
		number("SW.AnimationHeight", keys.Lift);
		anim("Chronosphere.BlastSrc", keys.BlastSrc);
		anim("Chronosphere.BlastDest", keys.BlastDest);
		auto const yes = [&](char const * key, bool & field) {
			field = ini->ReadBool(section, key, field);
		};
		yes("Chronosphere.ReconsiderBuildings", keys.ReconsiderBuildings);
		yes("Chronosphere.KillOrganic", keys.KillOrganic);
		yes("Chronosphere.KillTeleporters", keys.KillTeleporters);
		yes("Chronosphere.AffectsIronCurtain", keys.AffectsIronCurtain);
		yes("Chronosphere.AffectsUnwarpable", keys.AffectsUnwarpable);
		yes("Chronosphere.AffectsUndeployable", keys.AffectsUndeployable);
		yes("Chronosphere.BlowUnplaceable", keys.BlowUnplaceable);
	}
	if (type->Type == 9) {
		number("SW.Damage", keys.Damage);
		if (ini->ReadString(section, "SW.Warhead", "", value, sizeof value) > 0) {
			keys.Warhead = WarheadTypeClass::FindOrAllocate(value);
		}
		if (ini->ReadString(section, "Mutate.Explosion", "", value, sizeof value) > 0) {
			keys.Explosion = ini->ReadBool(section, "Mutate.Explosion", false) ? 1 : 0;
		}
		keys.IgnoreCyborg = ini->ReadBool(section, "Mutate.IgnoreCyborg", keys.IgnoreCyborg);
		keys.IgnoreNotHuman = ini->ReadBool(section, "Mutate.IgnoreNotHuman", keys.IgnoreNotHuman);
		keys.KillNatural = ini->ReadBool(section, "Mutate.KillNatural", keys.KillNatural);
	}
}

bool Mutate(SuperClass * super, CellStruct const & cell, CoordStruct const & centre)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr || super->Type->Type != 9) {
		return false;
	}
	RulesClass const * const rules = RulesClass::Instance;
	KindKeys const blank{};
	KindKeys const * const found = Keys_Of(super->Type);
	KindKeys const & keys = found != nullptr ? *found : blank;
	// Gamma 6: rulesmd.ini's MutateExplosion in series 2 to 5.
	bool const explode = keys.Explosion != -1 ? keys.Explosion != 0
		: Gamma6::First_Bool(Gamma6::FirstMutateExplosion, rules->MutateExplosion);
	WarheadTypeClass * const warhead = keys.Warhead != nullptr ? keys.Warhead
		: explode ? rules->MutateExplosionWarhead : rules->MutateWarhead;
	if (explode) {
		MapClass::DamageArea(centre, Pick(keys.Damage, 10000), nullptr, warhead, false, super->Owner);
		return true;
	}
	// The infantry of the cells covered (SW.Range=, else the nine), each
	// taking its full strength, defences ignored; the next object read
	// first.
	MapClass & map = MapClass::Instance;
	int const reach = Range_Reach(super->Type);
	int const each = reach >= 0 ? reach : 1;
	int const houses = House_Mask(super->Type, Affects_Owner | Affects_Allies | Affects_Enemies);
	int const ground = Target_Mask(super->Type, 0) & (Target_Land | Target_Water); // the things are ignored
	for (int dy = -each; dy <= each; ++dy) {
		for (int dx = -each; dx <= each; ++dx) {
			CellStruct const there{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
			if (reach >= 0 && !In_Range(super->Type, cell, there, 0.0)) {
				continue;
			}
			CellClass const * const where = map.GetCellAt(there);
			if (!Target_Allowed(ground, where->Land == LandType::Water, AbstractType::Infantry)) {
				continue;
			}
			bool const bridge = (where->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
			ObjectClass * object = bridge ? where->AltObject : where->FirstObject;
			while (object != nullptr) {
				ObjectClass * const next = object->NextObject;
				if (object->WhatAmI() == AbstractType::Infantry) {
					TechnoClass * const techno = static_cast<TechnoClass *>(object);
					InfantryTypeClass const * const type = static_cast<InfantryTypeClass const *>(techno->GetTechnoType());
					bool const spared = !House_Allowed(houses, super->Owner, techno->Owner)
						|| (keys.IgnoreCyborg && type->Cyborg) || (keys.IgnoreNotHuman && type->NotHuman);
					if (!spared) {
						// Mutate.KillNatural=: a Natural=yes one just killed
						// (modelled: by C4Warhead).
						bool const natural = keys.KillNatural && type->Natural;
						WarheadTypeClass * const hit = natural ? rules->C4Warhead : warhead;
						int damage = type->Strength;
						bool ignore = true;
						// Gamma 5 (0.5): SW.Damage= through the armour and
						// immunities (a Natural=yes one still killed).
						if (Gamma_Series() >= 5 && !natural) {
							damage = Pick(keys.Damage, 10000);
							ignore = false;
						}
						object->ReceiveDamage(&damage, 0, hit, nullptr, ignore, false, super->Owner);
					}
				}
				object = next;
			}
		}
	}
	return true;
}

bool Protect(SuperClass * super, CellStruct const & cell, CoordStruct const & centre)
{
	if (!In_Series() || super == nullptr || super->Type == nullptr || super->Owner == nullptr) {
		return false;
	}
	int const kind = super->Type->Type;
	if (kind != 1 && kind != 10) {
		return false;
	}
	bool const shield = kind == 10;
	RulesClass const * const rules = RulesClass::Instance;
	KindKeys const blank{};
	KindKeys const * const found = Keys_Of(super->Type);
	KindKeys const & keys = found != nullptr ? *found : blank;
	int const duration = Pick(keys.Duration, shield ? rules->ForceShieldDuration : rules->IronCurtainDuration);
	int const outage = Pick(keys.Outage, shield ? rules->ForceShieldBlackoutDuration : 0);
	int const fade = Pick(keys.Fade, shield ? rules->ForceShieldPlayFadeSoundTime : 0);
	if (shield || keys.Fade != Unset) {
		super->SpecialSoundDuration = duration - fade;
		super->SpecialSoundLocation = centre;
	}
	if (shield && super->Type->StartSound != -1) {
		VocClass::PlayAt(super->Type->StartSound, centre, nullptr);
	}
	if (shield || outage > 0) {
		super->Owner->CreatePowerOutage(outage);
	}
	MapClass & map = MapClass::Instance;
	int const houses = shield ? Affects_Owner | Affects_Allies : Affects_Owner | Affects_Allies | Affects_Enemies;
	int const targets = shield ? Target_Buildings : 0; // 0: anything
	auto const cover = [&](TechnoClass * techno) {
		bool const foot = (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
		if (foot && techno->IsImmobilized) {
			return;
		}
		CellStruct at;
		techno->GetMapCoords(&at);
		bool const water = map.GetCellAt(at)->Land == LandType::Water;
		if (!Affects(super->Type, super->Owner, techno, water, houses, targets)) {
			return;
		}
		// Gamma 6 (Ares 0.6): the type's ForceShield.Modifier= or
		// IronCurtain.Modifier= (0% or less: none).
		int const given = Gamma6::Protect_Duration(techno, duration, shield);
		if (duration > 0 && given <= 0) {
			return;
		}
		techno->IronCurtain(given, super->Owner, shield && techno->WhatAmI() == AbstractType::Building);
	};
	int const reach = Range_Reach(super->Type);
	if (reach >= 0 || !shield) {
		// The objects of the cells covered: SW.Range=, else the nine.
		int const each = reach >= 0 ? reach : 1;
		for (int dy = -each; dy <= each; ++dy) {
			for (int dx = -each; dx <= each; ++dx) {
				CellStruct const there{static_cast<short>(cell.X + dx), static_cast<short>(cell.Y + dy)};
				if (reach >= 0 && !In_Range(super->Type, cell, there, 0.0)) {
					continue;
				}
				CellClass const * const where = map.GetCellAt(there);
				bool const bridge = (where->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
				for (ObjectClass * object = bridge ? where->AltObject : where->FirstObject; object != nullptr;
					 object = object->NextObject) {
					if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
						cover(static_cast<TechnoClass *>(object));
					}
				}
			}
		}
		return true;
	}
	// The force shield's own circle: ForceShieldRadius cells round the
	// cell's centre (not raised), as gamemd measures it; nothing for a
	// centre that is the zero coordinate or (128, 128, 0).
	CoordStruct ground;
	map.GetCellAt(cell)->GetCoords(&ground);
	if ((ground.X == 0 && ground.Y == 0 && ground.Z == 0) || (ground.X == 128 && ground.Y == 128 && ground.Z == 0)) {
		return true;
	}
	int const radius = rules->ForceShieldRadius * 256;
	for (int i = TechnoClass::Array.Count - 1; i >= 0; --i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || (techno->InLimbo && techno->WhatAmI() != AbstractType::Building)) {
			continue;
		}
		CoordStruct at;
		techno->GetCoords(&at);
		if (Math::Length(Vector3D<int>(ground.X - at.X, ground.Y - at.Y, ground.Z - at.Z)) < radius) {
			cover(techno);
		}
	}
	return true;
}

namespace {

// The keys of the chronosphere behind a warp, or null.
KindKeys const * Sphere_Keys(SuperClass const * warp)
{
	SuperWeaponTypeClass const * const sphere = Warp_Sphere(warp);
	return sphere != nullptr && sphere->Type == 3 ? Keys_Of(sphere) : nullptr;
}

} // namespace

AnimTypeClass * Chrono_Anim(SuperClass const * sphere, AnimTypeClass * anim)
{
	KindKeys const * const keys = sphere != nullptr ? Keys_Of(sphere->Type) : nullptr;
	// Gamma 6: rulesmd.ini's ChronoPlacement in series 2 to 5.
	return keys != nullptr && keys->Placement != nullptr ? keys->Placement : Gamma6::First_Anim(Gamma6::FirstChronoPlacement, anim);
}

int Chrono_Anim_Height(SuperWeaponTypeClass const * sphere, int height)
{
	KindKeys const * const keys = Keys_Of(sphere);
	return keys != nullptr ? Pick(keys->Lift, height) : height;
}

AnimTypeClass * Chrono_Blast(SuperClass const * warp, bool destination, AnimTypeClass * anim)
{
	KindKeys const * const keys = Sphere_Keys(warp);
	AnimTypeClass * const own = keys == nullptr ? nullptr : destination ? keys->BlastDest : keys->BlastSrc;
	// Gamma 6: rulesmd.ini's ChronoBlast and ChronoBlastDest in series 2
	// to 5.
	return own != nullptr ? own
		: Gamma6::First_Anim(destination ? Gamma6::FirstChronoBlastDest : Gamma6::FirstChronoBlast, anim);
}

int Chrono_Reach(SuperClass const * warp)
{
	return Sphere_Keys(warp) != nullptr ? Range_Reach(Warp_Sphere(warp)) : -1;
}

bool Chrono_Covers(SuperClass const * warp, CellStruct const & by)
{
	SuperWeaponTypeClass const * const sphere = Warp_Sphere(warp);
	return sphere != nullptr && In_Range(sphere, CellStruct{0, 0}, by, 0.0);
}

bool Chrono_Leaves(SuperClass const * warp, TechnoClass const * foot)
{
	KindKeys const * const keys = Sphere_Keys(warp);
	if (keys == nullptr || foot == nullptr) {
		return false;
	}
	if (!keys->AffectsUnwarpable && !foot->GetTechnoType()->Warpable) {
		return true;
	}
	CellStruct at;
	foot->GetMapCoords(&at);
	bool const water = MapClass::Instance.GetCellAt(at)->Land == LandType::Water;
	return !Affects(Warp_Sphere(warp), warp->Owner, foot, water, Affects_Owner | Affects_Allies | Affects_Enemies,
		Target_Infantry | Target_Units);
}

bool Chrono_Kills(SuperClass const * warp, TechnoTypeClass const * type, bool kill)
{
	KindKeys const * const keys = Sphere_Keys(warp);
	if (keys == nullptr || type == nullptr) {
		return kill;
	}
	return (keys->KillOrganic && kill) || (keys->KillTeleporters && type->Teleporter);
}

bool Chrono_Curtained(SuperClass const * warp, bool curtained)
{
	KindKeys const * const keys = Sphere_Keys(warp);
	return keys != nullptr && keys->AffectsIronCurtain ? false : curtained;
}

namespace {

std::vector<BuildingClass *> Shifting; // the buildings the walk met, in order

CellStruct Cell_Of(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X >> 8), static_cast<short>(coords.Y >> 8)};
}

CoordStruct Centre_Of(CellStruct const & cell)
{
	return CoordStruct{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
}

// One building to its place; true when it moved.
bool Shift_Building(SuperClass * warp, BuildingClass * building, CellStruct const & delta, bool vehicle, bool blow)
{
	BuildingTypeClass * const type = building->Type;
	CellStruct const from = Cell_Of(building->Location);
	CellStruct const to{static_cast<short>(from.X + delta.X), static_cast<short>(from.Y + delta.Y)};
	DirType const facing = static_cast<DirType>(building->PrimaryFacing.Current().Raw >> 8);
	if (!building->Limbo()) {
		return false;
	}
	CellStruct place = to;
	bool found = type->CanPlaceHere(&place, building->Owner);
	for (int ring = 1; !found && vehicle && ring <= Chrono_Search_Rings; ++ring) {
		for (int dy = -ring; dy <= ring && !found; ++dy) {
			for (int dx = -ring; dx <= ring && !found; ++dx) {
				if (std::abs(dx) != ring && std::abs(dy) != ring) {
					continue;
				}
				place = CellStruct{static_cast<short>(to.X + dx), static_cast<short>(to.Y + dy)};
				found = type->CanPlaceHere(&place, building->Owner);
			}
		}
	}
	if (found && building->Unlimbo(Centre_Of(place), facing)) {
		return true;
	}
	// Back where it stood (free: the building itself was there).
	if (!building->Unlimbo(Centre_Of(from), facing)) {
		building->UnInit();
		return false;
	}
	if (blow) {
		int damage = type->Strength;
		building->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, nullptr, true, false, warp->Owner);
	}
	return false;
}

} // namespace

int Chrono_Building_Mode(SuperClass const * warp, BuildingClass const * building)
{
	KindKeys const * const keys = Sphere_Keys(warp);
	if (keys == nullptr || building == nullptr || building->WhatAmI() != AbstractType::Building || !building->IsAlive
		|| building->InLimbo || building->Type == nullptr) {
		return 0;
	}
	TechnoTypeClass const * const type = building->Type;
	if (!Chrono_Allowed(type) || (!keys->AffectsUnwarpable && !type->Warpable)
		|| (!keys->AffectsIronCurtain && building->IsIronCurtained())) {
		return 0;
	}
	Mission const mission = building->GetCurrentMission();
	if (mission == Mission::Construction || mission == Mission::Selling) {
		return 0;
	}
	SuperWeaponTypeClass const * const sphere = Warp_Sphere(warp);
	if (!House_Allowed(House_Mask(sphere, Affects_Owner | Affects_Allies | Affects_Enemies), warp->Owner,
		building->Owner)) {
		return 0;
	}
	if (keys->AffectsUndeployable && type->UndeploysInto != nullptr) {
		return 2;
	}
	bool const vehicle = keys->ReconsiderBuildings && Chrono_Is_Vehicle(type);
	bool const water = MapClass::Instance.GetCellAt(Cell_Of(building->Location))->Land == LandType::Water;
	if (!Target_Allowed(Target_Mask(sphere, Target_Infantry | Target_Units), water,
		vehicle ? AbstractType::Unit : AbstractType::Building)) {
		return 0;
	}
	return vehicle ? 2 : 1;
}

void Chrono_Collect(SuperClass const * warp, ObjectClass * object)
{
	if (object == nullptr || object->WhatAmI() != AbstractType::Building || Sphere_Keys(warp) == nullptr) {
		return;
	}
	BuildingClass * const building = static_cast<BuildingClass *>(object);
	if (std::find(Shifting.begin(), Shifting.end(), building) == Shifting.end()
		&& Chrono_Building_Mode(warp, building) != 0) {
		Shifting.push_back(building);
	}
}

void Chrono_Shift_Buildings(SuperClass * warp, CellStruct const & cell)
{
	std::vector<BuildingClass *> buildings;
	buildings.swap(Shifting);
	KindKeys const * const keys = Sphere_Keys(warp);
	if (keys == nullptr) {
		return;
	}
	CellStruct const delta{static_cast<short>(cell.X - warp->ChronoMapCoords.X),
		static_cast<short>(cell.Y - warp->ChronoMapCoords.Y)};
	for (BuildingClass * const building : buildings) {
		// Asked again: what the walk did may have changed the answer.
		int const mode = Chrono_Building_Mode(warp, building);
		if (mode != 0) {
			// Gamma 12 (Ares 3.0): Chronosphere.KillCargo=.
			Gamma12::Kill_Cargo(warp, building);
			Shift_Building(warp, building, delta, mode == 2, keys->BlowUnplaceable);
		}
	}
}

bool Own_Anim(SuperWeaponTypeClass const * type)
{
	return In_Series() && type != nullptr && Animating(type->Type)
		&& (Gamma1::Anim_Keys_Given(type) || Visibility_Given(type));
}

AnimTypeClass * Type_Anim(SuperClass const * super, AnimTypeClass * given, bool heightGiven, int & height)
{
	if (super == nullptr) {
		return given;
	}
	if (In_Series() && super->Type != nullptr && super->Type->Type == 3) {
		return nullptr; // the chronosphere's first click places its own (Chrono_Anim)
	}
	if (!Own_Anim(super->Type)) {
		return given;
	}
	if (!heightGiven) {
		height = 5;
	}
	if (given != nullptr) {
		return given;
	}
	RulesClass const * const rules = RulesClass::Instance;
	// Gamma 6: rulesmd.ini's in series 1 to 5.
	switch (super->Type->Type) {
	case 1:
		return Gamma6::First_Anim(Gamma6::FirstCurtainAnim, rules->IronCurtainInvokeAnim);
	case 9:
		return Gamma6::First_Anim(Gamma6::FirstIonBlast, rules->IonBlast);
	default:
		return Gamma6::First_Anim(Gamma6::FirstShieldAnim, rules->ForceShieldInvokeAnim);
	}
}

void Reset_Super_Kinds()
{
	Keys.clear();
	Shifting.clear();
}

} // namespace Gamma2
} // namespace Library
