// Wave 26 batch w26a04 (lower range): the cell's light convert release and
// reslope, the check box, the low-arc facing, the tick stopwatch's reading,
// the IPX command names, the direction keys, ConvertClass's deleting
// destructor, the counter's grow step, the connection records' compares,
// the connection enumerators' constructors, the CRC string, pipe and
// straw, the compressed stream's buffer flush, the free video memory, the
// vertical blank wait, the display modes' order, the text's line count,
// the DIB section, the fill pattern, the insert-disk box, the default
// window procedure and the drive locomotor's slope and head-to steps.
// Expected values by hand from the pseudocode and the disassembly (the
// CRC of "abc" is the standard CRC-32, 0x352441C2; the facing of the low
// arc is checked against FindDirection's, converted before).
#include "cddrive/cd.h"
#include "cell/cellclass.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "drawing/dibsection.h"
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "game/keyfacing.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "house/connectionpointclass.h"
#include "house/enumconnectionpointsclass.h"
#include "ipx/connectionclass.h"
#include "lighting/lightconvertclass.h"
#include "locomotion/drivelocomotionclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/com.h"
#include "platform/ddraw.h"
#include "platform/gdi.h"
#include "platform/window.h"
#include "runtime/crc.h"
#include "runtime/crcpipe.h"
#include "runtime/crcstraw.h"
#include "runtime/fixes.h"
#include "runtime/lowervectors.h"
#include "runtime/vectorclass.h"
#include "saveload/cstreamclass.h"
#include "techno/technoclass.h"
#include "trajectory/ballistics.h"
#include "ui/checkboxclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>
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

// VERIFIES 0x484A90
// VERIFIES 0x484F50
void TestCell()
{
	alignas(LightConvertClass) static unsigned char storage[sizeof(LightConvertClass)];
	LightConvertClass * const convert = reinterpret_cast<LightConvertClass *>(storage);
	convert->RefCount = 5;
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	CellClass::DereferenceLightConvert(convert);
	Check("light convert: no game, kept", convert->RefCount == 5);
	Game::IsActive = true;
	CellClass::DereferenceLightConvert(convert);
	Check("light convert: one less in a game", convert->RefCount == 4);
	Game::IsActive = savedActive;

	// No objects: nothing visited.
	CellClass cell;
	cell.ReslopeObjects();
	Check("reslope: an empty cell", cell.FirstObject == nullptr);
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
	int GetBytesPerPixel() const override { return 2; }
	std::vector<Rect> Calls;
};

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

int Fills(Recorder const & temp, int x, int y, int w, int h, unsigned color)
{
	int count = 0;
	for (Rect const & r : temp.Calls) {
		if (r.Fill && r.X == x && r.Y == y && r.W == w && r.H == h && r.Color == color) {
			++count;
		}
	}
	return count;
}

// VERIFIES 0x4880F0
// VERIFIES 0x488210
void TestCheckBox(Recorder & temp, Mouse & mouse)
{
	CheckBoxClass box(7, 10, 20, 8, 6);
	unsigned key = 0;
	box.Action(4, &key, static_cast<KeyModifier>(0));
	Check("check box: a release turns it on", box.IsOn);
	box.Action(4, &key, static_cast<KeyModifier>(0));
	Check("check box: a second turns it off", !box.IsOn);
	box.Action(0, &key, static_cast<KeyModifier>(0));
	Check("check box: no release, no change", !box.IsOn);

	// Draw_Box's scheme (GadgetClass::GetColorScheme finds none: 0), its
	// shades read through the button palette. Raw storage: ColorScheme's
	// constructors register the object.
	alignas(ColorScheme) static unsigned char schemeStorage[sizeof(ColorScheme)];
	ColorScheme * const scheme = reinterpret_cast<ColorScheme *>(schemeStorage);
	// Named, as every scheme of the game is (the executable hands each
	// listed name to _stricmp), and not the gadgets' "Grey".
	static char plain[] = "Plain";
	scheme->ID = plain;
	scheme->LightConvert = reinterpret_cast<decltype(scheme->LightConvert)>(ShapeButtonClass::PalettePal);
	ColorScheme * lent[1] = {scheme};
	DynamicVectorClass<ColorScheme *> & schemes = ColorScheme::Array;
	ColorScheme ** const savedItems = schemes.Items;
	int const savedCount = schemes.Count;
	int const savedCapacity = schemes.Capacity;
	schemes.Items = lent;
	schemes.Count = 1;
	schemes.Capacity = 1;

	temp.Calls.clear();
	mouse.Hides = mouse.Shows = 0;
	Check("check box: drawn", box.Draw(true));
	Check("check box: the inside in colour 13", Fills(temp, 11, 21, 7, 5, words[13]) == 1);
	Check("check box: off, no colour 4", Fills(temp, 11, 21, 7, 5, words[4]) == 0);
	Check("check box: the mouse hidden and shown", mouse.Hides == 1 && mouse.Shows == 1);
	box.Action(4, &key, static_cast<KeyModifier>(0));
	temp.Calls.clear();
	box.Draw(true);
	Check("check box: on, colour 4 over it", Fills(temp, 11, 21, 7, 5, words[13]) == 1
		&& Fills(temp, 11, 21, 7, 5, words[4]) == 1);
	schemes.Items = savedItems;
	schemes.Count = savedCount;
	schemes.Capacity = savedCapacity;
}

