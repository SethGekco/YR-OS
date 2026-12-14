// Library Gamma 11 (Ares 2.0): Ion Cannon warheads (IonCannon=,
// IonCannon.Blast=, .Beam=, .Warhead=, .Damage=, .Rock=, .Ripple=, the
// renamed Ripple.Radius=), BridgeAbsoluteDestroyer=, AffectsOwner=,
// EffectsRequireDamage=, EffectsRequireVerses=, AllowZeroDamage=,
// KillDriver.RemoveVeterancy= and PreImpactAnim.Moves= (new/warheads,
// new/killingdrivers), and the techno types' ImmuneToBerserk= and
// CanBeDriven= (gamma11.h).

#include "library/gamma11.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "ionblast/ionblastclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma11 {

namespace {

struct WarheadKeys
{
	bool Ion = false;                    // IonCannon=
	bool BlastGiven = false;             // IonCannon.Blast= ([General] IonBlast)
	AnimTypeClass * Blast = nullptr;
	bool BeamGiven = false;              // IonCannon.Beam= ([General] IonBeam)
	AnimTypeClass * Beam = nullptr;
	bool WarheadGiven = false;           // IonCannon.Warhead= ([CombatDamage] IonCannonWarhead)
	WarheadTypeClass * IonWarhead = nullptr;
	bool DamageGiven = false;            // IonCannon.Damage= ([CombatDamage] IonCannonDamage)
	int Damage = 0;
	bool Rock = true;                    // IonCannon.Rock=
	int Ripple = -1;                     // IonCannon.Ripple= (-1: 79 for an Ion Cannon, else 0)
	int BridgeAbsolute = -1;             // BridgeAbsoluteDestroyer= (-1: the Ion Cannon warhead's)
	int AffectsOwner = -1;               // AffectsOwner= (-1: AffectsAllies=)
	bool RequireDamage = false;          // EffectsRequireDamage=
	bool RequireVerses = true;           // EffectsRequireVerses=
	bool AllowZero = false;              // AllowZeroDamage=
	bool RemoveVeterancy = false;        // KillDriver.RemoveVeterancy=
	bool PreImpactMoves = false;         // PreImpactAnim.Moves=
};

struct TypeKeys
{
	int Berserk = -1;     // ImmuneToBerserk= (-1 unset)
	bool Driven = true;   // CanBeDriven=
};

// A warhead's ion blast: its keys, the firer's house and the frame its
// ripple ends.
struct Blast
{
	WarheadKeys const * Keys = nullptr;
	HouseClass * House = nullptr;
	int Ripple = 0;
};

std::unordered_map<WarheadTypeClass const *, WarheadKeys> Warheads;
std::unordered_map<TechnoTypeClass const *, TypeKeys> Types;
std::unordered_map<IonBlastClass const *, Blast> Blasts;

int const MostRipple = 79; // the executable's blast ends at 0x4F frames

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (warhead == nullptr || Warheads.empty()) {
		return nullptr;
	}
	auto const found = Warheads.find(warhead);
	return found != Warheads.end() ? &found->second : nullptr;
}

TypeKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (type == nullptr || Types.empty()) {
		return nullptr;
	}
	auto const found = Types.find(type);
	return found != Types.end() ? &found->second : nullptr;
}

bool Is_None(char const * value)
{
	std::string upper(value);
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper.empty() || upper == "NONE" || upper == "<NONE>";
}

// An animation key: given (none or empty for none) or left as it was.
void Read_Anim(INIClass * ini, char const * section, char const * key, bool & given, AnimTypeClass *& anim)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x40];
	ini->ReadString(section, key, "", value, sizeof(value));
	given = true;
	anim = Is_None(value) ? nullptr : AnimTypeClass::FindOrAllocate(value);
}

int Ripple_Of(WarheadKeys const & keys)
{
	int ripple = keys.Ripple != -1 ? keys.Ripple : (keys.Ion ? MostRipple : 0);
	if (ripple < 0) {
		ripple = 0;
	}
	return ripple > MostRipple ? MostRipple : ripple;
}

