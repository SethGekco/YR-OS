// VERIFIES 0x69E430 (SHPReference::SHPReference)
// VERIFIES 0x69E090 (SHPStruct::Load)
// VERIFIES 0x69E580 (SHPStruct::GetData)
// VERIFIES 0x69E7E0 (SHPStruct::GetFrameBounds)
// VERIFIES 0x69E740 (SHPStruct::GetPixels)
// VERIFIES 0x69E860 (SHPStruct::GetColor)
// VERIFIES 0x69E900 (SHPStruct::HasCompression)
// VERIFIES 0x69E930 (SHPStruct::~SHPStruct, the deleting form)
//
// The shape file the test writes is laid out by hand below (8 header
// bytes, three frame headers of 0x18 bytes, 20 pixel bytes: 100 bytes);
// every expected value is read off that layout.

#include "graphics/shpstruct.h"

#include <cstdio>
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

char const * const ShapeName = "w7l_shp_a.tmp";
char const * const OtherName = "w7l_shp_b.tmp";
char const * const MissingName = "w7l_shp_none.tmp";

void Put16(unsigned char * at, int value)
{
	at[0] = static_cast<unsigned char>(value & 0xFF);
	at[1] = static_cast<unsigned char>((value >> 8) & 0xFF);
}

void Put32(unsigned char * at, unsigned value)
{
	Put16(at, static_cast<int>(value & 0xFFFF));
	Put16(at + 2, static_cast<int>(value >> 16));
}

// 100 bytes: a 20 x 10 shape of three frames.
//   frame 0  at (1, 2) 3 x 4, plain, colour (10, 20, 30), pixels at 80
//   frame 1  at (5, 6) 7 x 8, run-length encoded, colour (40, 50, 60), pixels at 92
//   frame 2  empty (all zero, no pixels)
void BuildShape(unsigned char * bytes, int width)
{
	std::memset(bytes, 0, 100);
	Put16(bytes + 0, 0);
	Put16(bytes + 2, width);
	Put16(bytes + 4, 10);
	Put16(bytes + 6, 3);
	unsigned char * const first = bytes + 8;
	Put16(first + 0, 1);
	Put16(first + 2, 2);
	Put16(first + 4, 3);
	Put16(first + 6, 4);
	Put32(first + 8, 0);
	first[0x0C] = 10;
	first[0x0D] = 20;
	first[0x0E] = 30;
	Put32(first + 0x14, 80);
	unsigned char * const second = bytes + 8 + 0x18;
	Put16(second + 0, 5);
	Put16(second + 2, 6);
	Put16(second + 4, 7);
	Put16(second + 6, 8);
	Put32(second + 8, 2);
	second[0x0C] = 40;
	second[0x0D] = 50;
	second[0x0E] = 60;
	Put32(second + 0x14, 92);
	for (int i = 80; i < 100; ++i) {
		bytes[i] = static_cast<unsigned char>(i + 100);
	}
}

void WriteFile(char const * name, unsigned char const * bytes, int size)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file != nullptr) {
		std::fwrite(bytes, 1, static_cast<std::size_t>(size), file);
		std::fclose(file);
	}
}

bool SameRect(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

} // namespace

