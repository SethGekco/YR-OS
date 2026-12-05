// The owner-drawn dialogs' font cache (wave 26, w26b13): Make_Font's
// device context set-up, its LOGFONT (height -y after DPtoLP, weight and
// style bits) and, with a width, the font made again |x| * AveCharWidth /
// |y| + 0.5 wide (chopped); Find_Font's miss without a device context, its
// add (Capacity 10, then 20), its hit by name and three words, and a font
// not made. Expected values by hand from the disassembly. Under Fixes a
// face of 40 characters is cut at 31 (FontFaceBound).
// VERIFIES 0x775DB0
// VERIFIES 0x7760B0
#include "platform/gdi.h"
#include "platform/gdistate.h"
#include "platform/gdiwindow.h"
#include "runtime/fixes.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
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

std::vector<std::string> Calls;
std::vector<Platform::LogFont> Made;
std::vector<void *> Deleted;
std::intptr_t NextFont = 0x100;
bool FailCreate = false;
void * Selected = reinterpret_cast<void *>(0x50);
void * const DC = reinterpret_cast<void *>(0xDC);

void * Font(std::intptr_t value)
{
	return reinterpret_cast<void *>(value);
}

void Install()
{
	Platform::SaveDCHandler = [](void * dc) {
		Calls.push_back(dc == DC ? "save" : "save?");
		return 1;
	};
	Platform::RestoreDCHandler = [](void *, int level) {
		Calls.push_back("restore " + std::to_string(level));
		return 1;
	};
	Platform::GraphicsModeHandler = [](void *, int mode) {
		Calls.push_back("mode " + std::to_string(mode));
		return 1;
	};
	Platform::WorldTransformHandler = [](void *, void const * xform, unsigned mode) {
		Calls.push_back(std::string("xform ") + (xform == nullptr ? "null " : "set ") + std::to_string(mode));
		return 1;
	};
	Platform::ViewportOrgHandler = [](void *, int x, int y, Point2D * old) {
		Calls.push_back("viewport " + std::to_string(x) + " " + std::to_string(y) + (old == nullptr ? " null" : ""));
		return 1;
	};
	Platform::WindowOrgHandler = [](void *, int x, int y, Point2D * old) {
		Calls.push_back("window " + std::to_string(x) + " " + std::to_string(y) + (old == nullptr ? " null" : ""));
		return 1;
	};
	Platform::DPToLPHandler = [](void *, Point2D * points, int count) {
		Calls.push_back("dptolp " + std::to_string(count));
		points->X /= 2; // logical units: half the device's
		points->Y /= 2;
		return 1;
	};
	Platform::CreateFontIndirectHandler = [](Platform::LogFont const * font) -> void * {
		Made.push_back(*font);
		if (FailCreate) {
			return nullptr;
		}
		return Font(NextFont++);
	};
	Platform::SelectObjectHandler = [](void *, void * object) {
		void * const before = Selected;
		Selected = object;
		return before;
	};
	Platform::TextMetricsHandler = [](void *, Platform::TextMetric * metrics) {
		metrics->AveCharWidth = 7;
		return 1;
	};
	Platform::DeleteObjectHandler = [](void * object) {
		Deleted.push_back(object);
		return 1;
	};
}

void Reset()
{
	Calls.clear();
	Made.clear();
	Deleted.clear();
}