// VERIFIES 0x48AB20
void TestBallistics()
{
	DirStruct low{};
	DirStruct reference{};
	bool const found = Ballistics::FindDirection(200, 1024, 0, 6.0, &low);
	bool const found2 = Ballistics::FindDirection(false, 200, 1024, 0, 6.0, &reference);
	Check("low arc: found as FindDirection finds it", found && found2);
	Check("low arc: the facing of FindDirection's low arc", low.Raw == reference.Raw);
	Check("low arc: a target one lepton below", Ballistics::FindDirection(200, 1024, -1, 6.0, &low));
	Check("low arc: the height's high half", low.Padding == 0xFFFF);
	DirStruct untouched{};
	untouched.Raw = 0x1234;
	Check("low arc: out of reach", !Ballistics::FindDirection(1, 100000, 0, 6.0, &untouched) && untouched.Raw == 0x1234);
}

// VERIFIES 0x48C600
// VERIFIES 0x48C630
// VERIFIES 0x48DC20
void TestSmall()
{
	TickStopwatch const saved = TickStopwatch::Instance;
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 1234;
	Check("stopwatch: standing, the ticks gathered", TickStopwatch::InstanceValue() == 1234);
	TickStopwatch::Instance = saved;

	Check("command: 0", std::strcmp(ConnectionClass::Command_Name(0), "ADATA") == 0);
	Check("command: 1", std::strcmp(ConnectionClass::Command_Name(1), "NDATA") == 0);
	Check("command: 2", std::strcmp(ConnectionClass::Command_Name(2), "ACK") == 0);
	Check("command: 3 and -1", ConnectionClass::Command_Name(3) == nullptr && ConnectionClass::Command_Name(-1) == nullptr);

	int const expected[8] = {1, 3, 5, 7, 6, 0, 2, 4}; // 0x21 .. 0x28
	bool all = true;
	for (unsigned key = 0x21; key <= 0x28; ++key) {
		all = all && Key_To_Facing(key) == expected[key - 0x21];
	}
	Check("keys: the eight directions", all);
	Check("keys: shift, ctrl and alt ignored", Key_To_Facing(0x726) == 0 && Key_To_Facing(0x128) == 4);
	Check("keys: another bit is another key", Key_To_Facing(0x826) == -1);
	Check("keys: others", Key_To_Facing(0x20) == -1 && Key_To_Facing(0x29) == -1);
}

// VERIFIES 0x49FC80
// VERIFIES 0x49FF40
// VERIFIES 0x49FF60
void TestVectors()
{
	CounterClass counter;
	Check("reserve: grown to index + 10", CounterClass_Reserve(counter, 5) && counter.Capacity == 15);
	bool zero = true;
	for (int i = 0; i < counter.Capacity; ++i) {
		zero = zero && counter.Items[i] == 0;
	}
	Check("reserve: the new counts zero", zero);
	counter.Items[3] = 9;
	Check("reserve: below the capacity, kept", CounterClass_Reserve(counter, 14) && counter.Capacity == 15
		&& counter.Items[3] == 9);
	Check("reserve: grown again", CounterClass_Reserve(counter, 15) && counter.Capacity == 25 && counter.Items[3] == 9
		&& counter.Items[24] == 0);

	int a = 0;
	int b = 0;
	ConnectionData const one{&a, 1};
	ConnectionData const same{&a, 1};
	ConnectionData const other{&b, 1};
	ConnectionData const cookie{&a, 2};
	Check("connection data: equal", one == same && !(one != same));
	Check("connection data: another sink", !(one == other) && one != other);
	Check("connection data: another cookie", !(one == cookie) && one != cookie);
}

