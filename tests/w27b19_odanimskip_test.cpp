// OwnerDraw::Skip_Animated_Control_Draws and Resume_Animated_Control_Draws
// (wave 27, w27b19). Expected values by hand from the disassembly: each is
// EnumChildWindows (0x7E14E4) of the dialog in ECX with the procedure
// 0x606800 (SkipAnimatedControlDrawProc) and 1 (skip) or 0 (draw again);
// the answer is not used. The platform's handler records the calls.
#include "platform/windowops.h"
#include "ui/odextras.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Enumeration
{
	void * Parent;
	Platform::EnumChildProc Proc;
	std::intptr_t Param;
};

std::vector<Enumeration> calls;

// VERIFIES 0x6071C0
// VERIFIES 0x6071D0
void TestSkipAndResume()
{
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		calls.push_back(Enumeration{parent, proc, param});
		return 7; // not read
	};
	char dialogA = 0;
	char dialogB = 0;
	OwnerDraw::Skip_Animated_Control_Draws(&dialogA);
	Check("skip: one walk of the dialog's children", calls.size() == 1 && calls[0].Parent == &dialogA);
	Check("skip: the skip procedure with 1", calls.size() == 1 && calls[0].Proc == &OwnerDraw::SkipAnimatedControlDrawProc
		&& calls[0].Param == 1);
	OwnerDraw::Resume_Animated_Control_Draws(&dialogB);
	Check("resume: one walk of the dialog's children", calls.size() == 2 && calls[1].Parent == &dialogB);
	Check("resume: the skip procedure with 0", calls.size() == 2 && calls[1].Proc == &OwnerDraw::SkipAnimatedControlDrawProc
		&& calls[1].Param == 0);
	OwnerDraw::Skip_Animated_Control_Draws(nullptr);
	Check("skip: a null dialog handed on", calls.size() == 3 && calls[2].Parent == nullptr && calls[2].Param == 1);
	Platform::EnumChildWindowsHandler = nullptr;
}

} // namespace

int main()
{
	TestSkipAndResume();
	if (failures == 0) {
		std::printf("w27b19_odanimskip: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
