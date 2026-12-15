// Library Delta 4 (Phobos 0.4): drop pods by type. A TechnoType's (not a
// building's) keys stand in for the rules' for the pod that brings it down:
// DropPod.Angle= ([General] DropPodAngle=, radians), DropPod.AtmosphereEntry=
// ([AudioVisual] AtmosphereEntry=), DropPod.GroundAnim= (two animations,
// [General] DropPod=: the first for a pod from the east, the second from
// the west), DropPod.AirImage= (the SHP drawn for a soldier in the pod,
// POD), DropPod.Height= ([General] DropPodHeight=), DropPod.Puff=
// ([AudioVisual] DropPodPuff=), DropPod.Speed= ([General] DropPodSpeed=),
// DropPod.Trailer= (Gamma 6's [General] DropPodTrailer=, SMOKEY),
// DropPod.Weapon= ([General] DropPodWeapon=). New ones:
// DropPod.Trailer.Attached= (no): the trailer animation goes with the pod;
// DropPod.Trailer.SpawnDelay= (6): the frames between two trailers;
// DropPod.Weapon.HitLandOnly= (no): the weapon fires once, where the pod
// comes down, not around the destination while it falls (modelled: the
// same shot gamemd fires while falling, twice the weapon's Damage, not when
// the object nearest the destination is a friend's).
//
// DropPodLocomotionClass::Process and Move_To ask Pod_Angle, Pod_Speed,
// Pod_Height, Pod_Weapon, Pod_Puff, Pod_Ground, Pod_Entry, Pod_Trailer,
// Pod_Falls_Firing and Pod_Landing_Shot; InfantryClass::DrawIt Pod_Image.
// A pod's object is noted each frame it falls (Pod_Falling, for Delta 3's
// laser trails: a soldier's are not drawn while it falls in a pod unless
// the trail type has DropPodOnly=yes, and a DropPodOnly= trail only then).

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma6.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct PodKeys
{
	bool AngleSet = false;
	double Angle = 0.0;                  // DropPod.Angle=
	bool EntrySet = false;
	AnimTypeClass * Entry = nullptr;     // DropPod.AtmosphereEntry=
	std::vector<AnimTypeClass *> Ground; // DropPod.GroundAnim=
	std::string Image;                   // DropPod.AirImage= (its file name)
	bool HeightSet = false;
	int Height = 0;                      // DropPod.Height=
	bool PuffSet = false;
	AnimTypeClass * Puff = nullptr;      // DropPod.Puff=
	bool SpeedSet = false;
	int Speed = 0;                       // DropPod.Speed=
	bool TrailerSet = false;
	AnimTypeClass * Trailer = nullptr;   // DropPod.Trailer=
	bool Attached = false;               // DropPod.Trailer.Attached=
	int SpawnDelay = 6;                  // DropPod.Trailer.SpawnDelay=
	bool WeaponSet = false;
	WeaponTypeClass * Weapon = nullptr;  // DropPod.Weapon=
	bool HitLandOnly = false;            // DropPod.Weapon.HitLandOnly=
};

std::unordered_map<TechnoTypeClass const *, PodKeys> pods;
// The frame each pod's object last fell.
std::unordered_map<ObjectClass const *, int> falling;

char const * const Names[] = {"DropPod.Angle", "DropPod.AtmosphereEntry", "DropPod.GroundAnim", "DropPod.AirImage",
	"DropPod.Height", "DropPod.Puff", "DropPod.Speed", "DropPod.Trailer", "DropPod.Trailer.Attached",
	"DropPod.Trailer.SpawnDelay", "DropPod.Weapon", "DropPod.Weapon.HitLandOnly"};

AnimTypeClass * Anim_Named(char const * name)
{
	return Platform_Stricmp(name, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(name);
}

void Read_Anim_Key(INIClass * ini, char const * section, char const * key, bool & set, AnimTypeClass *& type)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		set = true;
		type = Anim_Named(value);
	}
}

PodKeys const * Keys_Of(TechnoClass const * techno)
{
	if (pods.empty() || !In_Series() || techno == nullptr) {
		return nullptr;
	}
	auto const found = pods.find(techno->GetTechnoType());
	return found != pods.end() ? &found->second : nullptr;
}

} // namespace

