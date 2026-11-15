#include "session/nodenametype.h"

DynamicVectorClass<NodeNameType *> NodeNameType::Array;
NodeNameType * NodeNameType::OpenObserverSlot = nullptr; // 0xAC11B4

// gamemd 0x696F10 NodeNameType::GetCountry() const
// (?) named by behavior, see the header
int NodeNameType::GetCountry() const
{
	if (InitialCountry != Random) {
		return Country;
	}
	return Random;
}

// gamemd 0x696F20 NodeNameType::GetColor() const
// (?) named by behavior, see the header
int NodeNameType::GetColor() const
{
	if (InitialColor != Random) {
		return Color;
	}
	return Random;
}

// gamemd 0x696F30 NodeNameType::GetPickedColor() const (?)
int NodeNameType::GetPickedColor() const
{
	if (InitialColor != Random || Color != -1) { // +0x57, +0x53
		return Color;
	}
	return Random;
}

// gamemd 0x696F50 NodeNameType::GetStartPoint() const
// (?) named by behavior, see the header
int NodeNameType::GetStartPoint() const
{
	// Unlike the country and color, a pair marked random but holding a real
	// value (not the -1 placeholder) reports that value.
	if (InitialStartPoint != Random || StartPoint != -1) {
		return StartPoint;
	}
	return Random;
}

// gamemd 0x696F70 NodeNameType::GetTeam() const
// (?) named by behavior, see the header
int NodeNameType::GetTeam() const
{
	if (InitialTeam != Random || Team != -1) {
		return Team;
	}
	return Random;
}

// gamemd 0x696F90 NodeNameType::SetCountry(int country)
// (?) named by behavior, see the header
void NodeNameType::SetCountry(int country)
{
	if (country == Random) {
		Country = 0;  // the country placeholder is 0, the others' is -1
		InitialCountry = Random;
		return;
	}
	Country = country;
	InitialCountry = -1;
}

// gamemd 0x696FC0 NodeNameType::SetColor(int color)
// (?) named by behavior, see the header
void NodeNameType::SetColor(int color)
{
	if (color == Random) {
		Color = -1;
		InitialColor = Random;
		return;
	}
	Color = color;
	InitialColor = -1;
}

// gamemd 0x696FF0 NodeNameType::SetStartPoint(int startPoint)
// (?) named by behavior, see the header
void NodeNameType::SetStartPoint(int startPoint)
{
	if (startPoint == Random) {
		StartPoint = -1;
		InitialStartPoint = Random;
		return;
	}
	StartPoint = startPoint;
	InitialStartPoint = -1;
}

// gamemd 0x697020 NodeNameType::SetTeam(int team)
// (?) named by behavior, see the header
void NodeNameType::SetTeam(int team)
{
	if (team == Random) {
		Team = -1;
		InitialTeam = Random;
		return;
	}
	Team = team;
	InitialTeam = -1;
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for NodeNameType *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x5C58A0 VectorClass<NodeNameType *>::~VectorClass() (deleting)
// gamemd 0x5C58F0 DynamicVectorClass<NodeNameType *>::~DynamicVectorClass() (deleting)
template VectorClass<NodeNameType *>::~VectorClass();
// gamemd 0x5C5390 VectorClass<NodeNameType *>::operator==(VectorClass<NodeNameType *> const &) const
template bool VectorClass<NodeNameType *>::operator==(VectorClass<NodeNameType *> const &) const;
// gamemd 0x5C53D0 VectorClass<NodeNameType *>::SetCapacity(int, NodeNameType * *)
template bool VectorClass<NodeNameType *>::SetCapacity(int, NodeNameType * *);
// gamemd 0x5C5510 DynamicVectorClass<NodeNameType *>::SetCapacity(int, NodeNameType * *)
template bool DynamicVectorClass<NodeNameType *>::SetCapacity(int, NodeNameType * *);
// gamemd 0x5C5480 VectorClass<NodeNameType *>::Clear()
template void VectorClass<NodeNameType *>::Clear();
// gamemd 0x5C5070 DynamicVectorClass<NodeNameType *>::Clear()
template void DynamicVectorClass<NodeNameType *>::Clear();
// gamemd 0x5C54B0 VectorClass<NodeNameType *>::FindItemIndex(NodeNameType * const &) const
template int VectorClass<NodeNameType *>::FindItemIndex(NodeNameType * const &) const;
// gamemd 0x5C55C0 DynamicVectorClass<NodeNameType *>::FindItemIndex(NodeNameType * const &) const
template int DynamicVectorClass<NodeNameType *>::FindItemIndex(NodeNameType * const &) const;
// gamemd 0x5C54F0 VectorClass<NodeNameType *>::GetItemIndex(NodeNameType * const *) const
// gamemd 0x5C50A0 VectorClass<NodeNameType *>::GetItemIndex(NodeNameType * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<NodeNameType *>::GetItemIndex(NodeNameType * const *) const;
// gamemd 0x5C50C0 VectorClass<NodeNameType *>::GetItem(int) const
template NodeNameType * VectorClass<NodeNameType *>::GetItem(int) const;
