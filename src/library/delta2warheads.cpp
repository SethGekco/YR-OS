// Library Delta 2 (Phobos 0.2 to 0.2.2.2): the warheads' keys
// (RemoveDisguise=, RemoveMindControl=, Crit.*, SplashList=,
// AnimList.PickRandom=, MindControl.Anim=) and ImmuneToCrit=; delta2.h.
// Delta 3 (Phobos 0.3) adds 0.3's critical hits, RemoveDisguise= on
// PermaDisguise soldiers and no sinking units as targets (by
// Delta_Series()).

#include "library/delta2.h"

#include "anim/animclass.h"
#include "bullet/bulletclass.h"
#include "animtype/animtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Library {
namespace Delta2 {

namespace {

// Crit.Affects=: Phobos' affected targets (delta2.h).

struct WarheadKeys
{
	bool RemoveDisguise = false;
	bool RemoveMindControl = false;
	double CritChance = 0.0;
	int CritExtraDamage = 0;
	unsigned CritAffects = AffectsAll;
	std::vector<AnimTypeClass *> CritAnims;
	std::vector<AnimTypeClass *> Splashes;
	bool SplashRandom = false;
	bool AnimRandom = false;
	bool ControlAnimGiven = false;
	AnimTypeClass * ControlAnim = nullptr; // given as none: no ring
	// Delta 3 (Phobos 0.3).
	bool CritPerTarget = false;               // Crit.ApplyChancePerTarget=
	WarheadTypeClass * CritWarhead = nullptr; // Crit.Warhead=
	double CritBelow = 1.0;                   // Crit.AffectBelowPercent=
	int CritAnimRandom = -1;                  // Crit.AnimList.PickRandom= (-1: AnimList.PickRandom='s)
	bool CritAnimOnTargets = false;           // Crit.AnimOnAffectedTargets=
	bool CritSuppressIntercepted = false;     // Crit.SuppressWhenIntercepted=
};

std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;
std::unordered_set<TechnoTypeClass const *> CritImmune;

// Delta 3: the bullets whose detonation made a critical hit, and their
// warheads, for Crit_Anim.
std::unordered_map<BulletClass const *, WarheadTypeClass const *> CritBullets;

// MindControl.Anim= of the warhead whose capture is under way.
bool ControlArmed = false;
AnimTypeClass * ControlAnim = nullptr;

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || Warheads.empty()) {
		return nullptr;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? &found->second : nullptr;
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

// The next comma-separated name of `cursor`, trimmed; null at the end.
char * Next_Name(char *& cursor)
{
	if (cursor == nullptr) {
		return nullptr;
	}
	char * const start = cursor;
	char * const comma = std::strchr(cursor, ',');
	if (comma != nullptr) {
		*comma = '\0';
		cursor = comma + 1;
	} else {
		cursor = nullptr;
	}
	return Trim(start);
}

bool Is_None(char const * name)
{
	return *name == '\0' || Platform_Stricmp(name, "none") == 0;
}

// A list of animations, the names that make none passed over (as gamemd's
// AnimList=).
void Read_Anims(char * value, std::vector<AnimTypeClass *> & list)
{
	list.clear();
	char * cursor = value;
	while (char * const name = Next_Name(cursor)) {
		if (Is_None(name)) {
			continue;
		}
		AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(name);
		if (type != nullptr) {
			list.push_back(type);
		}
	}
}

} // namespace

unsigned Read_Affects(char * value)
{
	static struct {
		char const * Name;
		unsigned Bits;
	} const names[] = {
		{"none", 0u}, {"land", AffectsLand}, {"water", AffectsWater}, {"empty", AffectsEmpty},
		{"infantry", AffectsInfantry}, {"units", AffectsUnits}, {"buildings", AffectsBuildings}, {"all", AffectsAll},
	};
	unsigned bits = 0;
	char * cursor = value;
	while (char * const name = Next_Name(cursor)) {
		for (auto const & entry : names) {
			if (Platform_Stricmp(name, entry.Name) == 0) {
				bits |= entry.Bits;
			}
		}
	}
	return bits;
}

namespace {

unsigned Kind_Of(TechnoClass const * techno)
{
	switch (techno->WhatAmI()) {
	case AbstractType::Infantry:
		return AffectsInfantry;
	case AbstractType::Unit:
	case AbstractType::Aircraft:
		return AffectsUnits;
	case AbstractType::Building:
		// Delta 4 (Phobos 0.4): one considered a vehicle is a unit.
		return Delta4::Target_Vehicle(techno) ? AffectsUnits : AffectsBuildings;
	default:
		return 0;
	}
}

int Distance(CoordStruct const & centre, TechnoClass const * techno)
{
	CoordStruct at;
	techno->GetCoords(&at);
	double const dx = static_cast<double>(centre.X - at.X);
	double const dy = static_cast<double>(centre.Y - at.Y);
	double const dz = static_cast<double>(centre.Z - at.Z);
	return static_cast<int>(std::sqrt(dx * dx + dy * dy + dz * dz));
}

bool Present(TechnoClass const * techno)
{
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		if (TechnoClass::Array.Items[i] == techno) {
			return true;
		}
	}
	return false;
}

bool Hit(TechnoClass const * techno)
{
	return techno != nullptr && techno->IsAlive && techno->IsOnMap && !techno->InLimbo && techno->Health > 0
		// Delta 3 (Phobos 0.3): a sinking unit is no longer a target.
		&& !(Delta_Series() >= 3 && techno->IsSinking);
}

// Delta 3: "0.25" or "25%" (Phobos 0.3's percents or absolute).
double Read_Share(INIClass * ini, char const * section, char const * key, double fallback)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return fallback;
	}
	char * const text = Trim(value);
	std::size_t const length = std::strlen(text);
	double const number = Delta_Number(text, nullptr);
	return length > 0 && text[length - 1] == '%' ? number / 100.0 : number;
}

