// Library Delta 2 (Phobos 0.2 to 0.2.2.2): custom radiation types
// ([RadiationTypes], [Weapon] RadType=), radiation owned by the firer's
// house ([Weapon] Rad.NoOwner=), the site warhead's Affects... keys, and
// radiation that hurts buildings (RadApplicationDelay.Building=);
// delta2.h. The site machinery follows Alpha 4's per-weapon kinds
// (alpha4radiation.cpp): a site of a type or an owner is tracked, runs
// with its type's values in [Radiation]'s place, and hurts by itself.

#include "library/delta2.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/gamma1.h"
#include "library/gamma10.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "radsite/radsiteclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta2 {

namespace {

// A site's radiation values (the rules' fields of the same names).
struct Radiation
{
	int DurationMultiple = 1;
	int ApplicationDelay = 16;
	int LevelMax = 500;
	int LevelDelay = 90;
	int LightDelay = 90;
	double LevelFactor = 0.2;
	double LightFactor = 0.1;
	double TintFactor = 1.0;
	ColorStruct Color{0, 255, 0};
	WarheadTypeClass * SiteWarhead = nullptr;
};

// A [RadiationTypes] type. Modelled: a key not given takes the value the
// documentation lists (gamemd's own [Radiation] defaults).
// Delta 3 (Phobos 0.3): RadHasOwner=, RadHasInvoker=,
// RadSiteWarhead.Detonate= of a type or [Radiation].
struct RadFlags
{
	bool HasOwner = false;
	bool HasInvoker = false;
	bool Detonate = false;
};

struct RadType
{
	std::string Name;
	Radiation Values;
	int BuildingDelay = 0;
	int BuildingMax = -1; // Delta 4: RadBuildingDamageMaxCount=
	RadFlags Flags;
	bool Read = false;
};

struct WeaponRad
{
	RadType const * Type = nullptr; // null: [Radiation]
	bool NoOwner = false;
};

// A site of a type or an owner (Delta 3: or an invoker, the firer, null
// once it is gone).
struct Site
{
	RadSiteClass const * Where = nullptr;
	RadType const * Type = nullptr;
	HouseClass * Owner = nullptr;
	TechnoClass * Invoker = nullptr;
};

std::vector<std::unique_ptr<RadType>> Types;
std::unordered_map<WeaponTypeClass const *, WeaponRad> Weapons;
std::vector<Site> Sites;
int PlainBuildingDelay = 0; // [Radiation] RadApplicationDelay.Building=
int PlainBuildingMax = -1;  // Delta 4: [Radiation] RadBuildingDamageMaxCount=
RadFlags PlainFlags;        // Delta 3: [Radiation]'s own
bool UseGlobalDelay = true; // Delta 3: [Radiation] UseGlobalRadApplicationDelay=

// Delta 3 (Phobos 0.3) reads the type's owner keys; Delta 2 the weapon's
// Rad.NoOwner=.
bool Series_3()
{
	return Delta_Series() >= 3;
}

void Read_Flags(RadFlags & flags, char const * section, INIClass * ini)
{
	flags.HasOwner = ini->ReadBool(section, "RadHasOwner", flags.HasOwner);
	flags.HasInvoker = ini->ReadBool(section, "RadHasInvoker", flags.HasInvoker);
	flags.Detonate = ini->ReadBool(section, "RadSiteWarhead.Detonate", flags.Detonate);
}

// Enter_Rad_Site's nesting, and the rules' own values while a type's are
// in their place.
int Depth = 0;
bool Swapped = false;
Radiation Saved;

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

RadType * Find_Or_Make(char const * name)
{
	for (auto const & type : Types) {
		if (Platform_Stricmp(type->Name.c_str(), name) == 0) {
			return type.get();
		}
	}
	Types.push_back(std::make_unique<RadType>());
	Types.back()->Name = name;
	return Types.back().get();
}

void Read_Type(RadType & type, INIClass * ini)
{
	char const * const section = type.Name.c_str();
	Radiation & values = type.Values;
	if (values.SiteWarhead == nullptr) {
		values.SiteWarhead = WarheadTypeClass::FindOrAllocate("RadSite");
	}
	values.DurationMultiple = ini->ReadInteger(section, "RadDurationMultiple", values.DurationMultiple);
	values.ApplicationDelay = ini->ReadInteger(section, "RadApplicationDelay", values.ApplicationDelay);
	type.BuildingDelay = ini->ReadInteger(section, "RadApplicationDelay.Building", type.BuildingDelay);
	type.BuildingMax = ini->ReadInteger(section, "RadBuildingDamageMaxCount", type.BuildingMax);
	values.LevelMax = ini->ReadInteger(section, "RadLevelMax", values.LevelMax);
	values.LevelDelay = ini->ReadInteger(section, "RadLevelDelay", values.LevelDelay);
	values.LightDelay = ini->ReadInteger(section, "RadLightDelay", values.LightDelay);
	values.LevelFactor = ini->ReadDouble(section, "RadLevelFactor", values.LevelFactor);
	values.LightFactor = ini->ReadDouble(section, "RadLightFactor", values.LightFactor);
	values.TintFactor = ini->ReadDouble(section, "RadTintFactor", values.TintFactor);
	char value[0x80];
	if (ini->ReadString(section, "RadColor", "", value, sizeof(value)) > 0) {
		int red = 0;
		int green = 0;
		int blue = 0;
		std::sscanf(value, "%d,%d,%d", &red, &green, &blue);
		values.Color = ColorStruct{static_cast<unsigned char>(red), static_cast<unsigned char>(green),
			static_cast<unsigned char>(blue)};
	}
	if (ini->ReadString(section, "RadSiteWarhead", "", value, sizeof(value)) > 0) {
		values.SiteWarhead = WarheadTypeClass::FindOrAllocate(Trim(value));
	}
	if (Series_3()) {
		Read_Flags(type.Flags, section, ini);
	}
	type.Read = true;
}

Site const * Entry_Of(RadSiteClass const * site)
{
	for (Site const & entry : Sites) {
		if (entry.Where == site) {
			return &entry;
		}
	}
	return nullptr;
}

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

// A type's values; [Radiation]'s (as they are now) for none.
Radiation Values_Of(RadType const * type)
{
	if (type != nullptr) {
		return type->Values;
	}
	return Swapped ? Saved : Rules_Radiation(*RulesClass::Instance);
}

// What a site left on `cell` (Alpha 4's measure): its share there, less
// the RadLevelDelay steps taken off since it was last set going.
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

// Whether the owner's radiation spares the techno's house: an ally (the
// owner's own house included) without AffectsAllies= (AffectsOwner= for
// the owner's own, with Gamma 11), an enemy with AffectsEnemies=no (with
// Gamma 1).
bool Spared(WarheadTypeClass const * warhead, HouseClass const * owner, HouseClass const * victim)
{
	if (warhead == nullptr || owner == nullptr || victim == nullptr) {
		return false;
	}
	if (owner == victim || owner->IsAlliedWith(victim)) {
		return !Gamma11::Affects_House(warhead, owner, victim);
	}
	return Gamma1::Spares_Enemy(warhead, owner, victim);
}

bool Can_Be_Hurt(TechnoClass const * techno)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	return type != nullptr && !Gamma10::Immune(techno, Gamma10::RadImmune, type->ImmuneToRadiation)
		&& !techno->InLimbo && techno->IsAlive;
}

