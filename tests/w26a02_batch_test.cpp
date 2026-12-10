// VERIFIES 0x4216C0
// VERIFIES 0x426E80
// VERIFIES 0x426ED0
// VERIFIES 0x426FD0
// VERIFIES 0x42A690
// VERIFIES 0x42AA40
// VERIFIES 0x42E0B0
// VERIFIES 0x42E100
// VERIFIES 0x42E110
// VERIFIES 0x42E150
// VERIFIES 0x42E1C0
// VERIFIES 0x42E640
// VERIFIES 0x42E670
// VERIFIES 0x42E800
// VERIFIES 0x42EAD0
// VERIFIES 0x430F60
// VERIFIES 0x4318F0
// VERIFIES 0x431920
// VERIFIES 0x431930
// VERIFIES 0x431970
// VERIFIES 0x4319D0
// VERIFIES 0x431A10
// VERIFIES 0x4333E0
// VERIFIES 0x4333F0
// VERIFIES 0x433180
// VERIFIES 0x433560
// VERIFIES 0x433570
// VERIFIES 0x4335A0
// VERIFIES 0x4335B0
// VERIFIES 0x4336C0
// VERIFIES 0x435340
// VERIFIES 0x4371B0
// VERIFIES 0x43A440
// VERIFIES 0x43A700
// VERIFIES 0x43A7E0
// VERIFIES 0x43AA90
// Wave 26 batch A01 (w26a02, lower range): the blend table, the ANM record
// helpers, the path finder's visit test and step direction, the progress
// bar, the base node lookups, the zero pair, the cycle timer, the Bink
// player's whole draw, subtitle time and focus test, the seven-bit
// cursor and unpacking, the shadowed text's null font, the saved
// rectangle's size and the brain's neuron taking and loading. Expected
// values by hand from the disassembly; the seven-bit round trip against
// the converted Wstring::PackSevenBits.
#include "alphashape/alphashapeclass.h"
#include "astar/astarclass.h"
#include "base/baseclass.h"
#include "bitfont/bitfont.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "movie/animfile.h"
#include "movie/binkplayer.h"
#include "neuron/neuronclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/bink.h"
#include "platform/com.h"
#include "platform/cpu.h"
#include "runtime/cycletimerclass.h"
#include "runtime/emptystubs.h"
#include "runtime/sevenbits.h"
#include "runtime/wstring.h"
#include "swizzle/swizzlemanagerclass.h"
#include "ui/progressbarclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

struct Rect
{
	int X, Y, W, H;
	unsigned Color;
	bool Fill;
};

// DSurface::Temp: records fills and outlines.
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Calls.push_back(Rect{rect.X, rect.Y, rect.Width, rect.Height, color, true});
		return true;
	}
	bool DrawRect(RectangleStruct const * rect, unsigned color) override
	{
		Calls.push_back(Rect{rect->X, rect->Y, rect->Width, rect->Height, color, false});
		return true;
	}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return Bytes; }
	std::vector<Rect> Calls;
	int Bytes = 2;
};

bool Is(Rect const & r, int x, int y, int w, int h, unsigned color, bool fill)
{
	return r.X == x && r.Y == y && r.W == w && r.H == h && r.Color == color && r.Fill == fill;
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void func_20(RectangleStruct) override {}
	void CallFunc10() override {}
	int GetX() const override { return 0; }
	int GetY() const override { return 0; }
	void HideCursor() override { ++Hides; }
	void ShowCursor() override { ++Shows; }
	int Hides = 0;
	int Shows = 0;
};

unsigned short words[16];

void TestBlendTable()
{
	AlphaShapeClass::BlendTableBuilt = true; // built whatever the flag says
	AlphaShapeClass::BlendTable[0x7F05] = 0xEE;
	AlphaShapeClass::FillBlendTable();
	Check("blend: the flag", AlphaShapeClass::BlendTableBuilt);
	Check("blend: 127 x 5 / 127", AlphaShapeClass::BlendTable[0x7F05] == 5);
	Check("blend: 2 x 128 / 127", AlphaShapeClass::BlendTable[0x0280] == 2);
	Check("blend: clamped", AlphaShapeClass::BlendTable[0xFFFF] == 0xFF && AlphaShapeClass::BlendTable[0x80FF] == 0xFF);
	Check("blend: zero", AlphaShapeClass::BlendTable[0x00FF] == 0 && AlphaShapeClass::BlendTable[0x7E01] == 0);
}