// A roll of `chance`, in steps of 1/10000 (modelled).
bool Roll(double chance)
{
	return chance > 0.0 && ScenarioClass::Instance->Random.RandomRanged(0, 9999) < static_cast<int>(chance * 10000.0);
}

// Delta 3: one of Crit.AnimList=, at random or by damage as gamemd picks
// from AnimList= (25 to a step; the first below 0). Delta 4: on each
// affected target not at random unless Crit.AnimList.PickRandom= says so.
AnimTypeClass * Pick_Crit_Anim(WarheadKeys const & keys, int damage, bool onTargets)
{
	int const count = static_cast<int>(keys.CritAnims.size());
	bool const random = keys.CritAnimRandom >= 0 ? keys.CritAnimRandom != 0
		: (onTargets && Delta4::In_Series() ? false : keys.AnimRandom);
	int index = 0;
	if (random) {
		index = count == 1 ? 0 : ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
	} else {
		int const step = damage < count * 25 - 1 ? damage : count * 25 - 1;
		index = step < 0 ? 0 : step / 25;
	}
	return keys.CritAnims[static_cast<std::size_t>(index)];
}

void Play_Crit_Anim(AnimTypeClass * type, CoordStruct const & at, TechnoClass const * firer)
{
	AnimClass * const anim = GameNew<AnimClass>(type, at, 0, 1, 0x600u, 0, false);
	if (firer != nullptr) {
		Delta3::Own_Anim(anim, firer->Owner);
	}
}

// The picked one, or (Delta 4 Crit.AnimList.CreateAll=) every one.
void Play_Crit_Anims(WarheadKeys const & keys, WarheadTypeClass const * warhead, CoordStruct const & at,
	TechnoClass const * firer, bool onTargets)
{
	if (Delta4::Crit_Creates_All(warhead, onTargets)) {
		for (AnimTypeClass * const type : keys.CritAnims) {
			Play_Crit_Anim(type, at, firer);
		}
		return;
	}
	Play_Crit_Anim(Pick_Crit_Anim(keys, keys.CritExtraDamage, onTargets), at, firer);
}

// Whether Crit_Anim's last answer was a critical hit's animation.
bool lastPickCrit = false;