// The strike of the executable's ion blast (IonBlastClass's first frame)
// with the warhead's keys: the splash on water or the blast, the beam,
// the damage on a bridge's deck and below it, and the flash.
void Strike(WarheadKeys const & keys, CoordStruct const & location, HouseClass * house)
{
	RulesClass const * const rules = RulesClass::Instance;
	AnimTypeClass * const blast = keys.BlastGiven ? keys.Blast : rules->IonBlast;
	AnimTypeClass * const beam = keys.BeamGiven ? keys.Beam : rules->IonBeam;
	WarheadTypeClass * const warhead = keys.WarheadGiven ? keys.IonWarhead : rules->IonCannonWarhead;
	int const damage = keys.DamageGiven ? keys.Damage : rules->IonCannonDamage;
	CoordStruct const raised{location.X, location.Y, location.Z + 5};
	MapClass & map = MapClass::Instance;
	CellClass const * const cell = map.GetTargetCell(Point2D{location.X, location.Y});
	if (cell->Land == LandType::Water) {
		if (rules->SplashList.Count > 0) {
			GameNew<AnimClass>(rules->SplashList.Items[rules->SplashList.Count - 1], raised, 0, 1, 0x600u, 0, false);
		}
	} else if (blast != nullptr) {
		GameNew<AnimClass>(blast, raised, 0, 1, 0x600u, 0, false);
	}
	if (beam != nullptr) {
		GameNew<AnimClass>(beam, raised, 0, 1, 0x600u, 0, false);
	}
	if (warhead == nullptr) {
		return;
	}
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		CoordStruct const deck{location.X, location.Y, location.Z + InitialValues::g_aa013c};
		MapClass::DamageArea(deck, damage, nullptr, warhead, true, house);
	}
	MapClass::DamageArea(location, damage, nullptr, warhead, true, house);
	MapClass::FlashbangWarheadAt(damage, warhead, location, false, 0);
}

Blast const * Blast_Of(IonBlastClass const * blast)
{
	if (blast == nullptr || Blasts.empty()) {
		return nullptr;
	}
	auto const found = Blasts.find(blast);
	return found != Blasts.end() ? &found->second : nullptr;
}

} // namespace

void Read_Warhead_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"IonCannon", "IonCannon.Blast", "IonCannon.Beam", "IonCannon.Warhead",
		"IonCannon.Damage", "IonCannon.Rock", "IonCannon.Ripple", "BridgeAbsoluteDestroyer", "AffectsOwner",
		"EffectsRequireDamage", "EffectsRequireVerses", "AllowZeroDamage", "KillDriver.RemoveVeterancy",
		"PreImpactAnim.Moves"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	WarheadKeys & keys = Warheads[warhead];
	keys.Ion = ini->ReadBool(section, "IonCannon", keys.Ion);
	Read_Anim(ini, section, "IonCannon.Blast", keys.BlastGiven, keys.Blast);
	Read_Anim(ini, section, "IonCannon.Beam", keys.BeamGiven, keys.Beam);
	if (ini->Exists(section, "IonCannon.Warhead")) {
		char value[0x40];
		ini->ReadString(section, "IonCannon.Warhead", "", value, sizeof(value));
		keys.WarheadGiven = true;
		keys.IonWarhead = Is_None(value) ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	}
	if (ini->Exists(section, "IonCannon.Damage")) {
		keys.DamageGiven = true;
		keys.Damage = ini->ReadInteger(section, "IonCannon.Damage", keys.Damage);
	}
	keys.Rock = ini->ReadBool(section, "IonCannon.Rock", keys.Rock);
	keys.Ripple = ini->ReadInteger(section, "IonCannon.Ripple", keys.Ripple);
	if (ini->Exists(section, "BridgeAbsoluteDestroyer")) {
		keys.BridgeAbsolute = ini->ReadBool(section, "BridgeAbsoluteDestroyer", false) ? 1 : 0;
	}
	if (ini->Exists(section, "AffectsOwner")) {
		keys.AffectsOwner = ini->ReadBool(section, "AffectsOwner", false) ? 1 : 0;
	}
	keys.RequireDamage = ini->ReadBool(section, "EffectsRequireDamage", keys.RequireDamage);
	keys.RequireVerses = ini->ReadBool(section, "EffectsRequireVerses", keys.RequireVerses);
	keys.AllowZero = ini->ReadBool(section, "AllowZeroDamage", keys.AllowZero);
	keys.RemoveVeterancy = ini->ReadBool(section, "KillDriver.RemoveVeterancy", keys.RemoveVeterancy);
	keys.PreImpactMoves = ini->ReadBool(section, "PreImpactAnim.Moves", keys.PreImpactMoves);
}

void Read_Type_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (!ini->Exists(section, "ImmuneToBerserk") && !ini->Exists(section, "CanBeDriven")) {
		return;
	}
	TypeKeys & keys = Types[type];
	if (ini->Exists(section, "ImmuneToBerserk")) {
		keys.Berserk = ini->ReadBool(section, "ImmuneToBerserk", false) ? 1 : 0;
	}
	keys.Driven = ini->ReadBool(section, "CanBeDriven", keys.Driven);
}

