#include "library/alpha4.h"

#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

// Not game functions: library Alpha 4's per-weapon radiation (alpha4.h).

namespace Library {
namespace Alpha4 {

namespace {

bool In_Series()
{
	return Alpha_Series() >= 4;
}

// The radiation keys of [Radiation], in its order.
enum Key
{
	DurationMultipleKey,
	ApplicationDelayKey,
	LevelMaxKey,
	LevelDelayKey,
	LightDelayKey,
	LevelFactorKey,
	LightFactorKey,
	TintFactorKey,
	ColorKey,
	SiteWarheadKey,
	KeyCount,
};

// A site's radiation values (the rules' fields of the same names).
struct Radiation
{
	int DurationMultiple = 0;
	int ApplicationDelay = 0;
	int LevelMax = 0;
	int LevelDelay = 0;
	int LightDelay = 0;
	double LevelFactor = 0.0;
	double LightFactor = 0.0;
	double TintFactor = 0.0;
	ColorStruct Color{};
	WarheadTypeClass * SiteWarhead = nullptr;
};

// A weapon's 1.07 radiation keys, by its ID: the values given (Given) and
// UseRadColor.
struct WeaponKeys
{
	char ID[0x18 + 1] = "";
	bool Given[KeyCount] = {};
	Radiation Values;
	bool UseRadColor = false;
};
DynamicVectorClass<WeaponKeys *> Weapons;

// A site that radiation of a kind made, and the kind.
struct SiteKind
{
	RadSiteClass const * Site = nullptr;
	WeaponKeys const * Keys = nullptr;
};
DynamicVectorClass<SiteKind *> Sites;

// Enter_Rad_Site's nesting, and the rules' own values while a kind's are
// in their place.
int Depth = 0;
bool Swapped = false;
Radiation Saved;

WeaponKeys * Weapon_Keys_Of(char const * id)
{
	for (int index = 0; index < Weapons.Count; ++index) {
		if (std::strcmp(Weapons.Items[index]->ID, id) == 0) {
			return Weapons.Items[index];
		}
	}
	return nullptr;
}

// Whether a weapon's keys make radiation of a kind: any radiation key
// given.
bool Is_Kind(WeaponKeys const * keys)
{
	if (keys == nullptr) {
		return false;
	}
	for (int key = 0; key < KeyCount; ++key) {
		if (keys->Given[key]) {
			return true;
		}
	}
	return false;
}

// A weapon's kind in the series, null for plain radiation.
WeaponKeys const * Kind_Of(WeaponTypeClass const * weapon)
{
	if (weapon == nullptr || !In_Series()) {
		return nullptr;
	}
	WeaponKeys const * const keys = Weapon_Keys_Of(weapon->ID);
	return Is_Kind(keys) ? keys : nullptr;
}

// A site's kind in the series, null for plain radiation.
WeaponKeys const * Kind_Of(RadSiteClass const * site)
{
	if (Sites.Count == 0 || !In_Series()) {
		return nullptr;
	}
	for (int index = 0; index < Sites.Count; ++index) {
		if (Sites.Items[index]->Site == site) {
			return Sites.Items[index]->Keys;
		}
	}
	return nullptr;
}

// The rules' radiation values.
Radiation Rules_Radiation(RulesClass const & rules)
{
	Radiation values;
	values.DurationMultiple = rules.RadDurationMultiple;
	values.ApplicationDelay = rules.RadApplicationDelay;
	values.LevelMax = rules.RadLevelMax;
	values.LevelDelay = rules.RadLevelDelay;
	values.LightDelay = rules.RadLightDelay;
	values.LevelFactor = rules.RadLevelFactor;
	values.LightFactor = rules.RadLightFactor;
	values.TintFactor = rules.RadTintFactor;
	values.Color = rules.RadColor;
	values.SiteWarhead = rules.RadSiteWarhead;
	return values;
}

void Set_Rules_Radiation(RulesClass & rules, Radiation const & values)
{
	rules.RadDurationMultiple = values.DurationMultiple;
	rules.RadApplicationDelay = values.ApplicationDelay;
	rules.RadLevelMax = values.LevelMax;
	rules.RadLevelDelay = values.LevelDelay;
	rules.RadLightDelay = values.LightDelay;
	rules.RadLevelFactor = values.LevelFactor;
	rules.RadLightFactor = values.LightFactor;
	rules.RadTintFactor = values.TintFactor;
	rules.RadColor = values.Color;
	rules.RadSiteWarhead = values.SiteWarhead;
}

// A kind's values: its own where given, the rules' [Radiation] (as they
// are now) elsewhere.
Radiation Values_Of(WeaponKeys const & keys)
{
	Radiation values = Swapped ? Saved : Rules_Radiation(*RulesClass::Instance);
	Radiation const & own = keys.Values;
	if (keys.Given[DurationMultipleKey]) {
		values.DurationMultiple = own.DurationMultiple;
	}
	if (keys.Given[ApplicationDelayKey]) {
		values.ApplicationDelay = own.ApplicationDelay;
	}
	if (keys.Given[LevelMaxKey]) {
		values.LevelMax = own.LevelMax;
	}
	if (keys.Given[LevelDelayKey]) {
		values.LevelDelay = own.LevelDelay;
	}
	if (keys.Given[LightDelayKey]) {
		values.LightDelay = own.LightDelay;
	}
	if (keys.Given[LevelFactorKey]) {
		values.LevelFactor = own.LevelFactor;
	}
	if (keys.Given[LightFactorKey]) {
		values.LightFactor = own.LightFactor;
	}
	if (keys.Given[TintFactorKey]) {
		values.TintFactor = own.TintFactor;
	}
	if (keys.Given[ColorKey]) {
		values.Color = own.Color;
	}
	if (keys.Given[SiteWarheadKey]) {
		values.SiteWarhead = own.SiteWarhead;
	}
	return values;
}

// What a site of a kind left on `cell`: its share there (as gamemd's
// GetRadLevelAt gives it) less the steps of RadLevelDelay frames taken off
// since it was last set going (each a LevelSteps-th of the share; none
// with no steps).
double Left_At(RadSiteClass const & site, Radiation const & values, CellStruct const & cell)
{
	int const dx = cell.X - site.BaseCell.X;
	int const dy = cell.Y - site.BaseCell.Y;
	if (dx < -site.Spread || dx > site.Spread || dy < -site.Spread || dy > site.Spread) {
		return 0.0;
	}
	double const share = site.GetRadLevelAt(&cell);
	if (share <= 0.0 || site.LevelSteps <= 0) {
		return share > 0.0 ? share : 0.0;
	}
	int taken = values.LevelDelay > 0 ? (site.RadDuration - site.RadTimeLeft) / values.LevelDelay : 0;
	if (taken > site.LevelSteps) {
		taken = site.LevelSteps;
	}
	if (taken < 0) {
		taken = 0;
	}
	return share * static_cast<double>(site.LevelSteps - taken) / static_cast<double>(site.LevelSteps);
}

} // namespace

void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini)
{
	char const * const section = weapon->ID;
	char value[0x80];
	WeaponKeys * keys = Weapon_Keys_Of(section);
	auto const made = [&]() {
		if (keys == nullptr) {
			keys = new WeaponKeys;
			std::strncpy(keys->ID, section, sizeof(keys->ID) - 1);
			Weapons.AddItem(keys);
		}
		return keys;
	};
	auto const has = [&](char const * key) {
		return ini->ReadString(section, key, "", value, sizeof(value)) != 0;
	};
	auto const integer = [&](char const * key, Key which, int Radiation::*field) {
		if (has(key)) {
			WeaponKeys * const to = made();
			to->Given[which] = true;
			to->Values.*field = ini->ReadInteger(section, key, 0);
		}
	};
	auto const real = [&](char const * key, Key which, double Radiation::*field) {
		if (has(key)) {
			WeaponKeys * const to = made();
			to->Given[which] = true;
			to->Values.*field = ini->ReadDouble(section, key, 0.0);
		}
	};
	integer("RadDurationMultiple", DurationMultipleKey, &Radiation::DurationMultiple);
	integer("RadApplicationDelay", ApplicationDelayKey, &Radiation::ApplicationDelay);
	integer("RadLevelMax", LevelMaxKey, &Radiation::LevelMax);
	integer("RadLevelDelay", LevelDelayKey, &Radiation::LevelDelay);
	integer("RadLightDelay", LightDelayKey, &Radiation::LightDelay);
	real("RadLevelFactor", LevelFactorKey, &Radiation::LevelFactor);
	real("RadLightFactor", LightFactorKey, &Radiation::LightFactor);
	real("RadTintFactor", TintFactorKey, &Radiation::TintFactor);
	if (has("RadColor")) {
		// Three numbers as the rules' Read3Bytes takes them (missing ones 0).
		int red = 0;
		int green = 0;
		int blue = 0;
		std::sscanf(value, "%d,%d,%d", &red, &green, &blue);
		WeaponKeys * const to = made();
		to->Given[ColorKey] = true;
		to->Values.Color.R = static_cast<unsigned char>(red);
		to->Values.Color.G = static_cast<unsigned char>(green);
		to->Values.Color.B = static_cast<unsigned char>(blue);
	}
	if (has("RadSiteWarhead")) {
		WeaponKeys * const to = made();
		to->Given[SiteWarheadKey] = true;
		to->Values.SiteWarhead = WarheadTypeClass::FindOrAllocate(value);
	}
	// Renamed IsCustomColor in 1.08 (Alpha 5).
	char const * const colorKey = Alpha5::Renamed() ? "IsCustomColor" : "UseRadColor";
	if (has(colorKey)) {
		made()->UseRadColor = ini->ReadBool(section, colorKey, false);
	}
}

bool Apply_Radiation(CellStruct const & cell, int spread, WeaponTypeClass const * weapon)
{
	if (weapon == nullptr || !In_Series()) {
		return false;
	}
	WeaponKeys const * const kind = Kind_Of(weapon);
	CellClass * const where = MapClass::Instance.GetCellAt(cell);
	RadSiteClass * const held = where->GetRadSite();
	if (kind == nullptr && (held == nullptr || Kind_Of(held) == nullptr)) {
		return false; // gamemd's ApplyRadiationToCell
	}
	// A site of the same kind on the base cell takes the amount.
	for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
		RadSiteClass * const site = RadSiteClass::Array.Items[index];
		if (site->BaseCell.X == cell.X && site->BaseCell.Y == cell.Y && Kind_Of(site) == kind) {
			site->Add(weapon->RadLevel);
			return true;
		}
	}
	RadSiteClass * const made = GameNew<RadSiteClass>();
	if (made == nullptr) {
		return true;
	}
	if (kind != nullptr) {
		SiteKind * const entry = new SiteKind;
		entry->Site = made;
		entry->Keys = kind;
		Sites.AddItem(entry);
	}
	made->SetBaseCell(&cell);
	made->SetSpread(spread);
	made->SetRadLevel(weapon->RadLevel);
	made->Activate();
	if (held == nullptr) {
		where->SetRadSite(made);
	}
	return true;
}

