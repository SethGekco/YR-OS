// Library Delta 6 (Phobos 0.5): sinking and drowning; delta6.h.
//
// - [General] Sinkable= (not given: gamemd's test) and a VehicleType's
//   own: yes, the vehicle sinks when it dies on water (still not while
//   warping out, on a bridge or in the air); no, it never sinks
//   (UnitClass::ReceiveDamage's death; gamemd: Naval, not Underwater or
//   Organic, at least ShipSinkingWeight).
// - [General] SinkSpeed= (5 leptons a frame) and a VehicleType's own: how
//   fast a sinking vehicle goes down (UnitClass::Update).
// - [General] Sinkable.SquidGrab= (yes) and a VehicleType's own: no, a
//   squid's cull deals the victim its health instead of sinking it at
//   once, the death then following Sinkable= (ParasiteClass::UpdateSquid).
// - [General] HoverDrownable= (yes) and a VehicleType's own: no, a hover
//   vehicle whose kick ends low over water (powered down) is not dropped
//   into it (HoverLocomotionClass::Process).
// A VehicleType's key not given takes the [General] one when asked.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

int const Unset = -0x7FFFFFFF - 1;

struct SinkKeys
{
	int Sinkable = Unset;  // -1 not given ([General]), 0 no, 1 yes
	int Speed = Unset;     // SinkSpeed=
	int SquidGrab = Unset; // Sinkable.SquidGrab=
	int Drowns = Unset;    // HoverDrownable=
};

SinkKeys general;
std::unordered_map<TechnoTypeClass const *, SinkKeys> sinks;

void Read_Keys(INIClass * ini, char const * section, SinkKeys & keys)
{
	char value[32];
	if (ini->ReadString(section, "Sinkable", "", value, sizeof(value)) > 0) {
		keys.Sinkable = ini->ReadBool(section, "Sinkable", false) ? 1 : 0;
	}
	if (ini->Exists(section, "SinkSpeed")) {
		keys.Speed = ini->ReadInteger(section, "SinkSpeed", 5);
	}
	if (ini->Exists(section, "Sinkable.SquidGrab")) {
		keys.SquidGrab = ini->ReadBool(section, "Sinkable.SquidGrab", true) ? 1 : 0;
	}
	if (ini->Exists(section, "HoverDrownable")) {
		keys.Drowns = ini->ReadBool(section, "HoverDrownable", true) ? 1 : 0;
	}
}

// The key of `techno`'s type, else the [General] one, else `otherwise`.
int Key(TechnoClass const * techno, int SinkKeys::*key, int otherwise)
{
	if (!In_Series() || techno == nullptr) {
		return otherwise;
	}
	auto const found = sinks.find(techno->GetTechnoType());
	if (found != sinks.end() && found->second.*key != Unset) {
		return found->second.*key;
	}
	return general.*key != Unset ? general.*key : otherwise;
}

} // namespace

void Read_Sink_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Keys(ini, "General", general);
}

void Read_Sink_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	SinkKeys keys;
	auto const found = sinks.find(type);
	if (found != sinks.end()) {
		keys = found->second;
	}
	Read_Keys(ini, type->ID, keys);
	if (keys.Sinkable != Unset || keys.Speed != Unset || keys.SquidGrab != Unset || keys.Drowns != Unset) {
		sinks[type] = keys;
	}
}

int Sinkable(TechnoClass const * techno)
{
	int const sinks = Key(techno, &SinkKeys::Sinkable, -1);
	return sinks < 0 ? -1 : sinks;
}

int Sink_Speed(TechnoClass const * techno)
{
	return Key(techno, &SinkKeys::Speed, 5);
}

bool Squid_Sinks(TechnoClass const * victim)
{
	return Key(victim, &SinkKeys::SquidGrab, 1) != 0;
}

bool Hover_Drowns(TechnoClass const * techno)
{
	return Key(techno, &SinkKeys::Drowns, 1) != 0;
}

void Reset_Sink()
{
	general = SinkKeys{};
	sinks.clear();
}

} // namespace Delta6
} // namespace Library
