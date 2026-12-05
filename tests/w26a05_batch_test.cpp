// Wave 26 batch w26a05 (lower range): the compressed block loader, the
// drop ship's add, get and allowance search, the string vector's
// assignment, the DirectDraw surface's device context, the Direct3D caps
// test, the Tesla bolt's fade, the whole-palette fading tables, the
// credits line's constructor and destructor, the event sequence number,
// the facing's difference and the float math functions and table
// builders. Expected values by hand from the pseudocode and the
// disassembly (the math functions against their converted double
// overloads).
#include "convert/bytepalette.h"
#include "convert/fadingtable.h"
#include "drawing/direct3d.h"
#include "ebolt/ebolt.h"
#include "ego/egoclass.h"
#include "event/eventclass.h"
#include "facing/facingclass.h"
#include "file/loaduncompress.h"
#include "file/ramfileclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/dropshipstruct.h"
#include "platform/d3d.h"
#include "platform/ddraw.h"
#include "runtime/math.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void Put16(unsigned char * at, unsigned short value)
{
	std::memcpy(at, &value, 2);
}

void Put32(unsigned char * at, unsigned value)
{
	std::memcpy(at, &value, 4);
}

// VERIFIES 0x5584F0
// VERIFIES 0x4A3A10
// VERIFIES 0x4A3B80
void TestLoadUncompress()
{
	// Uncompress_Data: a stored block, method 3 and an LCW block.
	unsigned char block[16] = {};
	block[0] = 0;
	Put32(block + 2, 3);
	Put16(block + 6, 2); // two extra bytes before the data
	block[10] = 'x';
	block[11] = 'y';
	block[12] = 'z';
	char out[8] = {};
	Check("stored size", Uncompress_Data(block, out) == 3);
	Check("stored data", std::memcmp(out, "xyz", 3) == 0);
	Check("null source", Uncompress_Data(nullptr, out) == 0);
	Check("null dest", Uncompress_Data(block, nullptr) == 0);
	block[0] = 3;
	std::memset(out, 0, sizeof(out));
	Check("method 3 size", Uncompress_Data(block, out) == 3);
	Check("method 3 writes nothing", out[0] == 0);
	unsigned char lcw[16] = {4, 0};
	Put32(lcw + 2, 3);
	Put16(lcw + 6, 0);
	lcw[8] = 0x83; // three literal bytes
	lcw[9] = 'a';
	lcw[10] = 'b';
	lcw[11] = 'c';
	lcw[12] = 0x80;
	Check("lcw size", Uncompress_Data(lcw, out) == 3);
	Check("lcw data", std::memcmp(out, "abc", 3) == 0);

	// Load_Uncompress: length (header + skip + data), the header, two
	// reserved bytes, four stored bytes.
	unsigned char file[32] = {};
	Put16(file, 8 + 2 + 4);
	file[2] = 0; // method: stored
	Put32(file + 4, 4);
	Put16(file + 8, 2);
	file[10] = 'R';
	file[11] = 'S';
	std::memcpy(file + 12, "DATA", 4);
	{
		RAMFileClass ram(file, 16);
		unsigned char scratch[32] = {};
		unsigned char destBytes[8] = {};
		LoadBuffer uncomp{scratch, sizeof(scratch)};
		LoadBuffer dest{destBytes, sizeof(destBytes)};
		char reserved[2] = {};
		Check("load size", Load_Uncompress(ram, uncomp, dest, reserved) == 4);
		Check("load reserved", reserved[0] == 'R' && reserved[1] == 'S');
		Check("load data", std::memcmp(destBytes, "DATA", 4) == 0);
		Check("load header at start", scratch[0] == 0 && scratch[6] == 0 && scratch[7] == 0); // Skip cleared
		Check("load packed at start", std::memcmp(scratch + 8, "DATA", 4) == 0);
		Check("load closed again", !ram.HasHandle());
	}
	{
		// The same block for both: the packed data at its end; the skip
		// is passed over without a reserved buffer.
		RAMFileClass ram(file, 16);
		unsigned char both[32] = {};
		LoadBuffer uncomp{both, sizeof(both)};
		Check("in place size", Load_Uncompress(ram, uncomp, uncomp, nullptr) == 4);
		Check("in place packed at end", std::memcmp(both + 32 - 4, "DATA", 4) == 0);
		Check("in place header", both[32 - 12 + 2] == 4);
		Check("in place data", std::memcmp(both, "DATA", 4) == 0);
	}
	{
		// Method 3 with a size of 16,000: two pages.
		unsigned char pages[16] = {};
		Put16(pages, 8);
		pages[2] = 3;
		Put32(pages + 4, 16000);
		RAMFileClass ram(pages, 10);
		unsigned char scratch[16] = {};
		unsigned char destBytes[4] = {};
		LoadBuffer uncomp{scratch, sizeof(scratch)};
		LoadBuffer dest{destBytes, sizeof(destBytes)};
		Check("pages", Load_Uncompress_Pages(ram, uncomp, dest, nullptr, 0) == 2);
	}
}

