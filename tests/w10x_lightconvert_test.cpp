// VERIFIES 0x555DA0 (LightConvertClass::LightConvertClass)
// VERIFIES 0x556520 (LightConvertClass::~LightConvertClass)
// VERIFIES 0x556090 (LightConvertClass::UpdateColors)
// VERIFIES 0x544E70 (LightConvertClass::InitLightConvert)
//
// LightConvertClass (lighting/lightconvertclass.h).
//
// Expected rows come from a small Python model of UpdateColors written from
// the disassembly of 0x556090 (the x87 product of the light with 0.065536
// chopped and truncated, the per-row sums and divisions, the fade ramp of
// the unlit colours, the four palette tinters' plain bodies and the generic
// packing), printed here as FNV-1a hashes of the rows (the words low byte
// first) and the first entries of some rows. The palette is P[i] = (7 i +
// 3, 13 i + 50, 29 i + 101) modulo 256; "thirds" is the table in which
// every colour whose number is not a multiple of 3 takes the light.
// A light of 1000 is the factor 65535, not 65536: the double 0.065536 is
// just below the number, and the product is chopped (so entry 1 of P under
// a white light, (10, 63, 130), comes out (9, 62, 129)).
// The fields the constructor stores, InitLightConvert's choices and the
// masked light values are by hand (see each test).
#include "lighting/lightconvertclass.h"

#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "graphics/surface.h"
#include "scenario/scenarioclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Byte = unsigned char;
using Word = unsigned short;

class FakeSurface : public Surface
{
public:
	explicit FakeSurface(int bytesPerPixel) : BytesPerPixel(bytesPerPixel) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return BytesPerPixel; }
	int BytesPerPixel;
};

BytePalette MakeP()
{
	BytePalette palette;
	for (int i = 0; i < 256; ++i) {
		palette.Entries[i] = ColorStruct{static_cast<Byte>(i * 7 + 3), static_cast<Byte>(i * 13 + 50),
			static_cast<Byte>(i * 29 + 101)};
	}
	return palette;
}

unsigned Fnv(void const * data, std::size_t bytes)
{
	unsigned hash = 0x811C9DC5u;
	Byte const * p = static_cast<Byte const *>(data);
	for (std::size_t i = 0; i < bytes; ++i) {
		hash ^= p[i];
		hash *= 0x01000193u;
	}
	return hash;
}

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Drawing::HalfbrightMask = 0x7BEF;
	Drawing::QuarterbrightMask = 0x39E7;
}

bool Is(int const color[3], int red, int green, int blue)
{
	return color[0] == red && color[1] == green && color[2] == blue;
}

int CountBlitters(ConvertClass const & c)
{
	int count = 0;
	for (Blitter * blitter : c.Blitters) {
		count += blitter != nullptr;
	}
	return count;
}

Byte Thirds[256];

// The first eight entries of the single row under (1000, 500, 250).
Word const ExpectedHeadSingle[8] = {0x0000, 0x08E4, 0x1124, 0x1165, 0x1986, 0x21C7, 0x29E0, 0x3221};

// 27 rows, thirds, light (1200, 800, 1000), generic packing: each row's hash.
unsigned const ExpectedRows27[27] = {
	0x4D7705C5u, 0xF27AF618u, 0x0431948Au, 0x01D03927u, 0x5605B1A8u, 0x491BA1DDu,
	0xF7F4E847u, 0xB4D42F8Du, 0x52E1C9E3u, 0x33D0A97Fu, 0xDF3EC921u, 0xD1962DEAu,
	0xE67C3F7Cu, 0xB44B08E3u, 0xA580FEECu, 0xC96D8CE8u, 0xF0670867u, 0x20570AF4u,
	0xC2839F90u, 0x4DBA3CF9u, 0x6E04456Cu, 0x12BEC253u, 0x869F8532u, 0x9D3E800Eu,
	0x92D83F0Cu, 0x9BEFBC99u, 0xF68D1BE0u,
};
Word const ExpectedHead27Row1[8] = {0x0000, 0x0001, 0x0021, 0x00E7, 0x0022, 0x0022, 0x0940, 0x0040};
Word const ExpectedHead27Row3[8] = {0x0000, 0x0043, 0x0064, 0x1AD7, 0x0886, 0x08A7, 0x2C02, 0x08C1};
Word const ExpectedHead27Row26[8] = {0x0000, 0x133F, 0x2BDF, 0x1AD7, 0x4D1F, 0x5DBF, 0x2C02, 0x7F0B};