// The technos the keys reach (`firer` for Delta 6's AffectsInvokerOnly=).
// Modelled: those within CellSpread= of the detonation; with no spread the
// target when it is a techno (from Delta 4 within a cell of the
// detonation).
std::vector<TechnoClass *> Reached(WarheadTypeClass const * warhead, CoordStruct const & coords, AbstractClass * target,
	TechnoClass const * firer)
{
	std::vector<TechnoClass *> reached;
	int const reach = static_cast<int>(warhead->CellSpread * 256.0f);
	if (reach <= 0) {
		if (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			TechnoClass * const techno = static_cast<TechnoClass *>(target);
			// Delta 4 (Phobos 0.4): not when it went off far from the
			// target. Modelled: more than a cell (256 leptons) from it, from
			// every foundation cell of a building.
			// Delta 6 (Phobos 0.5): AffectsAir=, AffectsGround=.
			if (Hit(techno) && (Delta_Series() < 4 || Delta4::Spread_Reaches(techno, coords, 256))
				&& !Delta6::Spread_Spares(warhead, techno) && !Delta6::Invoker_Spares(warhead, firer, techno)) {
				reached.push_back(techno);
			}
		}
		return reached;
	}
	bool const flat = Delta6::Spread_Flat(warhead);
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		// Delta 6 (Phobos 0.5) CellSpread.Cylinder=: measured at the
		// techno's own height (across the ground only).
		CoordStruct centre = coords;
		if (flat) {
			CoordStruct at;
			techno->GetCoords(&at);
			centre.Z = at.Z;
		}
		// Delta 4 (Phobos 0.4): a building through any foundation cell.
		// Delta 6 (Phobos 0.5): AffectsAir=, AffectsGround=, AffectsInvokerOnly=.
		if (Hit(techno) && (Distance(centre, techno) <= reach || Delta4::Spread_Reaches(techno, centre, reach))
			&& !Delta6::Spread_Spares(warhead, techno) && !Delta6::Invoker_Spares(warhead, firer, techno)) {
			reached.push_back(techno);
		}
	}
	return reached;
}

// Delta 3 (Phobos 0.3): RemoveDisguise=, RemoveMindControl= and 0.3's
// critical hit on one techno the effects reach (Detonated_3, Damage_Effects);
// whether it was a critical hit. `perTarget` rolls its own chance, else
// `rolled` is the detonation's roll.
bool Effects_On_3(WarheadKeys const & keys, WarheadTypeClass * warhead, TechnoClass * techno, TechnoClass * firer,
	HouseClass const * house, double chance, bool crits, bool perTarget, bool rolled)
{
	// Delta 4 (Phobos 0.4): only through a non-zero Verses=.
	if (!Delta4::Effects_Reach(warhead, techno)) {
		return false;
	}
	if (keys.RemoveDisguise && techno->IsDisguised()) {
		techno->ClearDisguise();
		// A PermaDisguise soldier's ClearDisguise puts the side's
		// disguise back on; 0.3 takes it off all the same.
		techno->Disguised = false;
		// Delta 4 (Phobos 0.4): a vehicle's kept off.
		Delta4::Disguise_Removed(techno);
	}
	if (keys.RemoveMindControl && techno->MindControlledBy != nullptr
		&& techno->MindControlledBy->CaptureManager != nullptr) {
		// Delta 6 RemoveMindControl.Silent= (Phobos 0.5).
		Delta6::Free_Controlled(techno, warhead, false);
	}
	if (!crits || (keys.CritAffects & Kind_Of(techno)) == 0 || CritImmune.count(techno->GetTechnoType()) != 0) {
		return false;
	}
	// Delta 4 (Phobos 0.4): Crit.AffectsHouses=, a shield's ImmuneToCrit=.
	if (!Delta4::Crit_House_Affected(warhead, house, techno) || Delta4::Crit_Immune_Shield(techno)) {
		return false;
	}
	if (keys.CritBelow < 1.0 && techno->GetHealthPercentage() > keys.CritBelow) {
		return false;
	}
	if (perTarget ? !Roll(chance) : !rolled) {
		return false;
	}
	if (keys.CritAnimOnTargets && !keys.CritAnims.empty()) {
		CoordStruct at;
		techno->GetCoords(&at);
		Play_Crit_Anims(keys, warhead, at, firer, true);
	}
	if (keys.CritWarhead != nullptr) {
		// Delta 4: Crit.Warhead.FullDetonation= (yes by default).
		if (!Delta4::Crit_Full_Detonation(warhead, keys.CritWarhead, keys.CritExtraDamage, techno, firer)) {
			Delta3::Detonate_On(keys.CritWarhead, keys.CritExtraDamage, techno, firer);
		}
	} else if (keys.CritExtraDamage != 0) {
		int damage = keys.CritExtraDamage;
		techno->ReceiveDamage(&damage, 0, warhead, firer, false, false, firer != nullptr ? firer->Owner : nullptr);
	}
	return true;
}

