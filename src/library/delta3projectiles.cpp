// Library Delta 3 (Phobos 0.3), batch d-5: the projectiles' own keys.
// [Projectile] Gravity= (the rules' Gravity= when not given),
// Shrapnel.AffectsGround=, Shrapnel.AffectsBuildings=, and the
// trajectories: Trajectory= Straight or Bombard, Trajectory.Speed= (100),
// Trajectory.Bombard.Height= (0); delta3.h.
//
// Delta 4 (Phobos 0.4), by Delta_Series(): a Straight one's
// Trajectory.Straight.DetonationDistance= (0.4 cells; 0 none),
// .TargetSnapDistance= (0.5 cells; 0 none), .PassThrough= (no) and
// .ApplyRangeModifiers= (no; read, but no range modifier exists yet). At
// the start of each step, before it moves, a Straight projectile within the
// detonation distance of its intended target (the target's place, the
// launch's goal without a target) goes off where it is, put on the target
// when within the snap distance; Delta 3's one landed on its goal when the
// step reached it. A pass-through one goes off only once it has travelled
// the detonation distance from where it was launched, and it is aimed level
// when the target stands as high as its firer. Modelled: nothing else
// stops either but gamemd's own checks (the ground, the map's edge).
// Their target's place is its centre (GetCenterCoords, as gamemd's own
// arrival measures: a bridge head cell's is raised by the bridge's height,
// any other object's is its place).
//
// From Delta 4 a type with a Trajectory= has gamemd's own flight switched
// off (the 0.4 page: Arcing, ROT, Vertical and Inviso "disabled and a
// warning being written to log file"): Read_Projectile clears the four on
// the type, so every gamemd use of them (the homing, the arc, the vertical
// fall, the instant flight and its scatter, the hiding) sees them off, and
// logs it. An Inviso type, which gamemd gave no image, loads its image
// then. Modelled: the values are kept, and given back if a later read (a
// map's) drops the Trajectory=. Delta 3 leaves them to gamemd as before
// (0.3's page only says they should not be combined).

#include "library/delta3.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/debuglog.h"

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
	// Delta 4's Straight keys.
	double Detonation = 0.4; // Trajectory.Straight.DetonationDistance= (cells)
	bool RangeModifiers = false; // Trajectory.Straight.ApplyRangeModifiers=
	double Snap = 0.5;       // Trajectory.Straight.TargetSnapDistance= (cells)
	bool PassThrough = false; // Trajectory.Straight.PassThrough=
	// Delta 4: gamemd's flight keys the Trajectory= switched off, as read.
	bool Switched = false;
	int ROT = 0;
	bool Arcing = false;
	bool Vertical = false;
	bool Inviso = false;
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
	// Delta 4's Straight: its distances in leptons and where it started.
	bool Series4 = false;
	bool PassThrough = false;
	double Detonation = 0.0;
	double Snap = 0.0;
	double StartX = 0.0;
	double StartY = 0.0;
	double StartZ = 0.0;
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

// Delta 4: a Trajectory= switches gamemd's flight keys off (Arcing=, ROT=,
// Vertical=, Inviso=), keeping what was read; without one they come back.
// A read since may have given one anew (a map's ROT=): that is kept too.
void Switch_Vanilla(BulletTypeClass * type, Keys & keys)
{
	bool const off = keys.Trajectory != 0 && Delta_Series() >= 4;
	if (off) {
		if (!keys.Switched) {
			keys.ROT = 0;
			keys.Arcing = keys.Vertical = keys.Inviso = false;
		}
		keys.ROT = type->ROT != 0 ? type->ROT : keys.ROT;
		keys.Arcing = keys.Arcing || type->Arcing;
		keys.Vertical = keys.Vertical || type->Vertical;
		bool const hidden = type->Inviso;
		keys.Inviso = keys.Inviso || hidden;
		if (type->ROT != 0 || type->Arcing || type->Vertical || hidden) {
			Debug::Log("[%s] Trajectory= with Arcing=, ROT=, Vertical= or Inviso=: those are disabled.\n", type->ID);
		}
		type->ROT = 0;
		type->Arcing = false;
		type->Vertical = false;
		type->Inviso = false;
		if (hidden) {
			// gamemd loads no image for an Inviso type.
			type->LoadTheaterImage();
		}
		keys.Switched = true;
	} else if (keys.Switched) {
		type->ROT = type->ROT != 0 ? type->ROT : keys.ROT;
		type->Arcing = type->Arcing || keys.Arcing;
		type->Vertical = type->Vertical || keys.Vertical;
		type->Inviso = type->Inviso || keys.Inviso;
		keys.Switched = false;
	}
}

} // namespace