// VERIFIES 0x4B69E0
// VERIFIES 0x4B6BE0
// VERIFIES 0x4B6BF0
void TestDropship()
{
	std::unique_ptr<ScenarioClass> const scenario(new ScenarioClass());
	ScenarioClass * const saved = ScenarioClass::Instance;
	ScenarioClass::Instance = scenario.get();
	UnitTypeClass * const a = new UnitTypeClass; // kept: types announce their end to the rules
	UnitTypeClass * const b = new UnitTypeClass;
	UnitTypeClass * const c = new UnitTypeClass;
	a->Cost = 100;
	b->Cost = 200;
	c->Cost = 300;
	scenario->AllowableUnits.AddItem(a);
	scenario->AllowableUnitMaximums.AddItem(1);
	scenario->DropshipUnitCounts.AddItem(0);
	scenario->AllowableUnits.AddItem(b);
	scenario->AllowableUnitMaximums.AddItem(-1);
	scenario->DropshipUnitCounts.AddItem(0);
	Check("index a", DropshipStruct::Allowance_Index(a) == 0);
	Check("index unlimited b", DropshipStruct::Allowance_Index(b) == -1);
	Check("index absent c", DropshipStruct::Allowance_Index(c) == -1);
	DropshipStruct ship;
	for (TechnoTypeClass *& type : ship.Types) {
		type = nullptr;
	}
	int const costA = a->GetCost();
	int const costB = b->GetCost();
	Check("add a", ship.Add_Type(a));
	Check("a counted", scenario->DropshipUnitCounts.Items[0] == 1);
	Check("a over its maximum", !ship.Add_Type(a));
	Check("add b", ship.Add_Type(b));
	Check("b not counted", scenario->DropshipUnitCounts.Items[1] == 0);
	Check("add c", ship.Add_Type(c));
	Check("count", ship.Count == 3);
	Check("cost", ship.TotalCost == costA + costB + c->GetCost());
	Check("get", ship.Get_Type(0) == a && ship.Get_Type(1) == b && ship.Get_Type(2) == c);
	Check("add four", ship.Add_Type(c));
	Check("add five", ship.Add_Type(c));
	Check("full", !ship.Add_Type(c) && ship.Count == 5);
	ScenarioClass::Instance = saved;
}

// VERIFIES 0x4B5830
void TestVectorAssign()
{
	unsigned short const one[] = {'1', 0};
	unsigned short const two[] = {'2', 0};
	VectorClass<unsigned short const *> from(2);
	from.Items[0] = one;
	from.Items[1] = two;
	VectorClass<unsigned short const *> to(5);
	to = from;
	Check("vector capacity", to.Capacity == 2);
	Check("vector items", to.Items[0] == one && to.Items[1] == two && to.Items != from.Items);
	Check("vector owns", to.IsAllocated);
	VectorClass<unsigned short const *> empty;
	to = empty;
	Check("vector emptied", to.Capacity == 0 && to.Items == nullptr && !to.IsAllocated);
}

struct FakeSurface : Platform::IDirectDrawSurface
{
	int DCResult = 0;
	int ReleaseResult = 0;
	void * Released = nullptr;
	unsigned Release() override { return 0; }
	int Blt(Platform::DDRect *, IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override { return 0; }
	int GetBltStatus(unsigned) override { return 0; }
	int GetSurfaceDesc(Platform::DDSurfaceDesc *) override { return 0; }
	int IsLost() override { return 0; }
	int Lock(Platform::DDRect *, Platform::DDSurfaceDesc *, unsigned, void *) override { return 0; }
	int Restore() override { return 0; }
	int SetClipper(Platform::IDirectDrawClipper *) override { return 0; }
	int Unlock(void *) override { return 0; }
	int GetDC(void ** dc) override
	{
		*dc = reinterpret_cast<void *>(0x1234);
		return DCResult;
	}
	int ReleaseDC(void * dc) override
	{
		Released = dc;
		return ReleaseResult;
	}
};

// VERIFIES 0x4BACF0
// VERIFIES 0x4BAD30
void TestDeviceContext()
{
	FakeSurface fake;
	DSurface surface(&fake);
	Check("dc", surface.GetDC() == reinterpret_cast<void *>(0x1234));
	Check("dc counts a lock", surface.LockLevel == 1);
	Check("dc while locked", surface.GetDC() == nullptr && surface.LockLevel == 1);
	Check("release", surface.ReleaseDC(reinterpret_cast<void *>(0x1234)) && fake.Released == reinterpret_cast<void *>(0x1234));
	Check("release uncounts", surface.LockLevel == 0);
	fake.ReleaseResult = Platform::DDERR_UNSUPPORTED;
	surface.LockLevel = 1;
	Check("release refused", surface.ReleaseDC(nullptr) && surface.LockLevel == 1);
	surface.LockLevel = 0;
	fake.ReleaseResult = 0;
	Check("release at zero", surface.ReleaseDC(nullptr) && surface.LockLevel == 0);
	fake.DCResult = Platform::DDERR_UNSUPPORTED;
	Check("dc refused", surface.GetDC() == nullptr && surface.LockLevel == 0);
}

struct FakeDraw2 : Platform::IDirectDraw2
{
	int Result = 0;
	unsigned Caps = 0;
	unsigned ZDepths = 0;
	unsigned SurfaceCaps = 0;
	unsigned Release() override { return 0; }
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		if (helCaps != nullptr || driverCaps->Size != 0x13C) {
			return -2;
		}
		driverCaps->Caps = Caps;
		driverCaps->Rest[0xC] = ZDepths;
		driverCaps->Rest2[0x10] = SurfaceCaps;
		return Result;
	}
};