// VERIFIES 0x4A02B0
// VERIFIES 0x4A0380
// VERIFIES 0x4A0CE0
void TestEnumerators()
{
	DynamicVectorClass<ConnectionData> sinks;
	auto * const sinkEnum = new EnumConnectionsClass(sinks);
	Check("enum connections: made", sinkEnum->Index == 0 && sinkEnum->RefCount == 0 && sinkEnum->Sinks.Count == 0);
	sinkEnum->AddRef();
	sinkEnum->Skip(3);
	IEnumConnections * copy = nullptr;
	Check("enum connections: cloned", sinkEnum->Clone(&copy) == 0 && copy != nullptr);
	auto * const cloned = static_cast<EnumConnectionsClass *>(copy);
	Check("enum connections: the copy's position", cloned->Index == 3 && cloned->RefCount == 1);
	copy->Release();
	sinkEnum->Release();

	DynamicVectorClass<IConnectionPoint *> points;
	auto * const pointEnum = new EnumConnectionPointsClass(points);
	pointEnum->AddRef();
	pointEnum->Skip(2);
	IEnumConnectionPoints * pointCopy = nullptr;
	Check("enum points: cloned", pointEnum->Clone(&pointCopy) == 0 && pointCopy != nullptr);
	auto * const pointClone = static_cast<EnumConnectionPointsClass *>(pointCopy);
	Check("enum points: the copy's position", pointClone->Index == 2 && pointClone->RefCount == 1
		&& pointClone->Points.Count == 0);
	pointCopy->Release();
	pointEnum->Release();
}

struct Source : Straw
{
	int Get(void * buffer, int length) override
	{
		std::memset(buffer, 'x', static_cast<std::size_t>(length));
		return length;
	}
};

// VERIFIES 0x4A1FF0
// VERIFIES 0x4A2030
// VERIFIES 0x4A2060
// VERIFIES 0x4A20B0
// VERIFIES 0x4A20F0
void TestCrc()
{
	Check("crc string: abc", Crc32_String("abc", 0) == 0x352441C2u);
	Check("crc string: the words' CRC", Crc32_String("hello", 0x12345678u)
		== Crc32_Words(0x12345678u, reinterpret_cast<unsigned char const *>("hello"), 5));
	Check("crc string: empty", Crc32_String("", 0xABCDu) == 0xABCDu);

	CRCPipe pipe;
	Check("crc pipe: the length", pipe.Put("abcdef", 6) == 6);
	CRCEngine reference;
	reference("abcdef", 6);
	Check("crc pipe: the CRC with two bytes staged", pipe.Result() == reference());
	pipe.Put("gh", 2);
	reference("gh", 2);
	Check("crc pipe: a whole word", pipe.Result() == reference());

	Source source;
	CRCStraw straw;
	straw.Get_From(&source);
	char buffer[5] = {};
	Check("crc straw: the bytes", straw.Get(buffer, 5) == 5 && buffer[4] == 'x');
	CRCEngine drawn;
	drawn("xxxxx", 5);
	Check("crc straw: the CRC", straw.Result() == drawn());
	Check("crc straw: no buffer, no length", straw.Get(nullptr, 5) == 0 && straw.Get(buffer, 0) == 0
		&& straw.Result() == drawn());
}

// VERIFIES 0x4A30E0
void TestStream()
{
	CStreamClass stream;
	Check("flush buffer: not writing", stream.Flush_Buffer() == 0);
	stream.Writing = true;
	stream.Available = 0;
	Check("flush buffer: nothing buffered", stream.Flush_Buffer() == 0);
	stream.Available = 5;
	Check("flush buffer: no stream", stream.Flush_Buffer() == static_cast<long>(0x80004005u));
	stream.Writing = false;
	stream.Available = 0;
}