void Read_Projectile(BulletTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Gravity", "Shrapnel.AffectsGround", "Shrapnel.AffectsBuildings", "Trajectory",
		"Trajectory.Speed", "Trajectory.Bombard.Height", "Trajectory.Straight.DetonationDistance",
		"Trajectory.Straight.ApplyRangeModifiers", "Trajectory.Straight.TargetSnapDistance",
		"Trajectory.Straight.PassThrough"};
	bool any = false;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		// gamemd's read may have given a switched-off key anew.
		auto const found = types.find(type);
		if (found != types.end()) {
			Switch_Vanilla(type, found->second);
		}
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
	if (Delta_Series() >= 4) {
		keys.Detonation = ini->ReadDouble(section, "Trajectory.Straight.DetonationDistance", keys.Detonation);
		keys.RangeModifiers = ini->ReadBool(section, "Trajectory.Straight.ApplyRangeModifiers", keys.RangeModifiers);
		keys.Snap = ini->ReadDouble(section, "Trajectory.Straight.TargetSnapDistance", keys.Snap);
		keys.PassThrough = ini->ReadBool(section, "Trajectory.Straight.PassThrough", keys.PassThrough);
	}
	Switch_Vanilla(type, keys);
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

// Where a Delta 4 Straight one's target is: the target's centre (slot 22:
// a bridge head cell's is up on the bridge), else the goal it was launched
// at.
CoordStruct Intended(BulletClass const * bullet, Flight const & flight)
{
	if (bullet->Target == nullptr) {
		return flight.Goal;
	}
	CoordStruct where{};
	bullet->Target->GetCenterCoords(&where);
	return where;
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
	// Not with gamemd's homing (ROT) or invisible flight (Delta 3: from
	// Delta 4 the read switched those off).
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
	double aimZ = flight.Goal.Z + apex;
	if (flight.Kind == 1 && Delta_Series() >= 4) {
		flight.Series4 = true;
		flight.PassThrough = keys->PassThrough;
		flight.Detonation = keys->Detonation * 256.0;
		flight.Snap = keys->Snap * 256.0;
		flight.StartX = flight.X;
		flight.StartY = flight.Y;
		flight.StartZ = flight.Z;
		if (flight.PassThrough) {
			// Level when the target stands as high as the firer (its
			// place, the ground under the launch without one).
			double const base = bullet->Owner != nullptr ? static_cast<double>(bullet->Owner->Location.Z)
				: static_cast<double>(MapClass::Instance.GetZPos(bullet->Location));
			aimZ = flight.Z + (flight.Goal.Z - base);
		}
	}
	Aim(flight, flight.Goal.X, flight.Goal.Y, aimZ);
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
	if (flight.Series4) {
		// Delta 4's Straight: checked before it moves.
		CoordStruct const aim = Intended(bullet, flight);
		bool off = false;
		if (flight.PassThrough) {
			double const dx = flight.X - flight.StartX;
			double const dy = flight.Y - flight.StartY;
			double const dz = flight.Z - flight.StartZ;
			off = flight.Detonation > 0.0 && std::sqrt(dx * dx + dy * dy + dz * dz) >= flight.Detonation;
		} else {
			off = flight.Detonation > 0.0 && Distance(flight, aim.X, aim.Y, aim.Z) <= flight.Detonation;
		}
		if (off) {
			*explode = true;
			if (flight.Snap > 0.0 && Distance(flight, aim.X, aim.Y, aim.Z) <= flight.Snap) {
				flight.X = aim.X;
				flight.Y = aim.Y;
				flight.Z = aim.Z;
			}
		} else {
			flight.X += flight.VX;
			flight.Y += flight.VY;
			flight.Z += flight.VZ;
		}
	} else if (flight.Kind == 1 || !flight.Falling) {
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
