// Library Delta 6 (Phobos 0.5): "Penetrates damage on transporter";
// delta6.h.
//
// [CombatDamage] PenetratesTransport.Level= (10): a techno type's level
// unless it sets its own. [Warhead] PenetratesTransport.Level= (0),
// PenetratesTransport.PassThrough= (1.0), .FatalRate= (0.0),
// .DamageMultiplier= (1.0), .DamageAll= (no), .CleanSound= (none).
// [TechnoType] PenetratesTransport.Level= ([CombatDamage]'s),
// .PassThroughMultiplier=, .FatalRateMultiplier=, .DamageMultiplier=
// (1.0).
//
// A hit that hurts a transport and leaves it alive (TechnoClass::
// ReceiveDamage, after the transport's own damage) goes on into it when
// the warhead's level is above the transport type's, with the chance
// PassThrough times the transport's PassThroughMultiplier. Then one
// passenger picked at random (DamageAll: every one) of those whose type's
// level is below the warhead's is killed outright with the chance
// FatalRate times the transport's FatalRateMultiplier, else takes the
// damage as it came times the warhead's and the transport's
// DamageMultiplier, against its own armour (Verses) at the hit's distance.
// A passenger brought to 0 dies as killed by the attacker, its own
// passengers with it. CleanSound plays at the transport when the hit
// left it empty.
// Modelled: the rolls are the scenario's (synced); a transport the hit
// killed is left to gamemd (its passengers die with it or get out); a
// heal is not passed on; the passenger's house armour and veterancy are
// not asked; a killed gunner hands the gun to the one aboard longest.

#include "library/delta6.h"

#include "audio/vocclass.h"
#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <initializer_list>
#include <optional>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

struct Warhead_Keys
{
	int Level = 0;
	double PassThrough = 1.0;
	double FatalRate = 0.0;
	double DamageMultiplier = 1.0;
	bool DamageAll = false;
	int CleanSound = -1;
};

struct Techno_Keys
{
	std::optional<int> Level;
	double PassThroughMultiplier = 1.0;
	double FatalRateMultiplier = 1.0;
	double DamageMultiplier = 1.0;
};

int globalLevel = 10;
std::unordered_map<WarheadTypeClass const *, Warhead_Keys> warheads;
std::unordered_map<TechnoTypeClass const *, Techno_Keys> technos;

char const * const Prefix = "PenetratesTransport.";

bool Any_Key(INIClass * ini, char const * section, std::initializer_list<char const *> names)
{
	char key[0x40];
	for (char const * name : names) {
		std::snprintf(key, sizeof(key), "%s%s", Prefix, name);
		if (ini->Exists(section, key)) {
			return true;
		}
	}
	return false;
}

char const * Key(char const * name)
{
	static char key[0x40];
	std::snprintf(key, sizeof(key), "%s%s", Prefix, name);
	return key;
}

int Level_Of(TechnoTypeClass const * type)
{
	auto const found = technos.find(type);
	return found != technos.end() && found->second.Level.has_value() ? *found->second.Level : globalLevel;
}

Techno_Keys const & Techno_Of(TechnoTypeClass const * type)
{
	static Techno_Keys const plain;
	auto const found = technos.find(type);
	return found != technos.end() ? found->second : plain;
}

bool Is_Foot(ObjectClass const * object)
{
	return object != nullptr && (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

// The passengers along the chain while they are feet (as gamemd walks it).
std::vector<FootClass *> Passengers_Of(TechnoClass const * transport)
{
	std::vector<FootClass *> list;
	FootClass * passenger = transport->Passengers.FirstPassenger;
	while (passenger != nullptr) {
		list.push_back(passenger);
		ObjectClass * const next = passenger->NextObject;
		passenger = Is_Foot(next) ? static_cast<FootClass *>(next) : nullptr;
	}
	return list;
}

bool Roll(double chance)
{
	if (chance >= 1.0) {
		return true;
	}
	return chance > 0.0 && ScenarioClass::Instance->Random.RandomRanged(0, 9999) < static_cast<int>(chance * 10000.0);
}

// Out of the transport for good, as KillPassengers takes each one: its
// team left, off the chain (a Gunner transport's gun handed on), its own
// passengers killed, its destruction registered, gone.
void Kill_Passenger(TechnoClass * transport, FootClass * victim, TechnoClass * killer)
{
	if (victim->Team != nullptr) {
		victim->Team->LiberateMember(victim, -1, false);
	}
	std::vector<FootClass *> const before = Passengers_Of(transport);
	bool const gunner = !before.empty() && before.back() == victim; // aboard longest
	transport->Passengers.RemovePassenger(victim);
	victim->NextObject = nullptr;
	if (Is_Foot(transport) && transport->GetTechnoType()->Gunner) {
		FootClass * const carrier = static_cast<FootClass *>(transport);
		if (transport->Passengers.NumPassengers == 0) {
			carrier->RemoveGunner(victim);
		} else if (gunner) {
			carrier->RemoveGunner(victim);
			std::vector<FootClass *> const after = Passengers_Of(transport);
			if (!after.empty()) {
				carrier->ReceiveGunner(after.back());
			}
		}
	}
	victim->KillPassengers(killer);
	victim->RegisterDestruction(killer);
	victim->UnInit();
}

} // namespace

void Read_Penetrate_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	globalLevel = ini->ReadInteger("CombatDamage", Key("Level"), globalLevel);
}

