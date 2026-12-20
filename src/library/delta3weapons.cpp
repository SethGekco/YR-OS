// Library Delta 3: Phobos 0.3's weapon keys (docs/LIBRARIES.md "Delta 3"):
// CanTarget=, CanTargetHouses=, AreaFire.Target=, Burst.Delays=,
// FeedbackWeapon= and IsSingleColor=. A weapon without them, or
// Delta_Series() under 3, is gamemd's.

#include "library/delta3.h"

#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/alpha8.h"
#include "library/delta4.h"
#include "library/delta2.h"
#include "library/delta6.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta3 {

namespace {

// AreaFire.Target=: base (gamemd's cell under the firer), self, random.
enum : int { AreaBase = 0, AreaSelf = 1, AreaRandom = 2 };

struct Keys
{
	unsigned Targets = Delta2::AffectsAll; // CanTarget=
	int Houses = HousesAll;                // CanTargetHouses=
	int AreaTarget = AreaBase;             // AreaFire.Target=
	std::vector<int> BurstDelays;          // Burst.Delays= (empty: gamemd's)
	WeaponTypeClass * Feedback = nullptr;  // FeedbackWeapon=
	bool SingleColor = false;              // IsSingleColor=
};

std::unordered_map<WeaponTypeClass const *, Keys> weapons;

Keys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (!In_Series() || weapon == nullptr || weapons.empty()) {
		return nullptr;
	}
	auto const found = weapons.find(weapon);
	return found != weapons.end() ? &found->second : nullptr;
}

char * Trim(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

bool Is_Techno(AbstractClass const * target)
{
	return (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0;
}

// The techno standing in a cell: on the bridge's deck first (0.3.0.1),
// then on the ground; null for none.
TechnoClass * Techno_In(CellClass const * cell)
{
	for (ObjectClass * object : {cell->AltObject, cell->FirstObject}) {
		for (; object != nullptr; object = object->NextObject) {
			if (Is_Techno(object)) {
				return static_cast<TechnoClass *>(object);
			}
		}
	}
	return nullptr;
}

// A place's surface bit: water for a water cell without a bridge, else
// land (a bridge counts as land, 0.3.0.1).
unsigned Surface_Of(CellClass const * cell, bool onBridge)
{
	bool const bridge = onBridge || (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
	return !bridge && cell->Land == LandType::Water ? Delta2::AffectsWater : Delta2::AffectsLand;
}

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return Delta2::AffectsInfantry;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return Delta2::AffectsUnits;
	case AbstractType::Building:
		// Delta 4 (Phobos 0.4): one considered a vehicle is a unit.
		return Delta4::Target_Vehicle(techno) ? Delta2::AffectsUnits : Delta2::AffectsBuildings;
	default:
		return 0;
	}
}

// Whether a place passes a CanTarget= list: the techno's kind (or empty,
// for a place with none) must be listed; land and water, when the list
// names either, must name the place's surface.
bool Listed(unsigned targets, unsigned what, unsigned surface)
{
	unsigned const surfaces = Delta2::AffectsLand | Delta2::AffectsWater;
	if ((targets & what) == 0) {
		return false;
	}
	return (targets & surfaces) == 0 || (targets & surface) != 0;
}

bool Techno_Eligible(Keys const & keys, TechnoClass const * firer, TechnoClass const * techno)
{
	CoordStruct buffer;
	CoordStruct const & at = *techno->GetCoords(&buffer);
	CellClass const * const cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)});
	if (!Listed(keys.Targets, Kind_Of(techno), Surface_Of(cell, techno->OnBridge))) {
		return false;
	}
	return House_Affected(keys.Houses, firer->Owner, techno->Owner);
}

bool Eligible(Keys const & keys, TechnoClass const * firer, AbstractClass * target)
{
	if (Is_Techno(target)) {
		return Techno_Eligible(keys, firer, static_cast<TechnoClass const *>(target));
	}
	CoordStruct buffer;
	CoordStruct const & at = *target->GetCoords(&buffer);
	CellClass const * const cell = target->WhatAmI() == AbstractType::Cell
		? static_cast<CellClass const *>(target)
		: MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)});
	if (TechnoClass const * const techno = Techno_In(cell)) {
		return Techno_Eligible(keys, firer, techno);
	}
	return Listed(keys.Targets, Delta2::AffectsEmpty, Surface_Of(cell, false));
}

// A target an AreaFire= weapon is given is not where its shot goes
// (AreaFire.Target= picks that): only CanTarget='s own shots are held.
bool Fires_At(Keys const & keys, TechnoClass const * firer, WeaponTypeClass const * weapon, AbstractClass * target)
{
	return weapon->AreaFire || Eligible(keys, firer, target);
}

} // namespace

void Read_Weapon(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		weapons.erase(weapon);
	}
	char const * const section = weapon->ID;
	static char const * const names[] = {"CanTarget", "CanTargetHouses", "AreaFire.Target", "Burst.Delays",
		"FeedbackWeapon", "IsSingleColor"};
	if (std::none_of(std::begin(names), std::end(names), [&](char const * name) { return ini->Exists(section, name); })) {
		return;
	}
	Keys & keys = weapons[weapon];
	char value[512];
	if (ini->ReadString(section, "CanTarget", "", value, sizeof(value)) > 0) {
		keys.Targets = Delta2::Read_Affects(value);
	}
	if (ini->ReadString(section, "CanTargetHouses", "", value, sizeof(value)) > 0) {
		int const mask = House_Mask(value);
		if (mask >= 0) {
			keys.Houses = mask;
		}
	}
	if (ini->ReadString(section, "AreaFire.Target", "", value, sizeof(value)) > 0) {
		char const * const name = Trim(value);
		if (Platform_Stricmp(name, "base") == 0) {
			keys.AreaTarget = AreaBase;
		} else if (Platform_Stricmp(name, "self") == 0) {
			keys.AreaTarget = AreaSelf;
		} else if (Platform_Stricmp(name, "random") == 0) {
			keys.AreaTarget = AreaRandom;
		}
	}
	if (ini->ReadString(section, "Burst.Delays", "", value, sizeof(value)) > 0) {
		keys.BurstDelays.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			keys.BurstDelays.push_back(std::atoi(Trim(word)));
		}
	}
	if (ini->ReadString(section, "FeedbackWeapon", "", value, sizeof(value)) > 0) {
		char const * const name = Trim(value);
		keys.Feedback = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(name);
	}
	keys.SingleColor = ini->ReadBool(section, "IsSingleColor", keys.SingleColor);
}