// The cells a techno stands on: a building's foundation, another's cell.
std::vector<CellStruct> Cells_Of(TechnoClass const * techno, bool building)
{
	std::vector<CellStruct> cells;
	if (building) {
		CellStruct origin{};
		techno->GetMapCoords(&origin);
		CellStruct const * offset = techno->GetFoundationData(false);
		for (; offset != nullptr && (offset->X != 0x7FFF || offset->Y != 0x7FFF); ++offset) {
			cells.push_back(CellStruct{static_cast<short>(origin.X + offset->X), static_cast<short>(origin.Y + offset->Y)});
		}
		if (cells.empty()) {
			cells.push_back(origin);
		}
		return cells;
	}
	CoordStruct buffer;
	CoordStruct const * const at = techno->GetCoords(&buffer);
	cells.push_back(CellStruct{static_cast<short>(at->X / 256), static_cast<short>(at->Y / 256)});
	return cells;
}

// Delta 3 RadSiteWarhead.Detonate= (Phobos 0.3; 0.3.0.1: on the object
// itself): the warhead goes off where the techno is, with its animation
// and Delta 2's keys. Modelled: as Ares' GenericWarhead, MapClass's area
// damage there (the radiation's damage, no CellSpread needed: the techno
// is the target of Delta 2's keys).
void Detonate_On(TechnoClass * techno, int damage, WarheadTypeClass * warhead, TechnoClass * attacker, HouseClass * owner)
{
	CoordStruct buffer;
	CoordStruct const where = *techno->GetCoords(&buffer);
	MapClass::DamageArea(where, damage, attacker, warhead, true, owner);
	CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
	if (AnimTypeClass * const anim = MapClass::SelectDamageAnimation(damage, warhead, land, where)) {
		new AnimClass(anim, where, 0, 1, 0x600, 0, false);
	}
	Detonated(warhead, where, attacker, techno);
}

