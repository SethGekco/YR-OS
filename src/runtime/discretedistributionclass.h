#pragma once

#include "runtime/vectorclass.h"

class AITriggerTypeClass;
class BuildingTypeClass;
class CellClass;

// A weighted pick among items (YRpp DiscreteDistributionClass.h for the
// names). The executable has it for cells (0x4DD2F0, 0x4E0A00), building
// types (0x506EF0, 0x510970) and AI trigger types (0x6F0AB0, 0x6F27F0);
// those users (FootClass::PickTiberiumCell, HouseClass::PlanBaseDefense,
// TeamTypeClass::SuggestedTeams) keep the pick inline, so only the element
// and the vectors of it are declared here (YRpp has the class as its item
// vector at +0x00 and the total weight at +0x18).
template<class T>
class DiscreteDistributionClass
{
public:
	// One item and its weight. The constructor (in line in the vectors'
	// SetCapacity) sets the weight to zero and leaves the value as the
	// memory had it; the destructor is a lone `ret` (0x4E0C30, 0x50FF40,
	// 0x6F25D0), but the type has one, so an array of these is allocated
	// with its count in front (new[] here).
	template<class U>
	struct DistributionObject
	{
		DistributionObject() : Weight(0) {}
		// The element's deleting destructors (the vectors' delete[] of the
		// block calls them with flag 3): flag 2 frees the block from the
		// count in front of it with no work on the elements, flag 1 frees
		// one element; either way the destructor's own body is nothing.
		// gamemd 0x4E0DE0 DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>::~DistributionObject() (deleting)
		// gamemd 0x510460 DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>::~DistributionObject() (deleting)
		// gamemd 0x4E0C30 DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>::~DistributionObject()
		// gamemd 0x50FF40 DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>::~DistributionObject()
		// gamemd 0x6F26E0 DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>::~DistributionObject() (deleting)
		~DistributionObject() {}
		// A copy constructor of its own, member by member: the vectors'
		// GetItem copies through one address (VC6's implicit copy would
		// index the storage twice).
		DistributionObject(DistributionObject const & other) : Value(other.Value), Weight(other.Weight) {}
		DistributionObject & operator=(DistributionObject const &) = default;

		U Value;              // +0x00 (left as it was: not set by the constructor)
		unsigned int Weight;  // +0x04
	};
};

using CellDistributionObject = DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>;
using BuildingTypeDistributionObject = DiscreteDistributionClass<BuildingTypeClass>::DistributionObject<BuildingTypeClass *>;
using AITriggerTypeDistributionObject = DiscreteDistributionClass<AITriggerTypeClass>::DistributionObject<AITriggerTypeClass *>;

// The executable compares both words (the vectors' FindItemIndex and
// operator== bodies read the value, then the weight); YRpp's operator==
// answers false.
inline bool operator==(CellDistributionObject const & left, CellDistributionObject const & right)
{
	return left.Value == right.Value && left.Weight == right.Weight;
}
inline bool operator==(BuildingTypeDistributionObject const & left, BuildingTypeDistributionObject const & right)
{
	return left.Value == right.Value && left.Weight == right.Weight;
}
inline bool operator==(AITriggerTypeDistributionObject const & left, AITriggerTypeDistributionObject const & right)
{
	return left.Value == right.Value && left.Weight == right.Weight;
}

// The vector members the executable has of its own for these element types:
// they build the elements (weight zero) in an array with its count in front
// and free it as such; defined in discretedistributionclass.cpp. Modelling:
// new[] and delete[] stand in for the counted block (the host's array
// layout); only these members read the count, so no mod sees it. A vector of these must start empty
// (capacity 0) and be filled through SetCapacity or AddItem: the
// constructors are the template's, which do not build elements.
template<>
VectorClass<CellDistributionObject>::~VectorClass();
// The cells' constructor builds the elements too: VectorClass's part of
// DynamicVectorClass's (0x4E0A00, in line there), as the building types'.
template<>
VectorClass<CellDistributionObject>::VectorClass(int capacity, CellDistributionObject * items);
template<>
bool VectorClass<CellDistributionObject>::SetCapacity(int capacity, CellDistributionObject * items);
template<>
void VectorClass<CellDistributionObject>::Clear();
template<>
bool DynamicVectorClass<CellDistributionObject>::SetCapacity(int capacity, CellDistributionObject * items);
template<>
void DynamicVectorClass<CellDistributionObject>::Clear();

template<>
VectorClass<BuildingTypeDistributionObject>::~VectorClass();
// The building types' constructor is one of the executable's own too
// (0x510970): it builds the elements.
template<>
VectorClass<BuildingTypeDistributionObject>::VectorClass(int capacity, BuildingTypeDistributionObject * items);
template<>
bool VectorClass<BuildingTypeDistributionObject>::SetCapacity(int capacity, BuildingTypeDistributionObject * items);
template<>
void VectorClass<BuildingTypeDistributionObject>::Clear();
template<>
bool DynamicVectorClass<BuildingTypeDistributionObject>::SetCapacity(int capacity, BuildingTypeDistributionObject * items);
template<>
void DynamicVectorClass<BuildingTypeDistributionObject>::Clear();

template<>
VectorClass<AITriggerTypeDistributionObject>::~VectorClass();
// The AI trigger types' constructor is one of the executable's own too
// (0x6F27F0, TeamTypeClass::SuggestedTeams' list): it builds the elements.
template<>
VectorClass<AITriggerTypeDistributionObject>::VectorClass(int capacity, AITriggerTypeDistributionObject * items);
template<>
bool VectorClass<AITriggerTypeDistributionObject>::SetCapacity(int capacity, AITriggerTypeDistributionObject * items);
template<>
void VectorClass<AITriggerTypeDistributionObject>::Clear();
template<>
bool DynamicVectorClass<AITriggerTypeDistributionObject>::SetCapacity(int capacity, AITriggerTypeDistributionObject * items);
template<>
void DynamicVectorClass<AITriggerTypeDistributionObject>::Clear();
