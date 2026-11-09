// VERIFIES 0x55BAE0 (LogicClass::RemoveObject). Expected values by hand
// from the pseudocode.
#include "fakes.h"

#include "layer/logicclass.h"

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
	LogicClass & logic = LogicClass::Instance;
	FakeObject a;
	FakeObject b;
	FakeObject c;
	logic.AddItem(&a);
	logic.AddItem(&b);
	logic.AddItem(&c);
	a.IsInLogic = true;
	b.IsInLogic = true;

	logic.RemoveObject(&c);
	Check("an object not flagged as in the logic is left in place", logic.Count == 3 && logic.Items[2] == &c);
	logic.RemoveObject(&a);
	Check("the first object is removed and the rest move down", logic.Count == 2 && logic.Items[0] == &b && logic.Items[1] == &c && !a.IsInLogic);
	a.IsInLogic = true;
	logic.RemoveObject(&a);
	Check("an object flagged but not listed only loses the flag", logic.Count == 2 && !a.IsInLogic);
	logic.RemoveObject(&b);
	Check("the last removal", logic.Count == 1 && logic.Items[0] == &c && !b.IsInLogic);

	logic.Clear();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
