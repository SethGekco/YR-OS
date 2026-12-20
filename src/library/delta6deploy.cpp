// Library Delta 6 (Phobos 0.5): a simple deployer's DeployDir=;
// delta6.h.
//
// [VehicleType] DeployDir= (0 to 7, north 0 turning clockwise, or -1; a
// unit with DeployingAnim=: [AudioVisual] DeployDir, any other: -1): the
// facing an IsSimpleDeployer= unit turns to on the ground before it
// deploys (UnitClass::Deploy waits while it turns, its DeployingAnim=
// after); -1 deploys facing any way. It supersedes Delta 3's
// DeployingAnim.AllowAnyDirection=, which Delta 6 no longer asks (0.5's
// migration notes), and a unit without DeployingAnim= now turns too when
// the key is given. Modelled: the ground only (0.4's
// AllowAnyDirection= "only works for ground units"); a jumpjet's turn as
// it lands is gamemd's (or Ares's). gamemd itself turns no deployer on the
// ground (UnitClass::Deploy, 0x739AC0); the 0.5 page's vanilla facing
// rule for DeployingAnim= units is taken as this default.

#include "library/delta6.h"

#include "ini/iniclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<TechnoTypeClass const *, int> dirs; // DeployDir= when given

} // namespace

void Read_Deploy_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || type->WhatAmI() != AbstractType::UnitType) {
		return;
	}
	if (ini->Exists(type->ID, "DeployDir")) {
		dirs[type] = ini->ReadInteger(type->ID, "DeployDir", -1);
	}
}

int Deploy_Facing(UnitClass const * unit)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr) {
		return -1;
	}
	auto const found = dirs.find(unit->Type);
	if (found != dirs.end()) {
		return found->second < 0 ? -1 : (found->second & 7) * 32;
	}
	if (unit->Type->DeployingAnim == nullptr) {
		return -1;
	}
	return RulesClass::Instance->DeployDir;
}

int Deploy_Turn(UnitClass * unit)
{
	if (!In_Series() || unit == nullptr) {
		return -1;
	}
	int const dir = Deploy_Facing(unit);
	if (dir < 0) {
		unit->Deploying = false;
		return 0;
	}
	unsigned short const target = static_cast<unsigned short>((dir & 0xFF) << 8);
	DirStruct const now = unit->PrimaryFacing.Current();
	if (now.Raw == target) {
		unit->Deploying = false;
		return 0;
	}
	if (!unit->PrimaryFacing.IsRotating()) {
		DirStruct facing = now;
		facing.Raw = target;
		unit->PrimaryFacing.SetDesired(facing);
	}
	// The deploy mission waits while it turns.
	unit->Deploying = true;
	return 1;
}

void Reset_Deploy()
{
	dirs.clear();
}

} // namespace Delta6
} // namespace Library
