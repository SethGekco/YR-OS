// The owner-drawn list view's window procedure (wave 25b). Expected values
// by hand from the disassembly.
// VERIFIES 0x612A60
#include "w25w_od_world.h"

#include "platform/gdi.h"

namespace {

using W25wOd::Check;

int Marker = 0;

void TestMessages()
{
	W25wOd::Reset();
	unsigned const savedText = OwnerDraw::PrimaryTextColor;
	OwnerDraw::PrimaryTextColor = 0x00123456;
	Platform::SetTextColorHandler = [](void * dc, unsigned color) -> unsigned {
		W19a::Log.push_back("text " + W19a::Hex(reinterpret_cast<std::uintptr_t>(dc)) + " " + W19a::Hex(color));
		return 0;
	};
	Platform::SetBkModeHandler = [](void * dc, int mode) {
		W19a::Log.push_back("mode " + W19a::Hex(reinterpret_cast<std::uintptr_t>(dc)) + " " + std::to_string(mode));
		return 2;
	};
	Platform::StockObjectHandler = [](int index) -> void * {
		W19a::Log.push_back("stock " + std::to_string(index));
		return &Marker;
	};
	W19a::Add(nullptr, "SysListView32", 0, W19a::Box(0, 0, 50, 40));
	void * const view = W19a::Handle(0);

	// Not in Dialogs and without an old procedure: every message still
	// handled the same (the call to 0 logged by the world).
	Check(OwnerDraw::SysListViewHandlerProc(view, 0x201, 1, 2) == 0 && W19a::Since(0) == "call 0x0 w0 0x201 0x1\n",
		"no old procedure: called with 0");
	W19a::Log.clear();
	Check(OwnerDraw::SysListViewHandlerProc(view, 0x133, 0x77, 0) == reinterpret_cast<std::intptr_t>(&Marker)
			&& W19a::Since(0) == "text 0x77 0x123456\nmode 0x77 1\nstock 5\n",
		"WM_CTLCOLORSTATIC: the text colour, transparent, the hollow brush");
	W19a::Log.clear();
	W25wOd::Enter(view, 9);
	OwnerDraw::DialogProcs.Insert(view, std::uintptr_t{0x4321});
	Check(OwnerDraw::SysListViewHandlerProc(view, 0xF, 3, 0) == 0 && W19a::Since(0) == "call 0x4321 w0 0xF 0x3\n",
		"WM_PAINT: the old procedure");
	W19a::Log.clear();
	Check(OwnerDraw::SysListViewHandlerProc(view, 0x133, 0x78, 0) == reinterpret_cast<std::intptr_t>(&Marker)
			&& W19a::Since(0) == "text 0x78 0x123456\nmode 0x78 1\nstock 5\n",
		"WM_CTLCOLORSTATIC in Dialogs: the same");

	Platform::SetTextColorHandler = nullptr;
	Platform::SetBkModeHandler = nullptr;
	Platform::StockObjectHandler = nullptr;
	OwnerDraw::PrimaryTextColor = savedText;
	W25wOd::Uninstall();
}

} // namespace

int main()
{
	TestMessages();
	if (W25wOd::Failures != 0) {
		std::printf("%d failure(s)\n", W25wOd::Failures);
		return 1;
	}
	std::printf("w25w_od_listview: ok\n");
	return 0;
}
