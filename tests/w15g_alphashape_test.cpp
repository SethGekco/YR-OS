// The alpha shapes' frame work (wave 15g): the loading constructor, the
// orphans' deletion with the blend table, and the two drawers into the
// alpha buffer, the cell one (masked by the cell diamond, the mask read
// from the cut's corner) and the area one (unmasked, every shape, the image
// fetched from the type when missing). Expected values by hand from the
// disassembly: a buffer word of 0x7F blended with image byte a becomes
// a * 127 / 127 = a, so a blended word shows its image byte and an
// untouched one stays 127.
// VERIFIES 0x420AF0
// VERIFIES 0x420E90
// VERIFIES 0x420F40
// VERIFIES 0x421350
#include "fakes.h"
#include "w12a_typerules.h"

#include "alphashape/alphashapeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/abuffer.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "object/pointerexpirednotification.h"
#include "tactical/tacticalclass.h"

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

int const W = 100;
int const H = 40;
int const Pad = 100;

// The alpha buffer's surface: W by H words between two padding runs.
struct AlphaWords : Surface
{
	AlphaWords() : Surface(W, H), Words(static_cast<std::size_t>(Pad + W * H + Pad), 0) {}
	void * Lock(int x, int y) override { return &Words[static_cast<std::size_t>(Pad + y * W + x)]; }
	bool Unlock() override { return true; }
	unsigned short At(int x, int y) const { return Words[static_cast<std::size_t>(Pad + y * W + x)]; }
	std::vector<unsigned short> Words;
};

// The ring filled with 0x7F, the padding with 0x1234; the ring's start at
// `position` bytes.
void Fresh(ABuffer & buffer, AlphaWords & words, int position)
{
	for (std::size_t i = 0; i < words.Words.size(); ++i) {
		words.Words[i] = (i >= static_cast<std::size_t>(Pad) && i < static_cast<std::size_t>(Pad + W * H)) ? 0x7F : 0x1234;
	}
	buffer.Surface = &words;
	buffer.Bounds = RectangleStruct{0, 0, W, H};
	buffer.BufferPosition = position;
	buffer.BufferHead = &words.Words[Pad];
	buffer.BufferTail = &words.Words[Pad + W * H];
	buffer.BufferSize = W * H * 2;
	buffer.Width = W;
	buffer.Height = H;
}

bool PaddingKept(AlphaWords const & words)
{
	for (int i = 0; i < Pad; ++i) {
		if (words.Words[static_cast<std::size_t>(i)] != 0x1234
			|| words.Words[static_cast<std::size_t>(Pad + W * H + i)] != 0x1234) {
			return false;
		}
	}
	return true;
}

// A one-frame alpha image: the frame's stored rectangle and its bytes.
struct Image
{
	Image(short left, short top, short width, short height, std::vector<unsigned char> const & bytes)
		: Bytes(8 + 0x18 + bytes.size(), 0)
	{
		SHPStruct * const shape = Get();
		shape->Type = 0;
		shape->Width = 8;
		shape->Height = 8;
		shape->Frames = 1;
		SHPFrame * const frame = reinterpret_cast<SHPFrame *>(Bytes.data() + 8);
		frame->Left = left;
		frame->Top = top;
		frame->Width = width;
		frame->Height = height;
		frame->Offset = 8 + 0x18;
		for (std::size_t i = 0; i < bytes.size(); ++i) {
			Bytes[8 + 0x18 + i] = bytes[i];
		}
	}
	SHPStruct * Get() { return reinterpret_cast<SHPStruct *>(Bytes.data()); }
	std::vector<unsigned char> Bytes;
};

// A shape made by the loading constructor and placed by hand.
AlphaShapeClass * Shape(Image & image, RectangleStruct rect, bool gone)
{
	auto * shape = new AlphaShapeClass;
	shape->AlphaImage = image.Get();
	shape->Rect = rect;
	shape->IsObjectGone = gone;
	return shape;
}

void DeleteAll()
{
	while (AlphaShapeClass::Array.Count > 0) {
		delete AlphaShapeClass::Array.Items[AlphaShapeClass::Array.Count - 1];
	}
}

