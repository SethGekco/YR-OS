// The tool tip managers' destructors (wave 25a): ToolTipManager's body
// (0x7240B0) and its deleting form (0x724C10), and CCToolTip's deleting
// form (0x7784A0), which calls the same body. The window timer is stopped,
// a current tip taken away through the class's own MarkToRedraw (a derived
// manager's override is not reached), the index table, every non-null tip
// and ToolTips' storage freed in that order, then the block itself for
// the deleting forms. The frees are seen through this test's own global
// operator delete. Expected values by hand from the disassembly.
// VERIFIES 0x7240B0
// VERIFIES 0x724C10
// VERIFIES 0x7784A0
#include "platform/wintimer.h"
#include "ui/cctooltip.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

namespace {

bool Watching = false;
std::vector<void *> * Freed = nullptr;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && Freed != nullptr) {
		Watching = false; // the vector's own growth is not counted
		Freed->push_back(block);
		Watching = true;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Overridden = 0;

// A manager whose slot 2 is its own: not reached from the destructor.
class Probe : public ToolTipManager
{
public:
	explicit Probe(void * window) : ToolTipManager(window) {}
	void MarkToRedraw(ToolTipManagerData & from) override
	{
		++Overridden;
		ToolTipManager::MarkToRedraw(from);
	}
};

char window = 0;

ToolTip Tip(unsigned id)
{
	ToolTip tip;
	tip.GadgetID = id;
	tip.Bounds = RectangleStruct{static_cast<int>(id), 0, 10, 10};
	return tip;
}

void Start_Timer()
{
	Platform::Timer_Set(&window, ToolTipManager::TimerID, 1000);
}

void TestDeleting()
{
	std::vector<void *> freed;
	Freed = &freed;
	Probe * const tips = new Probe(&window);
	tips->Add(Tip(5));
	tips->Add(Tip(3));
	tips->ToolTips.AddItem(nullptr); // a null entry: skipped
	ToolTip * const five = tips->ToolTips.Items[0];
	ToolTip * const three = tips->ToolTips.Items[1];
	tips->Find(3, nullptr); // sorts the index
	void * const table = tips->ToolTipIndex.IndexTable;
	void * const storage = tips->ToolTips.Items;
	tips->CurrentToolTip = three;
	Check("set up: two tips, a table", five != nullptr && three != nullptr && table != nullptr && storage != nullptr);
	Start_Timer();
	int const kills = Platform::Timer_Kills;
	Overridden = 0;
	ToolTipManager * const base = tips;
	Watching = true;
	delete base; // slot 0 with 1
	Watching = false;
	Check("deleting: the timer stopped", Platform::Timer_Kills == kills + 1 && !Platform::Timer_Running);
	Check("deleting: the derived slot 2 not reached", Overridden == 0);
	Check("deleting: the table, the tips, the storage, the block, in order",
		freed == std::vector<void *>{table, five, three, storage, static_cast<void *>(tips)});
	Freed = nullptr;
}

void TestBody()
{
	std::vector<void *> freed;
	Freed = &freed;
	alignas(ToolTipManager) static unsigned char room[sizeof(ToolTipManager)];
	ToolTipManager * const tips = new (room) ToolTipManager(&window);
	tips->Add(Tip(9));
	ToolTip * const nine = tips->ToolTips.Items[0];
	void * const table = tips->ToolTipIndex.IndexTable;
	void * const storage = tips->ToolTips.Items;
	tips->CurrentToolTip = nine;
	tips->CurrentToolTipData.Dimension = RectangleStruct{1, 2, 3, 4};
	int const kills = Platform::Timer_Kills;
	Watching = true;
	tips->~ToolTipManager();
	Watching = false;
	Check("body: the timer asked to stop (none running)", Platform::Timer_Kills == kills + 1);
	Check("body: the table, the tip, the storage; not the block",
		freed == std::vector<void *>{table, nine, storage});
	// The base's MarkToRedraw: the rectangle zeroed, the tip forgotten (the
	// storage is the test's, read back after the body).
	ToolTipManager const * const after = reinterpret_cast<ToolTipManager const *>(room);
	Check("body: the current tip taken away", after->CurrentToolTip == nullptr
		&& after->CurrentToolTipData.Dimension.X == 0 && after->CurrentToolTipData.Dimension.Height == 0);
	Check("body: the index and the tips emptied", after->ToolTipIndex.IndexTable == nullptr
		&& after->ToolTipIndex.IndexCount == 0 && after->ToolTips.Count == 0 && after->ToolTips.Items == nullptr);

	// No tips, no current one: the timer still asked, nothing freed.
	freed.clear();
	ToolTipManager * const empty = new (room) ToolTipManager(&window);
	int const before = Platform::Timer_Kills;
	Watching = true;
	empty->~ToolTipManager();
	Watching = false;
	Check("body, empty: the timer asked, nothing freed", Platform::Timer_Kills == before + 1 && freed.empty());
	Freed = nullptr;
}

void TestCCToolTip()
{
	std::vector<void *> freed;
	Freed = &freed;
	CCToolTip * const tips = new CCToolTip(&window);
	tips->Add(Tip(7));
	ToolTip * const seven = tips->ToolTips.Items[0];
	void * const table = tips->ToolTipIndex.IndexTable;
	void * const storage = tips->ToolTips.Items;
	tips->CurrentToolTip = seven;
	bool const dirty = CCToolTip::SidebarDirty;
	Start_Timer();
	int const kills = Platform::Timer_Kills;
	ToolTipManager * const base = tips;
	Watching = true;
	delete base;
	Watching = false;
	Check("CCToolTip: the timer stopped", Platform::Timer_Kills == kills + 1 && !Platform::Timer_Running);
	Check("CCToolTip: its own MarkToRedraw not reached", CCToolTip::SidebarDirty == dirty);
	Check("CCToolTip: the table, the tip, the storage, the block",
		freed == std::vector<void *>{table, seven, storage, static_cast<void *>(tips)});
	Freed = nullptr;
}

} // namespace

int main()
{
	TestDeleting();
	TestBody();
	TestCCToolTip();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
