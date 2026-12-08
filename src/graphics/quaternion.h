#pragma once

#include "core/basicstructures.h"

// A unit quaternion as the voxel renderer's matrix code uses it, 16 bytes:
// the vector part then the scalar. Name and layout from YRpp's Matrix3D.h
// (class Quaternion). Converted: FromAxis (0x646480), Slerp (0x646590),
// Trackball (0x646160).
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
	// zero axis, or one whose length is unordered, is used as it is):
	// (axis sin(angle/2), cos(angle/2)), written to `result`. A __fastcall
	// (`result` in ECX, `axis` in EDX). The x87 arithmetic is followed
	// (fpu.h: each step chopped to double, each store to float); the
	// squared length is a double, so an axis too short to square in a
	// float is still normalized.
	static Quaternion * FromAxis(Quaternion * result, Vector3D<float> const & axis, float angle);

	// The spherical interpolation from `a` to `b` by `t`, written to
	// `result`: the dot product (a double) decides. Its sum with 1 at or
	// below 1e-05, or unordered (a NaN part): (nearly) opposite, blended
	// by sin((1 - t) pi/2) and sin(t pi/2) (pi/2 as the executable's
	// double, 7 ulps short). 1 less it at or below 1e-05 (or unordered):
	// (nearly) the same, a linear blend. Else the sines over the angle
	// between them, kept as doubles. Each part is b wB + a wA stored as a
	// float. A __fastcall (`result` in ECX, `a` in EDX). The x87
	// arithmetic is followed as in FromAxis.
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

	// The virtual trackball's turn from screen point (x0, y0) to (x1, y1)
	// on a ball of `radius`, written to `result` and returned. The same
	// point (each coordinate equal, or either unordered) gives (0, 0, 0,
	// 1). Each point is lifted onto the ball: its distance d from the
	// centre (Math::sqrt of x x + y y), then z the root of radius radius -
	// d d when d is below radius * 0.70710677 stored as a float (or
	// unordered), else (radius * 0.70710677)^2 / d (the hyperbolic sheet,
	// the product kept on the x87). The first point's z is stored as a
	// float, the second's kept. The axis is p1 x p0 (each part stored as a
	// float), normalized (through the float Vector3D constructor 0x43A0B0)
	// unless its length is 0 or unordered; the angle is twice the asin
	// (0x4CAD80) of |p0 - p1| / (radius + radius), clamped to [-1, 1] (an
	// unordered ratio gives -1), stored as a float. The result is the axis
	// scaled (Scale) by the float sine of half the angle (0x4CACB0), W the
	// cosine (0x4CAD00). No caller in the executable. The x87 arithmetic is
	// followed (fpu.h, Math's table routines). A __fastcall free function
	// in the original (`result` in ECX, the floats on the stack).
	static Quaternion * Trackball(Quaternion * result, float x0, float y0, float x1, float y1, float radius);

	// (?) Each part divided by the squared length ((X X + Y Y) + Z Z) +
	// W W, kept on the x87) unless that is 0 or unordered (0x645C70, a
	// __thiscall). Quirk kept: divided by the squared length, not the
	// length (as Multiply). Named by behavior.
	void Normalize();

	// (?) The value of part `index` (0 X, 1 Y, 2 Z, 3 W), unchecked
	// (0x645D10; Component answers its address). Named by behavior.
	float Get(int index) const;

	// (?) This quaternion negated when that brings it nearer `other`
	// (0x645D60, a __thiscall answering this): the products this times
	// `other`'s conjugate and minus this times it (Multiply, each divided
	// by its squared length), their squared lengths summed W, Z, Y, X on
	// the x87; negated (fchs on each part) when the first is greater (not
	// when equal, smaller or unordered). Named by behavior.
	Quaternion & Nearest(Quaternion const & other);

	// (?) `a` times the conjugate of `b` (Multiply), written to `result`
	// and returned (0x646040, a __fastcall: `result` in ECX, `a` in EDX
	// passed on to Multiply as it came, `b` on the stack). Named by
	// behavior.
	static Quaternion * Divide(Quaternion * result, Quaternion const * a, Quaternion const * b);

	// (?) The conjugate of `q`, (-X, -Y, -Z, W), written to `result` and
	// returned (a __fastcall: `result` in ECX, `q` in EDX; read whole
	// before it is written). Two copies of the same instructions:
	// Conjugate (0x6460C0, Nearest calls it) and Inverse (0x646110, no
	// caller; the inverse of a unit quaternion). Named by behavior.
	static Quaternion * Conjugate(Quaternion * result, Quaternion const * q);
	static Quaternion * Inverse(Quaternion * result, Quaternion const * q);

	float X;  // +0x00
	float Y;  // +0x04
	float Z;  // +0x08
	float W;  // +0x0C
};
static_assert(sizeof(Quaternion) == 0x10);