// Delta 3 (Phobos 0.3): Detonated's work with 0.3's critical hits.
void Detonated_3(WarheadKeys const & keys, WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * firer,
	AbstractClass * target, BulletClass const * bullet)
{
	// Delta 4 (Phobos 0.4): the firer's attached Crit.Multiplier= and
	// Crit.ExtraChance=.
	double const chance = Delta4::Attached_Crit(firer, warhead, keys.CritChance);
	bool const crits = chance > 0.0 && !(keys.CritSuppressIntercepted && Was_Intercepted(bullet));
	// One roll for the detonation unless each techno rolls its own.
	bool const rolled = crits && !keys.CritPerTarget && Roll(chance);
	bool any = false;
	// Delta 4 (Phobos 0.4): Crit.ActiveChanceAnims= whenever there is a chance.
	if (chance > 0.0) {
		Delta4::Active_Chance_Anim(warhead, coords, firer);
	}
	HouseClass const * const house = bullet != nullptr ? Delta3::Bullet_House(bullet)
		: (firer != nullptr ? firer->Owner : nullptr);
	std::vector<TechnoClass *> const reached = Reached(warhead, coords, target, firer);
	for (TechnoClass * const techno : reached) {
		if (!Present(techno) || !Hit(techno)) {
			continue; // gone with an earlier one's damage
		}
		if (Effects_On_3(keys, warhead, techno, firer, house, chance, crits, keys.CritPerTarget, rolled)) {
			any = true;
		}
	}
	// No animation without a critical hit (0.3's fix).
	if (any && !keys.CritAnimOnTargets && !keys.CritAnims.empty()) {
		if (bullet != nullptr) {
			CritBullets[bullet] = warhead;
		} else {
			Play_Crit_Anims(keys, warhead, coords, firer, false);
		}
	}
}

} // namespace

void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Warheads.erase(warhead);
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"RemoveDisguise", "RemoveMindControl", "Crit.Chance", "Crit.ExtraDamage",
		"Crit.Affects", "Crit.AnimList", "SplashList", "SplashList.PickRandom", "AnimList.PickRandom", "MindControl.Anim"};
	// Delta 3's (Phobos 0.3).
	static char const * const names3[] = {"Crit.ApplyChancePerTarget", "Crit.Warhead", "Crit.AffectBelowPercent",
		"Crit.AnimList.PickRandom", "Crit.AnimOnAffectedTargets", "Crit.SuppressWhenIntercepted"};
	bool const third = Delta_Series() >= 3;
	auto const given = [&](char const * name) { return ini->Exists(section, name); };
	// LIBRARY Delta6 (Phobos 0.5): two Crit keys renamed.
	if (std::none_of(std::begin(names), std::end(names), given)
		&& !(third && std::any_of(std::begin(names3), std::end(names3), given))
		&& !Delta6::Given(ini, section, "Crit.AffectsTarget") && !Delta6::Given(ini, section, "Crit.AffectsBelowPercent")) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	keys.RemoveDisguise = ini->ReadBool(section, "RemoveDisguise", keys.RemoveDisguise);
	keys.RemoveMindControl = ini->ReadBool(section, "RemoveMindControl", keys.RemoveMindControl);
	keys.CritChance = third ? Read_Share(ini, section, "Crit.Chance", keys.CritChance)
		: ini->ReadDouble(section, "Crit.Chance", keys.CritChance);
	keys.CritExtraDamage = ini->ReadInteger(section, "Crit.ExtraDamage", keys.CritExtraDamage);
	char value[512];
	if (ini->ReadString(section, Delta6::Key(ini, section, "Crit.AffectsTarget", "Crit.Affects"), "", value, sizeof(value)) > 0) {
		keys.CritAffects = Read_Affects(value);
	}
	if (ini->ReadString(section, "Crit.AnimList", "", value, sizeof(value)) > 0) {
		Read_Anims(value, keys.CritAnims);
	}
	if (ini->ReadString(section, "SplashList", "", value, sizeof(value)) > 0) {
		Read_Anims(value, keys.Splashes);
	}
	keys.SplashRandom = ini->ReadBool(section, "SplashList.PickRandom", keys.SplashRandom);
	keys.AnimRandom = ini->ReadBool(section, "AnimList.PickRandom", keys.AnimRandom);
	if (ini->ReadString(section, "MindControl.Anim", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.ControlAnimGiven = true;
		keys.ControlAnim = Is_None(name) ? nullptr : AnimTypeClass::FindOrAllocate(name);
	}
	if (!third) {
		return;
	}
	keys.CritPerTarget = ini->ReadBool(section, "Crit.ApplyChancePerTarget", keys.CritPerTarget);
	if (ini->ReadString(section, "Crit.Warhead", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.CritWarhead = Is_None(name) ? nullptr : WarheadTypeClass::FindOrAllocate(name);
	}
	keys.CritBelow = Read_Share(ini, section, Delta6::Key(ini, section, "Crit.AffectsBelowPercent", "Crit.AffectBelowPercent"),
		keys.CritBelow);
	if (ini->Exists(section, "Crit.AnimList.PickRandom")) {
		keys.CritAnimRandom = ini->ReadBool(section, "Crit.AnimList.PickRandom", keys.CritAnimRandom == 1) ? 1 : 0;
	}
	keys.CritAnimOnTargets = ini->ReadBool(section, "Crit.AnimOnAffectedTargets", keys.CritAnimOnTargets);
	keys.CritSuppressIntercepted = ini->ReadBool(section, "Crit.SuppressWhenIntercepted", keys.CritSuppressIntercepted);
}

void Read_Techno_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		CritImmune.erase(type);
	}
	if (!ini->Exists(type->ID, "ImmuneToCrit")) {
		return;
	}
	if (ini->ReadBool(type->ID, "ImmuneToCrit", CritImmune.count(type) != 0)) {
		CritImmune.insert(type);
	} else {
		CritImmune.erase(type);
	}
}

