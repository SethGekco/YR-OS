// The off-screen surfaces made anew for a display mode: Allocate_Surfaces
// (wave 15b, middle range). DirectDraw is a recording stand-in that hands
// out host-memory surfaces (tests/w13s_ddraw.h), so the size and the
// memory each surface was asked in, their order and their fill are read
// back. Expected values by hand from the disassembly.
// VERIFIES 0x533FD0
#include "w13s_ddraw.h"

#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/videomode.h"
#include "graphics/surface.h"
#include "platform/ddraw.h"

#include <cstdio>
#include <memory>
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

// Hands out a host-memory surface of the size asked (its pixels all set,
// so a fill shows), in video memory for the creations listed in
// InVideo (by their number from 0); keeps every description asked.
struct Maker : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		(void)outer;
		int const number = static_cast<int>(Asked.size());
		Asked.push_back(*desc);
		unsigned caps = 0;
		for (int video : InVideo) {
			if (video == number) {
				caps = Platform::DDSCAPS_VIDEOMEMORY;
			}
		}
		Made.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width), static_cast<int>(desc->Height),
			0, 16, caps));
		Made.back()->FillWords(0xFFFF);
		*surface = Made.back().get();
		return Platform::DD_OK;
	}
	std::vector<Platform::DDSurfaceDesc> Asked;
	std::vector<std::unique_ptr<FakeDDSurface>> Made;
	std::vector<int> InVideo;
};

// A surface that counts its deletions.
struct Counted : BSurface
{
	Counted() : BSurface(4, 4) {}
	~Counted() override { ++Deleted; }
	static inline int Deleted = 0;
};

Platform::IDirectDrawSurface * Of(Surface * surface)
{
	return surface != nullptr ? static_cast<DSurface *>(surface)->VideoSurfacePtr : nullptr;
}

bool Asked(Maker const & maker, int at, unsigned width, unsigned height, unsigned caps)
{
	if (at >= static_cast<int>(maker.Asked.size())) {
		return false;
	}
	Platform::DDSurfaceDesc const & desc = maker.Asked[static_cast<std::size_t>(at)];
	return desc.Width == width && desc.Height == height && desc.Caps == caps;
}

// Filled with 0 once: one colour fill of the whole surface.
bool Filled(Maker const & maker, int at)
{
	FakeDDSurface const & made = *maker.Made[static_cast<std::size_t>(at)];
	return made.Blts == 1 && (made.LastFlags & Platform::DDBLT_COLORFILL) != 0 && made.LastFill == 0
		&& made.LastDest.Left == 0 && made.LastDest.Top == 0 && made.LastDest.Right == made.Width
		&& made.LastDest.Bottom == made.Height;
}

bool Is(Surface * surface, Maker const & maker, int at, int width, int height)
{
	return surface != nullptr && surface->Width == width && surface->Height == height
		&& Of(surface) == maker.Made[static_cast<std::size_t>(at)].get();
}