// Two rows, thirds, white light.
Word const ExpectedHeadTwoRow0[8] = {0x0000, 0x0000, 0x0000, 0x1AD7, 0x0000, 0x0000, 0x2C02, 0x0000};
Word const ExpectedHeadTwoRow1[8] = {0x0000, 0x13FF, 0x24BF, 0x1AD7, 0x3E5F, 0x4F3F, 0x2C02, 0x67EB};

BytePalette const P = MakeP();
BytePalette const Other = BytePalette(ColorStruct{1, 2, 3});

unsigned TableHash(LightConvertClass const & light)
{
	return Fnv(light.FullColorData, static_cast<std::size_t>(light.ShadeCount) * 512);
}

void TestConstructor()
{
	FakeSurface surface(2);
	Set565();
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	int const listed = ConvertClass::Array.Count;
	int const lights = LightConvertClass::Array.Count;
	{
		// One row under the light (1000, 500, 250); every colour takes it
		// (no table given).
		LightConvertClass light(&P, &Other, &surface, 1000, 500, 250, false, nullptr, 1);
		Check("ctor: pixel size and rows", light.BytesPerPixel == 2 && light.ShadeCount == 1);
		Check("ctor: palettes", light.UsedPalette1 == &P && light.UsedPalette2 == &Other);
		Check("ctor: default table", light.IndexesToIgnore == LightConvertClass::DefaultTinted);
		Check("ctor: no references", light.RefCount == 0);
		Check("ctor: both colours are the light", Is(light.Color1, 1000, 500, 250) && Is(light.Color2, 1000, 500, 250));
		Check("ctor: not tinted", !light.Tinted);
		// The display's mode was asked for and is still -1: the generic
		// packing.
		Check("ctor: colour mode fetched", LightConvertClass::ColorMode == -1);
		Word const * const row = static_cast<Word const *>(light.FullColorData);
		Check("ctor: row hash", Fnv(row, 512) == 0xF4AA9618u);
		// By hand, entry 1 = (10, 63, 130): the factors are 65535, 32767
		// and 16383, so (10 * 65535) >> 16 = 9, (63 * 32767) >> 16 = 31,
		// (130 * 16383) >> 16 = 32; 565: (9 >> 3) << 11 | (31 >> 2) << 5 |
		// 32 >> 3 = 0x0800 | 0x00E0 | 0x04.
		Check("ctor: entry 0 and 1", row[0] == 0 && row[1] == 0x08E4);
		Check("ctor: row head", std::memcmp(row, ExpectedHeadSingle, sizeof ExpectedHeadSingle) == 0);
		Check("ctor: PaletteData", light.PaletteData == light.FullColorData);
		Check("ctor: blitters made", CountBlitters(light) == 50);
		Check("ctor: in ConvertClass's list only", ConvertClass::Array.Count == listed + 1
			&& ConvertClass::Array.Items[listed] == &light && LightConvertClass::Array.Count == lights);
	}
	Check("dtor: out of ConvertClass's list", ConvertClass::Array.Count == listed);
	{
		// Blitters skipped; a table given is kept.
		LightConvertClass light(&P, &Other, &surface, 300, 400, 500, true, Thirds, 3);
		Check("ctor skipped: no blitters", CountBlitters(light) == 0);
		Check("ctor skipped: table", light.IndexesToIgnore == Thirds);
		Check("ctor skipped: rows", light.ShadeCount == 3
			&& light.PaletteData == static_cast<Word *>(light.FullColorData) + 256);
	}
	// The mode is fetched only while it is -1.
	Drawing::ColorMode = 2;
	{
		LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, nullptr, 1);
		Check("ctor: mode taken from the display", LightConvertClass::ColorMode == 2);
	}
	Drawing::ColorMode = 1;
	{
		LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, nullptr, 1);
		Check("ctor: mode kept", LightConvertClass::ColorMode == 2);
	}
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
}