void Detonated(WarheadTypeClass * warhead, CoordStruct const & coords, TechnoClass * firer, AbstractClass * target,
	BulletClass const * bullet)
{
	if (bullet != nullptr) {
		// Delta 4: its damage area applies them no second time.
		Delta4::Effects_Applied(warhead, coords);
	}
	// Delta 6 ApplyPerTargetEffectsOnDetonate=no (Phobos 0.5): the
	// per-target ones go on each techno the warhead hurts instead
	// (Damage_Effects); ReturnWarhead= stays here.
	bool const onDamage = Delta_Series() >= 6 && Delta6::Effects_On_Damage(warhead);
	if (!onDamage && Delta_Series() >= 3 && Has_Shield_Keys(warhead)) {
		// Delta 3 shields (Phobos 0.3): Shield.AttachTypes= and the rest on
		// each techno the warhead reaches.
		for (TechnoClass * const techno : Reached(warhead, coords, target, firer)) {
			if (Present(techno) && Hit(techno)) {
				Shield_Warhead_Hit(warhead, techno);
			}
		}
	}
	if (!onDamage && Delta_Series() >= 4 && Delta4::Warhead_Converts(warhead)) {
		// Delta 4 (Phobos 0.4): ConvertN.*= on each techno the effects
		// reach, by the firer's houses.
		HouseClass const * const house = firer != nullptr ? firer->Owner : nullptr;
		for (TechnoClass * const techno : Reached(warhead, coords, target, firer)) {
			if (Present(techno) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
				Delta4::Warhead_Convert(warhead, house, techno);
			}
		}
	}
	if (!onDamage && Delta_Series() >= 4 && Delta4::Warhead_Effects(warhead)) {
		// Delta 4 (Phobos 0.4): AttachEffect.RemoveTypes= and
		// AttachEffect.AttachTypes= on each techno the effects reach.
		HouseClass * const house = bullet != nullptr ? Delta3::Bullet_House(bullet)
			: (firer != nullptr ? firer->Owner : nullptr);
		for (TechnoClass * const techno : Reached(warhead, coords, target, firer)) {
			if (Present(techno) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
				Delta4::Warhead_Effect_Hit(warhead, firer, house, techno);
			}
		}
	}
	if (!onDamage && Delta_Series() >= 6 && Delta6::Sells_Buildings(warhead)) {
		// Delta 6 (Phobos 0.5): BuildingSell= and BuildingUndeploy= on each
		// building the effects reach.
		for (TechnoClass * const techno : Reached(warhead, coords, target, firer)) {
			if (Present(techno) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
				Delta6::Building_Hit(warhead, techno);
			}
		}
	}
	if (!onDamage && Delta_Series() >= 6 && Delta6::Reverses(warhead)) {
		// Delta 6 (Phobos 0.5): ReverseEngineer= on each techno the
		// effects reach, for the attacking house.
		HouseClass * const house = bullet != nullptr ? Delta3::Bullet_House(bullet)
			: (firer != nullptr ? firer->Owner : nullptr);
		for (TechnoClass * const techno : Reached(warhead, coords, target, firer)) {
			if (Present(techno) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
				Delta6::Reverse_Hit(warhead, techno, house);
			}
		}
	}
	if (Delta_Series() >= 6 && firer != nullptr && Delta6::Returns(warhead)) {
		// Delta 6 (Phobos 0.5): ReturnWarhead= from each techno the
		// effects reach, back at the firer.
		bool const rolled = Delta6::Return_Roll(warhead);
		for (TechnoClass * const techno : Reached(warhead, coords, target, firer)) {
			if (rolled && Present(firer) && Present(techno) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
				Delta6::Return_From(warhead, techno, firer, rolled);
			}
		}
	}
	if (Delta_Series() >= 6 && Delta6::Unlimbos(warhead)) {
		// Delta 6 UnlimboDetonate= (Phobos 0.5): a LimboLaunch= firer back
		// on the map.
		Delta6::Unlimbo_Hit(warhead, coords, firer, target);
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (onDamage || keys == nullptr || (!keys->RemoveDisguise && !keys->RemoveMindControl
			&& (Delta_Series() >= 4 ? Delta4::Attached_Crit(firer, warhead, keys->CritChance) : keys->CritChance) <= 0.0)) {
		return;
	}
	if (Delta_Series() >= 3) {
		Detonated_3(*keys, warhead, coords, firer, target, bullet);
		return;
	}
	// One roll for the detonation (Phobos' later Crit.ApplyChancePerTarget
	// is off by default). Modelled: the chance in steps of 1/10000.
	bool const critical = keys->CritChance > 0.0
		&& ScenarioClass::Instance->Random.RandomRanged(0, 9999) < static_cast<int>(keys->CritChance * 10000.0);
	std::vector<TechnoClass *> const reached = Reached(warhead, coords, target, firer);
	for (TechnoClass * const techno : reached) {
		if (!Present(techno) || !Hit(techno)) {
			continue; // gone with an earlier one's damage
		}
		if (keys->RemoveDisguise && techno->IsDisguised()) {
			techno->ClearDisguise();
		}
		// Not one controlled for good (no controller).
		if (keys->RemoveMindControl && techno->MindControlledBy != nullptr
			&& techno->MindControlledBy->CaptureManager != nullptr) {
			// Delta 6 RemoveMindControl.Silent= (Phobos 0.5).
		Delta6::Free_Controlled(techno, warhead, false);
		}
		if (!critical || (keys->CritAffects & Kind_Of(techno)) == 0 || CritImmune.count(techno->GetTechnoType()) != 0) {
			continue;
		}
		if (!keys->CritAnims.empty()) {
			int const count = static_cast<int>(keys->CritAnims.size());
			int const pick = count == 1 ? 0 : ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
			CoordStruct at;
			techno->GetCoords(&at);
			GameNew<AnimClass>(keys->CritAnims[static_cast<std::size_t>(pick)], at, 0, 1, 0x600u, 0, false);
		}
		if (keys->CritExtraDamage != 0) {
			int damage = keys->CritExtraDamage;
			techno->ReceiveDamage(&damage, 0, warhead, firer, false, false, firer != nullptr ? firer->Owner : nullptr);
		}
	}
}

void Damage_Effects(WarheadTypeClass * warhead, TechnoClass * techno, TechnoClass * firer, HouseClass * house)
{
	if (warhead == nullptr || !Hit(techno)) {
		return;
	}
	if (Delta_Series() >= 3 && Has_Shield_Keys(warhead)) {
		Shield_Warhead_Hit(warhead, techno);
	}
	if (Delta_Series() >= 4 && Delta4::Warhead_Converts(warhead) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
		Delta4::Warhead_Convert(warhead, house, techno);
	}
	if (Delta_Series() >= 4 && Delta4::Warhead_Effects(warhead) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
		Delta4::Warhead_Effect_Hit(warhead, firer, house, techno);
	}
	if (Delta_Series() >= 6 && Delta6::Sells_Buildings(warhead) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
		Delta6::Building_Hit(warhead, techno);
	}
	if (Delta_Series() >= 6 && Delta6::Reverses(warhead) && Hit(techno) && Delta4::Effects_Reach(warhead, techno)) {
		Delta6::Reverse_Hit(warhead, techno, house);
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || !Hit(techno)) {
		return;
	}
	// Each techno rolls its own chance and an intercepted projectile
	// does not count (Crit.ApplyChancePerTarget=yes and
	// Crit.SuppressWhenIntercepted=no, as Phobos forces them here).
	double const chance = Delta4::Attached_Crit(firer, warhead, keys->CritChance);
	if (!keys->RemoveDisguise && !keys->RemoveMindControl && chance <= 0.0) {
		return;
	}
	CoordStruct at;
	techno->GetCoords(&at);
	// Modelled: the chance animations and a critical hit's (not on the
	// targets) where the techno was hurt, with no detonation to play at.
	if (chance > 0.0) {
		Delta4::Active_Chance_Anim(warhead, at, firer);
	}
	if (Effects_On_3(*keys, warhead, techno, firer, house, chance, chance > 0.0, true, false)
		&& !keys->CritAnimOnTargets && !keys->CritAnims.empty()) {
		Play_Crit_Anims(*keys, warhead, at, firer, false);
	}
}

AnimTypeClass * Crit_Anim(BulletClass const * bullet, AnimTypeClass * stock)
{
	lastPickCrit = false;
	if (bullet == nullptr || CritBullets.empty()) {
		return stock;
	}
	auto const found = CritBullets.find(bullet);
	if (found == CritBullets.end()) {
		return stock;
	}
	WarheadTypeClass const * const warhead = found->second;
	CritBullets.erase(found);
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->CritAnims.empty()) {
		return stock;
	}
	if (stock != nullptr) {
		bool listed = false;
		for (int i = 0; i < warhead->AnimList.Count && !listed; ++i) {
			listed = warhead->AnimList.Items[i] == stock;
		}
		if (!listed) {
			return stock; // a splash
		}
	}
	lastPickCrit = true;
	return Pick_Crit_Anim(*keys, bullet->Health, false);
}