// The globals the maker reads and writes, saved and put back; the five
// surfaces start empty and are deleted at the end.
struct Scope
{
	Scope()
	{
		Saved[0] = DSurface::Alternate;
		Saved[1] = DSurface::Hidden;
		Saved[2] = DSurface::Composite;
		Saved[3] = Game::TileSurface;
		Saved[4] = DSurface::Sidebar;
		SavedDirectDraw = Platform::DirectDraw;
		SavedBackBuffer = Game::VideoBackBuffer;
		SavedVramSidebar = GameOptionsClass::Instance.AllowVRAMSidebar;
		SavedDirect3D = DSurface::AllowDirect3D;
		SavedFocused = DSurface::IsFocused;
		SavedBlitFills = DSurface::AllowSoftwareBlitFills;
		Clear();
		Platform::DirectDraw = &Made;
		Game::VideoBackBuffer = true;
		GameOptionsClass::Instance.AllowVRAMSidebar = false;
		DSurface::AllowDirect3D = false;
		DSurface::IsFocused = true; // the fills reach DirectDraw
		DSurface::AllowSoftwareBlitFills = true;
	}
	~Scope()
	{
		DeleteAll();
		DSurface::Alternate = Saved[0];
		DSurface::Hidden = Saved[1];
		DSurface::Composite = Saved[2];
		Game::TileSurface = Saved[3];
		DSurface::Sidebar = Saved[4];
		Platform::DirectDraw = SavedDirectDraw;
		Game::VideoBackBuffer = SavedBackBuffer;
		GameOptionsClass::Instance.AllowVRAMSidebar = SavedVramSidebar;
		DSurface::AllowDirect3D = SavedDirect3D;
		DSurface::IsFocused = SavedFocused;
		DSurface::AllowSoftwareBlitFills = SavedBlitFills;
	}
	static void Clear()
	{
		DSurface::Alternate = nullptr;
		DSurface::Hidden = nullptr;
		DSurface::Composite = nullptr;
		Game::TileSurface = nullptr;
		DSurface::Sidebar = nullptr;
	}
	static void DeleteAll()
	{
		delete DSurface::Alternate;
		delete DSurface::Hidden;
		delete DSurface::Composite;
		delete Game::TileSurface;
		delete DSurface::Sidebar;
		Clear();
	}
	Maker Made;
	Surface * Saved[5] = {};
	Platform::IDirectDraw * SavedDirectDraw = nullptr;
	bool SavedBackBuffer = false;
	bool SavedVramSidebar = false;
	bool SavedDirect3D = false;
	bool SavedFocused = false;
	bool SavedBlitFills = false;
};

unsigned const System = Platform::DDSCAPS_SYSTEMMEMORY;            // 0x800
unsigned const Device = Platform::DDSCAPS_3DDEVICE | Platform::DDSCAPS_OFFSCREENPLAIN; // 0x2040

void TestDeletes()
{
	Scope scope;
	Counted::Deleted = 0;
	DSurface::Alternate = new Counted();
	DSurface::Hidden = new Counted();
	DSurface::Composite = new Counted();
	Game::TileSurface = new Counted();
	DSurface::Sidebar = new Counted();
	RectangleStruct none{0, 0, 0, 0};
	bool const answer = Game::Allocate_Surfaces(&none, &none, &none, &none, false);
	Check("no sizes: true", answer);
	Check("no sizes: the five deleted and cleared", Counted::Deleted == 5 && DSurface::Alternate == nullptr
		&& DSurface::Hidden == nullptr && DSurface::Composite == nullptr && Game::TileSurface == nullptr
		&& DSurface::Sidebar == nullptr);
	Check("no sizes: nothing made", scope.Made.Asked.empty());
}

void TestHiddenLast()
{
	Scope scope;
	RectangleStruct hidden{0, 0, 1024, 768};
	RectangleStruct composite{0, 0, 856, 768};
	RectangleStruct tile{0, 0, 856, 700};
	RectangleStruct sidebar{0, 0, 168, 768};
	bool const answer = Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, false);
	Check("flag clear: true", answer);
	// Composite and tile in video memory may be (the back buffer allowed),
	// the sidebar in system memory (no video-memory sidebar), Hidden in
	// neither, Alternate in system memory.
	Check("flag clear: the order and the memory asked", scope.Made.Asked.size() == 5
		&& Asked(scope.Made, 0, 856, 768, 0) && Asked(scope.Made, 1, 856, 700, 0)
		&& Asked(scope.Made, 2, 168, 768, System) && Asked(scope.Made, 3, 1024, 768, 0)
		&& Asked(scope.Made, 4, 1024, 768, System));
	Check("flag clear: the surfaces", Is(DSurface::Composite, scope.Made, 0, 856, 768)
		&& Is(Game::TileSurface, scope.Made, 1, 856, 700) && Is(DSurface::Sidebar, scope.Made, 2, 168, 768)
		&& Is(DSurface::Hidden, scope.Made, 3, 1024, 768) && Is(DSurface::Alternate, scope.Made, 4, 1024, 768));
	Check("flag clear: each filled with 0", Filled(scope.Made, 0) && Filled(scope.Made, 1) && Filled(scope.Made, 2)
		&& Filled(scope.Made, 3) && Filled(scope.Made, 4) && scope.Made.Made[3]->Word(5, 5) == 0);
}

