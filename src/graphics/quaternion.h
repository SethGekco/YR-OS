#pragma once

// A unit quaternion as the voxel renderer's matrix code uses it, 16 bytes:
// the vector part then the scalar. Name and layout from YRpp's Matrix3D.h
// (class Quaternion). Its own methods (0x646480 FromAxis, 0x646590 Slerp)
// are not converted yet.
struct Quaternion
{
	float X;  // +0x00
	float Y;  // +0x04
	float Z;  // +0x08
	float W;  // +0x0C
};
static_assert(sizeof(Quaternion) == 0x10);
