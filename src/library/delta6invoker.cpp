// Library Delta 6 (Phobos 0.5): a warhead that affects only its invoker;
// delta6.h.
//
// [WarheadType] AffectsInvokerOnly= (no): the warhead's damage
// (MapClass::DamageArea's damage loop) and Phobos' warhead effects (Delta
// 2's Reached) reach only the techno that fired it; with
// AffectsInvokerOnly.Reverse= (no) everything but it.
// AffectsInvokerOnly.IgnoreInvokerState= ([CombatDamage]'s, yes): whether
// the rule holds when the invoker is gone or dead (with yes the warhead
// then reaches nothing, or with Reverse everything; with no it reaches as
// it would without the key). The firer's own DamageSelf= and Phobos'
// AllowDamageOnSelf= still decide whether the blast may hurt it at all, as
// the docs' hint says, so with neither the warhead hurts nobody.
//
// Modelled: Reverse= takes effect with AffectsInvokerOnly=yes (it is that
// key's option); the invoker is the damage area's source (the bullet's
// firer), gone when it is null or no longer alive.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "types/warheadtypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool Only = false;    // AffectsInvokerOnly=
	bool Reverse = false; // AffectsInvokerOnly.Reverse=
	int IgnoreState = -1; // AffectsInvokerOnly.IgnoreInvokerState= (-1: [CombatDamage]'s)
};

std::unordered_map<WarheadTypeClass const *, Keys> warheads;
bool ignoreStateGeneral = true; // [CombatDamage] AffectsInvokerOnly.IgnoreInvokerState=

} // namespace

void Read_Invoker_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	ignoreStateGeneral = ini->ReadBool("CombatDamage", "AffectsInvokerOnly.IgnoreInvokerState", ignoreStateGeneral);
}

void Read_Invoker_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (!ini->Exists(section, "AffectsInvokerOnly") && !ini->Exists(section, "AffectsInvokerOnly.Reverse")
		&& !ini->Exists(section, "AffectsInvokerOnly.IgnoreInvokerState") && warheads.find(warhead) == warheads.end()) {
		return;
	}
	Keys & keys = warheads[warhead];
	keys.Only = ini->ReadBool(section, "AffectsInvokerOnly", keys.Only);
	keys.Reverse = ini->ReadBool(section, "AffectsInvokerOnly.Reverse", keys.Reverse);
	if (ini->Exists(section, "AffectsInvokerOnly.IgnoreInvokerState")) {
		keys.IgnoreState = ini->ReadBool(section, "AffectsInvokerOnly.IgnoreInvokerState",
			keys.IgnoreState >= 0 ? keys.IgnoreState == 1 : ignoreStateGeneral) ? 1 : 0;
	}
	if (!keys.Only) {
		warheads.erase(warhead);
	}
}

bool Invoker_Spares(WarheadTypeClass const * warhead, TechnoClass const * invoker, ObjectClass const * target)
{
	if (!In_Series() || warhead == nullptr || warheads.empty()) {
		return false;
	}
	auto const found = warheads.find(warhead);
	if (found == warheads.end()) {
		return false;
	}
	Keys const & keys = found->second;
	bool const present = invoker != nullptr && invoker->IsAlive;
	if (!present && !(keys.IgnoreState >= 0 ? keys.IgnoreState == 1 : ignoreStateGeneral)) {
		return false;
	}
	bool const itself = present && target == invoker;
	return keys.Reverse ? itself : !itself;
}

void Reset_Invoker()
{
	warheads.clear();
	ignoreStateGeneral = true;
}

} // namespace Delta6
} // namespace Library