void TestConstructAndOrphans()
{
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	int const listenersBefore = listeners.Count;
	AlphaShapeClass::BlendTableBuilt = false;
	AlphaShapeClass::BlendTable[(200 << 8) | 127] = 0;
	auto * first = new AlphaShapeClass;
	Check("construct: empty", first->AttachedTo == nullptr && first->Rect.X == 0 && first->Rect.Width == 0
		&& first->AlphaImage == nullptr && !first->IsObjectGone);
	Check("construct: in both lists", AlphaShapeClass::Array.Count == 1 && AlphaShapeClass::Array.Items[0] == first
		&& listeners.Count == listenersBefore + 1 && listeners.FindItemIndex(first) != -1);
	// The table: high byte times low byte over 127, at most 255.
	Check("construct: the blend table", AlphaShapeClass::BlendTableBuilt
		&& AlphaShapeClass::BlendTable[(200 << 8) | 127] == 200 && AlphaShapeClass::BlendTable[(64 << 8) | 200] == 100
		&& AlphaShapeClass::BlendTable[0xFFFF] == 255 && AlphaShapeClass::BlendTable[0x00FF] == 0
		&& AlphaShapeClass::BlendTable[(1 << 8) | 126] == 0);

	// The orphans go, from the last; the others stay in order. The table
	// is built when it is not.
	auto * second = new AlphaShapeClass;
	auto * third = new AlphaShapeClass;
	auto * fourth = new AlphaShapeClass;
	second->IsObjectGone = true;
	fourth->IsObjectGone = true;
	AlphaShapeClass::BlendTableBuilt = false;
	AlphaShapeClass::BlendTable[(64 << 8) | 200] = 0;
	AlphaShapeClass::DeleteOrphans();
	Check("orphans: deleted", AlphaShapeClass::Array.Count == 2 && AlphaShapeClass::Array.Items[0] == first
		&& AlphaShapeClass::Array.Items[1] == third && listeners.Count == listenersBefore + 2
		&& listeners.FindItemIndex(second) == -1 && listeners.FindItemIndex(fourth) == -1);
	Check("orphans: the table built", AlphaShapeClass::BlendTableBuilt
		&& AlphaShapeClass::BlendTable[(64 << 8) | 200] == 100);
	AlphaShapeClass::DeleteOrphans();
	Check("orphans: none, nothing", AlphaShapeClass::Array.Count == 2);
	DeleteAll();
	Check("delete: both lists left", AlphaShapeClass::Array.Count == 0 && listeners.Count == listenersBefore);
	AlphaShapeClass::DeleteOrphans();
	Check("orphans: an empty list", AlphaShapeClass::Array.Count == 0);
}

// The view: TacticalPos (10, 5), the view's corner (4, 2); a rectangle at
// (x, y) is on the screen at (x - 6, y - 3).
void TestDrawIntoCell(ABuffer & buffer, AlphaWords & words)
{
	// A: on the screen at (44, 13), 8 by 3; its frame 4 by 3 from (2, 0),
	// so its pixels cover (46..49, 13..15).
	Image a(2, 0, 4, 3, {200, 100, 50, 0, 1, 2, 3, 4, 5, 6, 7, 8});
	// B: at (76, 25), 8 by 2, its frame all of it; the cell's right edge
	// (80) cuts it to 4 columns.
	Image b(0, 0, 8, 2, {11, 12, 13, 14, 15, 16, 17, 18, 21, 22, 23, 24, 25, 26, 27, 28});
	Shape(a, RectangleStruct{50, 16, 8, 3}, false);
	Shape(b, RectangleStruct{82, 28, 8, 2}, false);
	// C: A's place again but orphaned: not drawn (A's words would be
	// blended twice).
	Shape(a, RectangleStruct{50, 16, 8, 3}, true);

	// The cell's box from (20, 10): A covers mask rows 3 to 5 from column
	// 24; the mask is read from the cut's corner (3, 24) and steps 60 - 8
	// a row while the pixels start at column 26: rows (3, 24..27) all
	// inside, (4, 20..23) inside from 22, (5, 16..19) all outside. B: mask
	// (15, 56..59) inside, (16, 56..59) inside to 57.
	Fresh(buffer, words, 0);
	AlphaShapeClass::DrawIntoCell(Point2D{20, 10}, RectangleStruct{0, 0, 200, 200});
	// The buffer row is the screen's less 2; the column is the screen's.
	Check("cell: A's first row", words.At(46, 11) == 200 && words.At(47, 11) == 100 && words.At(48, 11) == 50
		&& words.At(49, 11) == 0);
	Check("cell: A's second row, the shifted mask", words.At(46, 12) == 127 && words.At(47, 12) == 127
		&& words.At(48, 12) == 3 && words.At(49, 12) == 4);
	Check("cell: A's third row, outside", words.At(46, 13) == 127 && words.At(47, 13) == 127
		&& words.At(48, 13) == 127 && words.At(49, 13) == 127);
	Check("cell: around A untouched", words.At(45, 11) == 127 && words.At(50, 11) == 127 && words.At(46, 10) == 127
		&& words.At(42, 11) == 127);
	Check("cell: B cut at the box", words.At(76, 23) == 11 && words.At(77, 23) == 12 && words.At(78, 23) == 13
		&& words.At(79, 23) == 14 && words.At(80, 23) == 127);
	Check("cell: B's second row, its bytes after a skip", words.At(76, 24) == 21 && words.At(77, 24) == 22
		&& words.At(78, 24) == 127 && words.At(79, 24) == 127);
	Check("cell: the padding kept", PaddingKept(words));

	// Bounds from x 45: A's cut is 7 wide from (3, 25) and steps 60 - 7:
	// (3, 25..28) and (4, 22..25) inside, (5, 19..22) inside from 20. B is
	// outside bounds that end at x 70.
	Fresh(buffer, words, 0);
	AlphaShapeClass::DrawIntoCell(Point2D{20, 10}, RectangleStruct{45, 0, 25, 200});
	Check("cell, bounded: A", words.At(46, 11) == 200 && words.At(49, 11) == 0 && words.At(46, 12) == 1
		&& words.At(47, 12) == 2 && words.At(48, 12) == 3 && words.At(49, 12) == 4 && words.At(46, 13) == 127
		&& words.At(47, 13) == 6 && words.At(48, 13) == 7 && words.At(49, 13) == 8);
	Check("cell, bounded: B outside", words.At(76, 23) == 127 && words.At(79, 24) == 127);

	// A cell box away from both: nothing.
	Fresh(buffer, words, 0);
	AlphaShapeClass::DrawIntoCell(Point2D{100, 100}, RectangleStruct{0, 0, 400, 400});
	bool untouched = true;
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			untouched = untouched && words.At(x, y) == 127;
		}
	}
	Check("cell: elsewhere, nothing", untouched);
	DeleteAll();
}