// VERIFIES 0x4C1440
void TestDirect3DCaps()
{
	FakeDraw2 draw;
	Platform::IDirectDraw2 * const saved = Platform::DirectDraw2;
	Platform::DirectDraw2 = &draw;
	draw.Result = 0x1234;
	Check("caps failure answered", Direct3D::Check_DirectDraw_Caps() == 0x1234);
	draw.Result = 0;
	Check("no 3d", Direct3D::Check_DirectDraw_Caps() == -1);
	draw.Caps = 1;           // DDCAPS_3D
	draw.ZDepths = 0x400;    // DDBD_16
	draw.SurfaceCaps = 0x3000; // 3D device, texture
	Check("no z-buffer", Direct3D::Check_DirectDraw_Caps() == -1);
	draw.SurfaceCaps = 0x23000;
	Check("all", Direct3D::Check_DirectDraw_Caps() == 0);
	draw.ZDepths = 0;
	Check("no 16-bit z", Direct3D::Check_DirectDraw_Caps() == -1);
	Platform::DirectDraw2 = saved;
}

// VERIFIES 0x4C2790
void TestBoltFade()
{
	// Without Lifetime the bolt is neither drawn nor counted.
	EBolt bolt;
	bolt.Lifetime = 0;
	bolt.Random = 7;
	bolt.Draw_And_Fade();
	Check("bolt idle", bolt.Lifetime == 0 && bolt.Random == 7);
}

// VERIFIES 0x4C3AD0
// VERIFIES 0x4C3B60
// VERIFIES 0x4C38E0
void TestFadingTables()
{
	BytePalette palette{};
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i].R = static_cast<unsigned char>(i);
		palette.Entries[i].G = static_cast<unsigned char>(i);
		palette.Entries[i].B = static_cast<unsigned char>(i);
	}
	unsigned char table[256] = {};
	Check("table answered", Build_Fading_Table(palette, table, 255, 0) == table);
	bool identity = true;
	for (int i = 0; i < 256; ++i) {
		identity = identity && table[i] == i;
	}
	Check("no fade: the whole palette maps to itself", identity);
	Check("null table", Build_Fading_Table(palette, nullptr, 255, 0) == nullptr);
	Build_Fading_Table(palette, table, 255, 255);
	unsigned char kept[256] = {};
	Check("kept answered", Build_Fading_Table_Keep_Zero(palette, kept, 255, 255) == kept);
	Check("index 0 faded", table[0] > 200);
	Check("index 0 kept", kept[0] == 0);
	bool same = true;
	for (int i = 1; i < 256; ++i) {
		same = same && kept[i] == table[i];
	}
	Check("kept equals the fade above 0", same);
	RemapFadeEntry const entries[2] = {{5, 255, 255, 0}, {9, 0, 0, 0}};
	unsigned char * const buffer = Build_Fading_Tables(palette, entries, 2, nullptr);
	Check("tables allocated", buffer != nullptr);
	Check("key", buffer[5] == 0 && buffer[9] == 1 && buffer[0] == 0xFF && buffer[255] == 0xFF);
	Check("first table", std::memcmp(buffer + 0x100, kept, 256) == 0);
	Check("second table", buffer[0x200] == 0 && buffer[0x200 + 77] == 77);
	::operator delete(buffer);
	unsigned char mine[3 * 256];
	Check("no entries", Build_Fading_Tables(palette, nullptr, 2, mine) == mine);
}

