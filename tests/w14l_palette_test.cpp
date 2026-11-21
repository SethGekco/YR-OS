// VERIFIES 0x4A4780
// VERIFIES 0x4A3C30
// VERIFIES 0x4251F0
// The screen palette (wave 14b, lower range): Set_Palette (?), the fade
// toward another palette (Fade_Palette_To (?)) and the nuke that goes off
// without its animation (NukeStrikeAt (?)), on the wave 10a world.
//
// Expected values by hand from the disassembly: the fade's step is
// (delay - left) * 256 / delay, so a black palette fading to (200, 100, 50)
// shows (0, 0, 0), (100, 50, 25) or, when the clock runs out between the
// two reads, (199, 99, 49) (each channel moves (to - from) * ratio >> 8),
// and ends on (200, 100, 50). The clock is the host's (16 ms ticks): the
// fades take 2 and 30 ticks. Game::CallBack (0x48D080, real since wave
// 19a), the fade's callback for the nuke, is seen at its in-game movie
// question (tests/w19l_callbackprobe.h; its audio service 0x406F70 is real
// since wave 19b).
#include "w12n_common.h"

#include "anim/nukestrike.h"
#include "convert/palettefade.h"
#include "game/game.h"
#include "graphics/surface.h"
#include "platform/ddrawpalette.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "types/warheadtypeclass.h"
#include "w13s_ddraw.h"
#include "w19l_callbackprobe.h"

#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// A DirectDraw palette that keeps every set of entries it was given.
struct FakePalette : Platform::IDirectDrawPalette
{
	unsigned Release() override { return 0; }
	int SetEntries(unsigned flags, unsigned start, unsigned count, Platform::PaletteEntry const * entries) override
	{
		Flags = flags;
		Start = start;
		Count = count;
		Same = entries == Platform::PaletteEntries;
		Sets.push_back(std::vector<Platform::PaletteEntry>(entries, entries + 256));
		return Platform::DD_OK;
	}
	unsigned Flags = 99;
	unsigned Start = 99;
	unsigned Count = 0;
	bool Same = false;
	std::vector<std::vector<Platform::PaletteEntry>> Sets;
};

int attaches = 0;
Platform::IDirectDrawSurface * attachedSurface = nullptr;
Platform::IDirectDrawPalette * attachedPalette = nullptr;

int RecordSetPalette(Platform::IDirectDrawSurface * surface, Platform::IDirectDrawPalette * palette)
{
	++attaches;
	attachedSurface = surface;
	attachedPalette = palette;
	return Platform::DD_OK;
}

int callbacks = 0;
void CountCallback()
{
	++callbacks;
}

BytePalette Uniform(unsigned char r, unsigned char g, unsigned char b)
{
	return BytePalette(ColorStruct{r, g, b});
}

bool Is(Platform::PaletteEntry const & entry, int r, int g, int b)
{
	return entry.Red == r && entry.Green == g && entry.Blue == b;
}

bool AllAre(std::vector<Platform::PaletteEntry> const & set, int r, int g, int b)
{
	for (Platform::PaletteEntry const & entry : set) {
		if (!Is(entry, r, g, b)) {
			return false;
		}
	}
	return true;
}

