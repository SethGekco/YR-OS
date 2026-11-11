#include "linetrail/linetrail.h"

#include "game/gameoptionsclass.h"
#include "object/objectclass.h"

DynamicVectorClass<LineTrail *> LineTrail::Array;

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

// gamemd 0x556B50 LineTrail::SetDecrement(int)
void LineTrail::SetDecrement(int value)
{
	if (GameOptionsClass::Instance.DetailLevel == 0) {
		value <<= 1;
	}
	Decrement = value;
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
