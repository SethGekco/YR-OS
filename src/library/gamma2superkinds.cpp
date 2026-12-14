// Library Gamma 2 (Ares 0.2): the superweapon kinds' own keys. Type=
// IronCurtain and Type=ForceShield (Protect.*), Type=GeneticConverter
// (Mutate.*), the per-type animation (docs/LIBRARIES.md, "Gamma 2"; see
// gamma2.h).

#include "library/gamma2.h"

#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/math.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <climits>
#include <string>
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
	bool const explode = keys.Explosion != -1 ? keys.Explosion != 0 : rules->MutateExplosion;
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
						WarheadTypeClass * const hit = keys.KillNatural && type->Natural ? rules->C4Warhead : warhead;
						int damage = type->Strength;
						object->ReceiveDamage(&damage, 0, hit, nullptr, true, false, super->Owner);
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
		techno->IronCurtain(duration, super->Owner, shield && techno->WhatAmI() == AbstractType::Building);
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

bool Own_Anim(SuperWeaponTypeClass const * type)
{
	return In_Series() && type != nullptr && Animating(type->Type)
		&& (Gamma1::Anim_Keys_Given(type) || Visibility_Given(type));
}

AnimTypeClass * Type_Anim(SuperClass const * super, AnimTypeClass * given, bool heightGiven, int & height)
{
	if (super == nullptr || !Own_Anim(super->Type)) {
		return given;
	}
	if (!heightGiven) {
		height = 5;
	}
	if (given != nullptr) {
		return given;
	}
	RulesClass const * const rules = RulesClass::Instance;
	switch (super->Type->Type) {
	case 1:
		return rules->IronCurtainInvokeAnim;
	case 9:
		return rules->IonBlast;
	default:
		return rules->ForceShieldInvokeAnim;
	}
}

void Reset_Super_Kinds()
{
	Keys.clear();
}

} // namespace Gamma2
} // namespace Library