void TestDestructor()
{
	FakeSurface surface(2);
	Set565();
	int const listed = ConvertClass::Array.Count;
	LightConvertClass * const light = new LightConvertClass(&P, &Other, &surface, 1000, 1000, 1000, false, nullptr, 2);
	LightConvertClass::Array.AddItem(light);
	int const lights = LightConvertClass::Array.Count;
	// Through the base: slot 0 is LightConvertClass's, which runs
	// ConvertClass's body (blitters, tables, ConvertClass::Array) and
	// leaves LightConvertClass::Array alone (kept).
	ConvertClass * const base = light;
	delete base;
	Check("dtor: out of ConvertClass::Array", ConvertClass::Array.Count == listed);
	Check("dtor: still in LightConvertClass::Array", LightConvertClass::Array.Count == lights
		&& LightConvertClass::Array.Items[lights - 1] == light);
	LightConvertClass::Array.RemoveItem(lights - 1);
}

void TestUpdateColors()
{
	FakeSurface surface(2);
	Set565();
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	{
		// 27 rows, thirds, light (1200, 800, 1000). The fade is 27 * 30 /
		// 200 - 1 = 3 rows.
		LightConvertClass light(&P, &Other, &surface, 1200, 800, 1000, true, Thirds, 27);
		Word const * const rows = static_cast<Word const *>(light.FullColorData);
		for (int row = 0; row < 27; ++row) {
			char what[48];
			std::snprintf(what, sizeof what, "update: generic row %d", row);
			Check(what, Fnv(rows + row * 256, 512) == ExpectedRows27[row]);
		}
		Check("update: row 1 head", std::memcmp(rows + 256, ExpectedHead27Row1, sizeof ExpectedHead27Row1) == 0);
		Check("update: row 3 head", std::memcmp(rows + 3 * 256, ExpectedHead27Row3, sizeof ExpectedHead27Row3) == 0);
		Check("update: row 26 head", std::memcmp(rows + 26 * 256, ExpectedHead27Row26, sizeof ExpectedHead27Row26) == 0);
		// By hand: colour 3 = (24, 89, 188) does not take the light; from
		// row 3 on it is itself: (24 >> 3) << 11 | (89 >> 2) << 5 | 188 >>
		// 3 = 0x1800 | 0x02C0 | 0x17. In row 0 its factor is 0.
		Check("update: an unlit colour above the fade", rows[3 * 256 + 3] == 0x1AD7 && rows[26 * 256 + 3] == 0x1AD7);
		Check("update: row 0 is black", Fnv(rows, 512) == Fnv(std::string(512, '\0').data(), 512));
		Check("update: whole table, generic", TableHash(light) == 0x056E6F63u);
		// The four tinters by the display's mode.
		unsigned const byMode[4] = {0x24EFB370u, 0xA0709529u, 0x056E6F63u, 0xAA6459A0u};
		for (int mode = 0; mode < 4; ++mode) {
			LightConvertClass::ColorMode = mode;
			light.UpdateColors(1200, 800, 1000, false);
			char what[48];
			std::snprintf(what, sizeof what, "update: mode %d", mode);
			Check(what, TableHash(light) == byMode[mode]);
		}
		// Any other mode is the generic packing.
		LightConvertClass::ColorMode = 4;
		light.UpdateColors(1200, 800, 1000, false);
		Check("update: mode 4 is generic", TableHash(light) == 0x056E6F63u);
		LightConvertClass::ColorMode = -1;
	}
	{
		// What is remembered. Tinted: Color2, each held to 0..2000.
		LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, Thirds, 3);
		light.UpdateColors(2500, -5, 1999, true);
		Check("update tinted: Color2 clamped", Is(light.Color2, 2000, 0, 1999) && light.Tinted);
		Check("update tinted: Color1 kept", Is(light.Color1, 1000, 1000, 1000));
		Check("update tinted: rows", TableHash(light) == 0xFCA36443u);
		// Red -1: the remembered tint again; green and blue are not read.
		light.UpdateColors(300, 300, 300, false);
		light.UpdateColors(-1, 77, 88, true);
		Check("update tinted -1: rows of the remembered tint", TableHash(light) == 0xFCA36443u);
		Check("update tinted -1: colours kept", Is(light.Color2, 2000, 0, 1999) && Is(light.Color1, 300, 300, 300)
			&& light.Tinted);
		// Untinted: Color1.
		light.UpdateColors(300, 400, 500, false);
		Check("update plain: Color1", Is(light.Color1, 300, 400, 500) && !light.Tinted && Is(light.Color2, 2000, 0, 1999));
		Check("update plain: rows", TableHash(light) == 0x24475513u);
		light.UpdateColors(-1, -1, -1, true);
		light.UpdateColors(-1, 0, 0, false);
		Check("update plain -1: rows of the remembered light", TableHash(light) == 0x24475513u && !light.Tinted);
		// A null table becomes the default one.
		light.IndexesToIgnore = nullptr;
		light.UpdateColors(-1, 0, 0, false);
		Check("update: null table", light.IndexesToIgnore == LightConvertClass::DefaultTinted);
	}
	{
		// Two rows: the fade has no length. The executable divides 0 by 0
		// for row 0; here the unlit colours get the full factor there
		// (deliberate, see lightconvertclass.cpp), the lit ones are black
		// in row 0 and twice the light in row 1.
		LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, Thirds, 2);
		Word const * const rows = static_cast<Word const *>(light.FullColorData);
		Check("update x2: row 0", Fnv(rows, 512) == 0x62C3B8FAu);
		Check("update x2: row 1", Fnv(rows + 256, 512) == 0xB318820Au);
		Check("update x2: row 0 head", std::memcmp(rows, ExpectedHeadTwoRow0, sizeof ExpectedHeadTwoRow0) == 0);
		Check("update x2: row 1 head", std::memcmp(rows + 256, ExpectedHeadTwoRow1, sizeof ExpectedHeadTwoRow1) == 0);
	}
	{
		// A shade count below one cannot be reached through the
		// constructor; UpdateColors itself does nothing for it.
		LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, nullptr, 1);
		unsigned const before = TableHash(light);
		light.ShadeCount = 0;
		light.UpdateColors(500, 500, 500, true);
		light.ShadeCount = 1;
		Check("update: no rows, nothing", TableHash(light) == before && !light.Tinted && Is(light.Color2, 1000, 1000, 1000));
	}
	{
		// An 8-bit surface: ConvertClass allocated 256 bytes a row, the
		// executable writes 512 a row and runs off the block; here the 256
		// bytes that fit are written (the first 128 pixels of the row) and
		// nothing more.
		FakeSurface eight(1);
		LightConvertClass light(&P, &P, &eight, 700, 700, 700, true, nullptr, 1);
		Check("update 8-bit: the bytes that fit", Fnv(light.FullColorData, 256) == 0xE5F87D5Fu);
	}
}

