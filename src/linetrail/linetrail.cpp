#include "linetrail/linetrail.h"

#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "tactical/tacticalclass.h"

#include <new>

// gamemd 0x5569A0 LineTrail::Array initializer (?)
// gamemd 0x5569E0 LineTrail::Array exit routine (?)
DynamicVectorClass<LineTrail *> LineTrail::Array; // 0xABCB78

namespace {

// Whether a node is still at the zero position (the CoordStruct at
// 0xABCB50, compared X, Y, Z).
bool AtZero(CoordStruct const & position)
{
	return position.X == 0 && position.Y == 0 && position.Z == 0;
}

} // namespace

// gamemd 0x556A20 LineTrail::LineTrail()
LineTrail::LineTrail()
{
	Color.R = 0x80;
	Color.G = 0x80;
	Color.B = 0x80;
	Owner = nullptr;
	Decrement = 16;
	ActiveSlot = 0;
	for (LineTrailNode & node : Trails) {
		node.Position = CoordStruct{0, 0, 0}; // the zero position at 0xABCB50
		node.Value = 0;
	}
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x556B30 LineTrail::~LineTrail()
LineTrail::~LineTrail()
{
	if (Owner != nullptr) {
		Owner->LineTrailer = nullptr;
		Owner = nullptr;
	}
}

// gamemd 0x556AD0 LineTrail::Unlink_And_Unlist() (?)
void LineTrail::Unlink_And_Unlist()
{
	if (Owner != nullptr) { // +0x04
		Owner->LineTrailer = nullptr; // +0xA8
		Owner = nullptr;
	}
	LineTrail * const self = this;
	int const index = Array.FindItemIndex(self); // slot 4
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
}

// gamemd 0x556D20 LineTrail::Is_Spent() const (?)
bool LineTrail::Is_Spent() const
{
	return Owner == nullptr && Trails[ActiveSlot].Value == 0; // +0x04; +0x1C + ActiveSlot * 0x10
}

// gamemd 0x556B50 LineTrail::SetDecrement(int)
void LineTrail::SetDecrement(int value)
{
	if (GameOptionsClass::Instance.DetailLevel == 0) {
		value <<= 1;
	}
	Decrement = value;
}

// gamemd 0x556B70 LineTrail::Update() (?)
void LineTrail::Update()
{
	if (Owner != nullptr) {
		CoordStruct const where = Owner->Location; // +0x9C
		LineTrailNode const & newest = Trails[ActiveSlot]; // +0x10 + ActiveSlot * 0x10
		if (where.X != newest.Position.X || where.Y != newest.Position.Y || where.Z != newest.Position.Z) {
			--ActiveSlot; // +0x0C
			if (ActiveSlot < 0) {
				ActiveSlot = 31;
			}
			LineTrailNode & fresh = Trails[ActiveSlot];
			fresh.Value = 0xFF;
			fresh.Position = where;
		}
	}
	// Round the ring once from the newest node. ActiveSlot is always 0 to
	// 31 here (the constructor and the step above keep it so).
	int slot = ActiveSlot;
	do {
		LineTrailNode & node = Trails[slot];
		node.Value -= Decrement; // +0x08
		if (node.Value < 0) {
			node.Value = 0;
		}
		if (++slot >= 32) {
			slot = 0;
		}
	} while (slot != ActiveSlot);
}

// gamemd 0x556D40 LineTrail::UpdateAll() (?)
void LineTrail::UpdateAll()
{
	// The count is read once; a removal only moves the entries above the
	// current one, which have been visited.
	for (int i = Array.Count - 1; i >= 0; --i) {
		LineTrail * const trail = Array.Items[i];
		if constexpr (Fixes::Enabled) {
			// FIX LineTrailNullEntry: the executable updates the entry
			// before its own null test, so a null entry faults there; this
			// passes it over.
			if (trail == nullptr) {
				continue;
			}
		}
		trail->Update();
		if (trail->Owner == nullptr && trail->Trails[trail->ActiveSlot].Value == 0) {
			// The vector's removal, inlined (FindItemIndex through the
			// vtable), then the storage freed with no destructor.
			int const index = Array.FindItemIndex(trail);
			if (index != -1 && index < Array.Count) {
				--Array.Count;
				for (int k = index; k < Array.Count; ++k) {
					Array.Items[k] = Array.Items[k + 1];
				}
			}
			::operator delete(trail); // 0x7C8B3D
		} else {
			trail->Draw();
		}
	}
}

// gamemd 0x556C00 LineTrail::Draw() (?)
void LineTrail::Draw()
{
	int const newest = ActiveSlot; // +0x0C
	LineTrailNode const * previous = &Trails[newest];
	int slot = newest + 1;
	if (slot >= 32) {
		slot = 0;
	}
	if (AtZero(previous->Position)) {
		return;
	}
	while (previous->Value != 0) {
		LineTrailNode const * const current = &Trails[slot];
		if (AtZero(current->Position)) {
			return;
		}
		if constexpr (Fixes::Enabled) {
			// FIX LineTrailNoTactical: without a tactical view the
			// executable converts through null (a fault); this draws
			// nothing more.
			if (TacticalClass::Instance == nullptr) {
				return;
			}
		}
		Point2D from;
		Point2D to;
		TacticalClass::Instance->CoordsToClient(&previous->Position, &from); // 0x887324; 0x6D2140, the answer not read
		TacticalClass::Instance->CoordsToClient(&current->Position, &to);
		int const fromZ = -2 - TacticalClass::AdjustForZ(previous->Position.Z); // 0x6D20E0
		int const toZ = -2 - TacticalClass::AdjustForZ(current->Position.Z);
		DSurface::DrawBlendedLine_AZ(DSurface::Composite, &DSurface::ViewBounds, &from, &to, &Color, previous->Value,
			fromZ, toZ); // 0x88731C, 0x886FA0; 0x4BEAC0
		if (++slot >= 32) {
			slot = 0;
		}
		if (slot == ActiveSlot) {
			return;
		}
		previous = current;
	}
}

// gamemd 0x556DF0 LineTrail::DeleteAll()
void LineTrail::DeleteAll()
{
	// The index advances although the trail at it has just been removed:
	// the one that moved into its place is skipped.
	for (int i = 0; i < Array.Count; ++i) {
		LineTrail * const trail = Array.Items[i];
		if (trail == nullptr) {
			continue;
		}
		// The destructor, inlined, then the removal from the array
		// (FindItemIndex through the vtable).
		if (trail->Owner != nullptr) {
			trail->Owner->LineTrailer = nullptr;
			trail->Owner = nullptr;
		}
		int const index = Array.FindItemIndex(trail);
		if (index != -1 && index < Array.Count) {
			--Array.Count;
			for (int k = index; k < Array.Count; ++k) {
				Array.Items[k] = Array.Items[k + 1];
			}
		}
		// The storage is freed after the inlined destructor; `delete`
		// here runs the same unlinking a second time on cleared fields.
		delete trail;
	}
	// The vector's Clear, inlined: the skipped trails are dropped.
	Array.Count = 0;
	if (Array.Items != nullptr && Array.IsAllocated) {
		::operator delete(Array.Items);
		Array.Items = nullptr;
	}
	Array.IsAllocated = false;
	Array.Capacity = 0;
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to LineTrail; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x556F50 VectorClass<LineTrail *>::SetCapacity(int, LineTrail * *)
template bool VectorClass<LineTrail *>::SetCapacity(int, LineTrail * *);
// gamemd 0x557000 VectorClass<LineTrail *>::Clear()
template void VectorClass<LineTrail *>::Clear();
// gamemd 0x557090 DynamicVectorClass<LineTrail *>::SetCapacity(int, LineTrail * *)
template bool DynamicVectorClass<LineTrail *>::SetCapacity(int, LineTrail * *);
// gamemd 0x556EB0 DynamicVectorClass<LineTrail *>::Clear()
template void DynamicVectorClass<LineTrail *>::Clear();
// gamemd 0x557140 DynamicVectorClass<LineTrail *>::FindItemIndex(LineTrail * const &) const
template int DynamicVectorClass<LineTrail *>::FindItemIndex(LineTrail * const &) const;

#include "runtime/vectorclass.h"

// The vector functions the executable holds for LineTrail *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x557170 VectorClass<LineTrail *>::~VectorClass() (deleting)
// gamemd 0x5571C0 DynamicVectorClass<LineTrail *>::~DynamicVectorClass() (deleting)
template VectorClass<LineTrail *>::~VectorClass();
// gamemd 0x556F10 VectorClass<LineTrail *>::operator==(VectorClass<LineTrail *> const &) const
template bool VectorClass<LineTrail *>::operator==(VectorClass<LineTrail *> const &) const;
// gamemd 0x557030 VectorClass<LineTrail *>::FindItemIndex(LineTrail * const &) const
template int VectorClass<LineTrail *>::FindItemIndex(LineTrail * const &) const;
// gamemd 0x557070 VectorClass<LineTrail *>::GetItemIndex(LineTrail * const *) const
// gamemd 0x556EE0 VectorClass<LineTrail *>::GetItemIndex(LineTrail * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LineTrail *>::GetItemIndex(LineTrail * const *) const;
// gamemd 0x556F00 VectorClass<LineTrail *>::GetItem(int) const
template LineTrail * VectorClass<LineTrail *>::GetItem(int) const;
