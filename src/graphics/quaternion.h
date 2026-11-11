#pragma once

#include "core/basicstructures.h"

// A unit quaternion as the voxel renderer's matrix code uses it, 16 bytes:
// the vector part then the scalar. Name and layout from YRpp's Matrix3D.h
// (class Quaternion). Converted: FromAxis (0x646480), Slerp (0x646590).
struct Quaternion
{
	// Nothing set (value-initialization gives zeros).
	Quaternion() = default;

	// (?) The four parts as given. The executable's one out-of-line copy
	// stores four words (the identity (0, 0, 0, 1) of the BounceClass
	// quaternions goes through it); Ghidra's library match calls it
	// CRect::CRect.
	// gamemd 0x645C30 Quaternion::Quaternion(float, float, float, float) (?)
	Quaternion(float x, float y, float z, float w) : X(x), Y(y), Z(z), W(w) {}

	// The rotation of `angle` radians about `axis` (normalized first; a
	// zero axis is used as it is): (axis sin(angle/2), cos(angle/2)),
	// written to `result`. Float policy: the x87 works in 80 bits and
	// rounds each store to float; computed in double here and stored as
	// float.
	static Quaternion * FromAxis(Quaternion * result, Vector3D<float> const & axis, float angle);

	// The spherical interpolation from `a` to `b` by `t`, written to
	// `result`: a linear blend when the two are (nearly) equal, a blend by
	// sin((1 - t) pi/2) and sin(t pi/2) when they are (nearly) opposite,
	// else the usual sines over the angle between them. Float policy as
	// FromAxis.
	static Quaternion * Slerp(Quaternion * result, Quaternion const & a, Quaternion const & b, float t);

	// (?) The assignment that answers by value: this quaternion becomes
	// `other`, and a copy of it is written to `result` (returned). The
	// four floats travel through the x87 into this quaternion and as
	// plain words into `result`. Named by behavior.
	Quaternion * Assign(Quaternion * result, Quaternion const & other);

	float X;  // +0x00
	float Y;  // +0x04
	float Z;  // +0x08
	float W;  // +0x0C
};
static_assert(sizeof(Quaternion) == 0x10);
