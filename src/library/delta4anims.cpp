// Library Delta 4 (Phobos 0.4): the techno's own wake, the promotion
// animation and the carryall's pickup voice (docs/LIBRARIES.md "Delta
// 4"); delta4.h.
//
// [TechnoType] Wake= ([General] Wake=): the wake it leaves on water
// (the hover locomotor moving, a vehicle dropped as a bomb into water).
// Wake.Grapple= (Wake=): the wakes of one held by a squid
// (FootClass::CreateWakes, asked by ParasiteClass only). Wake.Sinking=
// (Wake=): a sinking vehicle's or aircraft's. [AudioVisual]
// Promote.VeteranAnimation=, Promote.EliteAnimation= (the veteran one
// when unset): played on a techno promoted to that rank, following it.
// [AircraftType] VoicePickup= (a sound): a Carryall=yes aircraft's answer
// when ordered to lift a vehicle (TechnoClass::ClickedMission's move to
// a techno; gamemd: VoiceMove=).

#include "library/delta4.h"
#include "library/delta6.h"
#include "library/library.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "foot/footclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct Wake_Keys {
	bool HasWake = false;
	AnimTypeClass * Wake = nullptr;    // Wake=
	bool HasGrapple = false;
	AnimTypeClass * Grapple = nullptr; // Wake.Grapple=
	bool HasSinking = false;
	AnimTypeClass * Sinking = nullptr; // Wake.Sinking=
};

std::unordered_map<TechnoTypeClass const *, Wake_Keys> wakes;
AnimTypeClass * veteranAnim = nullptr; // Promote.VeteranAnimation=
AnimTypeClass * eliteAnim = nullptr;   // Promote.EliteAnimation=
std::unordered_map<TechnoTypeClass const *, int> pickupVoices; // VoicePickup=

// `has` set when the key is given (none: a null type).
void Read_Anim(INIClass * ini, char const * section, char const * key, bool & has, AnimTypeClass *& type)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	has = true;
	type = Platform_Stricmp(value, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(value);
}

} // namespace

AnimTypeClass * Wake_Of(TechnoClass const * techno, AnimTypeClass * stock, int kind)
{
	if (wakes.empty() || !In_Series() || techno == nullptr) {
		return stock;
	}
	auto const found = wakes.find(techno->GetTechnoType());
	if (found == wakes.end()) {
		return stock;
	}
	Wake_Keys const & keys = found->second;
	AnimTypeClass * const own = keys.HasWake ? keys.Wake : stock;
	if (kind == WakeSinking) {
		return keys.HasSinking ? keys.Sinking : own;
	}
	if (kind == WakeGrapple) {
		return keys.HasGrapple ? keys.Grapple : own;
	}
	return own;
}

void Promote_Anim(TechnoClass * techno, int was, int now)
{
	if (!In_Series() || techno == nullptr || was == -1 || now >= was || now > 1) {
		return;
	}
	// Delta 6 (Phobos 0.5): lists, and a type's own.
	if (Delta6::Promote_Anim(techno, now == 0)) {
		return;
	}
	AnimTypeClass * const type = now == 0 && eliteAnim != nullptr ? eliteAnim : veteranAnim;
	if (type == nullptr) {
		return;
	}
	CoordStruct buffer;
	CoordStruct const where = *techno->GetCoords(&buffer);
	if (AnimClass * const anim = GameNew<AnimClass>(type, where, 0, 1, 0x600u, 0, false)) {
		anim->SetOwnerObject(techno);
	}
}

bool Voice_Pickup(TechnoClass * techno, int mission, AbstractClass * target)
{
	if (pickupVoices.empty() || !In_Series() || techno == nullptr || target == nullptr
		|| mission != static_cast<int>(Mission::Move) || techno->WhatAmI() != AbstractType::Aircraft
		|| !static_cast<AircraftClass *>(techno)->Type->Carryall || AbstractClass::AsTechno(target) == nullptr) {
		return false;
	}
	auto const found = pickupVoices.find(techno->GetTechnoType());
	if (found == pickupVoices.end() || found->second < 0) {
		return false;
	}
	techno->QueueVoice(found->second);
	return true;
}

void Read_Wake_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	char value[64];
	if (type->WhatAmI() == AbstractType::AircraftType
		&& ini->ReadString(section, "VoicePickup", "", value, sizeof(value)) > 0) {
		pickupVoices[type] = VocClass::FindIndex(value);
	}
	if (wakes.count(type) == 0 && !ini->Exists(section, "Wake") && !ini->Exists(section, "Wake.Grapple")
		&& !ini->Exists(section, "Wake.Sinking")) {
		return;
	}
	Wake_Keys & keys = wakes[type];
	Read_Anim(ini, section, "Wake", keys.HasWake, keys.Wake);
	Read_Anim(ini, section, "Wake.Grapple", keys.HasGrapple, keys.Grapple);
	Read_Anim(ini, section, "Wake.Sinking", keys.HasSinking, keys.Sinking);
}

void Read_Promote_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (Delta_Series() >= 6) {
		return; // lists, read by Delta 6
	}
	bool has = false;
	Read_Anim(ini, "AudioVisual", "Promote.VeteranAnimation", has, veteranAnim);
	Read_Anim(ini, "AudioVisual", "Promote.EliteAnimation", has, eliteAnim);
}

void Reset_Anims()
{
	wakes.clear();
	pickupVoices.clear();
	veteranAnim = nullptr;
	eliteAnim = nullptr;
}

} // namespace Delta4
} // namespace Library
