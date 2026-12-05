// The focus lost (wave 26, w26b12): MainWindow::Focus_Loss, the copy of
// the window procedure's steps that nothing in the executable calls. With
// a mouse, whether it had the mouse captured is kept in MouseCaptured and
// the mouse is given back (slot 5); without one, neither. Expected values
// by hand from the disassembly.
// VERIFIES 0x7773C0
#include "shell/mainwindow.h"
#include "ui/wwmouseclass.h"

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

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override {}
	void ShowCursor() override {}
	void ReleaseMouse() override { ++Releases; }
	void CaptureMouse() override { ++Captures; }
	bool IsCaptured() const override
	{
		++Asked;
		return Captured;
	}
	void func_44(int *, int *) override {}
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override {}
	bool Captured = false;
	mutable int Asked = 0;
	int Releases = 0;
	int Captures = 0;
};

} // namespace

int main()
{
	// No mouse: nothing kept.
	WWMouseClass * const before = WWMouseClass::Instance;
	WWMouseClass::Instance = nullptr;
	MainWindow::MouseCaptured = true;
	MainWindow::Focus_Loss();
	Check("no mouse: the flag untouched", MainWindow::MouseCaptured);

	// A mouse that had it captured.
	Mouse mouse;
	mouse.Captured = true;
	WWMouseClass::Instance = &mouse;
	MainWindow::MouseCaptured = false;
	MainWindow::Focus_Loss();
	Check("captured: kept, released once", MainWindow::MouseCaptured && mouse.Asked == 1 && mouse.Releases == 1
		&& mouse.Captures == 0);

	// One that had not.
	mouse.Captured = false;
	MainWindow::Focus_Loss();
	Check("not captured: kept, released", !MainWindow::MouseCaptured && mouse.Asked == 2 && mouse.Releases == 2);

	WWMouseClass::Instance = before;
	MainWindow::MouseCaptured = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
