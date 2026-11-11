#pragma once

#include "core/basicstructures.h"
#include "graphics/quaternion.h"
#include "runtime/structures.h"

struct Matrix3D;

// The physics of a tumbling, bouncing object (YRpp BounceClass.h), 0x50
// bytes: three doubles of parameters, a float position and velocity, two
// quaternions. Only what the converted functions touch is declared (MERGE:
// Update).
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

	// The position as integer leptons, each float truncated.
	CoordStruct * GetCoords(CoordStruct * result) const;

	// The rotation matrix of the current angle.
	Matrix3D * GetDrawingMatrix(Matrix3D * result) const;

	double Elasticity = 0.0;        // +0x00  speed kept when bouncing off the ground
	double Gravity = 0.0;           // +0x08  taken off the Z speed every frame
	double MaxVelocity = 0.0;       // +0x10  0 for no cap
	Vector3D<float> Coords{};       // +0x18  the position, with precision
	Vector3D<float> Velocity{};     // +0x24
	Quaternion CurrentAngle{};      // +0x30  the angle drawn
	Quaternion AngularVelocity{};   // +0x40  its change per frame
};
