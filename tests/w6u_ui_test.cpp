// VERIFIES 0x6D1810
// VERIFIES 0x724AA0
// VERIFIES 0x724AB0
// VERIFIES 0x724B80
// VERIFIES 0x724BB0
// VERIFIES 0x724BD0
// VERIFIES 0x724A30
// VERIFIES 0x724AD0
// VERIFIES 0x724BE0
// VERIFIES 0x69DCF0
// VERIFIES 0x69DD30
// VERIFIES 0x69DDC0
// VERIFIES 0x69DE00
// VERIFIES 0x69DE70
// VERIFIES 0x7564A0
// VERIFIES 0x6406E0
// VERIFIES 0x6406F0
// ToolTip's constructor, ToolTipManager's five slots, FindFromPosition,
// Process and Hide, ShapeButtonClass's constructors, destructor, SetShape
// and ClearShape, VoxLib::leaSectionHeader and PreviewClass's constructor
// and destructor. Expected values by hand from the pseudocode. The global
// operator delete is replaced in this program to see which blocks the
// buttons free.
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/voxlib.h"
#include "scenario/previewclass.h"
#include "text/stringtable.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The block whose release is counted.
void * Watched = nullptr;
int WatchedFreed = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		std::abort();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr && block == Watched) {
		++WatchedFreed;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	::operator delete(block);
}

namespace
{

// A shape header in a block of its own, as the loader leaves it.
SHPStruct * MakeShape(short width, short height)
{
	SHPStruct * const shape = static_cast<SHPStruct *>(::operator new(sizeof(SHPStruct)));
	shape->Type = 0;
	shape->Width = width;
	shape->Height = height;
	shape->Frames = 1;
	return shape;
}

// A manager whose slots the test answers.
class Tips : public ToolTipManager
{
public:
	bool Update(ToolTipManagerData & from) override
	{
		++Updates;
		LastUpdate = &from;
		return Allow;
	}
	void DrawText(ToolTipManagerData & from) override
	{
		++Draws;
		LastDrawn = &from;
	}
	WideChar const * GetToolTipText(unsigned id) override
	{
		++Asked;
		LastAsked = id;
		return Text;
	}

	bool Allow = true;
	int Updates = 0;
	int Draws = 0;
	int Asked = 0;
	unsigned LastAsked = 0;
	ToolTipManagerData * LastUpdate = nullptr;
	ToolTipManagerData * LastDrawn = nullptr;
	WideChar const * Text = nullptr;
};

bool ZeroRect(RectangleStruct const & r)
{
	return r.X == 0 && r.Y == 0 && r.Width == 0 && r.Height == 0;
}

bool SameText(WideChar const * a, WideChar const * b)
{
	int i = 0;
	for (; a[i] != 0 && b[i] != 0; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
	}
	return a[i] == b[i];
}

// The preview's picture (PreviewClass::ImageSurface is a DSurface): one
// without a DirectDraw surface, counting its deletion.
class Canvas : public DSurface
{
public:
	~Canvas() override { ++Deleted; }
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	static int Deleted;
};
int Canvas::Deleted = 0;

} // namespace

