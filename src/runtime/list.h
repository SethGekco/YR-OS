#pragma once

#include "runtime/genericlist.h"

// The typed wrappers over GenericNode / GenericList (names from YRpp
// GenericList.h). They add no data, only casts, so the executable has one
// constructor and one destructor per instantiation and nothing else.

// Whether `node` is a member of a list: both links set. The end sentinels
// have one null link each, so a walk stops on them; test a node with this
// before casting it to the list's element type (the sentinel is a plain
// GenericNode).
inline bool IsLinked(GenericNode const * node)
{
	return node != nullptr && node->Next() != nullptr && node->Prev() != nullptr;
}

template<class T>
class Node : public GenericNode
{
public:
	Node() = default;

	T * Next() const { return static_cast<T *>(NextNode); }
	T * Prev() const { return static_cast<T *>(PrevNode); }

	// A node is in a list when both links are set (the sentinels at either
	// end have one null link each).
	bool IsValid() const { return NextNode != nullptr && PrevNode != nullptr; }

	// Takes the node out of its list. Inlined by the executable into every
	// destructor of a node (there is no GenericNode::Unlink function).
	void Unlink()
	{
		if (IsValid()) {
			PrevNode->NextNode = NextNode;
			NextNode->PrevNode = PrevNode;
			PrevNode = nullptr;
			NextNode = nullptr;
		}
	}
};

template<class T>
class List : public GenericList
{
public:
	List();
	~List() override;

	// The first / last element, or the far sentinel (not an element: see
	// IsLinked) when the list is empty.
	T * First() const { return static_cast<T *>(FirstNode.Next()); }
	T * Last() const { return static_cast<T *>(LastNode.Prev()); }

	// The same as untyped links, for walks that must test the sentinel
	// before casting.
	GenericNode * FirstLink() const { return FirstNode.Next(); }

	// Links `node` after the last node (before the end sentinel).
	void AddTail(GenericNode * node) { LastNode.Prev()->Link(node); }
};

// gamemd 0x52AF50 List<INIClass::INIEntry>::List()
// gamemd 0x49E8E0 List<INIClass::INISection>::List()
// The GenericList constructor (0x52ACE0) inlined, then this class's vtable.
template<class T>
List<T>::List()
{
}

// gamemd 0x52AFC0 List<INIClass::INIEntry>::~List()
// gamemd 0x40E4C0 List<INIClass::INISection>::~List() (deleting)
// (0x40E4C0 is slot 0 of the section list's vtable, 0x7E1AFC: the same
// body with the delete flag; INIClass's destructor runs the list's in
// line, so nothing calls it.)
// Unlinks every node still in the list, from the front; the nodes themselves
// are not deleted. Then the sentinels are unlinked from each other.
template<class T>
List<T>::~List()
{
	while (FirstNode.Next() != nullptr && FirstNode.Next()->Next() != nullptr && FirstNode.Next()->Prev() != nullptr) {
		GenericNode * node = FirstNode.Next();
		node->PrevNode->NextNode = node->NextNode;
		node->NextNode->PrevNode = node->PrevNode;
		node->NextNode = nullptr;
		node->PrevNode = nullptr;
	}
	// The sentinel destructors (inlined) unlink LastNode, then FirstNode.
	if (LastNode.NextNode != nullptr && LastNode.PrevNode != nullptr) {
		LastNode.PrevNode->NextNode = LastNode.NextNode;
		LastNode.NextNode->PrevNode = LastNode.PrevNode;
		LastNode.NextNode = nullptr;
		LastNode.PrevNode = nullptr;
	}
	if (FirstNode.NextNode != nullptr && FirstNode.PrevNode != nullptr) {
		FirstNode.PrevNode->NextNode = FirstNode.NextNode;
		FirstNode.NextNode->PrevNode = FirstNode.PrevNode;
		FirstNode.NextNode = nullptr;
		FirstNode.PrevNode = nullptr;
	}
}