void TestAnimFile()
{
	AnimFile anim;
	anim.Header.FrameCount = 10;
	anim.Header.PageCount = 2;
	anim.Pages[0] = AnimFile::PageEntry{0, 4, 0};
	anim.Pages[1] = AnimFile::PageEntry{4, 3, 0};
	Check("page of 3", anim.PageOfRecord(3) == 0);
	Check("page of 5", anim.PageOfRecord(5) == 1);
	Check("page of 7: none", anim.PageOfRecord(7) == -1);
	Check("page of 10: past the frames", anim.PageOfRecord(10) == -1);
	std::vector<unsigned char> buffer(0x10000, 0);
	// Page 1's sizes at +8: 10, 7, 1.
	buffer[8] = 10;
	buffer[10] = 7;
	buffer[12] = 1;
	anim.PageBuffer = buffer.data();
	anim.CurrentPage = 1;
	anim.IsLoaded = false; // no read
	Check("record 4 data", anim.RecordData(4) == buffer.data() + 3 * 2 + 8 + 2);
	Check("record 5 data", anim.RecordData(5) == buffer.data() + 3 * 2 + 8 + 10 + 2);
	Check("record 6 data", anim.RecordData(6) == buffer.data() + 3 * 2 + 8 + 17 + 2);
	Check("record 10 data: none", anim.RecordData(10) == nullptr);
	Check("record 4 size", anim.RecordSize(4) == 8);
	Check("record 5 size", anim.RecordSize(5) == 5);
	Check("record 6 size: below 2 kept", anim.RecordSize(6) == 1);
	Check("record 9 size: none", anim.RecordSize(9) == 0);
	Check("no page read", anim.CurrentPage == 1);
	anim.PageBuffer = nullptr;
}

void TestAStar()
{
	AStarClass & star = AStarClass::Instance;
	int * const savedVisits = star.VisitCounts;
	int * const savedAlt = star.AltVisitCounts;
	int const savedID = star.SearchID;
	int visits[4] = {7, 3, 7, 0};
	int alt[4] = {3, 7, 0, 7};
	star.VisitCounts = visits;
	star.AltVisitCounts = alt;
	star.SearchID = 7;
	Check("visited: ground", star.IsVisited(99, true, 0) && !star.IsVisited(0, true, 1) && star.IsVisited(0, true, 2));
	Check("visited: deck", !star.IsVisited(0, false, 0) && star.IsVisited(0, false, 1) && star.IsVisited(0, false, 3));
	star.VisitCounts = savedVisits;
	star.AltVisitCounts = savedAlt;
	star.SearchID = savedID;

	CellStruct const child{5, 5};
	Check("step east", AStarClass::StepDirection(child, CellStruct{6, 5}) == 6);
	Check("step north", AStarClass::StepDirection(child, CellStruct{5, 4}) == 4);
	Check("step south-west", AStarClass::StepDirection(child, CellStruct{4, 6}) == 1);
	Check("step north-west", AStarClass::StepDirection(child, CellStruct{4, 4}) == 3);
	Check("the same cell", AStarClass::StepDirection(child, child) == -1);
	Check("two away", AStarClass::StepDirection(child, CellStruct{7, 5}) == 8
		&& AStarClass::StepDirection(child, CellStruct{5, 3}) == 8);
}