// The hurt of each tracked type and owner (for a building only those with
// RadApplicationDelay.Building=), and for a building gamemd's sites by
// [Radiation]'s RadApplicationDelay.Building=.
bool Hurt(TechnoClass * techno, bool building)
{
	if (!Can_Be_Hurt(techno)) {
		return false;
	}
	std::vector<CellStruct> const cells = Cells_Of(techno, building);
	bool hit = false;
	int const now = Unsorted::CurrentFrame;
	for (std::size_t index = 0; index < Sites.size(); ++index) {
		RadType const * const type = Sites[index].Type;
		HouseClass * const owner = Sites[index].Owner;
		TechnoClass * const invoker = Sites[index].Invoker;
		bool seen = false;
		for (std::size_t earlier = 0; earlier < index && !seen; ++earlier) {
			seen = Sites[earlier].Type == type && Sites[earlier].Owner == owner && Sites[earlier].Invoker == invoker;
		}
		if (seen) {
			continue;
		}
		Radiation const values = Values_Of(type);
		int delay = building ? (type != nullptr ? type->BuildingDelay : PlainBuildingDelay) : values.ApplicationDelay;
		if (Series_3() && UseGlobalDelay) {
			// Delta 3 (Phobos 0.3): [Radiation]'s delays for every type.
			delay = building ? PlainBuildingDelay : Values_Of(nullptr).ApplicationDelay;
		}
		if (delay <= 0 || now % delay != 0) {
			continue;
		}
		if (building && Delta4::In_Series()) {
			// Delta 4 (Phobos 0.4): every cell of the foundation is hit by
			// each site there, a site at most RadBuildingDamageMaxCount=
			// times (negative: no limit).
			if (Spared(values.SiteWarhead, owner, techno->Owner)) {
				continue;
			}
			int const most = type != nullptr ? type->BuildingMax : PlainBuildingMax;
			TechnoClass * const source = invoker != nullptr && invoker->IsAlive ? invoker : nullptr;
			RadFlags const & marks = type != nullptr ? type->Flags : PlainFlags;
			for (std::size_t other = index; other < Sites.size(); ++other) {
				if (Sites[other].Type != type || Sites[other].Owner != owner || Sites[other].Invoker != invoker) {
					continue;
				}
				int times = 0;
				for (CellStruct const & cell : cells) {
					if (most >= 0 && times >= most) {
						break;
					}
					double const here = Left_At(*Sites[other].Where, values, cell);
					double const top = static_cast<double>(values.LevelMax);
					int const amount = FPU::Ftol(here >= top ? top : here);
					if (amount <= 0) {
						continue;
					}
					int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(amount), values.LevelFactor));
					if (marks.Detonate) {
						Detonate_On(techno, damage, values.SiteWarhead, source, owner);
					} else {
						techno->ReceiveDamage(&damage, 0, values.SiteWarhead, source, false, true, owner);
					}
					++times;
					hit = true;
					if (!techno->IsAlive) {
						return true;
					}
				}
			}
			continue;
		}
		// Modelled: a building takes the most any of its cells holds.
		double level = 0.0;
		for (CellStruct const & cell : cells) {
			double here = 0.0;
			for (std::size_t other = index; other < Sites.size(); ++other) {
				if (Sites[other].Type == type && Sites[other].Owner == owner && Sites[other].Invoker == invoker) {
					here += Left_At(*Sites[other].Where, values, cell);
				}
			}
			level = here > level ? here : level;
		}
		double const cap = static_cast<double>(values.LevelMax);
		int const amount = FPU::Ftol(level >= cap ? cap : level);
		if (amount <= 0 || Spared(values.SiteWarhead, owner, techno->Owner)) {
			continue;
		}
		int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(amount), values.LevelFactor));
		// Delta 3 (Phobos 0.3): the invoker (alive) dealt it.
		TechnoClass * const attacker = invoker != nullptr && invoker->IsAlive ? invoker : nullptr;
		RadFlags const & flags = type != nullptr ? type->Flags : PlainFlags;
		if (Series_3() && flags.Detonate) {
			Detonate_On(techno, damage, values.SiteWarhead, attacker, owner);
		} else {
			techno->ReceiveDamage(&damage, 0, values.SiteWarhead, attacker, false, true, owner);
		}
		hit = true;
		if (!techno->IsAlive) {
			return true;
		}
	}
	if (building && PlainBuildingDelay > 0 && now % PlainBuildingDelay == 0 && Delta4::In_Series()) {
		// Delta 4 (Phobos 0.4): gamemd's sites cell by cell, at most
		// [Radiation]'s RadBuildingDamageMaxCount= hits.
		int times = 0;
		for (CellStruct const & cell : cells) {
			if (PlainBuildingMax >= 0 && times >= PlainBuildingMax) {
				break;
			}
			int const here = Plain_Rad_Level(cell, MapClass::Instance.GetCellAt(cell)->GetRadLevel());
			if (here <= 0) {
				continue;
			}
			int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(here), RulesClass::Instance->RadLevelFactor));
			techno->ReceiveDamage(&damage, 0, RulesClass::Instance->RadSiteWarhead, nullptr, false, true, nullptr);
			++times;
			hit = true;
			if (!techno->IsAlive) {
				return true;
			}
		}
	} else if (building && PlainBuildingDelay > 0 && now % PlainBuildingDelay == 0) {
		int level = 0;
		for (CellStruct const & cell : cells) {
			int const here = Plain_Rad_Level(cell, MapClass::Instance.GetCellAt(cell)->GetRadLevel());
			level = here > level ? here : level;
		}
		if (level > 0) {
			int damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(level), RulesClass::Instance->RadLevelFactor));
			techno->ReceiveDamage(&damage, 0, RulesClass::Instance->RadSiteWarhead, nullptr, false, true, nullptr);
			hit = true;
		}
	}
	return hit;
}

} // namespace

