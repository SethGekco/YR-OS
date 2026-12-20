#pragma once

// Library Delta 6: Phobos 0.5 (2026, the release branch until its stable
// is published), series P6 (docs/LIBRARIES.md "Delta 6"). Delta 5's keys
// and fixes go on in it; where 0.5 changed one of them (a renamed or
// redefined key, a new default), the earlier series keeps its own and
// this one asks for the new. Read by gamemd's own files: forward
// declarations only (VC6).

class BulletTypeClass;
class INIClass;
template <typename T> struct Vector3D;

namespace Library {
namespace Delta6 {

// Delta_Series() is 6 or more.
bool In_Series();

// A key 0.5 renamed "for consistency" (its migration notes): the name to
// read in `section`. Before Delta 6 the old one. From Delta 6 the new one,
// unless only the old one is given there, which is still read and noted
// in debug.log (the new one wins when both are).
char const * Key(INIClass * ini, char const * section, char const * newer, char const * older);
// Whether `newer` is given in `section` and read (Delta 6 on): for the
// readers' checks of whether a section holds any of their keys.
bool Given(INIClass * ini, char const * section, char const * newer);

// The projectiles' keys (delta6projectiles.cpp): VerticalInitialFacing=
// and Vertical.AircraftFix=, read by Read_Bullet_Type.
void Read_Projectile(BulletTypeClass * type, INIClass * ini);
// TechnoClass::Fire: whether the shot takes gamemd's voxel pitch (straight
// down at a target below, else level). Before Delta 6 the type's Voxel=;
// from Delta 6 its VerticalInitialFacing=, Voxel= or Vertical= by default.
bool Initial_Facing(BulletTypeClass const * type);
// AircraftClass::Fire: whether a Vertical= shot is to drop straight down
// (Vertical.AircraftFix=, yes; Delta 6) in place of gamemd's turns.
bool Aircraft_Drop(BulletTypeClass const * type);
// The velocity straight down, its length kept.
void Drop_Straight(Vector3D<double> & velocity);

// Each file's state, emptied by Reset.
void Reset_Projectiles();
// Library::Clear: all of Delta 6's state.
void Reset();

} // namespace Delta6
} // namespace Library