void TestProgressBar(Recorder & temp, Mouse & mouse)
{
	ProgressBarClass bar(10, 20, 100, 8, 3, 4, 5);
	Check("bar: made", bar.Rect.X == 10 && bar.Rect.Y == 20 && bar.Rect.Width == 100 && bar.Rect.Height == 8
		&& bar.BarColor == 3 && bar.BackColor == 4 && bar.BorderColor == 5 && bar.Value == 0.0
		&& bar.DrawnValue == 0.0 && !bar.IsDrawn);
	Check("bar: horizontal", bar.IsHorizontal());
	ProgressBarClass tall(0, 0, 8, 8, 1, 2, 0);
	Check("bar: square is not horizontal", !tall.IsHorizontal());

	temp.Calls.clear();
	Check("bar: first update draws", bar.Update(0.5));
	// Inner 98 x 6 at (11, 21); 49 filled.
	Check("bar: drawn", temp.Calls.size() == 3 && Is(temp.Calls[0], 10, 20, 100, 8, 0x105, false)
		&& Is(temp.Calls[1], 11, 21, 49, 6, 0x103, true) && Is(temp.Calls[2], 60, 21, 98, 6, 0x104, true));
	Check("bar: the cursor hidden and shown", mouse.Hides == 1 && mouse.Shows == 1);
	Check("bar: noted", bar.IsDrawn && bar.DrawnValue == 0.5 && bar.Value == 0.5);
	temp.Calls.clear();
	Check("bar: a small step does not draw", !bar.Update(0.55) && temp.Calls.empty() && bar.Value == 0.55
		&& bar.DrawnValue == 0.5);
	Check("bar: a NaN does not draw", !bar.Update(std::numeric_limits<double>::quiet_NaN()) && temp.Calls.empty());
	Check("bar: a step back does not draw", !bar.Update(0.1) && temp.Calls.empty());
	Check("bar: a big step draws", bar.Update(0.7) && temp.Calls.size() == 3 && bar.DrawnValue == 0.7);

	// Vertical, no border: inner 8 x 40, 10 filled (0.25 x 40).
	ProgressBarClass column(0, 0, 8, 40, 1, 2, 0);
	temp.Calls.clear();
	column.Update(0.25);
	Check("column: filled from row 10, no rest (inner width 8 below 10)", temp.Calls.size() == 1
		&& Is(temp.Calls[0], 0, 10, 8, 40, 0x101, true));
	ProgressBarClass empty(0, 0, 8, 40, 1, 2, 0);
	temp.Calls.clear();
	empty.Update(0.0);
	Check("column: nothing filled, the rest -1 high", temp.Calls.size() == 1 && Is(temp.Calls[0], 0, 0, 8, -1, 0x102, true));
	ProgressBarClass small(0, 0, 4, 40, 1, 2, 0);
	temp.Calls.clear();
	small.Update(0.5);
	Check("column: filled past the width, no rest", temp.Calls.size() == 1 && Is(temp.Calls[0], 0, 20, 4, 40, 0x101, true));

	temp.Calls.clear();
	bar.DrawBorder();
	Check("border", temp.Calls.size() == 1 && Is(temp.Calls[0], 10, 20, 100, 8, 0x105, false));
	temp.Calls.clear();
	tall.DrawBorder();
	Check("border: none", temp.Calls.empty());
}

void TestBase()
{
	BaseNodeClass const a{3, CellStruct{4, 5}, false, 0};
	BaseNodeClass const b{3, CellStruct{4, 5}, true, 9};
	BaseNodeClass const c{3, CellStruct{4, 6}};
	Check("node ==", a == b && !(a == c));
	Check("node !=", !(a != b) && a != c && a != BaseNodeClass{2, CellStruct{4, 5}});
	BaseClass base;
	base.BaseNodes.AddItem(BaseNodeClass{1, CellStruct{2, 3}, true, 0});
	base.BaseNodes.AddItem(BaseNodeClass{2, CellStruct{7, 8}, false, 0});
	base.BaseNodes.AddItem(BaseNodeClass{5, CellStruct{7, 8}, true, 0});
	Check("placed", base.IsNodePlaced(0) && !base.IsNodePlaced(1) && base.IsNodePlaced(2));
	Check("node at a cell: the first", base.GetNode(CellStruct{7, 8}) == &base.BaseNodes.Items[1]
		&& base.GetNode(CellStruct{2, 3}) == &base.BaseNodes.Items[0]);
	Check("node at a cell: none", base.GetNode(CellStruct{8, 7}) == nullptr);
}

void TestStubsAndTimer()
{
	int pair[3] = {5, 6, 7};
	Check("zero pair", EmptyStubs::ZeroPair(pair) == pair && pair[0] == 0 && pair[1] == 0 && pair[2] == 7);

	static unsigned long long stamp = 0;
	auto const savedStamp = Platform::Processor.TimeStamp;
	Platform::Processor.TimeStamp = [] { return stamp; };
	stamp = 0x0000000312345678ull;
	CycleTimerClass timer;
	Check("timer: started", timer.StartTime == 0x31234567u && timer.Total == 0 && timer.Samples == 0 && timer.Calls == 0);
	stamp += 0x100; // 16 units
	timer.Stop();
	Check("timer: stop", timer.Total == 16 && timer.Samples == 1 && timer.Calls == 1);
	Check("timer: average", timer.Average() == 16);
	timer.Start(false);
	stamp += 0x50;
	timer.StopAveraged();
	Check("timer: averaged stop below 256", timer.Total == 21 && timer.Samples == 2 && timer.Calls == 2
		&& timer.Average() == 10);
	timer.Samples = 0x100;
	timer.Total = 25600;
	timer.Start(false);
	stamp += 0x20;
	timer.StopAveraged();
	Check("timer: at 256 a running average", timer.Total == 25600 - 100 + 2 && timer.Samples == 0x100 && timer.Calls == 3);
	timer.unknown_4 = 77;
	timer.Start(true);
	Check("timer: started anew", timer.Total == 0 && timer.Samples == 0 && timer.Calls == 0
		&& timer.StartTime == static_cast<unsigned>(stamp >> 4) && timer.unknown_4 == 77);
	Check("timer: no samples", timer.Average() == 0);
	timer.Total = 9;
	timer.Samples = 2;
	timer.Calls = 4;
	timer.Reset();
	Check("timer: reset", timer.Total == 0 && timer.Samples == 0 && timer.Calls == 0);
	Platform::Processor.TimeStamp = savedStamp;
}