void Read_Radiation_Types(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	PlainBuildingDelay = ini->ReadInteger("Radiation", "RadApplicationDelay.Building", PlainBuildingDelay);
	PlainBuildingMax = ini->ReadInteger("Radiation", "RadBuildingDamageMaxCount", PlainBuildingMax);
	if (Series_3()) {
		Read_Flags(PlainFlags, "Radiation", ini);
		UseGlobalDelay = ini->ReadBool("Radiation", "UseGlobalRadApplicationDelay", UseGlobalDelay);
	}
	int const count = ini->GetKeyCount("RadiationTypes");
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName("RadiationTypes", i);
		char value[0x80];
		if (key == nullptr || ini->ReadString("RadiationTypes", key, "", value, sizeof(value)) <= 0) {
			continue;
		}
		char * const name = Trim(value);
		if (*name != '\0' && Platform_Stricmp(name, "Radiation") != 0) {
			Read_Type(*Find_Or_Make(name), ini);
		}
	}
}

void Read_Weapon_Rad(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	if (!ini->Exists(section, "RadType") && !ini->Exists(section, "Rad.NoOwner")) {
		return;
	}
	WeaponRad & rad = Weapons[weapon];
	char value[0x80];
	if (ini->ReadString(section, "RadType", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		if (*name == '\0' || Platform_Stricmp(name, "Radiation") == 0) {
			rad.Type = nullptr;
		} else {
			RadType * const type = Find_Or_Make(name);
			// A type no list named is read with its user (a map's own).
			if (!type->Read) {
				Read_Type(*type, ini);
			}
			rad.Type = type;
		}
	}
	// Delta 3 (Phobos 0.3): Rad.NoOwner= removed (the type's RadHasOwner=).
	if (!Series_3()) {
		rad.NoOwner = ini->ReadBool(section, "Rad.NoOwner", rad.NoOwner);
	}
}

bool Apply_Radiation(CellStruct const & cell, int spread, WeaponTypeClass const * weapon, TechnoClass const * firer)
{
	if (!In_Series() || weapon == nullptr) {
		return false;
	}
	auto const found = Weapons.find(weapon);
	RadType const * const type = found != Weapons.end() ? found->second.Type : nullptr;
	bool const noOwner = found != Weapons.end() && found->second.NoOwner;
	HouseClass * owner = !noOwner && firer != nullptr ? firer->Owner : nullptr;
	TechnoClass * invoker = nullptr;
	bool detonate = false;
	if (Series_3()) {
		// Delta 3 (Phobos 0.3): an owner only with RadHasOwner= or
		// RadHasInvoker= (the firer too); 0.3.0.1: none off the map. A
		// plain site that detonates is tracked (gamemd's hurt does not).
		RadFlags const & flags = type != nullptr ? type->Flags : PlainFlags;
		owner = (flags.HasOwner || flags.HasInvoker) && firer != nullptr ? firer->Owner : nullptr;
		invoker = flags.HasInvoker ? const_cast<TechnoClass *>(firer) : nullptr;
		detonate = flags.Detonate;
		if (!MapClass::Instance.CoordinatesLegal(cell)) {
			return true;
		}
	}
	bool const tracked = type != nullptr || owner != nullptr || detonate;
	CellClass * const where = MapClass::Instance.GetCellAt(cell);
	RadSiteClass * const held = where->GetRadSite();
	if (!tracked && (held == nullptr || Entry_Of(held) == nullptr)) {
		return false; // gamemd's ApplyRadiationToCell
	}
	// A site of the same type and owner on the base cell takes the amount.
	for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
		RadSiteClass * const site = RadSiteClass::Array.Items[index];
		if (site->BaseCell.X != cell.X || site->BaseCell.Y != cell.Y) {
			continue;
		}
		Site const * const entry = Entry_Of(site);
		RadType const * const siteType = entry != nullptr ? entry->Type : nullptr;
		HouseClass const * const siteOwner = entry != nullptr ? entry->Owner : nullptr;
		TechnoClass const * const siteInvoker = entry != nullptr ? entry->Invoker : nullptr;
		if ((entry != nullptr) == tracked && siteType == type && siteOwner == owner && siteInvoker == invoker) {
			site->Add(weapon->RadLevel);
			return true;
		}
	}
	RadSiteClass * const made = GameNew<RadSiteClass>();
	if (made == nullptr) {
		return true;
	}
	if (tracked) {
		Sites.push_back(Site{made, type, owner, invoker});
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
	if (Depth != 1 || RulesClass::Instance == nullptr || Sites.empty()) {
		return;
	}
	Site const * const entry = Entry_Of(site);
	if (entry == nullptr || entry->Type == nullptr) {
		return;
	}
	Saved = Rules_Radiation(*RulesClass::Instance);
	Swapped = true;
	Set_Rules_Radiation(*RulesClass::Instance, entry->Type->Values);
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
	if (Sites.empty()) {
		return nullptr; // gamemd's clearing
	}
	bool tracked = false;
	for (auto it = Sites.begin(); it != Sites.end(); ++it) {
		if (it->Where == site) {
			Sites.erase(it);
			tracked = true;
			break;
		}
	}
	RadSiteClass * const held = MapClass::Instance.GetCellAt(site->BaseCell)->GetRadSite();
	if (held != nullptr && held != site) {
		return tracked || Entry_Of(held) != nullptr ? held : nullptr;
	}
	if (held == site) {
		for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
			RadSiteClass * const other = RadSiteClass::Array.Items[index];
			if (other != site && other->BaseCell.X == site->BaseCell.X && other->BaseCell.Y == site->BaseCell.Y
				&& (tracked || Entry_Of(other) != nullptr)) {
				return other;
			}
		}
	}
	return nullptr;
}

