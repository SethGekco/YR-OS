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