struct BinkLog
{
	std::vector<int> Pauses;
	int Copies = 0;
	unsigned X = 0;
	unsigned Y = 0;
	unsigned Flags = 0;
} binkLog;

// A surface whose Lock answers a block, for the frame copy.
struct Screen : Recorder
{
	void * Lock(int, int) override { return Pixels; }
	unsigned char Pixels[16] = {};
	int Unlocks = 0;
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
};

void TestBink()
{
	Platform::BinkPauseHandler = [](Platform::BinkMovie *, int pause) -> int {
		binkLog.Pauses.push_back(pause);
		return pause;
	};
	Platform::BinkCopyToBufferHandler = [](Platform::BinkMovie *, void *, int, unsigned, unsigned x, unsigned y,
		unsigned flags) -> int {
		++binkLog.Copies;
		binkLog.X = x;
		binkLog.Y = y;
		binkLog.Flags = flags;
		return 0;
	};
	Platform::BinkMovie movie{};
	movie.FrameNum = 12;
	Screen screen;
	BinkPlayer player("w26a02none.bik", &screen);
	player.Movie = &movie;
	player.FrameTime = 5;
	Check("subtitle time", player.SubtitleTime() == 60);
	player.SurfaceType = 3;
	player.DrawWhole(&screen, 7, 9);
	Check("whole: copied whole", binkLog.Copies == 1 && binkLog.X == 7 && binkLog.Y == 9
		&& binkLog.Flags == (3u | Platform::BinkCopyAll) && screen.Unlocks == 1);

	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = false;
	player.Playing = true;
	player.CheckFocus();
	Check("focus lost: paused", !player.Playing && binkLog.Pauses.size() == 1 && binkLog.Pauses[0] == 1);
	player.CheckFocus();
	Check("focus lost: once", binkLog.Pauses.size() == 1);
	DSurface::IsFocused = true;
	player.Target = &screen;
	player.Area = RectangleStruct{11, 13, 4, 4};
	player.CheckFocus();
	Check("focus back: resumed and drawn whole at the area", player.Playing && binkLog.Pauses.size() == 2
		&& binkLog.Pauses[1] == 0 && binkLog.Copies == 2 && binkLog.X == 11 && binkLog.Y == 13);
	player.CheckFocus();
	Check("focus back: once", binkLog.Pauses.size() == 2 && binkLog.Copies == 2);
	DSurface::IsFocused = savedFocus;
	player.Movie = nullptr;
	player.Target = nullptr;
	Platform::BinkPauseHandler = nullptr;
	Platform::BinkCopyToBufferHandler = nullptr;
}

void TestSevenBits()
{
	unsigned char bytes[2] = {0x05, 0x80};
	SevenBitCursor reader;
	Check("read: bit 0", reader.StartRead(bytes) && reader.At == bytes && reader.Bit == 0);
	Check("read: bit 1", !reader.NextBit() && reader.Bit == 1);
	Check("read: bit 2", reader.NextBit());
	for (int i = 3; i < 8; ++i) {
		reader.NextBit();
	}
	Check("read: bit 7 of the first byte", reader.Bit == 7 && reader.At == bytes);
	Check("read: the next byte", !reader.NextBit() && reader.At == bytes + 1 && reader.Bit == 0);

	unsigned char out[2] = {0xFF, 0xFF};
	SevenBitCursor writer;
	writer.StartWrite(out, 1);
	Check("write: the first byte whole", out[0] == 1 && writer.At == out && writer.Bit == 0);
	writer.PutBit(1);
	Check("write: bit 1", out[0] == 3);
	for (int i = 2; i < 8; ++i) {
		writer.PutBit(0);
	}
	writer.PutBit(1);
	Check("write: the next byte cleared first", out[0] == 3 && out[1] == 1 && writer.At == out + 1 && writer.Bit == 0);
	writer.PutBit(3);
	Check("write: a wide bit spills", out[1] == (1 | 3 << 1));

	unsigned char const source[4] = {'A', 'b', 0xC3, 0x00};
	unsigned char packed[8] = {};
	int const bits = 32;
	Wstring::PackSevenBits(source, packed, bits);
	unsigned char back[4] = {0x11, 0x22, 0x33, 0x44};
	unsigned const answer = SevenBits::Unpack(packed, back, bits);
	Check("unpack: the bytes back", std::memcmp(back, source, 4) == 0);
	Check("unpack: (bits + 7) / 8", answer == 4);
	unsigned char one[1] = {0};
	Check("unpack: one bit", SevenBits::Unpack(packed, one, 1) == 1 && one[0] == 1);
}

