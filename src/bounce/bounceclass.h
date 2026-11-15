#pragma once

#include "core/basicstructures.h"
#include "graphics/quaternion.h"
#include "runtime/structures.h"

struct Matrix3D;

// The physics of a tumbling, bouncing object (YRpp BounceClass.h), 0x50
// bytes: three doubles of parameters, a float position and velocity, two
// quaternions.
class BounceClass
{
public:
	// Starts the tumble: the three parameters, the position (the integer
	// coordinates as floats) and the velocity as given; the angle that of
	// the identity matrix; the angular velocity a turn of
	// `angularVelocity` radians (as a float) a frame about a random axis:
	// three draws of the scenario's random numbers from -65535 to 65535,
	// each times 1/65535 (the first draw is the axis's Z, the third its
	// X), normalized unless all three are 0.
	void Initialize(CoordStruct const & coords, double elasticity, double gravity, double maxVelocity,
		Vector3D<float> const & velocity, double angularVelocity);

	// (?) Initialize with a random throw: a speed between `minSpeed` and
	// `maxSpeed` (the scenario's random numbers, 0 .. 0x7FFFFFFE over
	// 2^31), times 3; a heading of one turn times a second draw; an
	// elevation of a quarter turn times one plus a third draw, over 4 (45
	// to 90 degrees); the velocity (cos elevation cos heading, cos
	// elevation sin heading, sin elevation) times the speed, as floats;
	// then Initialize with `elasticity`, gravity 3, no speed cap and no
	// spin. `unused` is not read. No caller in the executable. Named by
	// behavior.
	void InitializeRandom(CoordStruct const & coords, double elasticity, double unused, double minSpeed,
		double maxSpeed);

	// The position as integer leptons, each float truncated.
	CoordStruct * GetCoords(CoordStruct * result) const;

	// The rotation matrix of the current angle.
	Matrix3D * GetDrawingMatrix(Matrix3D * result) const;

	// YRpp's BounceClass::Status, what Update answers.
	enum : int {
		StatusNone = 0,   // in the air, or resting on the ground without a bounce
		StatusBounce = 1, // bounced (off the ground, a bridge or a cliff) and still lively
		StatusImpact = 2, // too little left (Energy below 2.5)
	};

	// The tumble's frame (YRpp's name). Gravity comes off the Z speed (the
	// speed cap is a no-op: the velocity is scaled by its length over
	// itself), the position moves by the velocity. Falling through a bridge
	// deck from above puts it on the deck; rising into one from below puts
	// it 20 leptons under the deck. Otherwise, at or under the ground (or
	// within 150 leptons above it over a building or a wall, but not over a
	// laser fence post of frame 8 or more, nor a building that is a
	// vehicle) it is put on the ground when less than 100 leptons under it,
	// and bounces: the velocity is turned into the frame of the cell's
	// slope, kept by Elasticity, its Z reversed there, and turned back; the
	// spin is reversed. A bounce that climbs two levels or more onto a
	// cliff while it was falling and went up (or, not falling fast, went
	// more than a lepton above where its speed would have taken it) is
	// undone: position and velocity go back, and when the cliff has a
	// direction (CellClass::GetCliffDirection) the velocity is turned by
	// that direction's matrix and kept by Elasticity. Each frame the angle
	// turns by the spin. The answer is StatusImpact when Energy is below
	// 2.5, else StatusBounce after a bounce and StatusNone without one.
	int Update();

	// (?) How lively the tumble still is (named by behavior): the length of
	// (vx, vy, h * Gravity + vz), truncated, where vx, vy are the velocity's
	// truncated X and Y, h the truncated height above the ground (above
	// the bridge deck over a bridge, when that high) and vz the Z speed.
	int Energy() const;

	// The end of Update's frame, shared by its two ways out (not a function
	// of the executable): the angle times the spin.
	void CurrentAngleTurns();

	double Elasticity = 0.0;        // +0x00  speed kept when bouncing off the ground
	double Gravity = 0.0;           // +0x08  taken off the Z speed every frame
	double MaxVelocity = 0.0;       // +0x10  0 for no cap
	Vector3D<float> Coords{};       // +0x18  the position, with precision
	Vector3D<float> Velocity{};     // +0x24
	Quaternion CurrentAngle{};      // +0x30  the angle drawn
	Quaternion AngularVelocity{};   // +0x40  its change per frame
};
