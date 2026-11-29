// The mouse cursor's destructors (ui/wwmouseclass.h, wave 25a), from the
// disassembly (expected values by hand): ~WWMouseClass (0x7B88D0, and its
// deleting variant 0x7BA3A0) takes the mouse mutex once, gives up
// ActiveMouse when it is this mouse, and deletes the three kept pictures;
// MouseBase (the executable's Mouse, 0x7BA300) only frees itself, and its
// other slots (0x4C9150) answer 0.
// VERIFIES 0x7B88D0
// VERIFIES 0x7BA3A0
// VERIFIES 0x7BA300
#include "ui/wwmouseclass.h"

#include "graphics/surface.h"
#include "platform/mouse.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

std::string Log;

// A kept picture that notes its deletion.
struct Picture : BSurface
{
	explicit Picture(char const * name) : BSurface(4, 4), Name(name) {}
	~Picture() override { Log += Name; Log += ";"; }
	char const * Name;
};

void TestDestructor()
{
	WWMouseClass * const other = new WWMouseClass();
	auto * const mouse = new WWMouseClass();
	mouse->SavedBackground = new Picture("saved");
	mouse->Buffer58 = new Picture("58");
	mouse->Buffer6C = new Picture("6C");
	WWMouseClass::ActiveMouse = mouse;
	int const locks = Platform::Mouse_LocksTaken;
	Log.clear();
	delete mouse; // slot 0 with 1: 0x7BA3A0, then 0x7B88D0
	Check("the three pictures deleted in order", Log == "saved;58;6C;");
	Check("no longer the active mouse", WWMouseClass::ActiveMouse == nullptr);
	Check("the mutex taken once and given back", Platform::Mouse_LocksTaken == locks + 1
		&& Platform::Mouse_LockDepth == 0);

	// Another mouse active: kept. No pictures: nothing deleted.
	WWMouseClass::ActiveMouse = other;
	auto * const plain = new WWMouseClass();
	plain->Buffer58 = new Picture("only58");
	Log.clear();
	delete plain;
	Check("another mouse stays active", WWMouseClass::ActiveMouse == other);
	Check("only the picture there deleted", Log == "only58;");
	Log.clear();
	delete other;
	Check("no pictures: nothing deleted, the active mouse let go", Log.empty() && WWMouseClass::ActiveMouse == nullptr);

	// A mouse on the stack: its pictures are deleted as it goes.
	Log.clear();
	{
		WWMouseClass local;
		local.Buffer6C = new Picture("local6C");
	}
	Check("a stack mouse deletes its pictures", Log == "local6C;");
}

void TestBase()
{
	MouseBase * const base = new MouseBase();
	Point2D at{5, 6};
	base->SetCursor(&at, nullptr, 0);
	base->GetCoords(&at);
	Check("the base's slots answer 0", !base->IsRefCountNegative() && !base->IsCaptured() && base->GetRefCount() == 0
		&& base->GetX() == 0 && base->GetY() == 0 && at.X == 5 && at.Y == 6);
	delete base; // 0x7BA300 with 1
	MouseBase * const derived = new WWMouseClass();
	int const locks = Platform::Mouse_LocksTaken;
	delete derived; // through the base's slot 0: WWMouseClass's
	Check("through the base: the mouse's destructor", Platform::Mouse_LocksTaken == locks + 1);
}

} // namespace

int main()
{
	TestDestructor();
	TestBase();
	if (failures == 0) {
		std::printf("w25w_wwmousedtor: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