void TestInitLightConvert()
{
	FakeSurface surface(2);
	Set565();
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	FileSystem::ISOx_PAL = P;
	FileSystem::TEMPERAT_PAL = Other;
	int const oldDetail = GameOptionsClass::Instance.DetailLevel;
	// Detail level 2: ScenarioLighting clears the low five bits.
	GameOptionsClass::Instance.DetailLevel = 2;
	Check("init: list starts empty", LightConvertClass::Array.Count == 0);

	// No primary surface: nothing.
	ScreenSurface::Primary = nullptr;
	Check("init: no surface", LightConvertClass::InitLightConvert(1000, 1000, 1000) == nullptr
		&& LightConvertClass::Array.Count == 0);

	ScreenSurface::Primary = &surface;
	// The first one: the list is empty, so even a white light goes the
	// long way: 1000 & ~31 = 992 each, a sum of 2000 or more, 53 rows,
	// blitters made.
	LightConvertClass * const first = LightConvertClass::InitLightConvert(1000, 1000, 1000);
	Check("init: first made", first != nullptr && LightConvertClass::Array.Count == 1
		&& LightConvertClass::Array.Items[0] == first);
	if (first != nullptr) {
		Check("init: first colour", Is(first->Color1, 992, 992, 992) && !first->Tinted);
		Check("init: first rows and blitters", first->ShadeCount == 53 && CountBlitters(*first) == 50);
		Check("init: first palettes", first->UsedPalette1 == &FileSystem::ISOx_PAL
			&& first->UsedPalette2 == &FileSystem::TEMPERAT_PAL
			&& first->IndexesToIgnore == LightConvertClass::DefaultTinted);
		Check("init: first table", TableHash(*first) == 0xDFD27BABu);
	}
	// A white light now answers the first entry at once.
	Check("init: white is the first", LightConvertClass::InitLightConvert(1000, 1000, 1000) == first
		&& LightConvertClass::Array.Count == 1);
	// (500, 600, 700) is masked to (480, 576, 672): a sum under 2000, 27
	// rows, no blitters (not the first).
	LightConvertClass * const second = LightConvertClass::InitLightConvert(500, 600, 700);
	Check("init: second made", second != nullptr && second != first && LightConvertClass::Array.Count == 2
		&& LightConvertClass::Array.Items[1] == second);
	if (second != nullptr) {
		Check("init: second colour", Is(second->Color1, 480, 576, 672));
		Check("init: second rows, no blitters", second->ShadeCount == 27 && CountBlitters(*second) == 0);
		Check("init: second table", TableHash(*second) == 0x2E61F609u);
	}
	// (510, 590, 690) masks to the same light: the second again.
	Check("init: same masked light", LightConvertClass::InitLightConvert(510, 590, 690) == second
		&& LightConvertClass::Array.Count == 2);
	// The first entry's colour is never compared: (992, 992, 992) makes a
	// third object although the first has that colour (kept). Values
	// above 999 count as 1000.
	LightConvertClass * const third = LightConvertClass::InitLightConvert(992, 5000, 1001);
	Check("init: the first is not compared", third != nullptr && third != first && third != second
		&& LightConvertClass::Array.Count == 3);
	if (third != nullptr) {
		Check("init: third colour", Is(third->Color1, 992, 992, 992) && third->ShadeCount == 53);
	}
	Check("init: now found from the second on", LightConvertClass::InitLightConvert(999, 1000, 1000) == third
		&& LightConvertClass::Array.Count == 3);
	// Below 1 counts as 0: (0, 0, 0) sums to less than 2000.
	LightConvertClass * const dark = LightConvertClass::InitLightConvert(-7, 0, 20);
	Check("init: dark", dark != nullptr && LightConvertClass::Array.Count == 4);
	if (dark != nullptr) {
		Check("init: dark colour and rows", Is(dark->Color1, 0, 0, 0) && dark->ShadeCount == 27);
	}
	// All of them are in ConvertClass::Array as well; the destructor
	// leaves only that one.
	for (int i = LightConvertClass::Array.Count - 1; i >= 0; --i) {
		delete LightConvertClass::Array.Items[i];
	}
	Check("init: destructors leave the light list alone", LightConvertClass::Array.Count == 4);
	LightConvertClass::Array.Count = 0;
	GameOptionsClass::Instance.DetailLevel = oldDetail;
	ScreenSurface::Primary = nullptr;
}