bool Last_Pick_Was_Crit()
{
	return lastPickCrit;
}

AnimTypeClass * Splash_At(WarheadTypeClass const * warhead, int index)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || index < 0 || index >= static_cast<int>(keys->Splashes.size())) {
		return nullptr;
	}
	return keys->Splashes[static_cast<std::size_t>(index)];
}

AnimTypeClass * Crit_Anim_At(WarheadTypeClass const * warhead, int index)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || index < 0 || index >= static_cast<int>(keys->CritAnims.size())) {
		return nullptr;
	}
	return keys->CritAnims[static_cast<std::size_t>(index)];
}

void Forget_Crit(BulletClass const * bullet)
{
	if (!CritBullets.empty()) {
		CritBullets.erase(bullet);
	}
}

bool Splash(WarheadTypeClass const * warhead, int damage, AnimTypeClass *& chosen)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->Splashes.empty()) {
		return false;
	}
	int const count = static_cast<int>(keys->Splashes.size());
	int index = 0;
	if (keys->SplashRandom) {
		index = ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
	} else {
		// gamemd's choice by damage, 35 to a step; the first below 0.
		int const step = damage < count * 35 - 1 ? damage : count * 35 - 1;
		index = step < 0 ? 0 : step / 35;
	}
	chosen = keys->Splashes[static_cast<std::size_t>(index)];
	return true;
}

bool Anim_List_Random(WarheadTypeClass const * warhead)
{
	if (!In_Series()) {
		return warhead->EMEffect;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->AnimRandom;
}

bool Capture(CaptureManagerClass * manager, AbstractClass * target, WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	ControlArmed = keys != nullptr && keys->ControlAnimGiven;
	ControlAnim = ControlArmed ? keys->ControlAnim : nullptr;
	TechnoClass * const techno = target != nullptr
			&& (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(target) : nullptr;
	HouseClass * const former = techno != nullptr ? techno->Owner : nullptr;
	bool const captured = manager->CaptureUnit(target);
	if (captured) {
		// Delta 6 (Phobos 0.5): MindControl.ThreatDelay=.
		Delta6::Note_Captured(techno, warhead, former);
	}
	ControlArmed = false;
	ControlAnim = nullptr;
	return captured;
}

AnimTypeClass * Control_Anim(AnimTypeClass * fallback)
{
	return ControlArmed ? ControlAnim : fallback;
}

void Reset()
{
	Warheads.clear();
	CritImmune.clear();
	CritBullets.clear();
	ControlArmed = false;
	ControlAnim = nullptr;
}

} // namespace Delta2
} // namespace Library