void TestSetPalette()
{
	FakeDirectDraw draw;
	FakeDDSurface surface(4, 4);
	FakePalette palette;
	Platform::SurfaceSetPalette = RecordSetPalette;
	for (Platform::PaletteEntry & entry : Platform::PaletteEntries) {
		entry = Platform::PaletteEntry{1, 2, 3, 0x44};
	}

	// No DirectDraw: only the current palette.
	Platform::DirectDraw = nullptr;
	Platform::PaletteSurface = &surface;
	Platform::Palette = &palette;
	Platform::PaletteAttached = false;
	BytePalette red = Uniform(200, 0, 0);
	red.Entries[7] = ColorStruct{7, 8, 9};
	Set_Palette(red);
	Check("set: the current palette", CurrentPalette.Entries[0].R == 200 && CurrentPalette.Entries[7].B == 9);
	Check("set: no DirectDraw, the table untouched", Is(Platform::PaletteEntries[0], 1, 2, 3) && palette.Sets.empty()
		&& attaches == 0);

	// No surface: likewise.
	Platform::DirectDraw = &draw;
	Platform::PaletteSurface = nullptr;
	Set_Palette(Uniform(10, 20, 30));
	Check("set: no surface, the table untouched", CurrentPalette.Entries[0].G == 20
		&& Is(Platform::PaletteEntries[0], 1, 2, 3) && palette.Sets.empty());

	// A surface but no palette object: the table only, the flags kept.
	Platform::PaletteSurface = &surface;
	Platform::Palette = nullptr;
	Set_Palette(red);
	Check("set: the table filled, flags kept", Is(Platform::PaletteEntries[0], 200, 0, 0)
		&& Is(Platform::PaletteEntries[7], 7, 8, 9) && Platform::PaletteEntries[255].Flags == 0x44
		&& Is(Platform::PaletteEntries[255], 200, 0, 0) && attaches == 0);

	// With the palette object: attached once, all 256 entries given.
	Platform::Palette = &palette;
	Set_Palette(Uniform(5, 6, 7));
	Check("set: attached to the surface the first time", attaches == 1 && attachedSurface == &surface
		&& attachedPalette == &palette && Platform::PaletteAttached);
	Check("set: SetEntries(0, 0, 256, the table)", palette.Sets.size() == 1 && palette.Flags == 0 && palette.Start == 0
		&& palette.Count == 256 && palette.Same && AllAre(palette.Sets[0], 5, 6, 7));
	Set_Palette(CurrentPalette);
	Check("set: the current palette again, not attached again", attaches == 1 && palette.Sets.size() == 2
		&& AllAre(palette.Sets[1], 5, 6, 7) && CurrentPalette.Entries[100].R == 5);

	Platform::DirectDraw = nullptr;
	Platform::PaletteSurface = nullptr;
	Platform::Palette = nullptr;
	Platform::PaletteAttached = false;
}

void TestFade()
{
	FakeDirectDraw draw;
	FakeDDSurface ddSurface(4, 4);
	FakePalette palette;
	Platform::DirectDraw = &draw;
	Platform::PaletteSurface = &ddSurface;
	Platform::Palette = &palette;
	Platform::PaletteAttached = true;
	Platform::SurfaceSetPalette = RecordSetPalette;
	attaches = 0;

	unsigned char pixels16[4 * 4 * 2] = {};
	BSurface wide(4, 4, 2, pixels16);
	unsigned char pixels8[4 * 4] = {};
	BSurface narrow(4, 4, 1, pixels8);
	Surface * const savedPrimary = DSurface::Primary;
	BytePalette const target = Uniform(200, 100, 50);

	// Not an 8-bit screen: nothing at all.
	DSurface::Primary = &wide;
	CurrentPalette = BytePalette();
	callbacks = 0;
	Fade_Palette_To(target, 2, CountCallback);
	Check("fade: 16 bits, nothing", palette.Sets.empty() && callbacks == 0 && CurrentPalette.Entries[0].R == 0);

	// No time: the target at once, no callback.
	DSurface::Primary = &narrow;
	Fade_Palette_To(target, 0, CountCallback);
	Check("fade: no time, the target at once", palette.Sets.size() == 1 && AllAre(palette.Sets[0], 200, 100, 50)
		&& callbacks == 0 && CurrentPalette.Entries[255].B == 50);

	// Two ticks: steps from black, the callback while waiting, the target
	// last.
	CurrentPalette = BytePalette();
	palette.Sets.clear();
	Fade_Palette_To(target, 2, CountCallback);
	bool stepsOk = palette.Sets.size() >= 2;
	for (std::size_t i = 0; stepsOk && i + 1 < palette.Sets.size(); ++i) {
		std::vector<Platform::PaletteEntry> const & set = palette.Sets[i];
		stepsOk = AllAre(set, 0, 0, 0) || AllAre(set, 100, 50, 25) || AllAre(set, 199, 99, 49);
	}
	Check("fade: the steps are blends from black", stepsOk);
	Check("fade: the target last", !palette.Sets.empty() && AllAre(palette.Sets.back(), 200, 100, 50)
		&& CurrentPalette.Entries[3].G == 100);
	Check("fade: the callback while it waits", callbacks >= 1);
	// Without a callback it still ends on the target.
	CurrentPalette = BytePalette();
	palette.Sets.clear();
	Fade_Palette_To(target, 1, nullptr);
	Check("fade: no callback, the target last", !palette.Sets.empty() && AllAre(palette.Sets.back(), 200, 100, 50));

	DSurface::Primary = savedPrimary;
	Platform::DirectDraw = nullptr;
	Platform::PaletteSurface = nullptr;
	Platform::Palette = nullptr;
	Platform::PaletteAttached = false;
}