void TestMake()
{
	Reset();
	// No width: one font, height -10 (20 device units halved), bold,
	// italic and strike-out from 0b1011.
	void * font = OwnerDraw::Make_Font(DC, "Arial", 0, 20, 0xB);
	Check("make: the first font", font == Font(0x100) && Made.size() == 1);
	Platform::LogFont const & a = Made[0];
	Check("make: height -y, width 0", a.Height == -10 && a.Width == 0 && a.Escapement == 0 && a.Orientation == 0);
	Check("make: bold, italic, strike-out", a.Weight == 700 && a.Italic == 1 && a.Underline == 0 && a.StrikeOut == 1);
	Check("make: the rest 0", a.CharSet == 0 && a.OutPrecision == 0 && a.ClipPrecision == 0 && a.Quality == 0
		&& a.PitchAndFamily == 0);
	Check("make: the face", std::strcmp(a.FaceName, "Arial") == 0);
	std::vector<std::string> const expected = {"save", "mode 2", "xform null 1", "viewport 0 0 null",
		"window 0 0 null", "dptolp 1", "restore -1"};
	Check("make: the state saved, reset, restored", Calls == expected);
	Check("make: nothing selected or deleted", Deleted.empty() && Selected == Font(0x50));

	// A width: 26 by -20 device units, 13 by -10 logical: 13 * 7 / 10 +
	// 0.5 = 9.6, 9. Underline only, normal weight.
	Reset();
	font = OwnerDraw::Make_Font(DC, "Courier", 26, -20, 4);
	Check("width: two fonts, the second answered", font == Font(0x102) && Made.size() == 2);
	Check("width: the first 0 wide, height 10", Made[0].Width == 0 && Made[0].Height == 10 && Made[0].Weight == 0
		&& Made[0].Underline == 1 && Made[0].Italic == 0 && Made[0].StrikeOut == 0);
	Check("width: the second 9 wide", Made[1].Width == 9 && Made[1].Height == 10
		&& std::strcmp(Made[1].FaceName, "Courier") == 0);
	Check("width: the first selected back out and deleted", Deleted.size() == 1 && Deleted[0] == Font(0x101)
		&& Selected == Font(0x50));

	// 15 by 10 logical: 15 * 7 / 10 + 0.5 = 11.0, 11.
	Reset();
	OwnerDraw::Make_Font(DC, "Courier", -30, 20, 0);
	Check("width: |x| * 7 / |y| + 0.5", Made.size() == 2 && Made[1].Width == 11);

	if constexpr (Fixes::Enabled) {
		Reset();
		char const * const longName = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmn"; // 40
		OwnerDraw::Make_Font(DC, longName, 0, 2, 0);
		Check("fix: the face cut at 31", Made.size() == 1 && std::strlen(Made[0].FaceName) == 31
			&& std::strncmp(Made[0].FaceName, longName, 31) == 0);
	}
}

OwnerDraw::FontRecord const & Record(int index)
{
	return static_cast<OwnerDraw::FontRecord const *>(OwnerDraw::RecordList::Instance.Items)[index];
}

void TestFind()
{
	OwnerDraw::RecordList & list = OwnerDraw::RecordList::Instance;
	Reset();
	NextFont = 0x200;
	Check("find: empty to start", list.Count == 0 && list.Capacity == 0 && list.Items == nullptr);
	Check("find: a miss without a device context", OwnerDraw::Find_Font(nullptr, "A", 1, 2, 0) == nullptr
		&& Made.empty() && list.Count == 0);

	void * const first = OwnerDraw::Find_Font(DC, "A", 0, 2, 0);
	Check("find: a miss makes and adds", first == Font(0x200) && Made.size() == 1 && list.Count == 1
		&& list.Capacity == 10 && list.Items != nullptr);
	Check("find: the record", std::strcmp(Record(0).Name, "A") == 0 && Record(0).Width == 0 && Record(0).Height == 2
		&& Record(0).Style == 0 && Record(0).Font == first);
	Check("find: a hit without a device context", OwnerDraw::Find_Font(nullptr, "A", 0, 2, 0) == first
		&& Made.size() == 1);
	Check("find: a hit with one", OwnerDraw::Find_Font(DC, "A", 0, 2, 0) == first && Made.size() == 1);
	Check("find: the name is compared with case", OwnerDraw::Find_Font(nullptr, "a", 0, 2, 0) == nullptr);
	Check("find: each word is compared", OwnerDraw::Find_Font(nullptr, "A", 0, 2, 1) == nullptr
		&& OwnerDraw::Find_Font(nullptr, "A", 0, 3, 0) == nullptr && OwnerDraw::Find_Font(nullptr, "A", 1, 2, 0) == nullptr);

	for (int i = 1; i < 10; ++i) {
		OwnerDraw::Find_Font(DC, "A", 0, 2, static_cast<unsigned>(i));
	}
	Check("find: ten in ten", list.Count == 10 && list.Capacity == 10 && Made.size() == 10);
	void * const before = list.Items;
	void * const eleventh = OwnerDraw::Find_Font(DC, "B", 0, 4, 0);
	Check("find: the eleventh grows the block to 20", list.Count == 11 && list.Capacity == 20 && list.Items != before
		&& eleventh == Font(0x20A));
	Check("find: the records kept", Record(0).Font == first && Record(9).Style == 9 && Record(10).Font == eleventh
		&& std::strcmp(Record(10).Name, "B") == 0);
	Check("find: the grown block zeroed behind", Record(11).Font == nullptr && Record(11).Name[0] == 0);
	Check("find: a hit after growing", OwnerDraw::Find_Font(nullptr, "A", 0, 2, 9) == Font(0x209));

	FailCreate = true;
	Check("find: no font made, nothing added", OwnerDraw::Find_Font(DC, "C", 0, 2, 0) == nullptr && list.Count == 11);
	FailCreate = false;

	// Left empty for the exit routine.
	::operator delete(list.Items);
	list.Items = nullptr;
	list.Count = 0;
	list.Capacity = 0;
}

} // namespace

int main()
{
	Install();
	TestMake();
	TestFind();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