struct FakeDirectDraw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc *, Platform::IDirectDrawSurface **, void *) override
	{
		return static_cast<int>(0x80004001u);
	}
	int GetCaps(Platform::DDCaps * caps, Platform::DDCaps *) override
	{
		if (Fail) {
			return static_cast<int>(0x80004005u);
		}
		SizeSeen = caps->Size;
		caps->VidMemFree = 0x123456;
		caps->VidMemTotal = 0x999999;
		return 0;
	}
	int WaitForVerticalBlank(unsigned flags, void *) override
	{
		++Waits;
		Flags = flags;
		return Answer;
	}
	bool Fail = false;
	unsigned SizeSeen = 0;
	int Waits = 0;
	unsigned Flags = 0;
	int Answer = 0;
};

int reported = 0;

// VERIFIES 0x4A45C0
// VERIFIES 0x4A4700
// VERIFIES 0x4A48C0
void TestVideo()
{
	Platform::IDirectDraw * const saved = Platform::DirectDraw;
	Platform::DirectDraw = nullptr;
	Check("free video: no DirectDraw", Get_Free_Video_Memory() == 0);
	FakeDirectDraw fake;
	Platform::DirectDraw = &fake;
	Check("free video: VidMemFree", Get_Free_Video_Memory() == 0x123456 && fake.SizeSeen == 0x13C);
	fake.Fail = true;
	Check("free video: GetCaps fails", Get_Free_Video_Memory() == 0);

	void (*const savedHandler)(int) = Drawing::DirectDrawErrorHandler;
	Drawing::DirectDrawErrorHandler = [](int error) { reported = error; };
	CanVblankSync = true;
	Wait_Vert_Blank();
	Check("vblank: waited for the start", fake.Waits == 1 && fake.Flags == 1 && CanVblankSync && reported == 0);
	fake.Answer = static_cast<int>(0x887601C2u);
	Wait_Vert_Blank();
	Check("vblank: a failure reported", reported == static_cast<int>(0x887601C2u) && CanVblankSync);
	fake.Answer = static_cast<int>(0x80004001u);
	Wait_Vert_Blank();
	Check("vblank: not implemented, given up", !CanVblankSync && fake.Waits == 3);
	Wait_Vert_Blank();
	Check("vblank: not asked again", fake.Waits == 3);
	CanVblankSync = true;
	Drawing::DirectDrawErrorHandler = savedHandler;
	Platform::DirectDraw = saved;

	int const small[2] = {640, 480};
	int const wide[2] = {800, 480};
	int const tall[2] = {640, 600};
	Check("modes: by width", Compare_Display_Modes(small, wide) == -1 && Compare_Display_Modes(wide, small) == 1);
	Check("modes: then by height", Compare_Display_Modes(small, tall) == -1 && Compare_Display_Modes(tall, small) == 1);
	Check("modes: the same", Compare_Display_Modes(small, small) == 0);
}

// VERIFIES 0x4A5E50
void TestTextLines()
{
	BitFont * const saved = BitFont::Instance;
	BitFont::Instance = nullptr;
	int width = 5;
	int height = 5;
	Check("text lines: no font", Drawing::GetTextLines(u"AB", 3, &width, &height) == 0 && width == 0 && height == 0);
	BitFont::Instance = saved;
}

unsigned char pixels[64];
int marker = 0;
int released = 0;