int main()
{
	unsigned char shape[100];
	unsigned char other[100];
	BuildShape(shape, 20);
	BuildShape(other, 33);
	WriteFile(ShapeName, shape, 100);
	WriteFile(OtherName, other, 100);
	std::remove(MissingName);

	SHPReference * const savedFirst = SHPReference::First;
	int const savedNext = SHPReference::NextIndex;
	SHPStruct * const savedScratch = SHPStruct::ScratchData;
	int const savedScratchSize = SHPStruct::ScratchSize;
	int const savedScratchIndex = SHPStruct::ScratchIndex;

	Check("the first reference gets index 1", SHPReference::NextIndex == 1);
	SHPReference::First = nullptr;
	SHPReference::NextIndex = 7;
	SHPStruct::ScratchData = nullptr;
	SHPStruct::ScratchSize = 0;
	SHPStruct::ScratchIndex = 0;

	// The constructor.
	SHPReference * const a = new SHPReference(ShapeName);
	Check("ctor: the next index", a->Index == 7 && SHPReference::NextIndex == 8);
	Check("ctor: a copy of the name", a->Filename != ShapeName && std::strcmp(a->Filename, ShapeName) == 0);
	Check("ctor: not loaded", !a->Loaded && a->Data == nullptr);
	Check("ctor: the file's header, marked a reference", a->Type == -1 && a->Width == 20 && a->Height == 10 && a->Frames == 3);
	Check("ctor: alone in the list", SHPReference::First == a && a->Next == nullptr && a->Prev == nullptr && a->unknown_20 == 0);

	SHPReference * const none = new SHPReference(MissingName);
	Check("ctor: no file, an empty header", none->Type == -1 && none->Width == 0 && none->Height == 0 && none->Frames == 0);
	Check("ctor: index counted up", none->Index == 8 && SHPReference::NextIndex == 9);
	Check("ctor: at the front of the list", SHPReference::First == none && none->Next == a && a->Prev == none && none->Prev == nullptr);

	SHPReference * const b = new SHPReference(OtherName);
	Check("ctor: the other file's width", b->Width == 33 && b->Index == 9);

	// A plain shape held in memory answers for itself.
	SHPStruct * const plain = static_cast<SHPStruct *>(::operator new(100));
	std::memcpy(static_cast<void *>(plain), shape, 100);
	Check("data: a plain shape is its own data", plain->GetData() == plain);
	plain->Load();
	Check("load: nothing for a plain shape", plain->Type == 0 && SHPStruct::ScratchData == nullptr);

	// GetData of an unloaded reference: the scratch block.
	{
		SHPStruct * const data = a->GetData();
		Check("data: the scratch block", data != nullptr && data == SHPStruct::ScratchData);
		Check("data: at least 0x300000 bytes", SHPStruct::ScratchSize == 0x300000);
		Check("data: remembers whose file", SHPStruct::ScratchIndex == 7);
		Check("data: the file's bytes", data != nullptr && std::memcmp(data, shape, 100) == 0);
		Check("data: the reference stays unloaded", !a->Loaded && a->Data == nullptr);

		// Asked again, the block is answered without reading the file.
		if (data != nullptr) {
			data->Height = 77;
		}
		Check("data: not read twice", a->GetData() == data && data != nullptr && data->Height == 77);

		// Another reference's file replaces the contents.
		SHPStruct * const second = b->GetData();
		Check("data: the same block for another reference", second == data && SHPStruct::ScratchIndex == 9);
		Check("data: the other file's bytes", second != nullptr && std::memcmp(second, other, 100) == 0);

		// A missing file: null, and the block is nobody's.
		Check("data: no file, no data", none->GetData() == nullptr && SHPStruct::ScratchIndex == 0);
		Check("data: the block is kept", SHPStruct::ScratchData == data && SHPStruct::ScratchSize == 0x300000);

		// A block too small for the file is replaced by one of exactly the
		// file's size.
		::operator delete(SHPStruct::ScratchData);
		SHPStruct * const small = static_cast<SHPStruct *>(::operator new(16));
		std::memset(static_cast<void *>(small), 0, 16);
		SHPStruct::ScratchData = small;
		SHPStruct::ScratchSize = 16;
		SHPStruct * const grown = a->GetData();
		Check("data: a larger block of the file's size", grown != nullptr && SHPStruct::ScratchSize == 100 && SHPStruct::ScratchIndex == 7);
		Check("data: the larger block holds the file", grown != nullptr && std::memcmp(grown, shape, 100) == 0);
	}

	// GetFrameBounds, GetColor, HasCompression: through the scratch block,
	// through a plain shape, and when there is nothing.
	{
		RectangleStruct r{9, 9, 9, 9};
		Check("bounds: answers its argument", a->GetFrameBounds(&r, 0) == &r);
		Check("bounds: frame 0", SameRect(r, 1, 2, 3, 4));
		a->GetFrameBounds(&r, 1);
		Check("bounds: frame 1", SameRect(r, 5, 6, 7, 8));
		a->GetFrameBounds(&r, 2);
		Check("bounds: the empty frame", SameRect(r, 0, 0, 0, 0));
		r = RectangleStruct{9, 9, 9, 9};
		a->GetFrameBounds(&r, 3);
		Check("bounds: past the last frame", SameRect(r, 0, 0, 0, 0));
		r = RectangleStruct{9, 9, 9, 9};
		a->GetFrameBounds(&r, -1);
		Check("bounds: a negative frame", SameRect(r, 0, 0, 0, 0));
		r = RectangleStruct{9, 9, 9, 9};
		none->GetFrameBounds(&r, 0);
		Check("bounds: no file", SameRect(r, 0, 0, 0, 0));
		plain->GetFrameBounds(&r, 1);
		Check("bounds: a plain shape", SameRect(r, 5, 6, 7, 8));

		ColorStruct c{1, 1, 1};
		Check("colour: answers its argument", a->GetColor(&c, 0) == &c);
		Check("colour: frame 0", c.R == 10 && c.G == 20 && c.B == 30);
		plain->GetColor(&c, 1);
		Check("colour: frame 1", c.R == 40 && c.G == 50 && c.B == 60);
		a->GetColor(&c, 3);
		Check("colour: past the last frame is black", c.R == 0 && c.G == 0 && c.B == 0);
		c = ColorStruct{1, 1, 1};
		none->GetColor(&c, 0);
		Check("colour: no file is black", c.R == 0 && c.G == 0 && c.B == 0);

		Check("rle: frame 0 is plain", !a->HasCompression(0));
		Check("rle: frame 1 is encoded", a->HasCompression(1) && plain->HasCompression(1));
		Check("rle: out of range", !a->HasCompression(3) && !a->HasCompression(-1));
		Check("rle: no file", !none->HasCompression(1));
		Check("still unloaded", !a->Loaded && !none->Loaded);
	}

	// Load.
	{
		none->Load();
		Check("load: no file leaves it unloaded", !none->Loaded && none->Data == nullptr);
		b->Load();
		Check("load: loaded", b->Loaded && b->Data != nullptr);
		Check("load: the whole file", b->Data != nullptr && std::memcmp(b->Data, other, 100) == 0);
		SHPStruct * const first = b->Data;
		b->Load();
		Check("load: once", b->Data == first);
		// (The scratch block is nobody's by now: the last file asked for
		// was the missing one.)
		int const index = SHPStruct::ScratchIndex;
		SHPStruct * const scratch = SHPStruct::ScratchData;
		Check("data: a loaded reference answers its shape", b->GetData() == first);
		Check("data: and leaves the scratch block alone", index == 0 && SHPStruct::ScratchIndex == 0 && SHPStruct::ScratchData == scratch);
	}

	// GetPixels loads a reference first.
	{
		unsigned char * const pixels = a->GetPixels(0);
		Check("pixels: loads the reference", a->Loaded && a->Data != nullptr);
		unsigned char * const base = reinterpret_cast<unsigned char *>(a->Data);
		Check("pixels: frame 0 at its offset", pixels == base + 80 && pixels != nullptr && pixels[0] == 180);
		Check("pixels: frame 1 at its offset", a->GetPixels(1) == base + 92);
		Check("pixels: an empty frame has none", a->GetPixels(2) == nullptr);
		Check("pixels: out of range", a->GetPixels(3) == nullptr && a->GetPixels(-1) == nullptr);
		Check("pixels: no file", none->GetPixels(0) == nullptr && !none->Loaded);
		Check("pixels: a plain shape", plain->GetPixels(1) == reinterpret_cast<unsigned char *>(plain) + 92);
	}

	// The deleting form: the loaded shape and the name go, the list closes.
	{
		Check("list before", SHPReference::First == b && b->Next == none && none->Next == a);
		delete none;
		Check("delete: the middle one is unlinked", SHPReference::First == b && b->Next == a && a->Prev == b);
		delete b;
		Check("delete: the head hands the list on", SHPReference::First == a && a->Prev == nullptr);
		delete a;
		Check("delete: the list is empty", SHPReference::First == nullptr);
	}

	::operator delete(plain);
	::operator delete(SHPStruct::ScratchData);
	SHPStruct::ScratchData = savedScratch;
	SHPStruct::ScratchSize = savedScratchSize;
	SHPStruct::ScratchIndex = savedScratchIndex;
	SHPReference::First = savedFirst;
	SHPReference::NextIndex = savedNext;
	std::remove(ShapeName);
	std::remove(OtherName);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