int Plain_Rad_Level(CellStruct const & cell, int level)
{
	if (Sites.empty() || !In_Series()) {
		return level;
	}
	double tracked = 0.0;
	for (Site const & entry : Sites) {
		tracked += Left_At(*entry.Where, Values_Of(entry.Type), cell);
	}
	if (tracked <= 0.0) {
		return level;
	}
	double plain = MapClass::Instance.GetCellAt(cell)->RadLevel - tracked;
	if (plain < 0.0) {
		plain = 0.0;
	}
	double const cap = static_cast<double>(RulesClass::Instance->RadLevelMax);
	return FPU::Ftol(plain >= cap ? cap : plain);
}

bool Irradiate(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || Sites.empty() || techno->IsInAir()) {
		return false;
	}
	return Hurt(techno, false);
}

bool Irradiate_Building(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || techno->WhatAmI() != AbstractType::Building) {
		return false;
	}
	if (Sites.empty() && PlainBuildingDelay <= 0) {
		return false;
	}
	return Hurt(techno, true);
}

HouseClass * Rad_Site_Owner(RadSiteClass const * site)
{
	Site const * const entry = In_Series() ? Entry_Of(site) : nullptr;
	return entry != nullptr ? entry->Owner : nullptr;
}

char const * Rad_Site_Type(RadSiteClass const * site)
{
	Site const * const entry = In_Series() ? Entry_Of(site) : nullptr;
	return entry != nullptr && entry->Type != nullptr ? entry->Type->Name.c_str() : nullptr;
}

void Forget_Rad_Invoker(TechnoClass const * techno)
{
	for (Site & site : Sites) {
		if (site.Invoker == techno) {
			site.Invoker = nullptr;
		}
	}
}

void Reset_Radiation()
{
	Types.clear();
	Weapons.clear();
	Sites.clear();
	PlainBuildingDelay = 0;
	PlainBuildingMax = -1;
	PlainFlags = RadFlags{};
	UseGlobalDelay = true;
	if (Swapped && RulesClass::Instance != nullptr) {
		Set_Rules_Radiation(*RulesClass::Instance, Saved);
	}
	Swapped = false;
	Depth = 0;
}

} // namespace Delta2
} // namespace Library
