#include "map/waypointpathclass.h"

DynamicVectorClass<WaypointPathClass *> WaypointPathClass::Array;

// gamemd 0x763730 WaypointPathClass::WaypointPathClass()
WaypointPathClass::WaypointPathClass()
	: AbstractClass()
	, CurrentWaypointIndex(-1)
	, Waypoints()  // empty, increment 10
{
	// The inlined DynamicVectorClass::AddItem, as in the constructor below.
	Array.AddItem(this);
}

// gamemd 0x763810 WaypointPathClass::WaypointPathClass(int index)
WaypointPathClass::WaypointPathClass(int index)
	: AbstractClass()
	, CurrentWaypointIndex(-1)
	, Waypoints()  // empty, increment 10, as the inlined vector constructor leaves it
{
	if (index < 0 || index > 11) {
		return;
	}
	// The inlined DynamicVectorClass::AddItem: the path is dropped when the
	// vector is full and may not grow.
	Array.AddItem(this);
}

// gamemd 0x763980 WaypointPathClass::GetWaypoint(int index) const
WaypointClass * WaypointPathClass::GetWaypoint(int index) const
{
	if (index >= 0 && index < Waypoints.Count) {
		return Waypoints.Items + index;
	}
	return nullptr;
}

// gamemd 0x763BA0 WaypointPathClass::GetWaypointAfter(WaypointClass const * waypoint) const
WaypointClass * WaypointPathClass::GetWaypointAfter(WaypointClass const * waypoint) const
{
	// DynamicVectorClass<WaypointClass>::ID(WaypointClass const *) (vtable
	// slot 5, 0x763F30, no pseudocode): the byte distance from Items
	// divided by 12, unsigned; 0 while the vector is not initialized.
	unsigned index = 0;
	if (Waypoints.IsInitialized) {
		index = static_cast<unsigned>(
			reinterpret_cast<char const *>(waypoint) - reinterpret_cast<char const *>(Waypoints.Items)) / sizeof(WaypointClass);
	}
	int next = static_cast<int>(index) + 1;
	if (CurrentWaypointIndex != -1 && next == Waypoints.Count) {
		next = CurrentWaypointIndex;
	}
	if (next >= 0 && next < Waypoints.Count) {
		return Waypoints.Items + next;
	}
	return nullptr;
}

// gamemd 0x763A50 WaypointPathClass::WaypointExistsAt(WaypointClass const * waypoint)
bool WaypointPathClass::WaypointExistsAt(WaypointClass const * waypoint)
{
	// Leptons to cells: divided by 256 toward zero, compared as shorts.
	short const x = static_cast<short>(waypoint->X / 256);
	short const y = static_cast<short>(waypoint->Y / 256);
	for (int i = 0; i < Waypoints.Count; ++i) {
		WaypointClass const & candidate = Waypoints.Items[i];
		if (static_cast<short>(candidate.X / 256) == x && static_cast<short>(candidate.Y / 256) == y) {
			CurrentWaypointIndex = i;
			return true;
		}
	}
	return false;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for WaypointClass: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7642B0 VectorClass<WaypointClass>::GetItemIndex(WaypointClass const *) const
// gamemd 0x763F30 VectorClass<WaypointClass>::GetItemIndex(WaypointClass const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WaypointClass>::GetItemIndex(WaypointClass const *) const;
// gamemd 0x7640B0 VectorClass<WaypointClass>::operator==(VectorClass<WaypointClass> const &) const
template bool VectorClass<WaypointClass>::operator==(VectorClass<WaypointClass> const &) const;
// gamemd 0x764260 VectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const
template int VectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const;
// gamemd 0x763F60 VectorClass<WaypointClass>::GetItem(int) const
template WaypointClass VectorClass<WaypointClass>::GetItem(int) const;

// The vector functions the executable holds for WaypointPathClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7646C0 VectorClass<WaypointPathClass *>::~VectorClass() (deleting)
// gamemd 0x764710 DynamicVectorClass<WaypointPathClass *>::~DynamicVectorClass() (deleting)
template VectorClass<WaypointPathClass *>::~VectorClass();
// gamemd 0x764460 VectorClass<WaypointPathClass *>::operator==(VectorClass<WaypointPathClass *> const &) const
template bool VectorClass<WaypointPathClass *>::operator==(VectorClass<WaypointPathClass *> const &) const;
// gamemd 0x7644A0 VectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *)
template bool VectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *);
// gamemd 0x7645E0 DynamicVectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *)
template bool DynamicVectorClass<WaypointPathClass *>::SetCapacity(int, WaypointPathClass * *);
// gamemd 0x764550 VectorClass<WaypointPathClass *>::Clear()
template void VectorClass<WaypointPathClass *>::Clear();
// gamemd 0x763F90 DynamicVectorClass<WaypointPathClass *>::Clear()
template void DynamicVectorClass<WaypointPathClass *>::Clear();
// gamemd 0x764580 VectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const
template int VectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const;
// gamemd 0x764690 DynamicVectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const
template int DynamicVectorClass<WaypointPathClass *>::FindItemIndex(WaypointPathClass * const &) const;
// gamemd 0x7645C0 VectorClass<WaypointPathClass *>::GetItemIndex(WaypointPathClass * const *) const
// gamemd 0x763FC0 VectorClass<WaypointPathClass *>::GetItemIndex(WaypointPathClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WaypointPathClass *>::GetItemIndex(WaypointPathClass * const *) const;
// gamemd 0x763FE0 VectorClass<WaypointPathClass *>::GetItem(int) const
template WaypointPathClass * VectorClass<WaypointPathClass *>::GetItem(int) const;