void TestHiddenFirst()
{
	Scope scope;
	// The back buffer in system memory, a video-memory sidebar, Direct3D:
	// the composite and tile surfaces are 3D-device surfaces (video wins
	// over system), the sidebar is asked in neither.
	Game::VideoBackBuffer = false;
	GameOptionsClass::Instance.AllowVRAMSidebar = true;
	DSurface::AllowDirect3D = true;
	RectangleStruct hidden{0, 0, 800, 600};
	RectangleStruct composite{0, 0, 632, 600};
	RectangleStruct tile{0, 0, 632, 600};
	RectangleStruct sidebar{0, 0, 168, 600};
	Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, true);
	Check("flag set: Hidden first", scope.Made.Asked.size() == 5 && Asked(scope.Made, 0, 800, 600, 0)
		&& Asked(scope.Made, 1, 632, 600, Device) && Asked(scope.Made, 2, 632, 600, Device)
		&& Asked(scope.Made, 3, 168, 600, 0) && Asked(scope.Made, 4, 800, 600, System));
	Check("flag set: the surfaces", Is(DSurface::Hidden, scope.Made, 0, 800, 600)
		&& Is(DSurface::Composite, scope.Made, 1, 632, 600) && Is(Game::TileSurface, scope.Made, 2, 632, 600)
		&& Is(DSurface::Sidebar, scope.Made, 3, 168, 600) && Is(DSurface::Alternate, scope.Made, 4, 800, 600));
	Check("flag set: each filled", Filled(scope.Made, 0) && Filled(scope.Made, 1) && Filled(scope.Made, 4));
	// Without Direct3D the system-memory back buffer is asked as such.
	Scope::DeleteAll();
	scope.Made.Asked.clear();
	DSurface::AllowDirect3D = false;
	Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, true);
	Check("flag set, no Direct3D: the back buffer in system memory", scope.Made.Asked.size() == 5
		&& Asked(scope.Made, 1, 632, 600, System) && Asked(scope.Made, 2, 632, 600, System));
}