void TestDrawing(Recorder & temp)
{
	temp.Bytes = 2;
	Check("saved bytes", Drawing::SaveRectBytes(&temp, 5, 7) == 70);
	temp.Bytes = 1;
	Check("saved bytes: one a pixel", Drawing::SaveRectBytes(&temp, 640, 480) == 640 * 480);
	temp.Bytes = 2;
	Check("shadowed text: no font", !BitText::Instance.DrawTextShadowed(nullptr, &temp, u"A", 0, 0, 0, 0, 0, 0, 0));
}

// A stream of bytes for the brain's save and load.
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return Fail ? static_cast<long>(static_cast<int>(0x80004005u)) : 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	bool Fail = false;
};

bool InTypes(AbstractClass * object)
{
	return PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(object) != -1;
}

void TestBrain()
{
	BrainClass brain;
	brain.Neurons.SetCapacity(0, nullptr);
	brain.Neurons.CapacityIncrement = 10;
	brain.MaxNeurons = 2;
	NeuronClass * const first = new NeuronClass;
	NeuronClass * const second = new NeuronClass;
	NeuronClass third;
	Check("add: taken", brain.AddNeuron(first) && brain.Neurons.Count == 1 && first->unknown_ptr_2C == &brain);
	Check("add: second", brain.AddNeuron(second) && brain.Neurons.Count == 2);
	Check("add: full", !brain.AddNeuron(&third) && brain.Neurons.Count == 2 && third.unknown_ptr_2C == nullptr);

	ByteStream stream;
	Check("save", brain.Save(&stream, 0) == 0 && stream.Bytes.size() == 4 + 2 * (4 + 0x38));

	BrainClass loaded;
	loaded.Neurons.CapacityIncrement = 10;
	loaded.MaxNeurons = 5;
	Check("load: 0", loaded.Load(&stream) == 0);
	Check("load: two neurons taken", loaded.Neurons.Count == 2 && loaded.Neurons.Items[0] != nullptr
		&& loaded.Neurons.Items[0]->unknown_ptr_2C == &loaded && loaded.Neurons.Items[1]->unknown_ptr_2C == &loaded
		&& InTypes(loaded.Neurons.Items[1]));
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Reset();
	Check("load: null stream", static_cast<unsigned>(loaded.Load(nullptr)) == 0x80004003u);
	ByteStream failing;
	failing.Fail = true;
	Check("load: a failed count read answered", static_cast<unsigned>(loaded.Load(&failing)) == 0x80004005u
		&& loaded.Neurons.Count == 2);
	ByteStream none;
	int const zero = 0;
	none.Write(&zero, 4, nullptr);
	Check("load: no neurons", loaded.Load(&none) == 0 && loaded.Neurons.Count == 2);
}

} // namespace

int main()
{
	for (int i = 0; i < 16; ++i) {
		words[i] = static_cast<unsigned short>(0x100 + i);
	}
	Recorder temp;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &temp;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	BytePalette palette = {};
	ConvertClass * const convert = new ConvertClass(palette, palette, &temp, 1, true);
	void * const savedData = convert->PaletteData;
	convert->PaletteData = words;
	convert->BytesPerPixel = 2;
	ConvertClass * const savedPal = ShapeButtonClass::PalettePal;
	ShapeButtonClass::PalettePal = convert;

	TestBlendTable();
	TestAnimFile();
	TestAStar();
	TestProgressBar(temp, mouse);
	TestBase();
	TestStubsAndTimer();
	TestBink();
	TestSevenBits();
	TestDrawing(temp);
	TestBrain();

	ShapeButtonClass::PalettePal = savedPal;
	convert->PaletteData = savedData;
	WWMouseClass::Instance = savedMouse;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