// The scenario's effect colours, when scenario/scenarioclass.h declares
// them (either spelling of the tint).
template <typename Lighting>
void SetTint(Lighting & lighting, int red, int green, int blue)
{
	if constexpr (requires { lighting.Tint.Red; }) {
		lighting.Tint.Red = red;
		lighting.Tint.Green = green;
		lighting.Tint.Blue = blue;
	} else {
		lighting.Tint[0] = red;
		lighting.Tint[1] = green;
		lighting.Tint[2] = blue;
	}
}

template <typename Scenario>
void SetEffectTints(Scenario & scenario)
{
	if constexpr (requires { scenario.IonLighting; scenario.NukeLighting; scenario.DominatorLighting; }) {
		SetTint(scenario.IonLighting, 90, 110, 130);
		SetTint(scenario.NukeLighting, 50, 60, 70);
		SetTint(scenario.DominatorLighting, 200, 10, 0);
	} else {
		(void)scenario;
	}
}

// Runs `body` in a child; answers the signal that ended it (0 for a normal
// exit) and what it wrote to stderr.
template <typename F>
int RunChild(F body, std::string & output)
{
	int ends[2];
	if (pipe(ends) != 0) {
		return -1;
	}
	std::fflush(stdout);
	pid_t const child = fork();
	if (child < 0) {
		return -1;
	}
	if (child == 0) {
		close(ends[0]);
		dup2(ends[1], 2);
		close(ends[1]);
		prctl(PR_SET_DUMPABLE, 0);
		std::signal(SIGABRT, SIG_DFL);
		body();
		_exit(0);
	}
	close(ends[1]);
	char buffer[256];
	ssize_t got;
	while ((got = read(ends[0], buffer, sizeof buffer)) > 0) {
		output.append(buffer, static_cast<std::size_t>(got));
	}
	close(ends[0]);
	int status = 0;
	waitpid(child, &status, 0);
	return WIFSIGNALED(status) ? WTERMSIG(status) : 0;
}