void Read_Pod_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() == AbstractType::BuildingType) {
		return;
	}
	char const * const section = type->ID;
	bool any = pods.count(type) != 0;
	for (char const * const name : Names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	PodKeys & keys = pods[type];
	if (ini->Exists(section, "DropPod.Angle")) {
		keys.AngleSet = true;
		keys.Angle = ini->ReadDouble(section, "DropPod.Angle", keys.Angle);
	}
	Read_Anim_Key(ini, section, "DropPod.AtmosphereEntry", keys.EntrySet, keys.Entry);
	char value[0x200];
	if (ini->ReadString(section, "DropPod.GroundAnim", "", value, sizeof(value)) > 0) {
		keys.Ground.clear();
		char * rest = value;
		while (char * const token = std::strtok(rest, ",")) {
			rest = nullptr;
			char * name = token;
			while (*name == ' ' || *name == '\t') {
				++name;
			}
			std::size_t length = std::strlen(name);
			while (length > 0 && (name[length - 1] == ' ' || name[length - 1] == '\t')) {
				name[--length] = '\0';
			}
			if (length > 0) {
				keys.Ground.push_back(Anim_Named(name));
			}
		}
	}
	if (ini->ReadString(section, "DropPod.AirImage", "", value, sizeof(value)) > 0) {
		keys.Image = value;
		if (keys.Image.find('.') == std::string::npos) {
			keys.Image += ".SHP";
		}
	}
	if (ini->Exists(section, "DropPod.Height")) {
		keys.HeightSet = true;
		keys.Height = ini->ReadInteger(section, "DropPod.Height", keys.Height);
	}
	Read_Anim_Key(ini, section, "DropPod.Puff", keys.PuffSet, keys.Puff);
	if (ini->Exists(section, "DropPod.Speed")) {
		keys.SpeedSet = true;
		keys.Speed = ini->ReadInteger(section, "DropPod.Speed", keys.Speed);
	}
	Read_Anim_Key(ini, section, "DropPod.Trailer", keys.TrailerSet, keys.Trailer);
	keys.Attached = ini->ReadBool(section, "DropPod.Trailer.Attached", keys.Attached);
	keys.SpawnDelay = ini->ReadInteger(section, "DropPod.Trailer.SpawnDelay", keys.SpawnDelay);
	if (ini->ReadString(section, "DropPod.Weapon", "", value, sizeof(value)) > 0) {
		keys.WeaponSet = true;
		keys.Weapon = Platform_Stricmp(value, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(value);
	}
	keys.HitLandOnly = ini->ReadBool(section, "DropPod.Weapon.HitLandOnly", keys.HitLandOnly);
}

double Pod_Angle(TechnoClass const * techno, double stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->AngleSet ? keys->Angle : stock;
}

int Pod_Speed(TechnoClass const * techno, int stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->SpeedSet ? keys->Speed : stock;
}

int Pod_Height(TechnoClass const * techno, int stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->HeightSet ? keys->Height : stock;
}

WeaponTypeClass * Pod_Weapon(TechnoClass const * techno, WeaponTypeClass * stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->WeaponSet ? keys->Weapon : stock;
}

AnimTypeClass * Pod_Puff(TechnoClass const * techno, AnimTypeClass * stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->PuffSet ? keys->Puff : stock;
}

AnimTypeClass * Pod_Ground(TechnoClass const * techno, int which, AnimTypeClass * stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr || keys->Ground.empty()) {
		return stock;
	}
	// One animation given serves both.
	std::size_t const index = static_cast<std::size_t>(which) < keys->Ground.size() ? static_cast<std::size_t>(which) : 0;
	return keys->Ground[index];
}

AnimTypeClass * Pod_Entry(TechnoClass const * techno, AnimTypeClass * stock)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->EntrySet ? keys->Entry : stock;
}

void * Pod_Image(TechnoClass const * techno)
{
	PodKeys const * const keys = Keys_Of(techno);
	return MixFileClass::Retrieve(keys != nullptr && !keys->Image.empty() ? keys->Image.c_str() : "POD.SHP", false); // 0x825530
}

void Pod_Trailer(TechnoClass * techno, CoordStruct const & where)
{
	if (!In_Series()) {
		Gamma6::Drop_Pod_Trailer(where);
		return;
	}
	falling[techno] = Unsorted::CurrentFrame;
	PodKeys const * const keys = Keys_Of(techno);
	int const delay = keys != nullptr && keys->SpawnDelay > 1 ? keys->SpawnDelay : keys != nullptr ? 1 : 6;
	if (Unsorted::CurrentFrame % delay != 0) {
		return;
	}
	AnimTypeClass * const type = keys != nullptr && keys->TrailerSet ? keys->Trailer : Gamma6::Drop_Pod_Trailer_Type();
	if (type == nullptr) {
		return;
	}
	AnimClass * const anim = GameNew<AnimClass>(type, where, 0, 1, 0x600u, 0, false); // gamemd's smoke's
	if (anim != nullptr && keys != nullptr && keys->Attached) {
		anim->SetOwnerObject(techno); // 0x424B50
	}
}

bool Pod_Falls_Firing(TechnoClass const * techno)
{
	PodKeys const * const keys = Keys_Of(techno);
	return keys == nullptr || !keys->HitLandOnly;
}

void Pod_Landing_Shot(TechnoClass * techno, CoordStruct const & landed, CoordStruct const & destination, WeaponTypeClass * weapon)
{
	falling.erase(techno);
	PodKeys const * const keys = Keys_Of(techno);
	if (keys == nullptr || !keys->HitLandOnly || weapon == nullptr) {
		return;
	}
	// As gamemd's shot while falling: not when a friend's is nearest the
	// destination; the report, twice the damage, the explosion.
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{destination.X, destination.Y}); // 0x565730
	ObjectClass * const nearest = cell->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
	if (techno->Owner->IsAlliedWith(nearest)) { // 0x4F9A90
		return;
	}
	if (weapon->Report.Count > 0) {
		unsigned const pick = static_cast<unsigned>(Randomizer::Global.Random()) % static_cast<unsigned>(weapon->Report.Count);
		VocClass::PlayAt(weapon->Report.Items[pick], landed, nullptr); // 0x7509E0
	}
	int const damage = weapon->Damage * 2;
	MapClass::DamageArea(landed, damage, techno, weapon->Warhead, true, nullptr); // 0x489280
	int const zAdjust = Game::GetExplosionZAdjust(landed); // 0x48ACE0
	AnimTypeClass * const type = MapClass::SelectDamageAnimation(damage, weapon->Warhead, static_cast<LandType>(0), landed); // 0x48A4F0
	GameNew<AnimClass>(type, landed, 0, 1, 0x2600u, zAdjust, false);
}

bool Pod_Falling(ObjectClass const * object)
{
	if (falling.empty() || object == nullptr) {
		return false;
	}
	auto const found = falling.find(object);
	return found != falling.end() && Unsorted::CurrentFrame - found->second <= 1;
}

void Reset_Pods()
{
	pods.clear();
	falling.clear();
}

} // namespace Delta4
} // namespace Library