void Enter_Rad_Site(RadSiteClass const * site)
{
	++Depth;
	if (Depth != 1 || RulesClass::Instance == nullptr) {
		return;
	}
	WeaponKeys const * const kind = Kind_Of(site);
	if (kind == nullptr) {
		return;
	}
	Radiation const values = Values_Of(*kind);
	Saved = Rules_Radiation(*RulesClass::Instance);
	Swapped = true;
	Set_Rules_Radiation(*RulesClass::Instance, values);
}

void Leave_Rad_Site()
{
	if (Depth > 0) {
		--Depth;
	}
	if (Depth == 0 && Swapped) {
		Swapped = false;
		Set_Rules_Radiation(*RulesClass::Instance, Saved);
	}
}

RadSiteClass * Forget_Rad_Site(RadSiteClass const * site)
{
	if (Sites.Count == 0) {
		return nullptr; // gamemd's clearing
	}
	bool ofKind = false;
	for (int index = 0; index < Sites.Count; ++index) {
		if (Sites.Items[index]->Site == site) {
			delete Sites.Items[index];
			Sites.RemoveItem(index);
			ofKind = true;
			break;
		}
	}
	RadSiteClass * const held = MapClass::Instance.GetCellAt(site->BaseCell)->GetRadSite();
	if (held != nullptr && held != site) {
		// The cell keeps the other site it holds.
		return ofKind || Kind_Of(held) != nullptr ? held : nullptr;
	}
	if (held == site) {
		// Another site on the base cell (one of a kind beside a plain one,
		// or the plain one beside it) is held in its place.
		for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
			RadSiteClass * const other = RadSiteClass::Array.Items[index];
			if (other != site && other->BaseCell.X == site->BaseCell.X && other->BaseCell.Y == site->BaseCell.Y
				&& (ofKind || Kind_Of(other) != nullptr)) {
				return other;
			}
		}
	}
	return nullptr;
}

