#pragma once

#include "runtime/structures.h"
#include "runtime/vectorclass.h"

class ObjectClass;

// One remembered position of a trail (YRpp LineTrailNode), 0x10 bytes.
struct LineTrailNode
{
	CoordStruct Position; // +0x00
	int Value = 0;        // +0x0C
};

// The fading line a flying object drags behind it (YRpp LineTrail.h), 0x210
// bytes: 32 remembered positions, a ring whose newest node is ActiveSlot.
// Converted from gamemd 0x556A20 / 0x556B30 / 0x556B50 / 0x556DF0, the
// per-frame update 0x556B70 / 0x556D40 and the drawing 0x556C00.
class LineTrail
{
public:
	// Grey, no owner, a decrement of 16, every node at the zero position
	// (the CoordStruct at 0xABCB50) with value 0; appended to Array (when
	// the vector takes it).
	LineTrail();

	// Unlinks the owner: its LineTrailer is cleared. The trail stays in
	// Array.
	~LineTrail();

	// The amount a node's value drops per step; doubled at the lowest
	// detail level.
	void SetDecrement(int value);

	// Destroys the trails in Array and frees its storage. Quirk kept: each
	// trail is taken out of the array while the index still advances, so
	// only every second one is destroyed; the others are forgotten with
	// their owners still pointing at them.
	static void DeleteAll();

	// One frame: an owner that has moved off the newest node's position
	// starts a new node there (the ring steps back one, wrapping to 31) at
	// value 0xFF; then every node, from the newest round the ring, loses
	// Decrement, not below 0. Named by behavior.
	void Update();

	// Each trail in Array, from the last: updated, then either drawn
	// (Draw) or, ownerless with the newest node at value 0, taken out of
	// Array and its storage freed without the destructor (which would find
	// no owner to unlink). Named by behavior.
	static void UpdateAll();

	// (?) The owner unlinked (as the destructor does) and the trail taken
	// out of Array (its first entry, RemoveItem in line). No caller in the
	// executable. Named by behavior.
	void Unlink_And_Unlist();

	// (?) Whether the trail is done: no owner and the newest node's Value
	// 0 (UpdateAll's test). Named by behavior.
	bool Is_Spent() const;

	// The lines from the newest node round the ring, each to the next
	// node, in the trail's Color at the newer node's Value (DSurface::
	// DrawBlendedLine_AZ on DSurface::Composite, clipped to ViewBounds),
	// the nodes' client points at depths -2 less their heights' rise
	// (TacticalClass::AdjustForZ). The walk stops at a node still at the
	// zero position (the newest one: nothing at all), at a node whose Value
	// is 0 (it draws nothing), or back at the newest node. Named by
	// behavior.
	void Draw();

	static DynamicVectorClass<LineTrail *> Array; // 0xABCB78

	ColorStruct Color{0x80, 0x80, 0x80};  // +0x00
	ObjectClass * Owner = nullptr;        // +0x04
	int Decrement = 16;                   // +0x08
	int ActiveSlot = 0;                   // +0x0C
	LineTrailNode Trails[32] = {};        // +0x10
};
