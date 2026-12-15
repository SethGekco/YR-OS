// Library Delta 3 (Phobos 0.3), batch d-5: the projectiles' own keys.
// [Projectile] Gravity= (the rules' Gravity= when not given),
// Shrapnel.AffectsGround=, Shrapnel.AffectsBuildings=, and the
// trajectories: Trajectory= Straight or Bombard, Trajectory.Speed= (100),
// Trajectory.Bombard.Height= (0); delta3.h.

#include "library/delta3.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace Library {
namespace Delta3 {

namespace {

struct Keys
{
	bool HasGravity = false; // Gravity=
	double Gravity = 0.0;
	bool Ground = false;     // Shrapnel.AffectsGround=
	bool Buildings = false;  // Shrapnel.AffectsBuildings=
	int Trajectory = 0;      // Trajectory=: 0 none, 1 Straight, 2 Bombard
	double Speed = 100.0;    // Trajectory.Speed=
	double Height = 0.0;     // Trajectory.Bombard.Height=
};

// A projectile on a trajectory: where it is (in doubles), where it goes,
// how fast, and whether a bombard one is falling.
struct Flight
{
	int Kind = 0;
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
	CoordStruct Goal{};
	double VX = 0.0;
	double VY = 0.0;
	double VZ = 0.0;
	double Speed = 0.0;
	double Height = 0.0;
	bool Falling = false;
};

std::unordered_map<BulletTypeClass const *, Keys> types;
std::unordered_map<BulletClass const *, Flight> flights;

Keys const * Keys_Of(BulletTypeClass const * type)
{
	if (types.empty() || type == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = types.find(type);
	return found != types.end() ? &found->second : nullptr;
}

} // namespace

void Read_Projectile(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Gravity", "Shrapnel.AffectsGround", "Shrapnel.AffectsBuildings", "Trajectory",
		"Trajectory.Speed", "Trajectory.Bombard.Height"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	Keys & keys = types[type];
	if (ini->Exists(section, "Gravity")) {
		keys.HasGravity = true;
		keys.Gravity = ini->ReadDouble(section, "Gravity", keys.Gravity);
	}
	keys.Ground = ini->ReadBool(section, "Shrapnel.AffectsGround", keys.Ground);
	keys.Buildings = ini->ReadBool(section, "Shrapnel.AffectsBuildings", keys.Buildings);
	if (ini->Exists(section, "Trajectory")) {
		char value[32];
		ini->ReadString(section, "Trajectory", "", value, sizeof(value));
		keys.Trajectory = Platform_Stricmp(value, "Straight") == 0 ? 1 : Platform_Stricmp(value, "Bombard") == 0 ? 2 : 0;
	}
	keys.Speed = ini->ReadDouble(section, "Trajectory.Speed", keys.Speed);
	keys.Height = ini->ReadDouble(section, "Trajectory.Bombard.Height", keys.Height);
}

double Bullet_Gravity(BulletTypeClass const * type, double stock)
{
	Keys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->HasGravity ? keys->Gravity : stock;
}

bool Shrapnel_Held(BulletClass * bullet)
{
	// gamemd's: none over an empty cell or a building.
	ObjectClass * const first = bullet->GetCell()->FirstObject;
	Keys const * const keys = Keys_Of(bullet->Type);
	if (first == nullptr) {
		return keys == nullptr || !keys->Ground;
	}
	if (first->WhatAmI() == AbstractType::Building) {
		return keys == nullptr || !keys->Buildings;
	}
	return false;
}

namespace {

// Aims the flight's velocity at a point at its speed.
void Aim(Flight & flight, double x, double y, double z)
{
	double const dx = x - flight.X;
	double const dy = y - flight.Y;
	double const dz = z - flight.Z;
	double const length = std::sqrt(dx * dx + dy * dy + dz * dz);
	if (length <= 0.0) {
		flight.VX = flight.VY = flight.VZ = 0.0;
		return;
	}
	flight.VX = dx / length * flight.Speed;
	flight.VY = dy / length * flight.Speed;
	flight.VZ = dz / length * flight.Speed;
}

double Distance(Flight const & flight, double x, double y, double z)
{
	double const dx = x - flight.X;
	double const dy = y - flight.Y;
	double const dz = z - flight.Z;
	return std::sqrt(dx * dx + dy * dy + dz * dz);
}

} // namespace

bool Has_Trajectory(BulletTypeClass const * type)
{
	Keys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Trajectory != 0;
}

bool Trajectory_Launch(BulletClass * bullet)
{
	Keys const * const keys = bullet != nullptr ? Keys_Of(bullet->Type) : nullptr;
	// Not with gamemd's homing (ROT) or invisible flight.
	if (keys == nullptr || keys->Trajectory == 0 || bullet->Type->ROT > 0 || bullet->Type->Inviso) {
		return false;
	}
	Flight & flight = flights[bullet];
	flight = Flight{};
	flight.Kind = keys->Trajectory;
	flight.X = static_cast<double>(bullet->Location.X);
	flight.Y = static_cast<double>(bullet->Location.Y);
	flight.Z = static_cast<double>(bullet->Location.Z);
	flight.Goal = bullet->TargetCoords;
	flight.Speed = keys->Speed > 0.0 ? keys->Speed : 1.0;
	flight.Height = keys->Height;
	double const apex = flight.Kind == 2 ? flight.Height : 0.0;
	Aim(flight, flight.Goal.X, flight.Goal.Y, flight.Goal.Z + apex);
	bullet->Velocity = Vector3D<double>{flight.VX, flight.VY, flight.VZ};
	bullet->Speed = static_cast<int>(flight.Speed);
	return true;
}

bool Trajectory_Step(BulletClass * bullet, CoordStruct * coord, bool * explode)
{
	if (flights.empty() || bullet == nullptr) {
		return false;
	}
	auto const found = flights.find(bullet);
	if (found == flights.end()) {
		return false;
	}
	Flight & flight = found->second;
	CoordStruct const & goal = flight.Goal;
	if (flight.Kind == 1 || !flight.Falling) {
		// Straight on to the goal (a bombard one's point above it).
		double const top = flight.Kind == 2 ? flight.Height : 0.0;
		double const gz = goal.Z + top;
		if (Distance(flight, goal.X, goal.Y, gz) <= flight.Speed) {
			flight.X = goal.X;
			flight.Y = goal.Y;
			flight.Z = gz;
			if (flight.Kind == 1) {
				*explode = true;
			} else {
				// From there it falls.
				flight.Falling = true;
				flight.VX = flight.VY = flight.VZ = 0.0;
			}
		} else {
			flight.X += flight.VX;
			flight.Y += flight.VY;
			flight.Z += flight.VZ;
		}
	} else {
		// Falling under the projectile's gravity, onto the target or the
		// ground.
		double const gravity = Bullet_Gravity(bullet->Type, static_cast<double>(RulesClass::Instance->Gravity));
		flight.VZ -= gravity;
		flight.Z += flight.VZ;
		CoordStruct const here{static_cast<int>(flight.X), static_cast<int>(flight.Y), static_cast<int>(flight.Z)};
		double const ground = static_cast<double>(MapClass::Instance.GetZPos(here));
		double const floor = std::max(ground, static_cast<double>(goal.Z));
		if (flight.Z <= floor) {
			flight.Z = floor;
			*explode = true;
		}
	}
	*coord = CoordStruct{static_cast<int>(std::lround(flight.X)), static_cast<int>(std::lround(flight.Y)),
		static_cast<int>(std::lround(flight.Z))};
	bullet->Velocity = Vector3D<double>{flight.VX, flight.VY, flight.VZ};
	return true;
}

void Forget_Flight(BulletClass const * bullet)
{
	if (!flights.empty()) {
		flights.erase(bullet);
	}
}

void Reset_Projectiles()
{
	types.clear();
	flights.clear();
}

} // namespace Delta3
} // namespace Library