void TestScreenEffects()
{
	static ScenarioClass scenario;
	static FakeSurface surface(2);
	Set565();
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	SetEffectTints(scenario);

	// An effect without a scenario: the executable reads through the null
	// pointer; here the light is applied as if no effect ran.
	ScenarioClass::Instance = nullptr;
	LightningStorm::Active = true;
	{
		LightConvertClass light(&P, &Other, &surface, 1000, 500, 250, true, nullptr, 1);
		Check("effect, no scenario: untinted", !light.Tinted && Is(light.Color1, 1000, 500, 250)
			&& Fnv(light.FullColorData, 512) == 0xF4AA9618u);
	}
	LightningStorm::Active = false;

	ScenarioClass::Instance = &scenario;
	// No effect running: the scenario is not asked.
	{
		LightConvertClass light(&P, &Other, &surface, 1000, 500, 250, true, nullptr, 1);
		Check("no effect: untinted", !light.Tinted && Fnv(light.FullColorData, 512) == 0xF4AA9618u);
	}

	if (LightConvertClass::HasScenarioEffectTints) {
		// The lightning storm: its tint (90, 110, 130) hundredths becomes
		// (900, 1100, 1300), tinted; Color1 stays the light given.
		LightningStorm::Active = true;
		NukeFlash::Status = 1;
		PsyDom::Status = 1;
		{
			LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, nullptr, 3);
			Check("storm: tint", light.Tinted && Is(light.Color2, 900, 1100, 1300) && Is(light.Color1, 1000, 1000, 1000));
			Check("storm: rows", TableHash(light) == 0x2074F2A1u);
		}
		{
			// A light of red -1 becomes white first.
			LightConvertClass light(&P, &Other, &surface, -1, 7, 8, true, nullptr, 3);
			Check("storm: red -1", light.Tinted && Is(light.Color1, 1000, 1000, 1000) && Is(light.Color2, 900, 1100, 1300));
		}
		// The nuclear flash fading in comes before the dominator.
		LightningStorm::Active = false;
		{
			LightConvertClass light(&P, &Other, &surface, 400, 500, 600, true, nullptr, 1);
			Check("nuke flash: tint", light.Tinted && Is(light.Color2, 500, 600, 700) && Is(light.Color1, 400, 500, 600));
		}
		// Fading out does not count; the chrono effect does.
		NukeFlash::Status = 2;
		ChronoScreenEffect::Status = 1;
		{
			LightConvertClass light(&P, &Other, &surface, 400, 500, 600, true, nullptr, 1);
			Check("chrono effect: the flash's tint", light.Tinted && Is(light.Color2, 500, 600, 700));
		}
		ChronoScreenEffect::Status = 0;
		{
			LightConvertClass light(&P, &Other, &surface, 400, 500, 600, true, nullptr, 1);
			Check("dominator: tint", light.Tinted && Is(light.Color2, 2000, 100, 0));
		}
		NukeFlash::Status = 0;
		PsyDom::Status = 0;
	} else {
		// scenario/scenarioclass.h has no IonLighting / NukeLighting /
		// DominatorLighting yet: the constructor stops the program with a
		// message naming them rather than invent a colour.
		std::printf("note: ScenarioClass has no effect lighting yet; the tinted constructor paths are not checked\n");
		std::string output;
		LightningStorm::Active = true;
		int const signal = RunChild([] {
			LightConvertClass light(&P, &Other, &surface, 1000, 1000, 1000, true, nullptr, 1);
		}, output);
		LightningStorm::Active = false;
		Check("effect without the fields: stops", signal == SIGABRT);
		Check("effect without the fields: names what it needs", output.find("ScenarioClass::IonLighting") != std::string::npos);
	}
	ScenarioClass::Instance = nullptr;
}

} // namespace

int main()
{
	for (int i = 0; i < 256; ++i) {
		Thirds[i] = (i % 3) != 0;
	}
	TestConstructor();
	TestDestructor();
	TestUpdateColors();
	TestInitLightConvert();
	TestScreenEffects();
	if (failures == 0) {
		std::printf("w10x_lightconvert_test: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
