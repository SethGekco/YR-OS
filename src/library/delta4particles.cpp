// Library Delta 4 (Phobos 0.4): particles and two of 0.4's fixes
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [ParticleSystemType] AdjustTargetCoordsOnRotation= (yes): no is a
// BehavesLike=Fire system that keeps its target place while its firer
// turns. [Particle] Gas.MaxDriftSpeed= (2; TS had 5): how fast a
// BehavesLike=Gas particle drifts sideways at most.
//
// Fixes (each from Delta_Series() 4 on): a building's
// NaturalParticleSystem= is not made for a building the map places
// (while the scenario is read); an engineer taking a mind-controlled
// building frees it from its controller first.

#include "library/delta4.h"

#include "capture/capturemanagerclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "techno/technoclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

std::unordered_map<ParticleSystemTypeClass const *, bool> follows; // AdjustTargetCoordsOnRotation=
std::unordered_map<ParticleTypeClass const *, int> drifts;          // Gas.MaxDriftSpeed=

} // namespace

bool Fire_Follows(ParticleSystemTypeClass const * type)
{
	if (follows.empty() || !In_Series()) {
		return true;
	}
	auto const found = follows.find(type);
	return found == follows.end() || found->second;
}

int Gas_Drift(ParticleTypeClass const * type)
{
	if (drifts.empty() || !In_Series()) {
		return 2;
	}
	auto const found = drifts.find(type);
	return found != drifts.end() ? found->second : 2;
}

bool Skip_Natural_System()
{
	return In_Series() && Unsorted::ScenarioInit != 0;
}

void Free_Captured(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr) {
		return;
	}
	TechnoClass * const controller = techno->MindControlledBy;
	if (controller != nullptr && controller->CaptureManager != nullptr) {
		controller->CaptureManager->FreeUnit(techno);
	}
}

void Read_Particle_System_Keys(ParticleSystemTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "AdjustTargetCoordsOnRotation")) {
		return;
	}
	follows[type] = ini->ReadBool(type->ID, "AdjustTargetCoordsOnRotation", Fire_Follows(type));
}

void Read_Particle_Keys(ParticleTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "Gas.MaxDriftSpeed")) {
		return;
	}
	drifts[type] = ini->ReadInteger(type->ID, "Gas.MaxDriftSpeed", Gas_Drift(type));
}

void Reset_Particles()
{
	follows.clear();
	drifts.clear();
}

} // namespace Delta4
} // namespace Library