bool Can_Target(TechnoClass const * firer, WeaponTypeClass const * weapon, AbstractClass * target)
{
	// Delta 6 CanTarget.MaxHealth=, .MinHealth= (Phobos 0.5).
	if (!Delta6::Health_Allows(weapon, target)) {
		return false;
	}
	Keys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || firer == nullptr || target == nullptr) {
		return true;
	}
	return Fires_At(*keys, firer, weapon, target);
}

int Pick_Weapon(TechnoClass const * techno, AbstractClass * target, WeaponTypeClass const * primary,
	WeaponTypeClass const * secondary)
{
	if (!In_Series() || (weapons.empty() && !Delta4::Attached_Filters_Any() && !Delta6::Health_Filters_Any())
		|| techno == nullptr || target == nullptr) {
		return -1;
	}
	// Delta 4 (Phobos 0.4): the attached effects a weapon asks for too.
	bool const first = Can_Target(techno, primary, target) && Delta4::Attached_Allows(techno, primary, target);
	bool const second = Can_Target(techno, secondary, target) && Delta4::Attached_Allows(techno, secondary, target);
	if (first == second) {
		return -1;
	}
	// NoSecondaryWeaponFallback=: the primary all the same.
	return first || No_Secondary_Fallback(techno) ? 0 : 1;
}

int Burst_Delay(TechnoClass const * techno, WeaponTypeClass const * weapon)
{
	Keys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || keys->BurstDelays.empty() || techno == nullptr
		|| techno->WhatAmI() == AbstractType::Aircraft || techno->CurrentBurstIndex <= 0) {
		return -1;
	}
	std::size_t const shot = std::min(static_cast<std::size_t>(techno->CurrentBurstIndex - 1), keys->BurstDelays.size() - 1);
	int const delay = keys->BurstDelays[shot];
	return delay >= 0 ? delay : -1;
}

bool Area_Target(TechnoClass * firer, WeaponTypeClass const * weapon, AbstractClass ** target, CoordStruct * aim)
{
	Keys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || keys->AreaTarget == AreaBase || firer == nullptr) {
		return true;
	}
	if (keys->AreaTarget == AreaSelf) {
		// The firer as any target: CanTarget=, CanTargetHouses= and its
		// warhead's Verses against it.
		WarheadTypeClass const * const warhead = weapon->Warhead;
		if (warhead == nullptr || !Techno_Eligible(*keys, firer, firer)
			|| Alpha8::Verse(warhead, Delta2::Armor_Of(firer, firer->GetTechnoType()->Armor, warhead)) == 0.0) {
			return false;
		}
		*target = firer;
		firer->GetTargetCoords(aim);
		return true;
	}
	// A cell within Range (cells), of those CanTarget= and
	// CanTargetHouses= allow; none: no shot.
	CoordStruct buffer;
	CoordStruct const & here = *firer->GetCoords(&buffer);
	CellStruct const centre{static_cast<short>(here.X / 256), static_cast<short>(here.Y / 256)};
	int const radius = std::max(0, weapon->Range / 256);
	std::vector<CellClass *> cells;
	for (int dy = -radius; dy <= radius; ++dy) {
		for (int dx = -radius; dx <= radius; ++dx) {
			if (dx * dx + dy * dy > radius * radius) {
				continue;
			}
			CellStruct const at{static_cast<short>(centre.X + dx), static_cast<short>(centre.Y + dy)};
			if (!MapClass::Instance.CoordinatesLegal(at)) {
				continue;
			}
			CellClass * const cell = MapClass::Instance.GetCellAt(at);
			if (Eligible(*keys, firer, cell)) {
				cells.push_back(cell);
			}
		}
	}
	if (cells.empty()) {
		return false;
	}
	CellClass * const cell = cells[static_cast<std::size_t>(
		ScenarioClass::Instance->Random.RandomRanged(0, static_cast<int>(cells.size()) - 1))];
	cell->GetCoords(aim);
	*target = cell;
	return true;
}

void Feedback(TechnoClass * firer, WeaponTypeClass const * weapon)
{
	Keys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || keys->Feedback == nullptr || keys->Feedback->Warhead == nullptr || firer == nullptr
		|| !firer->IsAlive) {
		return;
	}
	WeaponTypeClass * const feedback = keys->Feedback;
	TechnoClass * on = firer;
	if (firer->InOpenToppedTransport) {
		// From an open-topped transport: only a FireInTransport= feedback
		// weapon, on the transport.
		if (!feedback->FireInTransport || firer->Transporter == nullptr) {
			return;
		}
		on = firer->Transporter;
	} else if (firer->InLimbo) {
		return;
	}
	Detonate_On(feedback->Warhead, feedback->Damage, on, firer);
}

bool Single_Color(WeaponTypeClass const * weapon)
{
	Keys const * const keys = Keys_Of(weapon);
	return keys != nullptr && keys->SingleColor;
}

void Reset_Weapons()
{
	weapons.clear();
}

} // namespace Delta3
} // namespace Library
