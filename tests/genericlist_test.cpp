// VERIFIES 0x40E320 (GenericNode::GenericNode), VERIFIES 0x40E340
// (GenericNode::Link) and VERIFIES 0x52ACE0 (GenericList::GenericList).
// Expected link states worked out by hand from the pseudocode.
#include "runtime/genericlist.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	GenericNode loose;
	Check("new node has no links", loose.Next() == nullptr && loose.Prev() == nullptr);

	GenericList list;
	Check("empty list: first is the tail sentinel", list.First() == &list.LastNode);
	Check("empty list: last is the head sentinel", list.Last() == &list.FirstNode);
	Check("head sentinel has no prev", list.FirstNode.Prev() == nullptr);
	Check("tail sentinel has no next", list.LastNode.Next() == nullptr);

	GenericNode a;
	GenericNode b;
	list.FirstNode.Link(&a);
	Check("a is first", list.First() == &a);
	Check("a is last", list.Last() == &a);
	Check("a links", a.Prev() == &list.FirstNode && a.Next() == &list.LastNode);

	a.Link(&b);
	Check("b after a", a.Next() == &b && b.Prev() == &a);
	Check("b is last", list.Last() == &b && b.Next() == &list.LastNode);

	// Relinking takes the node out of its place first.
	list.FirstNode.Link(&b);
	Check("b moved to front", list.First() == &b && b.Next() == &a && a.Prev() == &b);
	Check("a still last", list.Last() == &a && a.Next() == &list.LastNode);

	// Linking into another list.
	GenericList other;
	other.FirstNode.Link(&a);
	Check("a left the first list", list.Last() == &b && b.Next() == &list.LastNode);
	Check("a in the other list", other.First() == &a && other.Last() == &a);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
