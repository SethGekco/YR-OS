// OwnerDraw::DialogControl's plain constructor 0x624080 and destructor
// 0x624090 (wave 25b: each stores the vtable, the constructor answers
// `this`), seen through a subclass of the test's; and the text-input test
// 0x6242B0 (converted before the ledger listed it): Edit and NewEdit take
// text, a ComboBox unless its style is CBS_DROPDOWNLIST, a ListBox only
// when Dialogs lists it as control type 1 (here it lists nothing). The
// class names come from a handler of the test's that always writes one.
// Expected values by hand from the disassembly.
// VERIFIES 0x624080
// VERIFIES 0x624090
// VERIFIES 0x6242B0
#include "platform/windowops.h"
#include "ui/dialogcontrolclass.h"
#include "ui/dialogshims.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Destroyed = 0;

struct Probe : OwnerDraw::DialogControl
{
	~Probe() override { ++Destroyed; }
	void End(void *, int result) override { Result = result; }
	bool IsDone() const override { return Result != 0; }
	int GetResult() const override { return Result; }
	bool ShouldStop() override { return false; }
	int Result = 0;
};

char const * NameNow = "";
std::intptr_t StyleNow = 0;

int ClassName(void *, char * buffer, int size)
{
	std::strncpy(buffer, NameNow, static_cast<std::size_t>(size) - 1);
	buffer[size - 1] = '\0';
	return static_cast<int>(std::strlen(buffer));
}

std::intptr_t WindowLong(void *, int index)
{
	return index == -16 ? StyleNow : 0;
}

bool Takes(char const * name, std::intptr_t style = 0)
{
	NameNow = name;
	StyleNow = style;
	alignas(16) static char window[16];
	return OwnerDraw::IsTextInputControl(window);
}

} // namespace

int main()
{
	// Construction and destruction through the base.
	OwnerDraw::DialogControl * const control = new Probe;
	control->End(nullptr, 7);
	Check("constructed: the slots answer", control->IsDone() && control->GetResult() == 7 && !control->ShouldStop());
	delete control;
	Check("destroyed through the base", Destroyed == 1);

	// The text-input test.
	Platform::ClassNameHandler = &ClassName;
	Platform::WindowLongHandler = &WindowLong;
	Check("input: Edit", Takes("Edit"));
	Check("input: NewEdit", Takes("NewEdit"));
	Check("input: the name is matched whole", !Takes("Edit2") && !Takes("edit"));
	Check("input: Static is not", !Takes("Static"));
	Check("input: a drop-down combo box", Takes("ComboBox", 0x50010002));
	Check("input: a simple combo box", Takes("ComboBox", 1));
	Check("input: a drop-down list is not", !Takes("ComboBox", 0x50010003));
	Check("input: a list box Dialogs does not list is not", !Takes("ListBox"));
	Platform::WindowLongHandler = nullptr;
	Platform::ClassNameHandler = nullptr;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w25u_a_dialogcontrol: all checks passed\n");
	return 0;
}