// What the techno under the nuke was told.
struct Struck : FakeTechno
{
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker, bool, bool,
		HouseClass * attackingHouse) override
	{
		++Calls;
		Damage = *damage;
		Distance = distance;
		Warhead = warhead;
		Attacker = attacker;
		House = attackingHouse;
		return DamageState::Unaffected;
	}
	int Calls = 0;
	int Damage = 0;
	int Distance = -1;
	WarheadTypeClass * Warhead = nullptr;
	ObjectClass * Attacker = reinterpret_cast<ObjectClass *>(1);
	HouseClass * House = reinterpret_cast<HouseClass *>(1);
};

void TestNukeStrike()
{
	world->Reset();
	static WarheadTypeClass nuke;
	nuke.CellSpread = 1.0f;
	world->Rules.NukeWarhead = &nuke;
	world->Rules.AtomDamage = 1000;
	Struck struck;
	struck.InLimbo = false;
	struck.IsOnMap = true;
	struck.Health = 100;
	struck.Location = Centre(5, 5);
	CellClass & under = world->At(5, 5);
	under.FirstObject = &struck;
	struck.NextObject = nullptr;

	FakeDirectDraw draw;
	FakeDDSurface ddSurface(4, 4);
	FakePalette palette;
	Platform::DirectDraw = &draw;
	Platform::PaletteSurface = &ddSurface;
	Platform::Palette = &palette;
	Platform::PaletteAttached = true;
	unsigned char pixels8[4 * 4] = {};
	BSurface narrow(4, 4, 1, pixels8);
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &narrow;
	FileSystem::TEMPERAT_PAL = Uniform(30, 60, 90);
	CurrentPalette = BytePalette();
	int idles = 0;
	CallBackProbe::Probe idle([&]() { ++idles; });

	// Not a campaign: the blast only.
	SessionClass::Instance.GameMode = 1;
	NukeStrikeAt(3, CellStruct{5, 5});
	Check("nuke: the blast at the cell's centre", struck.Calls == 1 && struck.Distance == 0);
	Check("nuke: AtomDamage with the NukeWarhead, nobody's", struck.Damage == 1000 && struck.Warhead == &nuke
		&& struck.Attacker == nullptr && struck.House == nullptr);
	Check("nuke: not a campaign, no fade", palette.Sets.empty() && idles == 0 && CurrentPalette.Entries[0].R == 0);

	// A campaign: the fade to the TEMPERAT palette, the game's idle work
	// while it waits.
	SessionClass::Instance.GameMode = 0;
	NukeStrikeAt(-1, CellStruct{5, 5});
	Check("nuke: the blast again", struck.Calls == 2);
	Check("nuke: faded to TEMPERAT", !palette.Sets.empty() && AllAre(palette.Sets.back(), 30, 60, 90)
		&& CurrentPalette.Entries[9].B == 90);
	Check("nuke: Game::CallBack while it fades", idles >= 1);

	under.FirstObject = nullptr;
	DSurface::Primary = savedPrimary;
	Platform::DirectDraw = nullptr;
	Platform::PaletteSurface = nullptr;
	Platform::Palette = nullptr;
	Platform::PaletteAttached = false;
	SessionClass::Instance.GameMode = 0;
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	TestSetPalette();
	TestFade();
	TestNukeStrike();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