int Plain_Rad_Level(CellStruct const & cell, int level)
{
	if (Sites.Count == 0 || !In_Series()) {
		return level;
	}
	double ofKinds = 0.0;
	for (int index = 0; index < Sites.Count; ++index) {
		SiteKind const & entry = *Sites.Items[index];
		ofKinds += Left_At(*entry.Site, Values_Of(*entry.Keys), cell);
	}
	if (ofKinds <= 0.0) {
		return level;
	}
	double plain = MapClass::Instance.GetCellAt(cell)->RadLevel - ofKinds;
	if (plain < 0.0) {
		plain = 0.0;
	}
	double const cap = static_cast<double>(RulesClass::Instance->RadLevelMax);
	return FPU::Ftol(plain >= cap ? cap : plain);
}

bool Irradiate(TechnoClass * techno)
{
	if (Sites.Count == 0 || !In_Series()) {
		return false;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if ((type != nullptr && type->ImmuneToRadiation) || techno->IsInAir() || techno->InLimbo) {
		return false;
	}
	CoordStruct buffer;
	CoordStruct const * const at = techno->GetCoords(&buffer);
	CellStruct const cell{static_cast<short>(at->X / 256), static_cast<short>(at->Y / 256)};
	bool hit = false;
	for (int index = 0; index < Sites.Count; ++index) {
		WeaponKeys const * const kind = Sites.Items[index]->Keys;
		bool seen = false;
		for (int earlier = 0; earlier < index && !seen; ++earlier) {
			seen = Sites.Items[earlier]->Keys == kind;
		}
		if (seen) {
			continue;
		}
		Radiation const values = Values_Of(*kind);
		if (values.ApplicationDelay <= 0 || Unsorted::CurrentFrame % values.ApplicationDelay != 0) {
			continue;
		}
		double level = 0.0;
		for (int other = index; other < Sites.Count; ++other) {
			if (Sites.Items[other]->Keys == kind) {
				level += Left_At(*Sites.Items[other]->Site, values, cell);
			}
		}
		double const cap = static_cast<double>(values.LevelMax);
		int const amount = FPU::Ftol(level >= cap ? cap : level);
		if (amount <= 0) {
			continue;
		}
		int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(amount), values.LevelFactor));
		techno->ReceiveDamage(&damage, 0, values.SiteWarhead, nullptr, false, true, nullptr);
		hit = true;
		if (!techno->IsAlive) {
			return true;
		}
	}
	return hit;
}

bool Rad_Color(WeaponTypeClass const * weapon, ColorStruct * color)
{
	if (weapon == nullptr || !In_Series() || RulesClass::Instance == nullptr) {
		return false;
	}
	WeaponKeys const * const keys = Weapon_Keys_Of(weapon->ID);
	if (keys == nullptr || !keys->UseRadColor) {
		return false;
	}
	*color = keys->Given[ColorKey] ? keys->Values.Color : RulesClass::Instance->RadColor;
	return true;
}

char const * Rad_Site_Kind(RadSiteClass const * site)
{
	WeaponKeys const * const kind = Kind_Of(site);
	return kind != nullptr ? kind->ID : nullptr;
}

void Reset_Radiation()
{
	for (int index = 0; index < Weapons.Count; ++index) {
		delete Weapons.Items[index];
	}
	Weapons.Clear();
	for (int index = 0; index < Sites.Count; ++index) {
		delete Sites.Items[index];
	}
	Sites.Clear();
	if (Swapped && RulesClass::Instance != nullptr) {
		Set_Rules_Radiation(*RulesClass::Instance, Saved);
	}
	Swapped = false;
	Depth = 0;
}

} // namespace Alpha4
} // namespace Library