void TestDrawIntoArea(ABuffer & buffer, AlphaWords & words)
{
	Image a(2, 0, 4, 3, {200, 100, 50, 0, 1, 2, 3, 4, 5, 6, 7, 8});
	Image c(0, 0, 3, 2, {31, 32, 33, 41, 42, 43});
	Image e(0, 0, 2, 2, {90, 91, 92, 93});
	Shape(a, RectangleStruct{50, 16, 8, 3}, false);
	// C: orphaned and without an image (as loaded): its object's type's
	// image is fetched; its rectangle (60, 20) is one row high, but both
	// of the image's rows are drawn.
	BuildingTypeClass type;
	type.AlphaImage = c.Get();
	FakeObject object;
	object.TypePtr = &type;
	AlphaShapeClass * const loaded = Shape(c, RectangleStruct{66, 23, 3, 1}, true);
	loaded->AlphaImage = nullptr;
	loaded->AttachedTo = &object;
	// E: on the screen at (10, 10), left of the area.
	Shape(e, RectangleStruct{16, 13, 2, 2}, false);

	// The area from (40, 10), 50 by 30. The buffer is addressed at the
	// screen less the view's corner (4, 2).
	Fresh(buffer, words, 0);
	AlphaShapeClass::DrawIntoArea(RectangleStruct{40, 10, 50, 30});
	Check("area: A unmasked", words.At(42, 11) == 200 && words.At(43, 11) == 100 && words.At(44, 11) == 50
		&& words.At(45, 11) == 0 && words.At(42, 12) == 1 && words.At(45, 12) == 4 && words.At(42, 13) == 5
		&& words.At(45, 13) == 8 && words.At(41, 11) == 127 && words.At(46, 11) == 127 && words.At(42, 14) == 127);
	Check("area: the image fetched", loaded->AlphaImage == c.Get());
	Check("area: the orphan drawn, both rows", words.At(56, 18) == 31 && words.At(57, 18) == 32 && words.At(58, 18) == 33
		&& words.At(56, 19) == 41 && words.At(57, 19) == 42 && words.At(58, 19) == 43 && words.At(59, 18) == 127
		&& words.At(56, 20) == 127);
	Check("area: outside, nothing", words.At(6, 8) == 127 && words.At(7, 9) == 127);
	Check("area: the padding kept", PaddingKept(words));

	// An area of A's first two rows and first two columns of pixels: the
	// rows end at the area's bottom, the columns at its right.
	Fresh(buffer, words, 0);
	AlphaShapeClass::DrawIntoArea(RectangleStruct{46, 13, 2, 2});
	Check("area: cut", words.At(42, 11) == 200 && words.At(43, 11) == 100 && words.At(44, 11) == 127
		&& words.At(42, 12) == 1 && words.At(43, 12) == 2 && words.At(44, 12) == 127 && words.At(42, 13) == 127);

	// The ring's start 12 rows before its end: A's first row falls on the
	// buffer's last row, the next two wrap to its first two.
	Fresh(buffer, words, (W * H - 12 * W) * 2);
	AlphaShapeClass::DrawIntoArea(RectangleStruct{40, 10, 10, 10});
	Check("area: wrapped", words.At(42, H - 1) == 200 && words.At(45, H - 1) == 0 && words.At(42, 0) == 1
		&& words.At(45, 0) == 4 && words.At(42, 1) == 5 && words.At(45, 1) == 8);
	Check("area: wrapped, the padding kept", PaddingKept(words));
	DeleteAll();
}

} // namespace

int main()
{
	RulesToTheEnd(); // the building type dies announcing itself to the rules
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	tactical.TacticalPos = Point2D{10, 5};
	RectangleStruct const savedView = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{4, 2, 640, 400};
	static AlphaWords words;
	static ABuffer buffer{};
	ABuffer * const savedBuffer = ABuffer::Instance;
	ABuffer::Instance = &buffer;

	TestConstructAndOrphans();
	TestDrawIntoCell(buffer, words);
	TestDrawIntoArea(buffer, words);

	ABuffer::Instance = savedBuffer;
	DSurface::ViewBounds = savedView;
	TacticalClass::Instance = savedTactical;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
