#include "runtime/linkclass.h"

// gamemd 0x556550 LinkClass::LinkClass(LinkClass &)
LinkClass::LinkClass(LinkClass & other)
	: Next(nullptr)
	, Prev(nullptr)
{
	// Remove() then Add(other) inlined; the head Add would return is
	// computed and dropped.
	Remove();
	Next = other.Next;
	other.Next = this;
	Prev = &other;
	if (Next != nullptr) {
		Next->Prev = this;
	}
	HeadOfList();
}

// gamemd 0x5565A0 LinkClass::~LinkClass()
// gamemd 0x4E1AD0 LinkClass::~LinkClass() (deleting)
LinkClass::~LinkClass()
{
	// Remove() inlined, with HeadOfList called directly and TailOfList
	// through the vtable (which is LinkClass's own by now either way).
	LinkClass * head = LinkClass::HeadOfList();
	LinkClass * tail = TailOfList();
	if (Prev != nullptr) {
		Prev->Next = Next;
	}
	if (Next != nullptr) {
		Next->Prev = Prev;
	}
	Prev = nullptr;
	Next = nullptr;
	if (head == this && tail != this) {
		tail->HeadOfList();
	}
}

// gamemd 0x5565F0 LinkClass::Zap()
void LinkClass::Zap()
{
	Next = nullptr;
	Prev = nullptr;
}

// gamemd 0x556640 LinkClass::HeadOfList()
LinkClass * LinkClass::HeadOfList()
{
	// Walks Prev to the node with none. A walk that comes back to this
	// node (a cycle) stops here.
	LinkClass * node = Prev;
	if (node == nullptr) {
		return this;
	}
	for (;;) {
		if (node == this) {
			return this;
		}
		if (node->Prev == nullptr) {
			return node;
		}
		node = node->Prev;
	}
}

// gamemd 0x556670 LinkClass::TailOfList()
LinkClass * LinkClass::TailOfList()
{
	LinkClass * node = Next;
	if (node == nullptr) {
		return this;
	}
	for (;;) {
		if (node == this) {
			return this;
		}
		if (node->Next == nullptr) {
			return node;
		}
		node = node->Next;
	}
}

// gamemd 0x5566A0 LinkClass::Add(LinkClass &)
LinkClass * LinkClass::Add(LinkClass & other)
{
	Remove();
	Next = other.Next;
	other.Next = this;
	Prev = &other;
	if (Next != nullptr) {
		Next->Prev = this;
	}
	return HeadOfList();
}

// gamemd 0x5566D0 LinkClass::AddHead(LinkClass &)
LinkClass * LinkClass::AddHead(LinkClass & other)
{
	Remove();
	LinkClass * head = other.HeadOfList();
	head->Prev = this;
	Next = head;
	Prev = nullptr;
	return this;
}

// gamemd 0x556700 LinkClass::AddTail(LinkClass &)
LinkClass * LinkClass::AddTail(LinkClass & other)
{
	Remove();
	LinkClass * tail = other.TailOfList();
	tail->Next = this;
	Prev = tail;
	Next = nullptr;
	return HeadOfList();
}

// gamemd 0x556730 LinkClass::Remove()
LinkClass * LinkClass::Remove()
{
	LinkClass * head = HeadOfList();
	LinkClass * tail = TailOfList();
	if (Prev != nullptr) {
		Prev->Next = Next;
	}
	if (Next != nullptr) {
		Next->Prev = Prev;
	}
	Prev = nullptr;
	Next = nullptr;
	if (head == this) {
		// This was the head: the new head is found from the old tail,
		// unless this was the only node.
		if (tail == this) {
			return nullptr;
		}
		return tail->HeadOfList();
	}
	return head;
}

// gamemd 0x556600 LinkClass::operator=(LinkClass&)
LinkClass & LinkClass::operator=(LinkClass & other)
{
	if (&other != this) {
		Remove();
		Add(other);
	}
	return *this;
}
