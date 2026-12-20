// Library Delta 6 (Phobos 0.5): the projectiles' new keys; delta6.h.
//
// [Projectile] VerticalInitialFacing= (yes for a Voxel= or a Vertical=
// one, no for any other): whether TechnoClass::Fire gives the shot
// gamemd's voxel pitch, straight down at a target lower than the firer and
// level otherwise, in place of the pitch worked out from the height
// (gamemd gives it to a Voxel= image only; Phobos 0.5 made it a key and
// gave it to Vertical= ones too, its migration notes' vanilla change).
// An Arcing= one's throw still comes first, as in gamemd.
//
// [Projectile] Vertical.AircraftFix= (yes): a Vertical= shot an aircraft
// fires drops straight down, as long as TechnoClass::Fire launched it,
// where gamemd's AircraftClass::Fire turns a straight shot (ROT 0) level
// along the aircraft's body at its speed and a ROT 1 one at the target
// (the shot then flew on level or sideways: "behaving erratically", the
// 0.5 changelog). Modelled: the direction is set straight down whatever
// the pitch, the length kept (1 lepton a frame from TechnoClass::Fire,
// speeding up by its Acceleration as any Vertical= one does).
//
// Before Delta 6 neither key is read and gamemd's rules hold.

#include "library/delta6.h"

#include "bullettype/bullettypeclass.h"
#include "core/basicstructures.h"
#include "ini/iniclass.h"
#include "library/library.h"

#include <cmath>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

std::unordered_map<BulletTypeClass const *, bool> initialFacing; // VerticalInitialFacing= when given
std::unordered_map<BulletTypeClass const *, bool> aircraftFix;   // Vertical.AircraftFix= when given

} // namespace

void Read_Projectile(BulletTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "VerticalInitialFacing")) {
		initialFacing[type] = ini->ReadBool(section, "VerticalInitialFacing", Initial_Facing(type));
	}
	if (ini->Exists(section, "Vertical.AircraftFix")) {
		aircraftFix[type] = ini->ReadBool(section, "Vertical.AircraftFix", true);
	}
}

bool Initial_Facing(BulletTypeClass const * type)
{
	if (!In_Series()) {
		return type->Voxel;
	}
	auto const found = initialFacing.find(type);
	if (found != initialFacing.end()) {
		return found->second;
	}
	return type->Voxel || type->Vertical;
}

bool Aircraft_Drop(BulletTypeClass const * type)
{
	if (!In_Series() || type == nullptr || !type->Vertical) {
		return false;
	}
	auto const found = aircraftFix.find(type);
	return found == aircraftFix.end() || found->second;
}

void Drop_Straight(Vector3D<double> & velocity)
{
	double const length = std::sqrt(velocity.X * velocity.X + velocity.Y * velocity.Y + velocity.Z * velocity.Z);
	velocity.X = 0.0;
	velocity.Y = 0.0;
	velocity.Z = -length;
}

void Reset_Projectiles()
{
	initialFacing.clear();
	aircraftFix.clear();
}

} // namespace Delta6
} // namespace Library