// VERIFIES 0x4A6840
// VERIFIES 0x4A6A20
// VERIFIES 0x4A67E0
void TestDibSection()
{
	unsigned char palette[768];
	for (int i = 0; i < 768; ++i) {
		palette[i] = static_cast<unsigned char>(i * 7);
	}
	{
		DIBSectionClass failed(nullptr, 10, 4, palette);
		unsigned char const * const info = static_cast<unsigned char const *>(failed.Info);
#ifdef _WIN32
		// The real GetDC and CreateDIBSection make the section.
		Check("dib: a real section", !failed.Failed && failed.Bitmap != nullptr && failed.View != nullptr);
#else
		Check("dib: no section, failed", failed.Failed && failed.Bitmap == nullptr && failed.View == nullptr);
#endif
		int word = 0;
		std::memcpy(&word, info + 8, 4);
		Check("dib: the header", info[0] == 0x28 && info[4] == 10 && word == -4 && info[0x0C] == 1 && info[0x0E] == 8
			&& info[0x20] == 0 && info[0x21] == 1 && info[0x25] == 1);
		Check("dib: entry 1 blue, green, red", info[0x2C] == palette[5] && info[0x2D] == palette[4]
			&& info[0x2E] == palette[3] && info[0x2F] == 0);
		Check("dib: entry 255", info[0x28 + 255 * 4] == palette[767] && info[0x28 + 255 * 4 + 2] == palette[765]);
		Check("dib: the asked size kept", failed.Width == 10 && failed.Height == 4);
	}
	Platform::GetDCHandler = [](void *) -> void * { return &marker; };
	Platform::ReleaseDCHandler = [](void *, void * dc) -> int {
		released += dc == &marker ? 1 : 100;
		return 1;
	};
	Platform::CreateDIBSectionHandler = [](void * dc, void const *, unsigned, void ** bits, void *, unsigned) -> void * {
		*bits = pixels;
		return dc;
	};
	{
		DIBSectionClass dib(nullptr, 10, 4, palette);
		Check("dib: made", !dib.Failed && dib.Bitmap == &marker && dib.Bits == pixels && released == 1);
		Check("dib: the size, top row and pitch", dib.Width == 10 && dib.Height == 4 && dib.TopRow == pixels
			&& dib.Pitch == 12 && dib.View != nullptr);
		dib.Clear(0x7F);
		Check("dib: cleared, width x height", pixels[0] == 0x7F && pixels[39] == 0x7F && pixels[40] == 0);
		dib.Bitmap = nullptr; // no DeleteObject handler needed
	}
	Platform::GetDCHandler = nullptr;
	Platform::ReleaseDCHandler = nullptr;
	Platform::CreateDIBSectionHandler = nullptr;

	unsigned char * const pattern = Make_Fill_Pattern(0xAB);
	bool ok = true;
	for (int i = 0; i < 16; ++i) {
		ok = ok && pattern[i] == (i < 11 ? 0 : 0xAB);
	}
	Check("fill pattern: eleven zeros, five values", ok);
	Check("fill pattern: the same block", Make_Fill_Pattern(1) == pattern && pattern[15] == 1);
}

std::string boxText;
std::string boxCaption;
unsigned boxType = 0;
int boxAnswer = 1;

// VERIFIES 0x4A83D0
// VERIFIES 0x4AE6D0
void TestBoxes()
{
	auto const saved = Platform::MessageBoxHandler;
	Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) -> int {
		boxText = text;
		boxCaption = caption;
		boxType = type + (window != nullptr ? 100 : 0);
		return boxAnswer;
	};
	Check("disk box: OK", Insert_Disk_Box(3));
	Check("disk box: the text", boxText == "Please insert disk 3" && boxCaption == "Hey!" && boxType == 1);
	boxAnswer = 2;
	Check("disk box: cancel", !Insert_Disk_Box(1));
	Platform::MessageBoxHandler = saved;

	std::size_t const before = Platform_DefaultMessages().size();
	Check("default procedure: answer", Default_Window_Proc(nullptr, 0x10, 1, 2) == 0);
#ifndef _WIN32
	// Not on Windows (wave 28d): there the call is the real one (a null window, or real sockets).
	Check("default procedure: left to Windows", Platform_DefaultMessages().size() == before + 1);
#endif
}

bool SameMatrix(Matrix3D const & left, Matrix3D const & right)
{
	return std::memcmp(&left, &right, sizeof(Matrix3D)) == 0;
}

