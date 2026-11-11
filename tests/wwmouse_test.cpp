// VERIFIES 0x7BA320
// VERIFIES 0x7BA330
// VERIFIES 0x7B89F0
// VERIFIES 0x7BA340
// VERIFIES 0x7BA350
// VERIFIES 0x7BA360
// VERIFIES 0x7BA380
// VERIFIES 0x7BA320 (WWMouseClass::IsRefCountNegative), 0x7BA330
// (IsCaptured), 0x7B89F0 (GetRefCount), 0x7BA340 (GetX), 0x7BA350 (GetY),
// 0x7BA360 (GetCoords), 0x7BA380 (SetCoords). Expected values read off the
// pseudocode.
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

} // namespace

int main()
{
	// Slot 1 (0x7B8A00, not converted) is pure.
	struct Mouse : WWMouseClass
	{
		void SetCursor(Point2D const *, SHPStruct *, int) override {}
	};
	Mouse mouse{};
	Check("ref count zero", mouse.GetRefCount() == 0 && !mouse.IsRefCountNegative());
	mouse.RefCount = -2;
	Check("ref count negative", mouse.GetRefCount() == -2 && mouse.IsRefCountNegative());
	mouse.RefCount = 3;
	Check("ref count positive", mouse.GetRefCount() == 3 && !mouse.IsRefCountNegative());
	Check("not captured", !mouse.IsCaptured());
	mouse.Captured = true;
	Check("captured", mouse.IsCaptured());
	mouse.SetCoords(Point2D{40, -7});
	Check("coords set", mouse.XY1.X == 40 && mouse.XY1.Y == -7 && mouse.GetX() == 40 && mouse.GetY() == -7);
	Check("other points untouched", mouse.XY2.X == 0 && mouse.Unknown_14.X == 0);
	Point2D out{1, 1};
	mouse.GetCoords(&out);
	Check("coords read", out.X == 40 && out.Y == -7);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
