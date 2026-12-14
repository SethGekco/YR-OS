// Not game functions: library Gamma 2 (Ares 0.2), customizable
// veterancy: [TechnoType] Experience.FromPassengers=,
// Experience.PromotePassengers=, Experience.PassengerModifier=,
// Experience.FromAirstrike=, Experience.AirstrikeModifier=,
// Experience.MindControlSelfModifier= and
// Experience.MindControlVictimModifier= (docs/LIBRARIES.md, "Gamma 2";
// see gamma2.h).
#include "library/gamma2.h"

#include "airstrike/airstrikeclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma6.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cctype>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct ExperienceKeys
{
	bool FromPassengers = true;
	bool PromotePassengers = false;
	double PassengerModifier = 1.0;
	bool FromAirstrike = false;
	double AirstrikeModifier = 1.0;
	double SelfModifier = 0.0;   // MindControlSelfModifier
	double VictimModifier = 1.0; // MindControlVictimModifier
	// Gamma 6 (Ares 0.6), on a carrier.
	double SpawnOwnerModifier = 0.0;
	double SpawnModifier = 1.0;
};

std::unordered_map<std::string, ExperienceKeys> Experience; // by the type's ID, upper case

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

ExperienceKeys const & Keys_Of(TechnoClass const * techno)
{
	static ExperienceKeys const none;
	if (techno == nullptr || Experience.empty() || techno->GetTechnoType() == nullptr) {
		return none;
	}
	auto const found = Experience.find(Upper(techno->GetTechnoType()->ID));
	return found != Experience.end() ? found->second : none;
}

bool Trainable(TechnoClass const * techno)
{
	return techno != nullptr && techno->GetTechnoType() != nullptr && techno->GetTechnoType()->Trainable;
}

// VeterancyStruct::Add's experience for a kill worth `cost`, times
// `factor`; Trainable=no earns nothing.
void Gain(TechnoClass * earner, HouseClass * victimOwner, int cost, double factor)
{
	if (!Trainable(earner) || !(factor > 0.0)) {
		return;
	}
	int const own = earner->GetTechnoType()->GetActualCost(victimOwner);
	if (factor == 1.0) {
		earner->Veterancy.Add(own, cost);
		return;
	}
	RulesClass const & rules = *RulesClass::Instance;
	double const sum = cost * factor / (own * rules.VeteranRatio) + earner->Veterancy.Veterancy;
	earner->Veterancy.Veterancy = static_cast<float>(rules.VeteranCap > sum ? sum : rules.VeteranCap);
}

// `earner`'s share; a mind-controlled one's by its
// MindControlVictimModifier=, its controller's by the controller's
// MindControlSelfModifier= (nothing for a captured ally's kill).
void Credit(TechnoClass * earner, HouseClass * victimOwner, int cost, double factor)
{
	TechnoClass * const controller = earner->MindControlledBy;
	if (controller == nullptr) {
		Gain(earner, victimOwner, cost, factor);
		return;
	}
	Gain(earner, victimOwner, cost, factor * Keys_Of(earner).VictimModifier);
	HouseClass const * const home = controller->CaptureManager != nullptr ? earner->GetOriginalOwner() : nullptr;
	if (home == nullptr || controller->Owner == nullptr || !controller->Owner->IsAlliedWith(home)) {
		Gain(controller, victimOwner, cost, factor * Keys_Of(controller).SelfModifier);
	}
}

// The unit that called the air strike `aircraft` flies in, if any.
TechnoClass * Designator_Of(TechnoClass const * aircraft)
{
	DynamicVectorClass<AirstrikeClass *> const & strikes = AirstrikeClass::Array;
	for (int i = 0; i < strikes.Count; ++i) {
		AirstrikeClass const * const strike = strikes.Items[i];
		if (strike == nullptr) {
			continue;
		}
		int count = 0;
		for (FootClass const * member = strike->FirstObject; member != nullptr && count < 101;
			 member = member->NextTeamMember, ++count) {
			if (member == aircraft) {
				return strike->Owner;
			}
		}
	}
	return nullptr;
}

} // namespace