int main()
{
	// 0x6D1810: every field is written.
	{
		alignas(ToolTip) unsigned char raw[sizeof(ToolTip)];
		std::memset(raw, 0xEE, sizeof raw);
		ToolTip const * const tip = new (raw) ToolTip;
		Check("ToolTip::ToolTip", tip->GadgetID == 0 && ZeroRect(tip->Bounds) && tip->Text == nullptr
			&& !tip->Unknown_18);
	}

	// The base slots.
	{
		ToolTipManager base{};
		ToolTip tip;
		ToolTipManagerData other{};
		other.Dimension = RectangleStruct{1, 2, 3, 4};
		// 0x724AA0
		Check("ToolTipManager::Update says yes", base.Update(other) && base.Update(base.CurrentToolTipData));
		// 0x724BD0
		Check("ToolTipManager::GetToolTipText has none", base.GetToolTipText(0) == nullptr
			&& base.GetToolTipText(77) == nullptr);
		// 0x724AB0: the manager's own rectangle, whatever is handed in.
		base.CurrentToolTip = &tip;
		base.CurrentToolTipData.Dimension = RectangleStruct{10, 20, 30, 40};
		base.CurrentToolTipData.HelpText[0] = u'A';
		base.MarkToRedraw(other);
		Check("ToolTipManager::MarkToRedraw zeroes its own rectangle", ZeroRect(base.CurrentToolTipData.Dimension)
			&& base.CurrentToolTip == nullptr);
		Check("ToolTipManager::MarkToRedraw leaves the argument and the text", other.Dimension.X == 1
			&& other.Dimension.Y == 2 && other.Dimension.Width == 3 && other.Dimension.Height == 4
			&& base.CurrentToolTipData.HelpText[0] == u'A');
		// 0x724BB0: nothing is left of the debug print.
		base.CurrentToolTip = &tip;
		base.CurrentToolTipData.Dimension = RectangleStruct{10, 20, 30, 40};
		base.DrawText(base.CurrentToolTipData);
		Check("ToolTipManager::DrawText does nothing", base.CurrentToolTip == &tip
			&& base.CurrentToolTipData.Dimension.X == 10 && base.CurrentToolTipData.Dimension.Height == 40
			&& base.CurrentToolTipData.HelpText[0] == u'A');
	}

	// 0x724A30: both edges of the bounds count, the first tip wins.
	{
		ToolTipManager base{};
		Check("FindFromPosition: no tips", base.FindFromPosition(Point2D{5, 5}) == nullptr);
		ToolTip first;
		first.Bounds = RectangleStruct{10, 20, 30, 40};
		ToolTip second;
		second.Bounds = RectangleStruct{30, 50, 100, 100};
		base.ToolTips.AddItem(&first);
		base.ToolTips.AddItem(&second);
		Check("FindFromPosition: inside", base.FindFromPosition(Point2D{15, 25}) == &first);
		Check("FindFromPosition: the left and top edges", base.FindFromPosition(Point2D{10, 20}) == &first);
		Check("FindFromPosition: the right and bottom edges", base.FindFromPosition(Point2D{40, 60}) == &first);
		Check("FindFromPosition: left of it", base.FindFromPosition(Point2D{9, 25}) == nullptr);
		Check("FindFromPosition: above it", base.FindFromPosition(Point2D{15, 19}) == nullptr);
		Check("FindFromPosition: past the right edge", base.FindFromPosition(Point2D{41, 25}) == nullptr);
		Check("FindFromPosition: past the bottom edge is the second", base.FindFromPosition(Point2D{35, 61}) == &second);
		Check("FindFromPosition: where both are, the first", base.FindFromPosition(Point2D{35, 55}) == &first);
		Check("FindFromPosition: the second's far corner", base.FindFromPosition(Point2D{130, 150}) == &second);
		Check("FindFromPosition: beyond both", base.FindFromPosition(Point2D{131, 150}) == nullptr);
		base.ToolTips.Clear(); // the destructor frees the tips it holds (wave 25a): these are the test's
	}

	// 0x724AD0.
	{
		Tips tips{};
		tips.CurrentMousePosition = Point2D{320, 240};
		tips.CurrentToolTipData.Dimension = RectangleStruct{1, 2, 90, 14};
		Check("Process: no tip", !tips.Process() && tips.Updates == 0 && tips.Asked == 0
			&& tips.CurrentToolTipData.Dimension.X == 1);

		// A tip without a label asks slot 5 for its text.
		ToolTip tip;
		tip.GadgetID = 0x44;
		static WideChar const hello[] = u"Hello";
		tips.Text = hello;
		tips.CurrentToolTip = &tip;
		for (WideChar & unit : tips.CurrentToolTipData.HelpText) {
			unit = u'#';
		}
		Check("Process: a tip with text stays", tips.Process() && tips.CurrentToolTip == &tip);
		Check("Process: the text is asked by the gadget's id", tips.Asked == 1 && tips.LastAsked == 0x44);
		Check("Process: the text is copied", SameText(tips.CurrentToolTipData.HelpText, hello));
		bool padded = true;
		for (int i = 5; i < 0x100; ++i) {
			padded = padded && tips.CurrentToolTipData.HelpText[i] == 0;
		}
		Check("Process: and padded with zeroes to the end", padded);
		Check("Process: the tip goes to the mouse, its size stays", tips.CurrentToolTipData.Dimension.X == 320
			&& tips.CurrentToolTipData.Dimension.Y == 240 && tips.CurrentToolTipData.Dimension.Width == 90
			&& tips.CurrentToolTipData.Dimension.Height == 14);
		Check("Process: slot 1 is asked with the manager's data", tips.Updates == 1
			&& tips.LastUpdate == &tips.CurrentToolTipData);

		// Slot 1 refuses: the tip is dropped.
		tips.Allow = false;
		Check("Process: a refused tip is dropped", !tips.Process() && tips.CurrentToolTip == nullptr
			&& ZeroRect(tips.CurrentToolTipData.Dimension) && tips.Updates == 2);
		Check("Process: the refused text stays in the buffer", SameText(tips.CurrentToolTipData.HelpText, hello));
		tips.Allow = true;

		// No text, or an empty one: dropped without asking slot 1.
		tips.CurrentToolTip = &tip;
		tips.CurrentToolTipData.Dimension = RectangleStruct{1, 2, 90, 14};
		tips.Text = nullptr;
		Check("Process: a tip without text is dropped", !tips.Process() && tips.CurrentToolTip == nullptr
			&& ZeroRect(tips.CurrentToolTipData.Dimension) && tips.Updates == 2);
		static WideChar const empty[] = u"";
		tips.CurrentToolTip = &tip;
		tips.CurrentToolTipData.Dimension = RectangleStruct{1, 2, 90, 14};
		tips.Text = empty;
		Check("Process: a tip with an empty text is dropped", !tips.Process() && tips.CurrentToolTip == nullptr
			&& ZeroRect(tips.CurrentToolTipData.Dimension) && tips.Updates == 2);
		Check("Process: the old text stays in the buffer", SameText(tips.CurrentToolTipData.HelpText, hello));

		// 300 units: the first 256 fill the buffer, with no terminator.
		static WideChar longText[301];
		for (int i = 0; i < 300; ++i) {
			longText[i] = static_cast<WideChar>(u'a' + i % 26);
		}
		longText[300] = 0;
		tips.CurrentToolTip = &tip;
		tips.Text = longText;
		Check("Process: a long text stays", tips.Process());
		bool filled = true;
		for (int i = 0; i < 0x100; ++i) {
			filled = filled && tips.CurrentToolTipData.HelpText[i] == longText[i];
		}
		Check("Process: 256 units are copied", filled);

		// A labelled tip takes the string table's answer; no table is
		// loaded in this program, so that is the table's no-table text.
		ToolTip labelled;
		labelled.GadgetID = 0x45;
		labelled.Text = "TXT_NOTHING";
		tips.CurrentToolTip = &labelled;
		int const asked = tips.Asked;
		Check("Process: a labelled tip stays", tips.Process() && tips.CurrentToolTip == &labelled);
		Check("Process: slot 5 is not asked for a labelled tip", tips.Asked == asked);
		Check("Process: the table's text is copied",
			SameText(tips.CurrentToolTipData.HelpText,
				StringTable::LoadString("TXT_NOTHING", nullptr, "w6u_ui_test", 0)));
	}

	// 0x724B80 and 0x724BE0.
	{
		Tips tips{};
		static WideChar const hello[] = u"Hello";
		tips.Text = hello;
		tips.Draw(false);
		Check("Draw: no tip, nothing drawn", tips.Draws == 0 && tips.Updates == 0);
		tips.Draw(true);
		Check("Draw on the sidebar: no tip, nothing drawn", tips.Draws == 0 && tips.Updates == 0);

		ToolTip tip;
		tip.GadgetID = 3;
		tips.CurrentToolTip = &tip;
		tips.Draw(false);
		Check("Draw: the tip's text is drawn from the manager's data", tips.Draws == 1
			&& tips.LastDrawn == &tips.CurrentToolTipData);
		Check("Draw: not processed first", tips.Updates == 0 && tips.Asked == 0);
		tips.Draw(true);
		Check("Draw on the sidebar: processed, then drawn", tips.Updates == 1 && tips.Asked == 1 && tips.Draws == 2);
		// Processing drops the tip: nothing is drawn.
		tips.Allow = false;
		tips.Draw(true);
		Check("Draw on the sidebar: a dropped tip is not drawn", tips.Updates == 2 && tips.Draws == 2
			&& tips.CurrentToolTip == nullptr);

		// Hide.
		tips.CurrentToolTipData.Dimension = RectangleStruct{5, 6, 7, 8};
		tips.Hide();
		Check("Hide: without a tip nothing changes", tips.CurrentToolTipData.Dimension.X == 5
			&& tips.CurrentToolTipData.Dimension.Height == 8);
		tips.CurrentToolTip = &tip;
		tips.Hide();
		Check("Hide: the tip goes away", tips.CurrentToolTip == nullptr && ZeroRect(tips.CurrentToolTipData.Dimension));
	}

	// ShapeButtonClass.
	{
		int palette = 0;
		ConvertClass * const savedPalette = ShapeButtonClass::PalettePal;
		ShapeButtonClass::PalettePal = reinterpret_cast<ConvertClass *>(&palette);

		// 0x69DCF0
		{
			ShapeButtonClass button;
			Check("ShapeButtonClass(): the gadget", button.ID == 0 && button.X == 0 && button.Y == 0
				&& button.Width == 0 && button.Height == 0);
			Check("ShapeButtonClass(): the flash state", !button.IsToFlash && button.FlashDelay == 0
				&& button.FlashCounter == 0 && !button.UseFlash);
			Check("ShapeButtonClass(): the drawing state", button.DrawPosition.X == 0 && button.DrawPosition.Y == 0
				&& !button.UseSidebarSurface && button.Drawer == ShapeButtonClass::PalettePal && !button.IsAlpha
				&& !button.IsShapeLoaded && button.ShapeData == nullptr && !button.IsDrawn);
		}

		// 0x69DD30
		SHPStruct * const shape = MakeShape(60, 48);
		{
			ShapeButtonClass button(0x123, shape, 10, 20, 0, 0, true);
			Check("ShapeButtonClass(shape): the gadget", button.ID == 0x123 && button.X == 10 && button.Y == 20);
			Check("ShapeButtonClass(shape): sized as the shape", button.Width == 60 && button.Height == 48);
			Check("ShapeButtonClass(shape): the shape is shown, not owned", button.ShapeData == shape
				&& !button.IsShapeLoaded && button.IsAlpha && button.Drawer == ShapeButtonClass::PalettePal);
			Check("ShapeButtonClass(shape): the rest", !button.IsToFlash && button.FlashDelay == 0 && !button.UseFlash
				&& button.DrawPosition.X == 0 && button.DrawPosition.Y == 0 && !button.UseSidebarSurface);
		}
		{
			ShapeButtonClass button(1, shape, 0, 0, 33, 0, false);
			Check("ShapeButtonClass(shape): a width given", button.Width == 33 && button.Height == 48
				&& !button.IsAlpha);
		}
		{
			ShapeButtonClass button(1, shape, 0, 0, 0, 9, false);
			Check("ShapeButtonClass(shape): a height given", button.Width == 60 && button.Height == 9);
		}
		{
			ShapeButtonClass button(1, nullptr, 4, 5, 0, 0, false);
			Check("ShapeButtonClass(no shape)", button.ShapeData == nullptr && button.Width == 0
				&& button.Height == 0 && button.X == 4 && button.Y == 5);
		}
		{
			ShapeButtonClass button(1, nullptr, 0, 0, 7, 9, false);
			Check("ShapeButtonClass(no shape): the size given", button.Width == 7 && button.Height == 9);
		}

		// 0x69DE70: only an owned shape is freed.
		{
			ShapeButtonClass button(1, shape, 0, 0, 0, 0, false);
			Watched = shape;
			WatchedFreed = 0;
			button.ClearShape();
			Check("ClearShape: a shape that is not owned stays", WatchedFreed == 0 && button.ShapeData == shape
				&& button.Width == 60 && button.Height == 48);
			SHPStruct * const owned = MakeShape(20, 10);
			button.ShapeData = owned;
			button.IsShapeLoaded = true;
			button.Width = 20;
			button.Height = 10;
			Watched = owned;
			button.ClearShape();
			Check("ClearShape: an owned shape is freed", WatchedFreed == 1 && button.ShapeData == nullptr
				&& !button.IsShapeLoaded && button.Width == 0 && button.Height == 0);
			// Owned, but nothing to free: the flag and the size stay.
			button.IsShapeLoaded = true;
			button.Width = 5;
			button.Height = 6;
			button.ClearShape();
			Check("ClearShape: owned without a shape", WatchedFreed == 1 && button.IsShapeLoaded
				&& button.Width == 5 && button.Height == 6);
			button.IsShapeLoaded = false;
			Watched = nullptr;
		}

		// 0x69DE00
		{
			ShapeButtonClass button;
			button.SetShape(shape, 0, 0);
			Check("SetShape: sized as the shape", button.ShapeData == shape && button.Width == 60
				&& button.Height == 48 && !button.IsShapeLoaded);
			button.SetShape(shape, 11, 0);
			Check("SetShape: a width given", button.Width == 11 && button.Height == 48);
			button.SetShape(shape, 0, 12);
			Check("SetShape: a height given", button.Width == 60 && button.Height == 12);
			button.SetShape(nullptr, 0, 0);
			Check("SetShape: no shape", button.ShapeData == nullptr && button.Width == 0 && button.Height == 0);
			button.SetShape(nullptr, 3, 4);
			Check("SetShape: no shape, the size given", button.Width == 3 && button.Height == 4);

			// An owned shape is freed before the new one is shown.
			SHPStruct * const owned = MakeShape(20, 10);
			button.ShapeData = owned;
			button.IsShapeLoaded = true;
			Watched = owned;
			WatchedFreed = 0;
			button.SetShape(shape, 0, 0);
			Check("SetShape: the owned shape is freed first", WatchedFreed == 1 && button.ShapeData == shape
				&& !button.IsShapeLoaded && button.Width == 60 && button.Height == 48);
			Watched = shape;
			WatchedFreed = 0;
			button.SetShape(nullptr, 0, 0);
			Check("SetShape: a shape that is not owned is not freed", WatchedFreed == 0);
			Watched = nullptr;
		}

		// 0x69DDC0: the destructor frees an owned shape, and only that.
		{
			SHPStruct * const owned = MakeShape(20, 10);
			Watched = owned;
			WatchedFreed = 0;
			{
				ShapeButtonClass button;
				button.SetShape(owned, 0, 0);
				button.IsShapeLoaded = true;
			}
			Check("~ShapeButtonClass frees an owned shape", WatchedFreed == 1);
			Watched = shape;
			WatchedFreed = 0;
			{
				ShapeButtonClass button(1, shape, 0, 0, 0, 0, false);
			}
			Check("~ShapeButtonClass leaves a shape that is not owned", WatchedFreed == 0);
			Watched = nullptr;
		}

		::operator delete(shape);
		ShapeButtonClass::PalettePal = savedPalette;
	}

	// 0x7564A0: the address of the header, unchecked.
	{
		VoxelSectionHeader headers[4] = {};
		VoxLib lib{};
		lib.HeaderData = headers;
		lib.CountHeaders = 4;
		Check("VoxLib::leaSectionHeader", lib.leaSectionHeader(0) == &headers[0]
			&& lib.leaSectionHeader(3) == &headers[3] && lib.leaSectionHeader(1) == headers + 1);
		lib.HeaderData = nullptr; // the destructor (0x755D10) frees what the library points at
	}

	// 0x6406E0 and 0x6406F0.
	{
		alignas(PreviewClass) unsigned char raw[sizeof(PreviewClass)];
		std::memset(raw, 0xEE, sizeof raw);
		PreviewClass * const preview = new (raw) PreviewClass;
		Check("PreviewClass::PreviewClass", preview->ImageSurface == nullptr);
		preview->~PreviewClass();
		Check("~PreviewClass without a picture", Canvas::Deleted == 0);
		{
			PreviewClass shown;
			shown.ImageSurface = new Canvas;
		}
		Check("~PreviewClass deletes the picture", Canvas::Deleted == 1);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
