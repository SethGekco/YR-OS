// GenericNode's and GenericList's destructors (wave 18, lower range).
//
// Expected link states by hand from the disassembly. The objects are
// built in storage of the test's and destroyed in place, so what the
// destructors leave behind can be read afterwards.
// VERIFIES 0x40E390
// VERIFIES 0x40E3E0
// VERIFIES 0x52AE20
// VERIFIES 0x5B46E0
// (Wave 24a: 0x52AE20 and 0x5B46E0 are second copies of the two bodies,
// the same pseudocode line for line; one conversion serves each pair.)
#include "runtime/genericlist.h"

#include <cstdio>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

alignas(GenericNode) unsigned char nodeStorage[sizeof(GenericNode)];
alignas(GenericList) unsigned char listStorage[sizeof(GenericList)];

void TestNode()
{
	GenericList list;
	GenericNode a;
	GenericNode c;
	GenericNode * const b = new (nodeStorage) GenericNode;
	list.FirstNode.Link(&a);
	a.Link(b);
	b->Link(&c);
	b->~GenericNode();
	GenericNode const * const left = reinterpret_cast<GenericNode const *>(nodeStorage);
	Check("node: out of the list", a.Next() == &c && c.Prev() == &a);
	Check("node: its links cleared", left->NextNode == nullptr && left->PrevNode == nullptr);
	// A node in no list, or half linked (a sentinel): nothing.
	GenericNode * const loose = new (nodeStorage) GenericNode;
	loose->~GenericNode();
	Check("loose: nothing", left->NextNode == nullptr && left->PrevNode == nullptr);
	GenericNode * const half = new (nodeStorage) GenericNode;
	half->NextNode = &c;
	half->~GenericNode();
	Check("half linked: kept", left->NextNode == &c && c.Prev() == &a);
}

void TestList()
{
	GenericList * const list = new (listStorage) GenericList;
	GenericNode a;
	GenericNode b;
	list->FirstNode.Link(&a);
	a.Link(&b);
	list->~GenericList();
	GenericList const * const left = reinterpret_cast<GenericList const *>(listStorage);
	Check("list: the nodes out, links cleared", a.Next() == nullptr && a.Prev() == nullptr && b.Next() == nullptr
		&& b.Prev() == nullptr);
	// The sentinels are left joined (each has one null link).
	Check("list: the sentinels joined", left->FirstNode.NextNode == &left->LastNode
		&& left->LastNode.PrevNode == &left->FirstNode && left->FirstNode.PrevNode == nullptr
		&& left->LastNode.NextNode == nullptr);
	// An empty list.
	GenericList * const empty = new (listStorage) GenericList;
	empty->~GenericList();
	Check("empty list", left->FirstNode.NextNode == &left->LastNode);
}

} // namespace

int main()
{
	TestNode();
	TestList();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_genericdestroy: all passed\n");
	return 0;
}