void Ion_Cannon(WarheadTypeClass const * warhead, CoordStruct const & coords, TechnoClass const * firer)
{
	if (!In_Series()) {
		return;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr) {
		return;
	}
	int const ripple = Ripple_Of(*keys);
	if (!keys->Ion && ripple <= 0) {
		return;
	}
	HouseClass * const house = firer != nullptr ? firer->Owner : nullptr;
	if (ripple <= 0) {
		// An Ion Cannon without a ripple strikes at once.
		Strike(*keys, coords, house);
		return;
	}
	IonBlastClass * const blast = new IonBlastClass(coords);
	blast->DisableIonBeam = keys->Ion ? 0 : 1; // without IonCannon=yes the ripple is drawn only
	Blasts[blast] = Blast{keys, house, ripple};
}

bool Ion_Strike(IonBlastClass const * blast)
{
	Blast const * const own = Blast_Of(blast);
	if (own == nullptr) {
		return false;
	}
	if (own->Keys->Ion) {
		Strike(*own->Keys, blast->Location, own->House);
	}
	return true;
}

bool Ion_Rocks(IonBlastClass const * blast)
{
	Blast const * const own = Blast_Of(blast);
	return own == nullptr || own->Keys->Rock;
}

bool Ripple_Done(IonBlastClass const * blast)
{
	Blast const * const own = Blast_Of(blast);
	return own != nullptr && blast->Lifetime >= own->Ripple;
}

void Forget_Blast(IonBlastClass const * blast)
{
	if (!Blasts.empty()) {
		Blasts.erase(blast);
	}
}

bool Bridge_Absolute(WarheadTypeClass const * warhead, bool stock)
{
	if (!In_Series()) {
		return stock;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->BridgeAbsolute != -1 ? keys->BridgeAbsolute == 1 : stock;
}

bool Affects_House(WarheadTypeClass const * warhead, HouseClass const * attacker, HouseClass const * victim)
{
	if (warhead == nullptr) {
		return false;
	}
	if (!In_Series() || attacker == nullptr || attacker != victim) {
		return warhead->AffectsAllies;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->AffectsOwner != -1 ? keys->AffectsOwner == 1 : warhead->AffectsAllies;
}

bool Affects_Allies(WarheadTypeClass const * warhead, ObjectClass const * attacker, HouseClass const * victim)
{
	HouseClass const * const house = attacker != nullptr ? static_cast<TechnoClass const *>(attacker)->Owner : nullptr;
	return Affects_House(warhead, house, victim);
}

bool Effect_Applies(WarheadTypeClass const * warhead, int damage, int armor)
{
	if (warhead == nullptr || damage < 0) {
		return false; // healing does not use them
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	bool const verses = keys != nullptr ? keys->RequireVerses : true;
	bool const dealt = keys != nullptr ? keys->RequireDamage : false;
	if (verses && Gamma1::Verse(warhead, armor) <= 0.0) {
		return false;
	}
	return !dealt || MapClass::GetTotalDamage(damage, warhead, armor, 0) >= 1;
}

bool Allow_Zero_Damage(WarheadTypeClass const * warhead)
{
	if (!In_Series()) {
		return false;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->AllowZero;
}

bool Berserk_Immune(TechnoClass const * techno, bool stock)
{
	if (!In_Series() || techno == nullptr) {
		return stock;
	}
	TypeKeys const * const keys = Keys_Of(techno->GetTechnoType());
	return keys != nullptr && keys->Berserk != -1 ? keys->Berserk == 1 : stock;
}

bool Removes_Veterancy(WarheadTypeClass const * warhead)
{
	if (!In_Series()) {
		return false;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->RemoveVeterancy;
}

bool Can_Be_Driven(TechnoClass const * vehicle)
{
	if (!In_Series() || vehicle == nullptr) {
		return true;
	}
	TypeKeys const * const keys = Keys_Of(vehicle->GetTechnoType());
	return keys == nullptr || keys->Driven;
}

void Follow_Pre_Impact(BulletClass * bullet)
{
	if (!In_Series() || bullet == nullptr || bullet->NextAnim == nullptr) {
		return;
	}
	WarheadKeys const * const keys = Keys_Of(bullet->WH);
	if (keys == nullptr || !keys->PreImpactMoves) {
		return;
	}
	CoordStruct const where = bullet->NextAnim->Location;
	if (where.X == bullet->Location.X && where.Y == bullet->Location.Y && where.Z == bullet->Location.Z) {
		return;
	}
	bullet->Location = where;
	CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	bullet->SetTarget(MapClass::Instance.GetCellAt(cell));
}

void Reset_Warheads()
{
	Warheads.clear();
	Types.clear();
	Blasts.clear();
}

} // namespace Gamma11
} // namespace Library
