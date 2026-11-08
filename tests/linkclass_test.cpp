// VERIFIES 0x556550 (LinkClass::LinkClass(LinkClass &))
// VERIFIES 0x5565A0 (LinkClass::~LinkClass)
// VERIFIES 0x5565F0 (LinkClass::Zap)
// VERIFIES 0x556640 (LinkClass::HeadOfList)
// VERIFIES 0x556670 (LinkClass::TailOfList)
// VERIFIES 0x5566A0 (LinkClass::Add)
// VERIFIES 0x5566D0 (LinkClass::AddHead)
// VERIFIES 0x556700 (LinkClass::AddTail)
// VERIFIES 0x556730 (LinkClass::Remove)
// VERIFIES 0x556600 (LinkClass::operator=)
// VERIFIES 0x556620 (LinkClass::GetNext) and VERIFIES 0x556630 (LinkClass::GetPrev)
// Expected link states worked out by hand from the pseudocode and the
// disassembly of the two walks.
#include "runtime/linkclass.h"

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

// The list a..d as a string of node letters, walking Next from the head.
char const * Letters(LinkClass * head, LinkClass * a, LinkClass * b, LinkClass * c, LinkClass * d)
{
	static char text[8];
	int n = 0;
	for (LinkClass * node = head; node != nullptr && n < 7; node = node->Next) {
		text[n++] = node == a ? 'a' : node == b ? 'b' : node == c ? 'c' : node == d ? 'd' : '?';
	}
	text[n] = '\0';
	return text;
}

bool Same(char const * x, char const * y)
{
	while (*x != '\0' && *x == *y) {
		++x;
		++y;
	}
	return *x == *y;
}

} // namespace

int main()
{
	LinkClass a;
	LinkClass b;
	LinkClass c;
	LinkClass d;

	// A lone node is its own head and tail; removing it gives no head.
	Check("lone head", a.HeadOfList() == &a);
	Check("lone tail", a.TailOfList() == &a);
	Check("lone remove", a.Remove() == nullptr);

	// Add: b after a.
	Check("add returns head", b.Add(a) == &a);
	Check("add links", a.Next == &b && b.Prev == &a && b.Next == nullptr && a.Prev == nullptr);
	Check("head from b", b.HeadOfList() == &a);
	Check("tail from a", a.TailOfList() == &b);

	// Add c after a: a c b.
	Check("insert in the middle", c.Add(a) == &a);
	Check("order a c b", Same(Letters(&a, &a, &b, &c, &d), "acb"));

	// AddTail d: a c b d, returns the head.
	Check("add tail returns head", d.AddTail(c) == &a);
	Check("order a c b d", Same(Letters(&a, &a, &b, &c, &d), "acbd"));
	Check("tail from c", c.TailOfList() == &d);

	// AddHead moves c to the front and returns c: c a b d.
	Check("add head returns itself", c.AddHead(b) == &c);
	Check("order c a b d", Same(Letters(&c, &a, &b, &c, &d), "cabd"));
	Check("old neighbours rejoined", a.Next == &b && b.Prev == &a);

	// Remove from the middle returns the head; from the head returns the
	// new head.
	Check("remove middle", b.Remove() == &c);
	Check("order c a d", Same(Letters(&c, &a, &b, &c, &d), "cad"));
	Check("removed node is alone", b.Next == nullptr && b.Prev == nullptr);
	Check("remove head", c.Remove() == &a);
	Check("order a d", Same(Letters(&a, &a, &b, &c, &d), "ad"));

	// Zap forgets the links without telling the neighbours.
	a.Zap();
	Check("zap", a.Next == nullptr && a.Prev == nullptr && d.Prev == &a);
	d.Zap();

	// The copy constructor links the new node right after the other one.
	{
		LinkClass e(a);
		Check("copy constructor links after", a.Next == &e && e.Prev == &a && e.Next == nullptr);
		LinkClass f(a);
		Check("copy constructor inserts", Same(Letters(&a, &a, &e, &f, &d), "acb"));
		// The destructors of f and e take them out again.
	}
	Check("destructor unlinks", a.Next == nullptr && a.Prev == nullptr);

	// A cycle: HeadOfList and TailOfList stop when they come back round.
	a.Next = &b;
	b.Prev = &a;
	b.Next = &a;
	a.Prev = &b;
	Check("cyclic head", a.HeadOfList() == &a);
	Check("cyclic tail", a.TailOfList() == &a);
	a.Zap();
	b.Zap();

	// operator=: leaves its own list and links after the other node.
	{
		LinkClass p;
		LinkClass q;
		LinkClass r;
		LinkClass s;
		q.Add(p);  // p q
		s.Add(r);  // r s
		r = p;     // p r q; s alone
		Check("assign links after", p.Next == &r && r.Next == &q && q.Prev == &r && r.Prev == &p);
		Check("assign leaves the old list", s.Next == nullptr && s.Prev == nullptr);
		r = r;
		Check("self assignment changes nothing", p.Next == &r && r.Next == &q);
		Check("getters", p.GetNext() == &r && r.GetPrev() == &p && q.GetNext() == nullptr && p.GetPrev() == nullptr);
		p.Zap();
		q.Zap();
		r.Zap();
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
