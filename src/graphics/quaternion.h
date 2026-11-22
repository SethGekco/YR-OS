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

	// (?) The address of part `index` (0 X, 1 Y, 2 Z, 3 W); the index is
	// not checked, as in the original. Named by behavior.
	float * Component(int index);

	// (?) The product a * b (the vector part a.W b + b.W a + a x b, the
	// scalar a.W b.W - a . b) divided by its squared length when that is
	// not 0, written to `result` and returned. Quirk kept: divided by the
	// squared length, not the length. The x87 arithmetic is followed
	// (fpu.h: each step chopped to double, each store to float). A
	// __fastcall free function in the original (`result` in ECX, `a` in
	// EDX, `b` on the stack). Named by behavior.
	static Quaternion * Multiply(Quaternion * result, Quaternion const * a, Quaternion const * b);

	// (?) The four parts set as given (the voxel renderer's 0x754CB0 sets
	// its quaternions through it; wave 22u). Named by behavior.
	void Set(float x, float y, float z, float w);

	// (?) Each part multiplied by `factor` (Trackball 0x646160 scales its
	// result; wave 22u). The x87 product of two floats is exact; the store
	// chops it to float (fpu.h). Named by behavior.
	void Scale(float factor);

	float X;  // +0x00
	float Y;  // +0x04
	float Z;  // +0x08
	float W;  // +0x0C
};
static_assert(sizeof(Quaternion) == 0x10);