void Read_Experience_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const keyNames[] = {"Experience.FromPassengers", "Experience.PromotePassengers",
		"Experience.PassengerModifier", "Experience.FromAirstrike", "Experience.AirstrikeModifier",
		"Experience.MindControlSelfModifier", "Experience.MindControlVictimModifier"};
	bool any = false;
	for (char const * key : keyNames) {
		any = any || ini->Exists(section, key);
	}
	bool const spawns = Gamma6::In_Series();
	if (spawns) {
		any = any || ini->Exists(section, "Experience.SpawnOwnerModifier") || ini->Exists(section, "Experience.SpawnModifier");
	}
	if (!any) {
		return;
	}
	ExperienceKeys & keys = Experience[Upper(section)];
	keys.FromPassengers = ini->ReadBool(section, "Experience.FromPassengers", keys.FromPassengers);
	keys.PromotePassengers = ini->ReadBool(section, "Experience.PromotePassengers", keys.PromotePassengers);
	keys.PassengerModifier = ini->ReadDouble(section, "Experience.PassengerModifier", keys.PassengerModifier);
	keys.FromAirstrike = ini->ReadBool(section, "Experience.FromAirstrike", keys.FromAirstrike);
	keys.AirstrikeModifier = ini->ReadDouble(section, "Experience.AirstrikeModifier", keys.AirstrikeModifier);
	keys.SelfModifier = ini->ReadDouble(section, "Experience.MindControlSelfModifier", keys.SelfModifier);
	keys.VictimModifier = ini->ReadDouble(section, "Experience.MindControlVictimModifier", keys.VictimModifier);
	if (spawns) {
		keys.SpawnOwnerModifier = ini->ReadDouble(section, "Experience.SpawnOwnerModifier", keys.SpawnOwnerModifier);
		keys.SpawnModifier = ini->ReadDouble(section, "Experience.SpawnModifier", keys.SpawnModifier);
	}
}

bool Share_Experience(TechnoClass * victim, TechnoClass * destroyer, int cost)
{
	if (!In_Series() || victim == nullptr || destroyer == nullptr || destroyer->GetTechnoType() == nullptr) {
		return false;
	}
	// A garrison's kill: gamemd's.
	if (!Trainable(destroyer) && destroyer->CanOccupyFire() && destroyer->WhatAmI() == AbstractType::Building) {
		return false;
	}
	HouseClass * const victimOwner = victim->Owner;
	// A passenger firing from an open-topped transport, or a gunner
	// vehicle with passengers.
	TechnoClass * transport = nullptr;
	TechnoClass * passenger = nullptr;
	if (destroyer->InOpenToppedTransport && destroyer->Transporter != nullptr) {
		transport = destroyer->Transporter;
		passenger = destroyer;
	} else if (destroyer->GetTechnoType()->Gunner && destroyer->Passengers.NumPassengers > 0) {
		transport = destroyer;
		passenger = destroyer->Passengers.FirstPassenger;
	}
	if (transport != nullptr) {
		ExperienceKeys const & keys = Keys_Of(transport);
		if (!keys.FromPassengers) {
			// Only its own kills: a passenger's is the passenger's, a
			// gunner vehicle with passengers earns nothing.
			if (passenger == destroyer) {
				Credit(passenger, victimOwner, cost, 1.0);
			}
			return true;
		}
		if (!Trainable(transport)) {
			// As in gamemd: a passenger's own kill is its own, an untrained
			// gunner vehicle's nobody's.
			if (passenger == destroyer) {
				Credit(passenger, victimOwner, cost, 1.0);
			}
			return true;
		}
		// A mind-controlled transport earns nothing from a passenger not
		// allied with it.
		if (transport->MindControlledBy != nullptr && passenger != nullptr && transport->Owner != nullptr
			&& !transport->Owner->IsAlliedWith(passenger->Owner)) {
			return true;
		}
		if (keys.PromotePassengers && transport->Veterancy.IsElite() && passenger != nullptr) {
			Credit(passenger, victimOwner, cost, keys.PassengerModifier);
			return true;
		}
		Credit(transport, victimOwner, cost, keys.PassengerModifier);
		return true;
	}
	// An aircraft of an air strike: its designator with
	// Experience.FromAirstrike=.
	if (destroyer->WhatAmI() == AbstractType::Aircraft) {
		TechnoClass * const designator = Designator_Of(destroyer);
		if (designator != nullptr && Keys_Of(designator).FromAirstrike) {
			Credit(designator, victimOwner, cost, Keys_Of(designator).AirstrikeModifier);
			return true;
		}
	}
	// Gamma 6 (Ares 0.6): a spawn's kill, the spawn and its carrier both
	// trainable, shared by the carrier's keys.
	TechnoClass * const carrier = destroyer->SpawnOwner;
	if (Gamma6::In_Series() && carrier != nullptr && Trainable(destroyer) && Trainable(carrier)) {
		ExperienceKeys const & keys = Keys_Of(carrier);
		double const victim = carrier->MindControlledBy != nullptr ? keys.VictimModifier : 1.0;
		Credit(destroyer, victimOwner, cost, keys.SpawnModifier * victim);
		Credit(carrier, victimOwner, cost, keys.SpawnOwnerModifier);
		return true;
	}
	// gamemd's: the destroyer, else a missile's spawner.
	if (Trainable(destroyer)) {
		Credit(destroyer, victimOwner, cost, 1.0);
	} else if (destroyer->GetTechnoType()->MissileSpawn && Trainable(destroyer->SpawnOwner)) {
		Credit(destroyer->SpawnOwner, victimOwner, cost, 1.0);
	}
	return true;
}

void Reset_Experience()
{
	Experience.clear();
}

} // namespace Gamma2
} // namespace Library