// VERIFIES 0x4C3C90
// VERIFIES 0x4C3CD0
void TestEgo()
{
	WideChar const text[] = {u'H', u'i', 0};
	EgoClass * const ego = new EgoClass(3, 40, text, 0x100);
	Check("ego fields", ego->X == 3 && ego->Y == 40 && ego->Flags == 0x100);
	Check("ego text", ego->Text != text && ego->Text[0] == u'H' && ego->Text[1] == u'i' && ego->Text[2] == 0);
	delete ego;
}

// VERIFIES 0x4C6570
void TestSequence()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 10;
	Check("another frame", EventClass::Next_Sequence() == 0 && EventClass::SequenceCounter == 1);
	EventClass::SequenceFrame = 10;
	Check("same frame 1", EventClass::Next_Sequence() == 1);
	Check("same frame 2", EventClass::Next_Sequence() == 2 && EventClass::SequenceCounter == 3);
	EventClass::SequenceCounter = 255;
	Check("wraps", EventClass::Next_Sequence() == 255 && EventClass::SequenceCounter == 0);
	EventClass::SequenceFrame = -1;
	Unsorted::CurrentFrame = savedFrame;
}

// VERIFIES 0x4C95D0
void TestFacingDifference()
{
	FacingClass facing;
	facing.DesiredFacing.Raw = 0x4000;
	facing.StartFacing.Raw = 0x4000;
	facing.ROT.Raw = 0; // not turning: Current() is DesiredFacing
	DirStruct other{0x6000, 0};
	DirStruct result{0, 0};
	Check("difference answered", facing.Difference(&result, other) == &result);
	Check("difference", result.Raw == 0x2000);
	other.Raw = 0x2000;
	facing.Difference(&result, other);
	Check("difference wraps", result.Raw == 0xE000);
}

// VERIFIES 0x4CB060
// VERIFIES 0x4CB260
// VERIFIES 0x4CB290
// VERIFIES 0x4CB320
// VERIFIES 0x4CB480
// VERIFIES 0x4CAF20
// VERIFIES 0x4CB0E0
// VERIFIES 0x4CB200
// VERIFIES 0x4CB2C0
void TestMath()
{
	Check("sqrtf 16", Math::sqrtf(16.0f) == 4.0f);
	Check("sqrtf negative", Math::sqrtf(-16.0f) == 4.0f);
	Check("sqrtf zero", Math::sqrtf(0.0f) == 0.0f);
	Check("sqrtf 2", Math::sqrtf(2.0f) == static_cast<float>(Math::sqrt(2.0)));
	Check("asinf", Math::asinf(0.5f) == static_cast<float>(Math::asin(0.5)));
	Check("acosf", Math::acosf(0.25f) == Math::acos(0.25));
	Check("tanf", Math::tanf(0.5f) == static_cast<float>(Math::tan(0.5)));
	Check("tanf negative", Math::tanf(-0.5f) == static_cast<float>(Math::tan(-0.5)));
	Check("atanf", Math::atanf(2.0f) == static_cast<float>(Math::atan(2.0)));
	Check("atanf negative", Math::atanf(-0.5f) == static_cast<float>(Math::atan(-0.5)));
	// The builders read the tables they write: the sqrt and asin tables
	// get their own entries back.
	double const roots[3] = {Math::sqrt(2.0), Math::sqrt(3.5), Math::sqrt(1000.0)};
	Math::Build_Sqrt_Table();
	Check("sqrt table kept", Math::sqrt(2.0) == roots[0] && Math::sqrt(3.5) == roots[1] && Math::sqrt(1000.0) == roots[2]);
	double const asins[2] = {Math::asin(0.3), Math::asin(-0.7)};
	Math::Build_Asin_Table();
	Check("asin table kept", Math::asin(0.3) == asins[0] && Math::asin(-0.7) == asins[1]);
	float const sines[2] = {Math::sinf(1.0f), Math::sinf(2.5f)};
	Math::Build_Sin_Table();
	Check("sin table kept in the first turn", Math::sinf(1.0f) == sines[0] && Math::sinf(2.5f) == sines[1]);
	// 0x2800 scales to 20479 under the chop (Python model with exact
	// fractions): index 0x7FF, odd, so 0x800: sin(pi / 2), 1.
	Check("sin gap written", Math::Sin_Table_Gap() == 1.0f);
	Math::Build_Tan_Table();
	Check("tan table zero", Math::tan(0.0) == 0.0);
}

} // namespace

int main()
{
	TestLoadUncompress();
	TestDropship();
	TestVectorAssign();
	TestDeviceContext();
	TestDirect3DCaps();
	TestBoltFade();
	TestFadingTables();
	TestEgo();
	TestSequence();
	TestFacingDifference();
	TestMath();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