void Read_Penetrate_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (warheads.count(warhead) == 0
		&& !Any_Key(ini, section, {"Level", "PassThrough", "FatalRate", "DamageMultiplier", "DamageAll", "CleanSound"})) {
		return;
	}
	Warhead_Keys & keys = warheads[warhead];
	keys.Level = ini->ReadInteger(section, Key("Level"), keys.Level);
	keys.PassThrough = ini->ReadDouble(section, Key("PassThrough"), keys.PassThrough);
	keys.FatalRate = ini->ReadDouble(section, Key("FatalRate"), keys.FatalRate);
	keys.DamageMultiplier = ini->ReadDouble(section, Key("DamageMultiplier"), keys.DamageMultiplier);
	keys.DamageAll = ini->ReadBool(section, Key("DamageAll"), keys.DamageAll);
	char value[0x80];
	if (ini->ReadString(section, Key("CleanSound"), "", value, sizeof(value)) > 0) {
		keys.CleanSound = VocClass::FindIndex(value);
	}
}

void Read_Penetrate_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (technos.count(type) == 0
		&& !Any_Key(ini, section, {"Level", "PassThroughMultiplier", "FatalRateMultiplier", "DamageMultiplier"})) {
		return;
	}
	Techno_Keys & keys = technos[type];
	if (ini->Exists(section, Key("Level"))) {
		keys.Level = ini->ReadInteger(section, Key("Level"), keys.Level.value_or(globalLevel));
	}
	keys.PassThroughMultiplier = ini->ReadDouble(section, Key("PassThroughMultiplier"), keys.PassThroughMultiplier);
	keys.FatalRateMultiplier = ini->ReadDouble(section, Key("FatalRateMultiplier"), keys.FatalRateMultiplier);
	keys.DamageMultiplier = ini->ReadDouble(section, Key("DamageMultiplier"), keys.DamageMultiplier);
}

void Penetrate_Transport(TechnoClass * transport, int damage, int distance, WarheadTypeClass const * warhead,
	ObjectClass * attacker, DamageState result)
{
	if (warheads.empty() || !In_Series() || transport == nullptr || warhead == nullptr || damage <= 0
		|| result == DamageState::Unaffected || result == DamageState::NowDead || result == DamageState::PostMortem
		|| !transport->IsAlive || transport->Passengers.FirstPassenger == nullptr || ScenarioClass::Instance == nullptr) {
		return;
	}
	auto const found = warheads.find(warhead);
	if (found == warheads.end()) {
		return;
	}
	Warhead_Keys const & keys = found->second;
	TechnoTypeClass const * const type = transport->GetTechnoType();
	if (keys.Level <= Level_Of(type)) {
		return;
	}
	Techno_Keys const & carrier = Techno_Of(type);
	if (!Roll(FPU::Chop_Multiply(keys.PassThrough, carrier.PassThroughMultiplier))) {
		return;
	}
	std::vector<FootClass *> victims;
	for (FootClass * passenger : Passengers_Of(transport)) {
		if (keys.Level > Level_Of(passenger->GetTechnoType())) {
			victims.push_back(passenger);
		}
	}
	if (victims.empty()) {
		return;
	}
	if (!keys.DamageAll) {
		int const pick = ScenarioClass::Instance->Random.RandomRanged(0, static_cast<int>(victims.size()) - 1);
		victims = std::vector<FootClass *>{victims[static_cast<std::size_t>(pick)]};
	}
	TechnoClass * const killer = attacker != nullptr
			&& (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0
		? static_cast<TechnoClass *>(attacker)
		: nullptr;
	double const fatal = FPU::Chop_Multiply(keys.FatalRate, carrier.FatalRateMultiplier);
	double const multiplier = FPU::Chop_Multiply(keys.DamageMultiplier, carrier.DamageMultiplier);
	bool killed = false;
	for (FootClass * victim : victims) {
		if (!Roll(fatal)) {
			int amount = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), multiplier));
			amount = MapClass::GetTotalDamage(amount, warhead, victim->GetTechnoType()->Armor, distance);
			if (amount <= 0) {
				continue;
			}
			if (victim->Health > amount) {
				victim->Health -= amount;
				victim->EstimatedHealth = victim->Health;
				continue;
			}
		}
		Kill_Passenger(transport, victim, killer);
		killed = true;
	}
	if (killed && transport->Passengers.FirstPassenger == nullptr && keys.CleanSound != -1) {
		VocClass::PlayAt(keys.CleanSound, transport->Location, nullptr);
	}
}

void Reset_Penetrate()
{
	globalLevel = 10;
	warheads.clear();
	technos.clear();
}

} // namespace Delta6
} // namespace Library