void TestSplitMemory()
{
	{
		// The composite surface came in video memory, the tile surface not:
		// both are deleted and asked again in system memory, not filled.
		Scope scope;
		scope.Made.InVideo = {0};
		RectangleStruct hidden{0, 0, 640, 480};
		RectangleStruct composite{0, 0, 472, 480};
		RectangleStruct tile{0, 0, 470, 400};
		RectangleStruct sidebar{0, 0, 168, 480};
		Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, false);
		Check("split: asked again in system memory", scope.Made.Asked.size() == 7
			&& Asked(scope.Made, 0, 472, 480, 0) && Asked(scope.Made, 1, 470, 400, 0)
			&& Asked(scope.Made, 2, 472, 480, System) && Asked(scope.Made, 3, 470, 400, System)
			&& Asked(scope.Made, 4, 168, 480, System) && Asked(scope.Made, 5, 640, 480, 0)
			&& Asked(scope.Made, 6, 640, 480, System));
		Check("split: the first pair released", scope.Made.Made[0]->Releases == 1 && scope.Made.Made[1]->Releases == 1);
		Check("split: the new pair kept, not filled", Is(DSurface::Composite, scope.Made, 2, 472, 480)
			&& Is(Game::TileSurface, scope.Made, 3, 470, 400) && scope.Made.Made[2]->Blts == 0
			&& scope.Made.Made[3]->Blts == 0);
		Check("split: the others as before", Is(DSurface::Sidebar, scope.Made, 4, 168, 480)
			&& Is(DSurface::Hidden, scope.Made, 5, 640, 480) && Is(DSurface::Alternate, scope.Made, 6, 640, 480)
			&& Filled(scope.Made, 4) && Filled(scope.Made, 5) && Filled(scope.Made, 6));
	}
	{
		// The other way round: the same.
		Scope scope;
		scope.Made.InVideo = {1};
		RectangleStruct hidden{0, 0, 640, 480};
		RectangleStruct composite{0, 0, 472, 480};
		RectangleStruct tile{0, 0, 470, 400};
		RectangleStruct sidebar{0, 0, 0, 0};
		Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, false);
		Check("split the other way: asked again", scope.Made.Asked.size() == 6
			&& Asked(scope.Made, 2, 472, 480, System) && Asked(scope.Made, 3, 470, 400, System)
			&& DSurface::Sidebar == nullptr);
	}
	{
		// Both in video memory: kept.
		Scope scope;
		scope.Made.InVideo = {0, 1};
		RectangleStruct hidden{0, 0, 640, 480};
		RectangleStruct composite{0, 0, 472, 480};
		RectangleStruct tile{0, 0, 470, 400};
		RectangleStruct sidebar{0, 0, 168, 480};
		Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, false);
		Check("both in video memory: kept", scope.Made.Asked.size() == 5
			&& Is(DSurface::Composite, scope.Made, 0, 472, 480) && Is(Game::TileSurface, scope.Made, 1, 470, 400)
			&& static_cast<DSurface *>(DSurface::Composite)->IsInVideoRam);
	}
	{
		// Only one of the two made: nothing to compare.
		Scope scope;
		scope.Made.InVideo = {0};
		RectangleStruct hidden{0, 0, 0, 0};
		RectangleStruct composite{0, 0, 472, 480};
		RectangleStruct tile{0, 0, 470, 0};
		RectangleStruct sidebar{0, 0, 0, 0};
		Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, false);
		Check("no tile surface: the composite kept", scope.Made.Asked.size() == 1
			&& Is(DSurface::Composite, scope.Made, 0, 472, 480) && Game::TileSurface == nullptr);
	}
}

void TestEmptySizes()
{
	Scope scope;
	RectangleStruct composite{0, 0, 0, 480};
	RectangleStruct tile{0, 0, 470, -1};
	RectangleStruct sidebar{0, 0, 168, 0};
	// Hidden without a width, then without a height: neither Hidden nor
	// Alternate.
	RectangleStruct narrow{0, 0, 0, 480};
	Game::Allocate_Surfaces(&narrow, &composite, &tile, &sidebar, false);
	Check("no width: nothing made", scope.Made.Asked.empty() && DSurface::Hidden == nullptr
		&& DSurface::Alternate == nullptr && DSurface::Composite == nullptr && Game::TileSurface == nullptr
		&& DSurface::Sidebar == nullptr);
	RectangleStruct flat{0, 0, 640, 0};
	Game::Allocate_Surfaces(&flat, &composite, &tile, &sidebar, false);
	Check("no height: nothing made", scope.Made.Asked.empty() && DSurface::Hidden == nullptr
		&& DSurface::Alternate == nullptr);
	Game::Allocate_Surfaces(&flat, &composite, &tile, &sidebar, true);
	Check("no height, flag set: nothing made", scope.Made.Asked.empty() && DSurface::Hidden == nullptr);
	// Hidden alone.
	RectangleStruct hidden{0, 0, 320, 200};
	Game::Allocate_Surfaces(&hidden, &composite, &tile, &sidebar, true);
	Check("Hidden alone: Hidden and Alternate", scope.Made.Asked.size() == 2 && Asked(scope.Made, 0, 320, 200, 0)
		&& Asked(scope.Made, 1, 320, 200, System) && DSurface::Composite == nullptr);
}

} // namespace

int main()
{
	TestDeletes();
	TestHiddenLast();
	TestHiddenFirst();
	TestSplitMemory();
	TestEmptySizes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
