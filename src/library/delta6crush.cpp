// Library Delta 6 (Phobos 0.5): "SkipCrushSlowdown" and the [General]
// default of Delta 4's CrushSlowdownMultiplier=; delta6.h.
//
// gamemd's drive and ship movement hold a vehicle that is crushing
// something (FootClass::IsCrushingSomething) at no more than 0.2 of its
// speed, as both the speed and the speed to reach; Delta 4's
// [VehicleType] CrushSlowdownMultiplier= sets the 0.2. From Delta 6
// [General] CrushSlowdownMultiplier= (0.2) is the default of a type that
// does not give its own, and [General] SkipCrushSlowdown= (no) and
// [VehicleType] SkipCrushSlowdown= (the [General] one's) leave the
// slowdown out altogether: the speed then goes on as when not crushing
// (braking, acceleration toward the speed to reach), which the notes say
// is not the same as a multiplier of 1.0 (the bug with Accelerates=yes and
// MovementZone=CrushAll).

#include "library/delta4.h"
#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	int Skip = -1;       // SkipCrushSlowdown= (-1: [General]'s)
	bool Given = false;  // CrushSlowdownMultiplier= given
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
bool skipAll = false;        // [General] SkipCrushSlowdown=
bool slowdownGiven = false;  // [General] CrushSlowdownMultiplier= given
double slowdown = 0.2;

Keys const * Keys_Of(TechnoClass const * techno)
{
	if (types.empty() || techno == nullptr) {
		return nullptr;
	}
	auto const found = types.find(techno->GetTechnoType());
	return found != types.end() ? &found->second : nullptr;
}

} // namespace

void Read_Crush_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	skipAll = ini->ReadBool("General", "SkipCrushSlowdown", skipAll);
	if (ini->Exists("General", "CrushSlowdownMultiplier")) {
		slowdown = ini->ReadDouble("General", "CrushSlowdownMultiplier", slowdown);
		slowdownGiven = true;
	}
}

void Read_Crush_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	char const * const section = type->ID;
	bool const skip = ini->Exists(section, "SkipCrushSlowdown");
	bool const given = ini->Exists(section, "CrushSlowdownMultiplier");
	if (!skip && !given) {
		return;
	}
	Keys & keys = types[type];
	if (skip) {
		keys.Skip = ini->ReadBool(section, "SkipCrushSlowdown", keys.Skip > 0) ? 1 : 0;
	}
	keys.Given = keys.Given || given;
}

bool Skip_Crush_Slowdown(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	Keys const * const keys = Keys_Of(techno);
	return keys != nullptr && keys->Skip >= 0 ? keys->Skip > 0 : skipAll;
}

double Crush_Slowdown(TechnoClass const * techno, double stock)
{
	if (In_Series() && slowdownGiven) {
		Keys const * const keys = Keys_Of(techno);
		if (keys == nullptr || !keys->Given) {
			return slowdown;
		}
	}
	return Delta4::Crush_Slowdown(techno, stock);
}

void Reset_Crush()
{
	types.clear();
	skipAll = false;
	slowdownGiven = false;
	slowdown = 0.2;
}

} // namespace Delta6
} // namespace Library