// VERIFIES 0x4AF9B0
// VERIFIES 0x4AFAA0
// VERIFIES 0x4AFB00
// VERIFIES 0x4AFED0
// VERIFIES 0x4B0DA0
// VERIFIES 0x4B0DF0
// VERIFIES 0x4B0E80
void TestDrive()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100; // a start of frame - 1 is not -1 (stopped)
	DriveLocomotionClass loco;
	loco.SlopeRate = 0;
	Check("progress: no rate", loco.Slope_Progress() == 1.0);
	loco.SlopeRate = 4;
	loco.SlopeTimer.StartTime = Unsorted::CurrentFrame - 1;
	loco.SlopeTimer.TimeLeft = 3;
	Check("progress: two of four left", loco.Slope_Progress() == 0.5);
	loco.SlopeTimer.StartTime = -1;
	loco.SlopeTimer.TimeLeft = 1;
	Check("progress: a stopped timer", loco.Slope_Progress() == 0.75);

	Matrix3D identity;
	Matrix3D_MakeIdentity(&identity);
	loco.SlopeRate = 0;
	loco.CurrentRamp = 0;
	Check("slope matrix: flat", SameMatrix(loco.Slope_Matrix(), identity));
	loco.CurrentRamp = 3;
	Matrix3D ramp;
	CopyVoxelRampMatrix(&ramp, 3);
	Check("slope matrix: the ramp", SameMatrix(loco.Slope_Matrix(), ramp));
	loco.SlopeRate = 4;
	loco.SlopeTimer.StartTime = -1;
	loco.SlopeTimer.TimeLeft = 2;
	loco.PreviousRamp = 1;
	Matrix3D blend;
	BlendVoxelRampMatrix(&blend, 1, 3, 0.5);
	Check("slope matrix: halfway", SameMatrix(loco.Slope_Matrix(), blend));

	loco.CurrentRamp = 2;
	loco.PreviousRamp = 7;
	loco.SlopeRate = 0;
	loco.Start_Slope(2);
	Check("start slope: the same ramp, nothing", loco.PreviousRamp == 7 && loco.SlopeRate == 0);
	loco.Start_Slope(5);
	Check("start slope: three frames", loco.CurrentRamp == 5 && loco.PreviousRamp == 2 && loco.SlopeRate == 3
		&& loco.SlopeTimer.TimeLeft == 3 && loco.SlopeTimer.StartTime == Unsorted::CurrentFrame);

	CoordStruct const zero{0, 0, 0};
	loco.HeadToCoord = CoordStruct{1, 2, 3};
	loco.IsDriving = true;
	Check("clear head to: was set", loco.Clear_Head_To() && loco.HeadToCoord.X == 0 && !loco.IsDriving);
	Check("clear head to: was not", !loco.Clear_Head_To());
	loco.HeadToCoord = CoordStruct{4, 5, 6};
	loco.IsDriving = true;
	Check("set head to: zero", !loco.Set_Head_To(zero) && loco.HeadToCoord.X == 0 && loco.HeadToCoord.Z == 0
		&& !loco.IsDriving);

	// Upright: the techno's two angles read (raw storage, only they are).
	alignas(TechnoClass) static unsigned char technoStorage[sizeof(TechnoClass)];
	TechnoClass * const techno = reinterpret_cast<TechnoClass *>(technoStorage);
	loco.LinkedTo = techno;
	loco.SlopeRate = 0;
	techno->AngleRotatedSideways = 0.004f;
	techno->AngleRotatedForwards = -0.004f;
	Check("upright: tipped, both angles small", loco.Is_Upright());
	techno->AngleRotatedForwards = -0.006f;
	Check("upright: tilted forwards", !loco.Is_Upright());
	techno->AngleRotatedForwards = 0.0f;
	loco.SlopeRate = 4;
	loco.SlopeTimer.StartTime = -1;
	loco.SlopeTimer.TimeLeft = 1;
	Check("upright: still tipping", !loco.Is_Upright());
	loco.LinkedTo = nullptr;
	Unsorted::CurrentFrame = savedFrame;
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

	TestCell();
	TestCheckBox(temp, mouse);
	TestBallistics();
	TestSmall();
	TestVectors();
	TestEnumerators();
	TestCrc();
	TestStream();
	TestVideo();
	TestTextLines();
	TestDibSection();
	TestBoxes();
	TestDrive();

	ShapeButtonClass::PalettePal = savedPal;
	convert->PaletteData = savedData;
	WWMouseClass::Instance = savedMouse;
	DSurface::Temp = savedTemp;

	// VERIFIES 0x491210
	// The deleting destructor: the object leaves ConvertClass::Array.
	int const count = ConvertClass::Array.Count;
	delete convert;
	bool gone = ConvertClass::Array.Count == count - 1;
	for (int i = 0; i < ConvertClass::Array.Count; ++i) {
		gone = gone && ConvertClass::Array.Items[i] != convert;
	}
	Check("convert: deleted and out of the list", gone);

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
