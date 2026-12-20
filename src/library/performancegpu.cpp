// Library Performance: the stand-in DirectDraw, its OpenGL renderer and
// the helper threads (performancegpu.h). Plugin code, not a conversion:
// the game's DSurface code calls the platform's DirectDraw interface
// (platform/ddraw.h, platform/ddrawmode.h) and gets these objects.

#include "library/performancegpu.h"

#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "library/performance.h"
#include "library/performanceeffects.h"
#include "library/performanceram.h"
#include "library/performanceworld.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "platform/stricmp.h"
#include "runtime/debuglog.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <GL/gl.h>
#endif

namespace Library {
namespace Performance {

namespace {

using Platform::DD_OK;
using Platform::DDERR_UNSUPPORTED;

// RA2MD.INI [Performance].
bool openGL = false;   // Renderer=OpenGL
bool vsync = true;     // VSync=
int threadsAsked = 0;  // Threads=
bool installed = false;
int laserGlow = 0;     // LaserGlow=, 0 to 100
std::string effectsText; // Effects= (performanceeffects.h)

// ---------------------------------------------------------------------
// The helper threads: a fixed set, each taking its share of the rows of
// one job at a time; the caller takes the first share and waits for the
// rest.

class Helpers_Pool
{
public:
	~Helpers_Pool() { Stop(); }

	int Count() const { return static_cast<int>(threads.size()); }

	void Start(int count)
	{
		Stop();
		std::lock_guard<std::mutex> hold(guard);
		stopping = false;
		// New threads start from the job count as it stands: the last job
		// before a restart is not theirs (its rows' context is gone).
		unsigned const now = generation;
		for (int i = 0; i < count; ++i) {
			threads.emplace_back([this, i, now]() { Loop(i + 1, now); });
		}
	}

	void Stop()
	{
		{
			std::lock_guard<std::mutex> hold(guard);
			stopping = true;
		}
		wake.notify_all();
		for (std::thread & thread : threads) {
			if (thread.joinable()) {
				thread.join();
			}
		}
		threads.clear();
		std::lock_guard<std::mutex> hold(guard);
		job = nullptr;
		jobContext = nullptr;
		pending = 0;
	}

	// False when another thread's job is running (the caller then does
	// its job alone).
	bool Run(int rows, void (*work)(int, int, void *), void * context)
	{
		std::unique_lock<std::mutex> busy(running, std::try_to_lock);
		if (!busy.owns_lock() || threads.empty()) {
			return false;
		}
		int const parts = Count() + 1;
		{
			std::lock_guard<std::mutex> hold(guard);
			job = work;
			jobContext = context;
			jobRows = rows;
			jobParts = parts;
			pending = Count();
			++generation;
		}
		wake.notify_all();
		work(0, rows / parts, context);
		std::unique_lock<std::mutex> hold(guard);
		done.wait(hold, [this]() { return pending == 0; });
		return true;
	}

private:
	void Loop(int part, unsigned seen)
	{
		for (;;) {
			void (*work)(int, int, void *) = nullptr;
			void * context = nullptr;
			int rows = 0;
			int parts = 1;
			{
				std::unique_lock<std::mutex> hold(guard);
				wake.wait(hold, [&]() { return stopping || generation != seen; });
				if (stopping) {
					return;
				}
				seen = generation;
				work = job;
				context = jobContext;
				rows = jobRows;
				parts = jobParts;
			}
			int const first = static_cast<int>(static_cast<long long>(rows) * part / parts);
			int const last = static_cast<int>(static_cast<long long>(rows) * (part + 1) / parts);
			if (first < last) {
				work(first, last, context);
			}
			{
				std::lock_guard<std::mutex> hold(guard);
				--pending;
			}
			done.notify_one();
		}
	}

	std::vector<std::thread> threads;
	std::mutex guard;
	std::mutex running;
	std::condition_variable wake;
	std::condition_variable done;
	void (*job)(int, int, void *) = nullptr;
	void * jobContext = nullptr;
	int jobRows = 0;
	int jobParts = 1;
	int pending = 0;
	unsigned generation = 0;
	bool stopping = false;
};

Helpers_Pool & Pool()
{
	static Helpers_Pool pool;
	return pool;
}

bool poolStarted = false;
std::mutex poolStart;

int Helpers_Wanted()
{
	if (threadsAsked == 1) {
		return 0;
	}
	int count = threadsAsked > 1 ? threadsAsked - 1 : static_cast<int>(std::thread::hardware_concurrency()) - 1;
	return std::clamp(count, 0, 15);
}

// Rows below this many pixels in all are done by the caller alone.
int const ShareFrom = 128 * 1024;

// ---------------------------------------------------------------------
// The stand-in surfaces.

std::uint32_t const RedMask = 0xF800;
std::uint32_t const GreenMask = 0x07E0;
std::uint32_t const BlueMask = 0x001F;

class Soft_Surface;

// The primary surface the renderer shows, and the call that tells it the
// pixels changed.
std::mutex primaryGuard;
Soft_Surface * primary = nullptr;
void (*Primary_Changed)() = nullptr;

// LaserGlow=: the surface this frame's beams are drawn on, their lines (in
// its pixels) until it is copied to the screen, and the lines shown with
// the screen (in its pixels) within the part of it that copy covered.
std::mutex glowGuard;
Platform::IDirectDrawSurface * glowSurface = nullptr;
bool glowFrame = false;
std::vector<Glow_Line> glowPending;
std::vector<Glow_Line> glowShown;
int glowClip[4] = {0, 0, 0, 0}; // left, top, right, bottom
std::chrono::steady_clock::time_point glowAt{}; // the battlefield's last copy to the screen
bool glowLogged = false;                        // the debug log told once

// WorldEffects= (performanceworld.h): this frame's sprites (in the
// battlefield surface's pixels) until it is copied to the screen, and the
// ones shown with the screen, carried as the glow's lines are.
std::vector<World_Sprite> worldPending;
World_Picture worldFrame; // the pending frame's view and strengths
World_Picture worldShown;

// Whether the battlefield's frames are followed to the screen: for the
// glow's lines or the world effects.
bool Following()
{
	return laserGlow > 0 || World_Config().Any();
}

// Whether the screen's part `left` to `right`, `top` to `bottom` covers
// the battlefield's (something else, a menu, now shown there).
bool Covers_Glow(int left, int top, int right, int bottom)
{
	return left <= glowClip[0] && top <= glowClip[1] && right >= glowClip[2] && bottom >= glowClip[3];
}

// A copy of `source`'s `src` to the screen's `dest`, of which `left` to
// `right` and `top` to `bottom` is on the screen. The battlefield's
// surface: a new frame's lines move to the screen as the copy moves its
// pixels (scaled when it stretches), clipped to that part. Another
// surface's copy over the whole battlefield takes the lines away.
void Commit_Glow(Platform::IDirectDrawSurface * source, Platform::DDRect const & src, Platform::DDRect const & dest,
	int left, int top, int right, int bottom)
{
	std::lock_guard<std::mutex> hold(glowGuard);
	if (source != glowSurface || glowSurface == nullptr) {
		if ((!glowShown.empty() || worldShown.Shown) && Covers_Glow(left, top, right, bottom)) {
			glowShown.clear();
			worldShown.Shown = false;
			worldShown.Sprites.clear();
		}
		return;
	}
	glowAt = std::chrono::steady_clock::now();
	if (!glowFrame) {
		return; // the same picture again: the same lines
	}
	if (!glowLogged && !glowPending.empty()) {
		glowLogged = true;
		Debug::Log("Performance: laser glow shown (%d beams on the first frame with any)\n",
			static_cast<int>(glowPending.size()));
	}
	float const scaleX = static_cast<float>(dest.Right - dest.Left) / static_cast<float>(src.Right - src.Left);
	float const scaleY = static_cast<float>(dest.Bottom - dest.Top) / static_cast<float>(src.Bottom - src.Top);
	glowShown.clear();
	for (Glow_Line line : glowPending) {
		line.X0 = static_cast<float>(dest.Left) + (line.X0 - static_cast<float>(src.Left)) * scaleX;
		line.X1 = static_cast<float>(dest.Left) + (line.X1 - static_cast<float>(src.Left)) * scaleX;
		line.Y0 = static_cast<float>(dest.Top) + (line.Y0 - static_cast<float>(src.Top)) * scaleY;
		line.Y1 = static_cast<float>(dest.Top) + (line.Y1 - static_cast<float>(src.Top)) * scaleY;
		glowShown.push_back(line);
	}
	glowClip[0] = left;
	glowClip[1] = top;
	glowClip[2] = right;
	glowClip[3] = bottom;
	glowPending.clear();
	if (worldFrame.Shown) {
		// The world's sprites the same way; the view's map pixel at the
		// screen's top-left.
		float const scale = (scaleX + scaleY) * 0.5f;
		worldShown = worldFrame;
		worldShown.Sprites.clear();
		worldShown.Sprites.reserve(worldPending.size());
		for (World_Sprite sprite : worldPending) {
			sprite.X = static_cast<float>(dest.Left) + (sprite.X - static_cast<float>(src.Left)) * scaleX;
			sprite.Y = static_cast<float>(dest.Top) + (sprite.Y - static_cast<float>(src.Top)) * scaleY;
			sprite.DX *= scaleX;
			sprite.DY *= scaleY;
			sprite.Size *= scale;
			worldShown.Sprites.push_back(sprite);
		}
		worldShown.ViewX = worldFrame.ViewX + static_cast<float>(src.Left) - static_cast<float>(dest.Left) / scaleX;
		worldShown.ViewY = worldFrame.ViewY + static_cast<float>(src.Top) - static_cast<float>(dest.Top) / scaleY;
		std::memcpy(worldShown.Clip, glowClip, sizeof(glowClip));
		worldPending.clear();
		worldFrame.Shown = false;
	}
	glowFrame = false;
}

// A colour fill of the screen's `left` to `right`, `top` to `bottom`: over
// the whole battlefield, the lines go.
void Fill_Over_Glow(int left, int top, int right, int bottom)
{
	std::lock_guard<std::mutex> hold(glowGuard);
	if ((!glowShown.empty() || worldShown.Shown) && Covers_Glow(left, top, right, bottom)) {
		glowShown.clear();
		worldShown.Shown = false;
		worldShown.Sprites.clear();
	}
}

// The world effects to draw now (as Glow_Now).
World_Picture World_Now_Locked()
{
	std::lock_guard<std::mutex> hold(glowGuard);
	if (!World_Config().Any() || !worldShown.Shown || std::chrono::steady_clock::now() - glowAt > std::chrono::seconds(1)) {
		return World_Picture{};
	}
	return worldShown;
}

// The lines to draw now: none once the battlefield has not been copied to
// the screen for a second (the game left it, or stopped drawing it).
std::vector<Glow_Line> Glow_Now(int * clip)
{
	std::lock_guard<std::mutex> hold(glowGuard);
	if (laserGlow <= 0 || glowShown.empty() || std::chrono::steady_clock::now() - glowAt > std::chrono::seconds(1)) {
		return {};
	}
	if (clip != nullptr) {
		std::memcpy(clip, glowClip, sizeof(glowClip));
	}
	return glowShown;
}

// A 16-bit (5-6-5) surface's description.
void Describe_Format(Platform::DDSurfaceDesc & desc, int width, int height, int pitch, unsigned caps)
{
	desc = Platform::DDSurfaceDesc{};
	desc.Size = 0x6C;
	desc.Flags = Platform::DDSD_CAPS | Platform::DDSD_HEIGHT | Platform::DDSD_WIDTH | 0x8 /* DDSD_PITCH */
		| 0x1000 /* DDSD_PIXELFORMAT */;
	desc.Height = static_cast<unsigned>(height);
	desc.Width = static_cast<unsigned>(width);
	desc.Pitch = pitch;
	desc.PixelFormat.Size = 0x20;
	desc.PixelFormat.Flags = 0x40; // DDPF_RGB
	desc.PixelFormat.RGBBitCount = 16;
	desc.PixelFormat.RBitMask = RedMask;
	desc.PixelFormat.GBitMask = GreenMask;
	desc.PixelFormat.BBitMask = BlueMask;
	desc.Caps = caps;
}

class Soft_Clipper final : public Platform::IDirectDrawClipper
{
public:
	unsigned Release() override
	{
		delete this;
		return 0;
	}
	int SetHWnd(unsigned, void * window) override
	{
		Window = window;
		return DD_OK;
	}
	void * Window = nullptr;
};

class Soft_Surface final : public Platform::IDirectDrawSurface
{
public:
	Soft_Surface(int width, int height, unsigned caps) : Width(width), Height(height), Caps(caps)
	{
		Pitch = (Width * 2 + 3) & ~3;
#ifdef _WIN32
		struct
		{
			BITMAPINFOHEADER Header;
			DWORD Masks[3];
		} info{};
		info.Header.biSize = sizeof(BITMAPINFOHEADER);
		info.Header.biWidth = Width;
		info.Header.biHeight = -Height; // top down
		info.Header.biPlanes = 1;
		info.Header.biBitCount = 16;
		info.Header.biCompression = BI_BITFIELDS;
		info.Masks[0] = RedMask;
		info.Masks[1] = GreenMask;
		info.Masks[2] = BlueMask;
		void * bits = nullptr;
		Dib = CreateDIBSection(nullptr, reinterpret_cast<BITMAPINFO *>(&info), DIB_RGB_COLORS, &bits, nullptr, 0);
		if (Dib != nullptr && bits != nullptr) {
			Pixels = static_cast<std::uint8_t *>(bits);
			std::memset(Pixels, 0, static_cast<std::size_t>(Pitch) * Height);
		}
#endif
		if (Pixels == nullptr) {
			Memory.assign(static_cast<std::size_t>(Pitch) * Height, 0);
			Pixels = Memory.data();
		}
	}

	~Soft_Surface() override
	{
		{
			std::lock_guard<std::mutex> hold(primaryGuard);
			if (primary == this) {
				primary = nullptr;
			}
		}
#ifdef _WIN32
		if (Dc != nullptr) {
			SelectObject(static_cast<HDC>(Dc), static_cast<HGDIOBJ>(OldBitmap));
			DeleteDC(static_cast<HDC>(Dc));
		}
		if (Dib != nullptr) {
			DeleteObject(Dib);
		}
#endif
	}

	unsigned Release() override
	{
		if (--References == 0) {
			delete this;
			return 0;
		}
		return References;
	}

	int Blt(Platform::DDRect * destRect, Platform::IDirectDrawSurface * source, Platform::DDRect * sourceRect,
		unsigned flags, Platform::DDBltFX * fx) override;

	int GetBltStatus(unsigned) override { return DD_OK; }

	int GetSurfaceDesc(Platform::DDSurfaceDesc * desc) override
	{
		if (desc == nullptr) {
			return DDERR_UNSUPPORTED;
		}
		Describe(*desc);
		return DD_OK;
	}

	int IsLost() override { return DD_OK; }

	int Lock(Platform::DDRect * rect, Platform::DDSurfaceDesc * desc, unsigned, void *) override
	{
		if (desc == nullptr) {
			return DDERR_UNSUPPORTED;
		}
		Describe(*desc);
		int x = 0;
		int y = 0;
		if (rect != nullptr) {
			x = std::clamp(rect->Left, 0, Width);
			y = std::clamp(rect->Top, 0, Height);
		}
		desc->Surface = Pixels + static_cast<std::size_t>(y) * Pitch + static_cast<std::size_t>(x) * 2;
		return DD_OK;
	}

	int Restore() override { return DD_OK; }

	int SetClipper(Platform::IDirectDrawClipper *) override { return DD_OK; }

	int Unlock(void *) override
	{
		Changed();
		return DD_OK;
	}

	int GetDC(void ** dc) override
	{
#ifdef _WIN32
		if (dc == nullptr || Dib == nullptr) {
			return DDERR_UNSUPPORTED;
		}
		if (Dc == nullptr) {
			Dc = CreateCompatibleDC(nullptr);
			if (Dc == nullptr) {
				return DDERR_UNSUPPORTED;
			}
			OldBitmap = SelectObject(static_cast<HDC>(Dc), Dib);
		}
		GdiFlush();
		*dc = Dc;
		return DD_OK;
#else
		(void)dc;
		return DDERR_UNSUPPORTED;
#endif
	}

	int ReleaseDC(void *) override
	{
#ifdef _WIN32
		GdiFlush();
#endif
		Changed();
		return DD_OK;
	}

	std::uint16_t * Row(int y) { return reinterpret_cast<std::uint16_t *>(Pixels + static_cast<std::size_t>(y) * Pitch); }

	void Changed() const
	{
		if ((Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0 && Primary_Changed != nullptr) {
			Primary_Changed();
		}
	}

	void Describe(Platform::DDSurfaceDesc & desc) const { Describe_Format(desc, Width, Height, Pitch, Caps); }

	int const Width;
	int const Height;
	unsigned const Caps;
	int Pitch = 0;
	std::uint8_t * Pixels = nullptr;
	std::vector<std::uint8_t> Memory;
	unsigned References = 1;
#ifdef _WIN32
	HBITMAP Dib = nullptr;
	void * Dc = nullptr;
	void * OldBitmap = nullptr;
#endif
};

// The work of one copy or fill, shared out by rows.
struct Copy_Job
{
	Soft_Surface * To;
	Soft_Surface const * From; // null: a fill
	std::uint16_t Fill;
	int ToX;
	int ToY;
	int Width;
	int FromX;
	int FromY;
	// A stretch: the source row and column of each target one.
	std::vector<int> const * Columns;
	std::vector<int> const * Rows;
	std::vector<std::uint16_t> const * Saved; // an overlapping copy's source
	int SavedPitch;
};

void Copy_Rows(int first, int last, void * context)
{
	Copy_Job const & job = *static_cast<Copy_Job const *>(context);
	for (int y = first; y < last; ++y) {
		std::uint16_t * const to = job.To->Row(job.ToY + y) + job.ToX;
		if (job.From == nullptr) {
			std::fill(to, to + job.Width, job.Fill);
		} else if (job.Columns != nullptr) {
			int const row = (*job.Rows)[static_cast<std::size_t>(y)];
			std::uint16_t const * const from = job.Saved != nullptr
				? job.Saved->data() + static_cast<std::size_t>(row) * job.SavedPitch
				: const_cast<Soft_Surface *>(job.From)->Row(row);
			for (int x = 0; x < job.Width; ++x) {
				to[x] = from[(*job.Columns)[static_cast<std::size_t>(x)]];
			}
		} else if (job.Saved != nullptr) {
			std::memcpy(to, job.Saved->data() + static_cast<std::size_t>(y) * job.SavedPitch,
				static_cast<std::size_t>(job.Width) * 2);
		} else {
			std::uint16_t const * const from = const_cast<Soft_Surface *>(job.From)->Row(job.FromY + y) + job.FromX;
			std::memcpy(to, from, static_cast<std::size_t>(job.Width) * 2);
		}
	}
}

void Run_Rows(int rows, int width, Copy_Job & job)
{
	if (static_cast<long long>(rows) * width >= ShareFrom) {
		Parallel_Rows(rows, &Copy_Rows, &job);
	} else {
		Copy_Rows(0, rows, &job);
	}
}

int Soft_Surface::Blt(Platform::DDRect * destRect, Platform::IDirectDrawSurface * source, Platform::DDRect * sourceRect,
	unsigned flags, Platform::DDBltFX * fx)
{
	Platform::DDRect const whole{0, 0, Width, Height};
	Platform::DDRect const dest = destRect != nullptr ? *destRect : whole;
	if (dest.Right <= dest.Left || dest.Bottom <= dest.Top) {
		return DD_OK;
	}
	// The part of the target inside the surface.
	int const left = std::max(dest.Left, 0);
	int const top = std::max(dest.Top, 0);
	int const right = std::min(dest.Right, Width);
	int const bottom = std::min(dest.Bottom, Height);
	if (right <= left || bottom <= top) {
		return DD_OK;
	}
	Copy_Job job{this, nullptr, 0, left, top, right - left, 0, 0, nullptr, nullptr, nullptr, 0};
	std::unique_lock<std::mutex> showing(primaryGuard, std::defer_lock);
	if ((Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0) {
		showing.lock(); // the renderer reads whole pictures
	}
	if ((flags & Platform::DDBLT_COLORFILL) != 0) {
		job.Fill = static_cast<std::uint16_t>(fx != nullptr ? fx->FillColor : 0);
		Run_Rows(bottom - top, right - left, job);
		if ((Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0 && Following()) {
			Fill_Over_Glow(left, top, right, bottom);
		}
	} else {
		auto * const from = dynamic_cast<Soft_Surface *>(source);
		if (from == nullptr) {
			return DDERR_UNSUPPORTED;
		}
		Platform::DDRect const src = sourceRect != nullptr ? *sourceRect : Platform::DDRect{0, 0, from->Width, from->Height};
		int const sourceWidth = src.Right - src.Left;
		int const sourceHeight = src.Bottom - src.Top;
		int const destWidth = dest.Right - dest.Left;
		int const destHeight = dest.Bottom - dest.Top;
		if (sourceWidth <= 0 || sourceHeight <= 0) {
			return DD_OK;
		}
		std::vector<int> columns;
		std::vector<int> rows;
		std::vector<std::uint16_t> saved;
		if (sourceWidth != destWidth || sourceHeight != destHeight) {
			// Stretched: each target pixel takes the source pixel it falls on.
			columns.resize(static_cast<std::size_t>(right - left));
			for (int x = left; x < right; ++x) {
				int const at = src.Left + static_cast<int>(static_cast<long long>(x - dest.Left) * sourceWidth / destWidth);
				columns[static_cast<std::size_t>(x - left)] = std::clamp(at, 0, from->Width - 1);
			}
			rows.resize(static_cast<std::size_t>(bottom - top));
			for (int y = top; y < bottom; ++y) {
				int const at = src.Top + static_cast<int>(static_cast<long long>(y - dest.Top) * sourceHeight / destHeight);
				rows[static_cast<std::size_t>(y - top)] = std::clamp(at, 0, from->Height - 1);
			}
			job.From = from;
			job.Columns = &columns;
			job.Rows = &rows;
			if (from == this) {
				// Onto itself: from a copy of the whole surface.
				int const words = Pitch / 2;
				saved.resize(static_cast<std::size_t>(words) * Height);
				std::memcpy(saved.data(), Pixels, static_cast<std::size_t>(Pitch) * Height);
				job.Saved = &saved;
				job.SavedPitch = words;
			}
			Run_Rows(bottom - top, right - left, job);
		} else {
			// The same size: the source moves with the target's clipping, and
			// is clipped to its own surface in turn.
			int fromX = src.Left + (left - dest.Left);
			int fromY = src.Top + (top - dest.Top);
			int toX = left;
			int toY = top;
			int width = right - left;
			int height = bottom - top;
			if (fromX < 0) {
				toX -= fromX;
				width += fromX;
				fromX = 0;
			}
			if (fromY < 0) {
				toY -= fromY;
				height += fromY;
				fromY = 0;
			}
			width = std::min(width, from->Width - fromX);
			height = std::min(height, from->Height - fromY);
			if (width <= 0 || height <= 0) {
				return DD_OK;
			}
			job.From = from;
			job.ToX = toX;
			job.ToY = toY;
			job.Width = width;
			job.FromX = fromX;
			job.FromY = fromY;
			if (from == this) {
				// Overlapping parts of one surface: from a copy of the source.
				saved.resize(static_cast<std::size_t>(width) * height);
				for (int y = 0; y < height; ++y) {
					std::memcpy(saved.data() + static_cast<std::size_t>(y) * width, Row(fromY + y) + fromX,
						static_cast<std::size_t>(width) * 2);
				}
				job.Saved = &saved;
				job.SavedPitch = width;
			}
			Run_Rows(height, width, job);
		}
		if ((Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0 && Following()) {
			Commit_Glow(source, src, dest, left, top, right, bottom);
		}
	}
	if (showing.owns_lock()) {
		showing.unlock();
	}
	Changed();
	return DD_OK;
}

class Soft_DirectDraw final : public Platform::IDirectDraw
{
public:
	Soft_DirectDraw(int width, int height) : ModeWidth(width), ModeHeight(height) {}

	int CreateClipper(unsigned, Platform::IDirectDrawClipper ** clipper, void *) override
	{
		if (clipper == nullptr) {
			return DDERR_UNSUPPORTED;
		}
		*clipper = new Soft_Clipper();
		return DD_OK;
	}

	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		if (desc == nullptr || surface == nullptr) {
			return DDERR_UNSUPPORTED;
		}
		bool const isPrimary = (desc->Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0;
		int width = ModeWidth;
		int height = ModeHeight;
		if (!isPrimary && (desc->Flags & Platform::DDSD_WIDTH) != 0) {
			width = static_cast<int>(desc->Width);
		}
		if (!isPrimary && (desc->Flags & Platform::DDSD_HEIGHT) != 0) {
			height = static_cast<int>(desc->Height);
		}
		if (width <= 0 || height <= 0) {
			return DDERR_UNSUPPORTED;
		}
		auto * const made = new Soft_Surface(width, height, desc->Caps);
		if (isPrimary) {
			std::lock_guard<std::mutex> hold(primaryGuard);
			primary = made;
		}
		*surface = made;
		return DD_OK;
	}

	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		// Blits (0x40), stretched ones (0x200) and colour fills (0x4000000).
		for (Platform::DDCaps * caps : {driverCaps, helCaps}) {
			if (caps != nullptr) {
				caps->Caps = 0x40 | 0x200 | 0x4000000;
				caps->VidMemTotal = 0x10000000;
				caps->VidMemFree = 0x10000000;
			}
		}
		return DD_OK;
	}

	int WaitForVerticalBlank(unsigned, void *) override { return DD_OK; }

	int ModeWidth;
	int ModeHeight;
};

// ---------------------------------------------------------------------
// The renderer (Windows): a thread with an OpenGL context on the game's
// window, which shows the primary surface whenever it changed.

#ifdef _WIN32

#ifndef GL_UNSIGNED_SHORT_5_6_5
#define GL_UNSIGNED_SHORT_5_6_5 0x8363
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

// The renderer's window: a child of the game's on top of its other
// children (the dialogs), the size of its client area. The game's window
// clips its children (WS_CLIPCHILDREN), so a picture drawn on it would
// leave out every dialog's area; DirectDraw's primary surface is the
// screen itself, over every window. The mouse goes through it to the
// windows under it (HTTRANSPARENT: the game's thread made both).
LRESULT CALLBACK Picture_Window(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

char const PictureClass[] = "YROSPicture";

// Effects= (performanceeffects.h) needs OpenGL 2.0's shaders and the
// framebuffer objects (OpenGL 3.0, or the EXT extension before it), which
// Windows' own opengl32.dll (OpenGL 1.1) leaves out: they are asked of the
// graphics card's driver once the context is current.
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_INFO_LOG_LENGTH
#define GL_INFO_LOG_LENGTH 0x8B84
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0 0x8CE0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_TEXTURE1
#define GL_TEXTURE1 0x84C1
#endif

struct Gl2
{
	GLuint(APIENTRY * CreateShader)(GLenum) = nullptr;
	void(APIENTRY * ShaderSource)(GLuint, GLsizei, char const * const *, GLint const *) = nullptr;
	void(APIENTRY * CompileShader)(GLuint) = nullptr;
	void(APIENTRY * GetShaderiv)(GLuint, GLenum, GLint *) = nullptr;
	void(APIENTRY * GetShaderInfoLog)(GLuint, GLsizei, GLsizei *, char *) = nullptr;
	void(APIENTRY * DeleteShader)(GLuint) = nullptr;
	GLuint(APIENTRY * CreateProgram)() = nullptr;
	void(APIENTRY * AttachShader)(GLuint, GLuint) = nullptr;
	void(APIENTRY * LinkProgram)(GLuint) = nullptr;
	void(APIENTRY * GetProgramiv)(GLuint, GLenum, GLint *) = nullptr;
	void(APIENTRY * GetProgramInfoLog)(GLuint, GLsizei, GLsizei *, char *) = nullptr;
	void(APIENTRY * UseProgram)(GLuint) = nullptr;
	void(APIENTRY * DeleteProgram)(GLuint) = nullptr;
	GLint(APIENTRY * GetUniformLocation)(GLuint, char const *) = nullptr;
	void(APIENTRY * Uniform1i)(GLint, GLint) = nullptr;
	void(APIENTRY * Uniform1f)(GLint, GLfloat) = nullptr;
	void(APIENTRY * Uniform2f)(GLint, GLfloat, GLfloat) = nullptr;
	void(APIENTRY * Uniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat) = nullptr;
	void(APIENTRY * ActiveTexture)(GLenum) = nullptr;
	void(APIENTRY * GenFramebuffers)(GLsizei, GLuint *) = nullptr;
	void(APIENTRY * BindFramebuffer)(GLenum, GLuint) = nullptr;
	void(APIENTRY * FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = nullptr;
	GLenum(APIENTRY * CheckFramebufferStatus)(GLenum) = nullptr;
	void(APIENTRY * DeleteFramebuffers)(GLsizei, GLuint const *) = nullptr;
};

// `name` (or `other`) from the driver; some answer 1, 2, 3 or -1 for one
// they do not have.
template <class Function>
bool Gl_Function(Function & function, char const * name, char const * other = nullptr)
{
	auto const missing = [](PROC found) {
		std::intptr_t const value = reinterpret_cast<std::intptr_t>(found);
		return value == 0 || value == 1 || value == 2 || value == 3 || value == -1;
	};
	PROC found = wglGetProcAddress(name);
	if (missing(found) && other != nullptr) {
		found = wglGetProcAddress(other);
	}
	if (missing(found)) {
		function = nullptr;
		return false;
	}
	static_assert(sizeof(function) == sizeof(found), "function pointers");
	std::memcpy(&function, &found, sizeof(function));
	return true;
}

bool Load_Gl2(Gl2 & gl)
{
	bool ok = true;
	ok = Gl_Function(gl.CreateShader, "glCreateShader") && ok;
	ok = Gl_Function(gl.ShaderSource, "glShaderSource") && ok;
	ok = Gl_Function(gl.CompileShader, "glCompileShader") && ok;
	ok = Gl_Function(gl.GetShaderiv, "glGetShaderiv") && ok;
	ok = Gl_Function(gl.GetShaderInfoLog, "glGetShaderInfoLog") && ok;
	ok = Gl_Function(gl.DeleteShader, "glDeleteShader") && ok;
	ok = Gl_Function(gl.CreateProgram, "glCreateProgram") && ok;
	ok = Gl_Function(gl.AttachShader, "glAttachShader") && ok;
	ok = Gl_Function(gl.LinkProgram, "glLinkProgram") && ok;
	ok = Gl_Function(gl.GetProgramiv, "glGetProgramiv") && ok;
	ok = Gl_Function(gl.GetProgramInfoLog, "glGetProgramInfoLog") && ok;
	ok = Gl_Function(gl.UseProgram, "glUseProgram") && ok;
	ok = Gl_Function(gl.DeleteProgram, "glDeleteProgram") && ok;
	ok = Gl_Function(gl.GetUniformLocation, "glGetUniformLocation") && ok;
	ok = Gl_Function(gl.Uniform1i, "glUniform1i") && ok;
	ok = Gl_Function(gl.Uniform1f, "glUniform1f") && ok;
	ok = Gl_Function(gl.Uniform2f, "glUniform2f") && ok;
	ok = Gl_Function(gl.Uniform4f, "glUniform4f") && ok;
	ok = Gl_Function(gl.ActiveTexture, "glActiveTexture", "glActiveTextureARB") && ok;
	ok = Gl_Function(gl.GenFramebuffers, "glGenFramebuffers", "glGenFramebuffersEXT") && ok;
	ok = Gl_Function(gl.BindFramebuffer, "glBindFramebuffer", "glBindFramebufferEXT") && ok;
	ok = Gl_Function(gl.FramebufferTexture2D, "glFramebufferTexture2D", "glFramebufferTexture2DEXT") && ok;
	ok = Gl_Function(gl.CheckFramebufferStatus, "glCheckFramebufferStatus", "glCheckFramebufferStatusEXT") && ok;
	ok = Gl_Function(gl.DeleteFramebuffers, "glDeleteFramebuffers", "glDeleteFramebuffersEXT") && ok;
	return ok;
}

// A file's text (a shader of one's own), at most 256 KB.
bool Read_Text(std::string const & path, std::string & text)
{
	std::FILE * const file = std::fopen(path.c_str(), "rb");
	if (file == nullptr) {
		return false;
	}
	text.clear();
	char block[4096];
	std::size_t got = 0;
	while ((got = std::fread(block, 1, sizeof(block), file)) > 0 && text.size() < 256 * 1024) {
		text.append(block, got);
	}
	std::fclose(file);
	return true;
}

// openyr-effects.log in the game's folder: written anew at each start
// with Effects= set, a later problem added at its end.
void Effects_Log(std::vector<std::string> const & lines, bool fresh)
{
	std::FILE * const file = std::fopen("openyr-effects.log", fresh ? "w" : "a");
	if (file == nullptr) {
		return;
	}
	for (std::string const & line : lines) {
		std::fprintf(file, "%s\n", line.c_str());
	}
	std::fclose(file);
}

// One effect ready to run: its program and where its uniforms are.
struct Effect_Pass
{
	std::string Name;
	float Strength = 0.5f;
	GLuint Program = 0;
	GLint PictureSize = -1;
	GLint TextureSize = -1;
	GLint OutputSize = -1;
	GLint StrengthAt = -1;
	GLint TimeAt = -1;
};

class Renderer
{
public:
	// On the game's thread, which made its window.
	void Start(HWND parent)
	{
		if (thread.joinable() || parent == nullptr) {
			return;
		}
		static bool registered = false;
		if (!registered) {
			WNDCLASSA type{};
			type.lpfnWndProc = &Picture_Window;
			type.hInstance = GetModuleHandleA(nullptr);
			type.lpszClassName = PictureClass;
			registered = RegisterClassA(&type) != 0;
		}
		RECT client{};
		GetClientRect(parent, &client);
		window = CreateWindowExA(WS_EX_NOPARENTNOTIFY, PictureClass, "", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0,
			client.right, client.bottom, parent, nullptr, GetModuleHandleA(nullptr), nullptr);
		if (window == nullptr) {
			return;
		}
		owner = parent;
		SetWindowPos(window, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		stopping = false;
		thread = std::thread([this]() { Loop(); });
	}

	void Stop()
	{
		{
			std::lock_guard<std::mutex> hold(guard);
			stopping = true;
		}
		wake.notify_all();
		if (thread.joinable()) {
			thread.join();
		}
		if (window != nullptr) {
			// Only its own thread may destroy a window; any other has it closed.
			if (GetWindowThreadProcessId(window, nullptr) == GetCurrentThreadId()) {
				DestroyWindow(window);
			} else {
				PostMessageA(window, WM_CLOSE, 0, 0);
			}
			window = nullptr;
			owner = nullptr;
		}
	}

	void Changed()
	{
		Keep_On_Top();
		{
			std::lock_guard<std::mutex> hold(guard);
			dirty = true;
		}
		wake.notify_one();
	}

	// On the game's thread: the window back over dialogs opened since, and
	// the size of the game's window (set after the display mode).
	void Keep_On_Top()
	{
		HWND const picture = window;
		if (picture == nullptr || GetWindowThreadProcessId(picture, nullptr) != GetCurrentThreadId()) {
			return;
		}
		RECT client{};
		RECT own{};
		GetClientRect(owner, &client);
		GetClientRect(picture, &own);
		bool const resize = client.right != own.right || client.bottom != own.bottom;
		if (resize || GetWindow(owner, GW_CHILD) != picture) {
			SetWindowPos(picture, HWND_TOP, 0, 0, client.right, client.bottom,
				SWP_NOMOVE | SWP_NOACTIVATE | (resize ? 0 : SWP_NOSIZE));
		}
	}

	~Renderer() { Stop(); }

private:
	bool Set_Up(HDC dc)
	{
		PIXELFORMATDESCRIPTOR format{};
		format.nSize = sizeof(format);
		format.nVersion = 1;
		format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
		format.iPixelType = PFD_TYPE_RGBA;
		format.cColorBits = 32;
		format.iLayerType = PFD_MAIN_PLANE;
		int const chosen = ChoosePixelFormat(dc, &format);
		if (chosen == 0 || !SetPixelFormat(dc, chosen, &format)) {
			return false;
		}
		context = wglCreateContext(dc);
		if (context == nullptr || !wglMakeCurrent(dc, context)) {
			return false;
		}
		using SwapInterval = BOOL(WINAPI *)(int);
		SwapInterval swap = nullptr;
		PROC const found = wglGetProcAddress("wglSwapIntervalEXT");
		static_assert(sizeof(swap) == sizeof(found), "function pointers");
		std::memcpy(&swap, &found, sizeof(swap));
		if (swap != nullptr) {
			swap(vsync ? 1 : 0);
		}
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glEnable(GL_TEXTURE_2D);
		glDisable(GL_DEPTH_TEST);
		glDisable(GL_LIGHTING);
		started = std::chrono::steady_clock::now();
		Set_Up_Effects();
		Set_Up_World();
		return true;
	}

	// A shader from `first` and `second` (null: none) source strings; 0
	// with the compiler's message in `message` when it does not compile.
	GLuint Compile(GLenum kind, char const * first, char const * second, std::string & message)
	{
		GLuint const shader = gl.CreateShader(kind);
		if (shader == 0) {
			message = "no shader object";
			return 0;
		}
		char const * const parts[2] = {first, second};
		gl.ShaderSource(shader, second != nullptr ? 2 : 1, parts, nullptr);
		gl.CompileShader(shader);
		GLint compiled = 0;
		gl.GetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
		if (compiled == 0) {
			GLint length = 0;
			gl.GetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
			std::string text(static_cast<std::size_t>(std::max<GLint>(length, 1)), '\0');
			gl.GetShaderInfoLog(shader, static_cast<GLsizei>(text.size()), nullptr, text.data());
			message = text.c_str();
			gl.DeleteShader(shader);
			return 0;
		}
		return shader;
	}

	// Effects=: each effect compiled and linked with the vertex shader,
	// the log written (performanceeffects.h). Nothing when it is not set.
	void Set_Up_Effects()
	{
		passes.clear();
		if (effectsText.empty()) {
			return;
		}
		std::vector<std::string> log;
		char const * const version = reinterpret_cast<char const *>(glGetString(GL_VERSION));
		char const * const card = reinterpret_cast<char const *>(glGetString(GL_RENDERER));
		log.push_back(std::string("OpenGL ") + (version != nullptr ? version : "(unknown)") + " on "
			+ (card != nullptr ? card : "(unknown)"));
		log.push_back("Effects=" + effectsText);
		std::vector<std::string> problems;
		std::vector<Effect_Request> asked = Parse_Effects(effectsText.c_str(), &problems);
		log.insert(log.end(), problems.begin(), problems.end());
		gl2 = !asked.empty() && Load_Gl2(gl);
		if (!asked.empty() && !gl2) {
			log.push_back("This OpenGL has no shaders or no framebuffer objects (OpenGL 2.0 and 3.0, or their "
						  "extensions): no effects.");
			asked.clear();
		}
		GLuint vertex = 0;
		if (!asked.empty()) {
			std::string message;
			vertex = Compile(GL_VERTEX_SHADER, Vertex_Source(), nullptr, message);
			if (vertex == 0) {
				log.push_back("The vertex shader did not compile: no effects. " + message);
				asked.clear();
			}
		}
		for (Effect_Request const & effect : asked) {
			std::string body = effect.Body;
			std::string where = "built in";
			if (!effect.BuiltIn) {
				where = Effect_File(effect.Name);
				if (!Read_Text(where, body)) {
					log.push_back(effect.Name + ": no built-in effect has this name and there is no " + where
						+ "; left out.");
					continue;
				}
			}
			std::string message;
			GLuint const fragment = Compile(GL_FRAGMENT_SHADER, Effect_Prelude(), body.c_str(), message);
			if (fragment == 0) {
				log.push_back(effect.Name + " (" + where + ") did not compile; left out. The compiler said "
					+ "(source string 1 is " + (effect.BuiltIn ? "the effect" : "the file") + ", its lines counted from 1):");
				log.push_back(Body_Line_Numbers(message));
				continue;
			}
			GLuint const program = gl.CreateProgram();
			gl.AttachShader(program, vertex);
			gl.AttachShader(program, fragment);
			gl.LinkProgram(program);
			gl.DeleteShader(fragment);
			GLint linked = 0;
			gl.GetProgramiv(program, GL_LINK_STATUS, &linked);
			if (linked == 0) {
				GLint length = 0;
				gl.GetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
				std::string text(static_cast<std::size_t>(std::max<GLint>(length, 1)), '\0');
				gl.GetProgramInfoLog(program, static_cast<GLsizei>(text.size()), nullptr, text.data());
				log.push_back(effect.Name + " (" + where + ") did not link; left out: " + text.c_str());
				gl.DeleteProgram(program);
				continue;
			}
			Effect_Pass pass;
			pass.Name = effect.Name;
			pass.Strength = static_cast<float>(effect.Strength) / 100.0f;
			pass.Program = program;
			pass.PictureSize = gl.GetUniformLocation(program, "PictureSize");
			pass.TextureSize = gl.GetUniformLocation(program, "TextureSize");
			pass.OutputSize = gl.GetUniformLocation(program, "OutputSize");
			pass.StrengthAt = gl.GetUniformLocation(program, "Strength");
			pass.TimeAt = gl.GetUniformLocation(program, "Time");
			gl.UseProgram(program);
			gl.Uniform1i(gl.GetUniformLocation(program, "Picture"), 0);
			passes.push_back(pass);
			log.push_back(effect.Name + " (" + where + "), strength " + std::to_string(effect.Strength) + ": on");
		}
		if (vertex != 0) {
			gl.DeleteShader(vertex); // kept while the programs hold it
		}
		if (gl2) {
			gl.UseProgram(0);
		}
		if (!passes.empty()) {
			// Read blended: an effect's whole-pixel places fall on texel
			// middles (the same colours), FXAA's in-between ones blend.
			glBindTexture(GL_TEXTURE_2D, texture);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			if (passes.size() > 1) {
				gl.GenFramebuffers(2, frames);
				glGenTextures(2, targets);
			}
		}
		log.push_back(passes.empty() ? "No effect runs." : std::to_string(passes.size()) + " effects run, in this order.");
		Effects_Log(log, true);
	}

	// The two pictures the passes before the last draw into, as large as
	// the texture; false (and the effects off, said in the log) when the
	// driver cannot draw into them.
	bool Effect_Targets(int width, int height)
	{
		if (passes.size() < 2) {
			return true;
		}
		int const textureW = Power_Of_Two(width);
		int const textureH = Power_Of_Two(height);
		if (textureW == targetsWidth && textureH == targetsHeight) {
			return true;
		}
		for (int index = 0; index < 2; ++index) {
			glBindTexture(GL_TEXTURE_2D, targets[index]);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, textureW, textureH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
			gl.BindFramebuffer(GL_FRAMEBUFFER, frames[index]);
			gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, targets[index], 0);
			GLenum const status = gl.CheckFramebufferStatus(GL_FRAMEBUFFER);
			gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
			if (status != GL_FRAMEBUFFER_COMPLETE) {
				Effects_Log({"The driver cannot draw into a " + std::to_string(textureW) + " x " + std::to_string(textureH)
								+ " picture (framebuffer status " + std::to_string(status) + "): effects off."},
					false);
				Drop_Effects();
				glBindTexture(GL_TEXTURE_2D, texture);
				return false;
			}
		}
		glBindTexture(GL_TEXTURE_2D, texture);
		targetsWidth = textureW;
		targetsHeight = textureH;
		return true;
	}

	// The effects let go (the picture shown plainly again).
	void Drop_Effects()
	{
		if (!gl2) {
			return;
		}
		gl.UseProgram(0);
		for (Effect_Pass const & pass : passes) {
			gl.DeleteProgram(pass.Program);
		}
		passes.clear();
		if (frames[0] != 0) {
			gl.DeleteFramebuffers(2, frames);
			frames[0] = frames[1] = 0;
		}
		if (targets[0] != 0) {
			glDeleteTextures(2, targets);
			targets[0] = targets[1] = 0;
		}
		targetsWidth = targetsHeight = 0;
		if (texture != 0) {
			glBindTexture(GL_TEXTURE_2D, texture);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		}
	}

	// The effects in order, each reading the last one's picture; the ones
	// before the last draw into the targets (the picture kept as the
	// texture has it, its top row first), the last on the window's part
	// `left`, `bottom`, `shownWidth` x `shownHeight` (the picture's top
	// row at the top).
	void Run_Effects(GLuint first, int width, int height, int left, int bottom, int shownWidth, int shownHeight)
	{
		float const u = static_cast<float>(width) / Power_Of_Two(width);
		float const v = static_cast<float>(height) / Power_Of_Two(height);
		float const seconds = std::chrono::duration<float>(std::chrono::steady_clock::now() - started).count();
		GLuint input = first;
		for (std::size_t index = 0; index < passes.size(); ++index) {
			Effect_Pass const & pass = passes[index];
			bool const last = index + 1 == passes.size();
			if (last) {
				gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
				glViewport(left, bottom, shownWidth, shownHeight);
			} else {
				gl.BindFramebuffer(GL_FRAMEBUFFER, frames[index % 2]);
				glViewport(0, 0, width, height);
			}
			glBindTexture(GL_TEXTURE_2D, input);
			gl.UseProgram(pass.Program);
			gl.Uniform2f(pass.PictureSize, static_cast<float>(width), static_cast<float>(height));
			gl.Uniform2f(pass.TextureSize, static_cast<float>(Power_Of_Two(width)), static_cast<float>(Power_Of_Two(height)));
			gl.Uniform2f(pass.OutputSize, static_cast<float>(last ? shownWidth : width),
				static_cast<float>(last ? shownHeight : height));
			gl.Uniform1f(pass.StrengthAt, pass.Strength);
			gl.Uniform1f(pass.TimeAt, seconds);
			glBegin(GL_QUADS);
			if (last) {
				glTexCoord2f(0.0f, v);
				glVertex2f(-1.0f, -1.0f);
				glTexCoord2f(u, v);
				glVertex2f(1.0f, -1.0f);
				glTexCoord2f(u, 0.0f);
				glVertex2f(1.0f, 1.0f);
				glTexCoord2f(0.0f, 0.0f);
				glVertex2f(-1.0f, 1.0f);
			} else {
				glTexCoord2f(0.0f, 0.0f);
				glVertex2f(-1.0f, -1.0f);
				glTexCoord2f(u, 0.0f);
				glVertex2f(1.0f, -1.0f);
				glTexCoord2f(u, v);
				glVertex2f(1.0f, 1.0f);
				glTexCoord2f(0.0f, v);
				glVertex2f(-1.0f, 1.0f);
			}
			glEnd();
			input = targets[index % 2];
		}
		gl.UseProgram(0);
		glBindTexture(GL_TEXTURE_2D, texture);
	}

	static int Power_Of_Two(int value)
	{
		int power = 1;
		while (power < value) {
			power <<= 1;
		}
		return power;
	}

	void Show(HDC dc)
	{
		int width = 0;
		int height = 0;
		{
			std::lock_guard<std::mutex> hold(primaryGuard);
			if (primary == nullptr) {
				return;
			}
			width = primary->Width;
			height = primary->Height;
			staging.resize(static_cast<std::size_t>(width) * height);
			for (int y = 0; y < height; ++y) {
				std::memcpy(staging.data() + static_cast<std::size_t>(y) * width, primary->Row(y),
					static_cast<std::size_t>(width) * 2);
			}
		}
		if (width != textureWidth || height != textureHeight) {
			textureWidth = width;
			textureHeight = height;
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, Power_Of_Two(width), Power_Of_Two(height), 0, GL_RGB,
				GL_UNSIGNED_SHORT_5_6_5, nullptr);
		}
		glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
		glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, staging.data());
		RECT client{};
		GetClientRect(window, &client);
		int const clientWidth = std::max<int>(client.right - client.left, 1);
		int const clientHeight = std::max<int>(client.bottom - client.top, 1);
		// The picture as large as the window allows, keeping its shape.
		double const scale = std::min(static_cast<double>(clientWidth) / width, static_cast<double>(clientHeight) / height);
		int const shownWidth = static_cast<int>(width * scale + 0.5);
		int const shownHeight = static_cast<int>(height * scale + 0.5);
		int const x = (clientWidth - shownWidth) / 2;
		int const y = (clientHeight - shownHeight) / 2;
		glViewport(0, 0, clientWidth, clientHeight);
		glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		// WorldEffects= (performanceworld.h): drawn into the picture first,
		// so that Effects= (Bloom) take them in.
		GLuint picture = texture;
		World_Picture world;
		if (puff != 0) {
			world = World_Now();
		}
		bool const intoPicture = world.Shown && worldReady && World_Targets(width, height);
		if (intoPicture) {
			picture = Draw_World(world, width, height);
			gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
			glViewport(0, 0, clientWidth, clientHeight);
		}
		if (!passes.empty() && Effect_Targets(width, height)) {
			// Effects= (performanceeffects.h).
			Run_Effects(picture, width, height, x, clientHeight - y - shownHeight, shownWidth, shownHeight);
		} else {
			glViewport(x, clientHeight - y - shownHeight, shownWidth, shownHeight);
			float const u = static_cast<float>(width) / Power_Of_Two(width);
			float const v = static_cast<float>(height) / Power_Of_Two(height);
			glBindTexture(GL_TEXTURE_2D, picture);
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, v);
			glVertex2f(-1.0f, -1.0f);
			glTexCoord2f(u, v);
			glVertex2f(1.0f, -1.0f);
			glTexCoord2f(u, 0.0f);
			glVertex2f(1.0f, 1.0f);
			glTexCoord2f(0.0f, 0.0f);
			glVertex2f(-1.0f, 1.0f);
			glEnd();
			glBindTexture(GL_TEXTURE_2D, texture);
		}
		if (world.Shown && !intoPicture) {
			// No framebuffers: the sprites over the picture as it is shown.
			Draw_World_Over(world, width, height, scale, x, clientHeight - y - shownHeight);
		}
		Draw_Glow(width, height, scale, x, clientHeight - y - shownHeight);
		SwapBuffers(dc);
	}

	// WorldEffects=: the soft round blob every puff, glow and leaf is
	// drawn with (white, its alpha falling off from the middle), the world
	// pass's program, and the pictures it draws into. Logged to
	// openyr-effects.log with the effects.
	void Set_Up_World()
	{
		World_Settings const & settings = World_Config();
		if (!settings.Any()) {
			return;
		}
		std::vector<std::string> log;
		if (effectsText.empty()) {
			char const * const version = reinterpret_cast<char const *>(glGetString(GL_VERSION));
			char const * const card = reinterpret_cast<char const *>(glGetString(GL_RENDERER));
			log.push_back(std::string("OpenGL ") + (version != nullptr ? version : "(unknown)") + " on "
				+ (card != nullptr ? card : "(unknown)"));
		}
		log.push_back(World_Description(settings));
		int const size = 64;
		std::vector<std::uint8_t> blob(static_cast<std::size_t>(size) * size * 4);
		for (int y = 0; y < size; ++y) {
			for (int x = 0; x < size; ++x) {
				float const dx = (x + 0.5f - size * 0.5f) / (size * 0.5f);
				float const dy = (y + 0.5f - size * 0.5f) / (size * 0.5f);
				float const fall = std::max(0.0f, 1.0f - (dx * dx + dy * dy));
				std::uint8_t * const texel = &blob[(static_cast<std::size_t>(y) * size + x) * 4];
				texel[0] = texel[1] = texel[2] = 255;
				texel[3] = static_cast<std::uint8_t>(std::min(255.0f, fall * fall * 255.0f + 0.5f));
			}
		}
		glGenTextures(1, &puff);
		glBindTexture(GL_TEXTURE_2D, puff);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, blob.data());
		glBindTexture(GL_TEXTURE_2D, texture);
		if (!gl2) {
			gl2 = Load_Gl2(gl);
		}
		if (!gl2) {
			log.push_back("World effects: this OpenGL has no shaders or no framebuffer objects; the sprites are drawn over "
						  "the picture (no heat haze, cloud shadows or sun rays, and Effects= do not reach them).");
			Effects_Log(log, effectsText.empty());
			return;
		}
		std::string message;
		GLuint const vertex = Compile(GL_VERTEX_SHADER, Vertex_Source(), nullptr, message);
		GLuint const fragment = vertex != 0 ? Compile(GL_FRAGMENT_SHADER, Effect_Prelude(), World_Shader(), message) : 0;
		if (fragment != 0) {
			worldProgram = gl.CreateProgram();
			gl.AttachShader(worldProgram, vertex);
			gl.AttachShader(worldProgram, fragment);
			gl.LinkProgram(worldProgram);
			GLint linked = 0;
			gl.GetProgramiv(worldProgram, GL_LINK_STATUS, &linked);
			if (linked == 0) {
				log.push_back("World effects: the world pass did not link; no heat haze, cloud shadows or sun rays.");
				gl.DeleteProgram(worldProgram);
				worldProgram = 0;
			}
		} else {
			log.push_back("World effects: the world pass did not compile; no heat haze, cloud shadows or sun rays. "
				+ Body_Line_Numbers(message));
		}
		if (fragment != 0) {
			gl.DeleteShader(fragment);
		}
		if (vertex != 0) {
			gl.DeleteShader(vertex);
		}
		if (worldProgram != 0) {
			GLuint const program = worldProgram;
			worldAt.PictureSize = gl.GetUniformLocation(program, "PictureSize");
			worldAt.TextureSize = gl.GetUniformLocation(program, "TextureSize");
			worldAt.OutputSize = gl.GetUniformLocation(program, "OutputSize");
			worldAt.Strength = gl.GetUniformLocation(program, "Strength");
			worldAt.Time = gl.GetUniformLocation(program, "Time");
			worldAt.Clip = gl.GetUniformLocation(program, "Clip");
			worldAt.View = gl.GetUniformLocation(program, "View");
			worldAt.Drift = gl.GetUniformLocation(program, "Drift");
			worldAt.Haze = gl.GetUniformLocation(program, "Haze");
			worldAt.Clouds = gl.GetUniformLocation(program, "Clouds");
			worldAt.SunRays = gl.GetUniformLocation(program, "SunRays");
			worldAt.Darkness = gl.GetUniformLocation(program, "Darkness");
			gl.UseProgram(program);
			gl.Uniform1i(gl.GetUniformLocation(program, "Picture"), 0);
			gl.Uniform1i(gl.GetUniformLocation(program, "HazeMask"), 1);
			gl.UseProgram(0);
		}
		gl.GenFramebuffers(3, worldFrames);
		glGenTextures(3, worldTargets);
		worldReady = true;
		log.push_back(worldProgram != 0 ? "World effects: on, drawn into the picture before Effects=."
										: "World effects: on, the sprites only.");
		Effects_Log(log, effectsText.empty());
	}

	// The world's three pictures (the picture with the sprites, after the
	// world pass, the heat haze's mask) as large as the texture; false
	// (logged, the sprites then drawn over the picture) when the driver
	// cannot draw into them.
	bool World_Targets(int width, int height)
	{
		int const textureW = Power_Of_Two(width);
		int const textureH = Power_Of_Two(height);
		if (textureW == worldWidth && textureH == worldHeight) {
			return true;
		}
		for (int index = 0; index < 3; ++index) {
			glBindTexture(GL_TEXTURE_2D, worldTargets[index]);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, textureW, textureH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
			gl.BindFramebuffer(GL_FRAMEBUFFER, worldFrames[index]);
			gl.FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, worldTargets[index], 0);
			GLenum const status = gl.CheckFramebufferStatus(GL_FRAMEBUFFER);
			gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
			if (status != GL_FRAMEBUFFER_COMPLETE) {
				Effects_Log({"World effects: the driver cannot draw into a " + std::to_string(textureW) + " x "
								+ std::to_string(textureH) + " picture (framebuffer status " + std::to_string(status)
								+ "): the sprites are drawn over the picture."},
					false);
				worldReady = false;
				glBindTexture(GL_TEXTURE_2D, texture);
				return false;
			}
		}
		glBindTexture(GL_TEXTURE_2D, texture);
		worldWidth = textureW;
		worldHeight = textureH;
		return true;
	}

	// The sprites' passes: blended over the picture (smoke, dust, debris,
	// leaves), rain and hail lightening dark ground and darkening light
	// ground (the colour premultiplied, blended with GL_ONE_MINUS_DST_COLOR
	// and GL_ONE_MINUS_SRC_ALPHA), added light (flames, flashes, sparks),
	// and the heat haze's mask.
	enum class Sprite_Pass
	{
		Blended,
		Contrast,
		Added,
		Haze,
	};

	static Sprite_Pass Pass_Of(Sprite_Kind kind)
	{
		switch (kind) {
		case Sprite_Kind::Glow:
		case Sprite_Kind::Spark:
			return Sprite_Pass::Added;
		case Sprite_Kind::Streak:
			return Sprite_Pass::Contrast;
		case Sprite_Kind::Haze:
			return Sprite_Pass::Haze;
		default:
			return Sprite_Pass::Blended;
		}
	}

	// The sprites of one pass, in picture pixels under the projection in
	// force, with the pass's blending already set.
	static void Draw_Sprites(std::vector<World_Sprite> const & sprites, Sprite_Pass pass)
	{
		bool const premultiplied = pass == Sprite_Pass::Contrast;
		glBegin(GL_QUADS);
		for (World_Sprite const & sprite : sprites) {
			if (Pass_Of(sprite.Kind) != pass) {
				continue;
			}
			float const alpha = std::clamp(sprite.A, 0.0f, 1.0f);
			if (alpha <= 0.003f || sprite.Size <= 0.0f) {
				continue;
			}
			float const tint = premultiplied ? alpha : 1.0f;
			glColor4f(sprite.R * tint, sprite.G * tint, sprite.B * tint, alpha);
			switch (sprite.Kind) {
			case Sprite_Kind::Streak:
			case Sprite_Kind::Spark: {
				// From the head back along its way, fading to its tail.
				float const length = std::sqrt(sprite.DX * sprite.DX + sprite.DY * sprite.DY);
				float const half = std::max(sprite.Size, 1.2f) * 0.5f; // at least a pixel wide, or it breaks up
				float ux = 1.0f, uy = 0.0f;
				if (length > 0.01f) {
					ux = sprite.DX / length;
					uy = sprite.DY / length;
				}
				float const reach = std::max(length, half * 2.0f);
				float const nx = -uy * half;
				float const ny = ux * half;
				float const tailX = sprite.X - ux * reach;
				float const tailY = sprite.Y - uy * reach;
				glTexCoord2f(0.5f, 0.5f);
				glVertex2f(sprite.X + nx, sprite.Y + ny);
				glVertex2f(sprite.X - nx, sprite.Y - ny);
				glColor4f(premultiplied ? 0.0f : sprite.R, premultiplied ? 0.0f : sprite.G, premultiplied ? 0.0f : sprite.B, 0.0f);
				glVertex2f(tailX - nx, tailY - ny);
				glVertex2f(tailX + nx, tailY + ny);
				break;
			}
			case Sprite_Kind::Chunk:
			case Sprite_Kind::Leaf: {
				// A turned piece: solid for debris, the blob's oval for a leaf.
				bool const leaf = sprite.Kind == Sprite_Kind::Leaf;
				float const c = std::cos(sprite.Angle);
				float const n = std::sin(sprite.Angle);
				float const hx = sprite.Size;
				float const hy = sprite.Size * (leaf ? 0.45f : 0.75f);
				float const corners[4][2] = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
				float const uvs[4][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
				for (int corner = 0; corner < 4; ++corner) {
					if (leaf) {
						glTexCoord2f(uvs[corner][0], uvs[corner][1]);
					} else {
						glTexCoord2f(0.5f, 0.5f);
					}
					glVertex2f(sprite.X + corners[corner][0] * c - corners[corner][1] * n,
						sprite.Y + corners[corner][0] * n + corners[corner][1] * c);
				}
				break;
			}
			default: {
				float const r = sprite.Size;
				glTexCoord2f(0.0f, 0.0f);
				glVertex2f(sprite.X - r, sprite.Y - r);
				glTexCoord2f(1.0f, 0.0f);
				glVertex2f(sprite.X + r, sprite.Y - r);
				glTexCoord2f(1.0f, 1.0f);
				glVertex2f(sprite.X + r, sprite.Y + r);
				glTexCoord2f(0.0f, 1.0f);
				glVertex2f(sprite.X - r, sprite.Y + r);
				break;
			}
			}
		}
		glEnd();
	}

	// The picture with the world's sprites drawn into it, then the world
	// pass (heat haze, cloud shadows, sun rays, a stormy sky); the picture
	// answered (top row first, like the texture) for the effects or the
	// window.
	GLuint Draw_World(World_Picture const & world, int width, int height)
	{
		float const u = static_cast<float>(width) / Power_Of_Two(width);
		float const v = static_cast<float>(height) / Power_Of_Two(height);
		int const clipLeft = std::clamp(world.Clip[0], 0, width);
		int const clipTop = std::clamp(world.Clip[1], 0, height);
		int const clipRight = std::clamp(world.Clip[2], clipLeft, width);
		int const clipBottom = std::clamp(world.Clip[3], clipTop, height);
		auto whole = [&]() {
			glBegin(GL_QUADS);
			glTexCoord2f(0.0f, 0.0f);
			glVertex2f(-1.0f, -1.0f);
			glTexCoord2f(u, 0.0f);
			glVertex2f(1.0f, -1.0f);
			glTexCoord2f(u, v);
			glVertex2f(1.0f, 1.0f);
			glTexCoord2f(0.0f, v);
			glVertex2f(-1.0f, 1.0f);
			glEnd();
		};
		gl.UseProgram(0);
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		gl.BindFramebuffer(GL_FRAMEBUFFER, worldFrames[0]);
		glViewport(0, 0, width, height);
		glBindTexture(GL_TEXTURE_2D, texture);
		whole();
		// The sprites over it, picture pixels with the top row first.
		glOrtho(0.0, width, 0.0, height, -1.0, 1.0);
		glEnable(GL_SCISSOR_TEST);
		glScissor(clipLeft, clipTop, clipRight - clipLeft, clipBottom - clipTop);
		glBindTexture(GL_TEXTURE_2D, puff);
		glEnable(GL_BLEND);
		Draw_Passes(world.Sprites);
		bool haze = false;
		if (world.Haze > 0.0f && worldProgram != 0) {
			for (World_Sprite const & sprite : world.Sprites) {
				if (sprite.Kind == Sprite_Kind::Haze) {
					haze = true;
					break;
				}
			}
		}
		if (haze) {
			gl.BindFramebuffer(GL_FRAMEBUFFER, worldFrames[2]);
			glDisable(GL_SCISSOR_TEST);
			glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
			glClear(GL_COLOR_BUFFER_BIT);
			glEnable(GL_SCISSOR_TEST);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			Draw_Sprites(world.Sprites, Sprite_Pass::Haze);
		}
		glDisable(GL_BLEND);
		glDisable(GL_SCISSOR_TEST);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glLoadIdentity();
		bool const pass = worldProgram != 0
			&& (haze || world.Clouds > 0.0f || world.SunRays > 0.0f || world.Darkness > 0.002f);
		if (!pass) {
			glBindTexture(GL_TEXTURE_2D, texture);
			return worldTargets[0];
		}
		gl.BindFramebuffer(GL_FRAMEBUFFER, worldFrames[1]);
		glViewport(0, 0, width, height);
		gl.ActiveTexture(GL_TEXTURE1);
		glBindTexture(GL_TEXTURE_2D, worldTargets[2]);
		gl.ActiveTexture(GL_TEXTURE0);
		glBindTexture(GL_TEXTURE_2D, worldTargets[0]);
		gl.UseProgram(worldProgram);
		gl.Uniform2f(worldAt.PictureSize, static_cast<float>(width), static_cast<float>(height));
		gl.Uniform2f(worldAt.TextureSize, static_cast<float>(Power_Of_Two(width)), static_cast<float>(Power_Of_Two(height)));
		gl.Uniform2f(worldAt.OutputSize, static_cast<float>(width), static_cast<float>(height));
		gl.Uniform1f(worldAt.Strength, 1.0f);
		gl.Uniform1f(worldAt.Time, world.Time);
		gl.Uniform4f(worldAt.Clip, static_cast<float>(clipLeft), static_cast<float>(clipTop), static_cast<float>(clipRight),
			static_cast<float>(clipBottom));
		gl.Uniform2f(worldAt.View, world.ViewX, world.ViewY);
		gl.Uniform2f(worldAt.Drift, world.DriftX, world.DriftY);
		gl.Uniform1f(worldAt.Haze, haze ? world.Haze : 0.0f);
		gl.Uniform1f(worldAt.Clouds, world.Clouds);
		gl.Uniform1f(worldAt.SunRays, world.SunRays);
		gl.Uniform1f(worldAt.Darkness, world.Darkness);
		whole();
		gl.UseProgram(0);
		glBindTexture(GL_TEXTURE_2D, texture);
		return worldTargets[1];
	}

	// Without framebuffers: the sprites over the picture as shown (as the
	// glow is drawn), within the battlefield.
	void Draw_World_Over(World_Picture const & world, int width, int height, double scale, int left, int bottom)
	{
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		glOrtho(0.0, width, height, 0.0, -1.0, 1.0);
		glEnable(GL_SCISSOR_TEST);
		glScissor(left + static_cast<int>(world.Clip[0] * scale), bottom + static_cast<int>((height - world.Clip[3]) * scale),
			static_cast<int>((world.Clip[2] - world.Clip[0]) * scale + 0.5),
			static_cast<int>((world.Clip[3] - world.Clip[1]) * scale + 0.5));
		glBindTexture(GL_TEXTURE_2D, puff);
		glEnable(GL_BLEND);
		Draw_Passes(world.Sprites);
		glDisable(GL_BLEND);
		glDisable(GL_SCISSOR_TEST);
		glBindTexture(GL_TEXTURE_2D, texture);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glLoadIdentity();
	}

	// The blended, contrast and added passes in turn.
	static void Draw_Passes(std::vector<World_Sprite> const & sprites)
	{
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		Draw_Sprites(sprites, Sprite_Pass::Blended);
		glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA);
		Draw_Sprites(sprites, Sprite_Pass::Contrast);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		Draw_Sprites(sprites, Sprite_Pass::Added);
	}

	void Drop_World()
	{
		if (puff != 0) {
			glDeleteTextures(1, &puff);
			puff = 0;
		}
		if (gl2) {
			gl.UseProgram(0);
			if (worldProgram != 0) {
				gl.DeleteProgram(worldProgram);
				worldProgram = 0;
			}
			if (worldFrames[0] != 0) {
				gl.DeleteFramebuffers(3, worldFrames);
				worldFrames[0] = worldFrames[1] = worldFrames[2] = 0;
			}
		}
		if (worldTargets[0] != 0) {
			glDeleteTextures(3, worldTargets);
			worldTargets[0] = worldTargets[1] = worldTargets[2] = 0;
		}
		worldWidth = worldHeight = 0;
		worldReady = false;
	}

	// LaserGlow=: each line a band of light across its width (strongest on
	// the line, none at the band's edges) and past its ends, added to the
	// picture, within the battlefield's part of the screen. `width` and
	// `height` are the picture's, shown `scale` times as large from window
	// pixel `left`, `bottom` (OpenGL counts up from the bottom).
	void Draw_Glow(int width, int height, double scale, int left, int bottom)
	{
		int clip[4] = {};
		std::vector<Glow_Line> const lines = Glow_Now(clip);
		if (lines.empty()) {
			return;
		}
		float const radius = 3.0f + 0.09f * static_cast<float>(laserGlow); // picture pixels
		float const strength = 0.25f + 0.0075f * static_cast<float>(laserGlow);
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
		glOrtho(0.0, width, height, 0.0, -1.0, 1.0);
		glDisable(GL_TEXTURE_2D);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glShadeModel(GL_SMOOTH);
		glEnable(GL_SCISSOR_TEST);
		glScissor(left + static_cast<int>(clip[0] * scale), bottom + static_cast<int>((height - clip[3]) * scale),
			static_cast<int>((clip[2] - clip[0]) * scale + 0.5), static_cast<int>((clip[3] - clip[1]) * scale + 0.5));
		glBegin(GL_QUADS);
		for (Glow_Line const & line : lines) {
			float dx = line.X1 - line.X0;
			float dy = line.Y1 - line.Y0;
			float const length = std::sqrt(dx * dx + dy * dy);
			if (length < 0.001f) {
				dx = 1.0f;
				dy = 0.0f;
			} else {
				dx /= length;
				dy /= length;
			}
			// Along the line and across it, `radius` long.
			float const ax = dx * radius;
			float const ay = dy * radius;
			float const nx = -dy * radius;
			float const ny = dx * radius;
			float const alpha = std::clamp(line.A * strength, 0.0f, 1.0f);
			// Four points along (past the start, the start, the end, past the
			// end) by three across (one side, the line, the other side); the
			// light only at the line's own two points.
			float const xs[4] = {line.X0 - ax, line.X0, line.X1, line.X1 + ax};
			float const ys[4] = {line.Y0 - ay, line.Y0, line.Y1, line.Y1 + ay};
			float const alphas[4] = {0.0f, alpha, alpha, 0.0f};
			for (int along = 0; along < 3; ++along) {
				for (int side = -1; side <= 1; side += 2) {
					glColor4f(line.R, line.G, line.B, alphas[along]);
					glVertex2f(xs[along], ys[along]);
					glColor4f(line.R, line.G, line.B, alphas[along + 1]);
					glVertex2f(xs[along + 1], ys[along + 1]);
					glColor4f(line.R, line.G, line.B, 0.0f);
					glVertex2f(xs[along + 1] + side * nx, ys[along + 1] + side * ny);
					glVertex2f(xs[along] + side * nx, ys[along] + side * ny);
				}
			}
		}
		glEnd();
		glDisable(GL_SCISSOR_TEST);
		glDisable(GL_BLEND);
		glEnable(GL_TEXTURE_2D);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glMatrixMode(GL_PROJECTION);
		glLoadIdentity();
	}

	void Loop()
	{
		HDC const dc = GetDC(window);
		if (dc == nullptr) {
			return;
		}
		if (Set_Up(dc)) {
			for (;;) {
				{
					std::unique_lock<std::mutex> hold(guard);
					wake.wait_for(hold, std::chrono::milliseconds(100), [this]() { return stopping || dirty; });
					if (stopping) {
						break;
					}
					if (!dirty) {
						continue;
					}
					dirty = false;
				}
				Show(dc);
			}
		}
		if (context != nullptr) {
			Drop_World();
			Drop_Effects();
			if (texture != 0) {
				glDeleteTextures(1, &texture);
				texture = 0;
			}
			textureWidth = textureHeight = 0;
			wglMakeCurrent(nullptr, nullptr);
			wglDeleteContext(context);
			context = nullptr;
		}
		ReleaseDC(window, dc);
	}

	HWND window = nullptr;
	HWND owner = nullptr;
	HGLRC context = nullptr;
	GLuint texture = 0;
	int textureWidth = 0;
	int textureHeight = 0;
	std::vector<std::uint16_t> staging;
	// Effects=.
	Gl2 gl;
	bool gl2 = false;
	std::vector<Effect_Pass> passes;
	GLuint frames[2] = {};
	GLuint targets[2] = {};
	int targetsWidth = 0;
	int targetsHeight = 0;
	// WorldEffects=.
	struct World_Uniforms
	{
		GLint PictureSize = -1, TextureSize = -1, OutputSize = -1, Strength = -1, Time = -1, Clip = -1, View = -1,
			  Drift = -1, Haze = -1, Clouds = -1, SunRays = -1, Darkness = -1;
	};
	bool worldReady = false;
	GLuint puff = 0;
	GLuint worldProgram = 0;
	World_Uniforms worldAt;
	GLuint worldFrames[3] = {};
	GLuint worldTargets[3] = {};
	int worldWidth = 0;
	int worldHeight = 0;
	std::chrono::steady_clock::time_point started;
	std::thread thread;
	std::mutex guard;
	std::condition_variable wake;
	bool dirty = false;
	bool stopping = false;
};

Renderer & The_Renderer()
{
	static Renderer renderer;
	return renderer;
}

void Renderer_Changed()
{
	The_Renderer().Changed();
}

LRESULT CALLBACK Picture_Window(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
	case WM_NCHITTEST:
		return HTTRANSPARENT;
	case WM_MOUSEACTIVATE:
		return MA_NOACTIVATE;
	case WM_ERASEBKGND:
		return 1;
	case WM_PAINT: {
		PAINTSTRUCT paint;
		BeginPaint(window, &paint);
		EndPaint(window, &paint);
		The_Renderer().Changed();
		return 0;
	}
	default:
		return DefWindowProcA(window, message, wParam, lParam);
	}
}

bool modeChanged = false;

#endif // _WIN32

// ---------------------------------------------------------------------
// The platform's DirectDraw hooks while the stand-in is in place: the
// stand-in's object is answered here, any other goes to the hook that was
// there before.

int (*oldCreate)(Platform::IDirectDraw **) = nullptr;
int (*oldCooperative)(Platform::IDirectDraw *, void *, unsigned) = nullptr;
int (*oldSetMode)(Platform::IDirectDraw *, int, int, int) = nullptr;
int (*oldPalette)(Platform::IDirectDraw *, unsigned, Platform::PaletteEntry *, Platform::IDirectDrawPalette **, void *)
	= nullptr;
int (*oldRestore)(Platform::IDirectDraw *) = nullptr;
unsigned (*oldRelease)(Platform::IDirectDraw *) = nullptr;
int (*oldGetMode)(Platform::IDirectDraw *, Platform::DDSurfaceDesc *) = nullptr;
int (*oldEnum)(Platform::IDirectDraw *, unsigned, Platform::DDSurfaceDesc *, void *, Platform::EnumModesCallback)
	= nullptr;

void * gameWindow = nullptr;

Soft_DirectDraw * Ours(Platform::IDirectDraw * object)
{
	return dynamic_cast<Soft_DirectDraw *>(object);
}

int Soft_Create(Platform::IDirectDraw ** object)
{
	if (object == nullptr) {
		return DDERR_UNSUPPORTED;
	}
	*object = Make_Soft_DirectDraw(640, 480);
	return DD_OK;
}

int Soft_Cooperative(Platform::IDirectDraw * object, void * window, unsigned flags)
{
	if (Ours(object) == nullptr) {
		return oldCooperative(object, window, flags);
	}
	gameWindow = window;
	return DD_OK;
}

int Soft_Set_Mode(Platform::IDirectDraw * object, int width, int height, int bits)
{
	Soft_DirectDraw * const ours = Ours(object);
	if (ours == nullptr) {
		return oldSetMode(object, width, height, bits);
	}
	if (bits != 16 || width <= 0 || height <= 0) {
		return DDERR_UNSUPPORTED;
	}
	ours->ModeWidth = width;
	ours->ModeHeight = height;
#ifdef _WIN32
	HWND const window = static_cast<HWND>(gameWindow);
	// The display set to the game's size, its colours as they are (only
	// for a game's window: a test sets none).
	DEVMODEA mode{};
	mode.dmSize = sizeof(mode);
	if (window != nullptr && EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &mode)
		&& (static_cast<int>(mode.dmPelsWidth) != width || static_cast<int>(mode.dmPelsHeight) != height)) {
		DEVMODEA wanted{};
		wanted.dmSize = sizeof(wanted);
		wanted.dmPelsWidth = static_cast<DWORD>(width);
		wanted.dmPelsHeight = static_cast<DWORD>(height);
		wanted.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT;
		if (ChangeDisplaySettingsA(&wanted, CDS_FULLSCREEN) == DISP_CHANGE_SUCCESSFUL) {
			modeChanged = true;
		}
	}
	if (window != nullptr) {
		// As DirectDraw does for a full screen mode: the game's window over
		// the mode's area, on top (the game centres movies in its client
		// area and draws them there on the primary surface).
		SetWindowPos(window, HWND_TOPMOST, 0, 0, width, height, SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOACTIVATE);
		The_Renderer().Start(window);
	}
#endif
	return DD_OK;
}

int Soft_Palette(Platform::IDirectDraw * object, unsigned flags, Platform::PaletteEntry * entries,
	Platform::IDirectDrawPalette ** palette, void * outer)
{
	if (Ours(object) == nullptr) {
		return oldPalette(object, flags, entries, palette, outer);
	}
	return DDERR_UNSUPPORTED; // 16 bits only
}

int Soft_Restore(Platform::IDirectDraw * object)
{
	if (Ours(object) == nullptr) {
		return oldRestore(object);
	}
#ifdef _WIN32
	if (modeChanged) {
		ChangeDisplaySettingsA(nullptr, 0);
		modeChanged = false;
	}
#endif
	return DD_OK;
}

unsigned Soft_Release(Platform::IDirectDraw * object)
{
	Soft_DirectDraw * const ours = Ours(object);
	if (ours == nullptr) {
		return oldRelease(object);
	}
#ifdef _WIN32
	The_Renderer().Stop();
#endif
	delete ours;
	return 0;
}

int Soft_Get_Mode(Platform::IDirectDraw * object, Platform::DDSurfaceDesc * desc)
{
	Soft_DirectDraw * const ours = Ours(object);
	if (ours == nullptr) {
		return oldGetMode(object, desc);
	}
	if (desc == nullptr) {
		return DDERR_UNSUPPORTED;
	}
	Describe_Format(*desc, ours->ModeWidth, ours->ModeHeight, ours->ModeWidth * 2, 0);
	return DD_OK;
}

int Soft_Enum(Platform::IDirectDraw * object, unsigned flags, Platform::DDSurfaceDesc * desc, void * context,
	Platform::EnumModesCallback callback)
{
	if (Ours(object) == nullptr) {
		return oldEnum(object, flags, desc, context, callback);
	}
	(void)flags;
	if (callback == nullptr) {
		return DD_OK;
	}
	std::vector<std::pair<int, int>> sizes;
#ifdef _WIN32
	DEVMODEA mode{};
	mode.dmSize = sizeof(mode);
	for (DWORD i = 0; EnumDisplaySettingsA(nullptr, i, &mode); ++i) {
		sizes.emplace_back(static_cast<int>(mode.dmPelsWidth), static_cast<int>(mode.dmPelsHeight));
	}
#endif
	if (sizes.empty()) {
		sizes = {{640, 480}, {800, 600}, {1024, 768}, {1280, 720}, {1280, 1024}, {1366, 768}, {1600, 900}, {1920, 1080}};
	}
	std::sort(sizes.begin(), sizes.end());
	sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
	for (auto const & size : sizes) {
		if (desc != nullptr && (desc->Flags & Platform::DDSD_WIDTH) != 0 && static_cast<int>(desc->Width) != size.first) {
			continue;
		}
		if (desc != nullptr && (desc->Flags & Platform::DDSD_HEIGHT) != 0 && static_cast<int>(desc->Height) != size.second) {
			continue;
		}
		Platform::DDSurfaceDesc mode{};
		Describe_Format(mode, size.first, size.second, size.first * 2, 0);
		if (callback(&mode, context) == 0) {
			break;
		}
	}
	return DD_OK;
}

void Install()
{
	if (installed) {
		return;
	}
	installed = true;
	oldCreate = Platform::DirectDrawCreate;
	oldCooperative = Platform::SetCooperativeLevel;
	oldSetMode = Platform::SetDisplayMode;
	oldPalette = Platform::CreatePalette;
	oldRestore = Platform::RestoreDisplayMode;
	oldRelease = Platform::ReleaseDirectDraw;
	oldGetMode = Platform::GetDisplayMode;
	oldEnum = Platform::EnumDisplayModes;
	Platform::DirectDrawCreate = &Soft_Create;
	Platform::SetCooperativeLevel = &Soft_Cooperative;
	Platform::SetDisplayMode = &Soft_Set_Mode;
	Platform::CreatePalette = &Soft_Palette;
	Platform::RestoreDisplayMode = &Soft_Restore;
	Platform::ReleaseDirectDraw = &Soft_Release;
	Platform::GetDisplayMode = &Soft_Get_Mode;
	Platform::EnumDisplayModes = &Soft_Enum;
#ifdef _WIN32
	Primary_Changed = &Renderer_Changed;
#endif
}

void Uninstall()
{
	if (!installed) {
		return;
	}
	installed = false;
	Platform::DirectDrawCreate = oldCreate;
	Platform::SetCooperativeLevel = oldCooperative;
	Platform::SetDisplayMode = oldSetMode;
	Platform::CreatePalette = oldPalette;
	Platform::RestoreDisplayMode = oldRestore;
	Platform::ReleaseDirectDraw = oldRelease;
	Platform::GetDisplayMode = oldGetMode;
	Platform::EnumDisplayModes = oldEnum;
	Primary_Changed = nullptr;
}

} // namespace

void Video_Settings(INIClass & ini)
{
	char value[32] = {};
	ini.ReadString("Performance", "Renderer", "DirectDraw", value, sizeof(value));
	openGL = Platform_Stricmp(value, "OpenGL") == 0;
	vsync = ini.ReadBool("Performance", "VSync", true);
	threadsAsked = std::clamp(ini.ReadInteger("Performance", "Threads", 0), 0, 16);
	laserGlow = std::clamp(ini.ReadInteger("Performance", "LaserGlow", 0), 0, 100);
	// WorldEffects= and its keys (performanceworld.h).
	Set_World_Settings(Read_World_Settings(ini));
	char effects[512] = {};
	ini.ReadString("Performance", "Effects", "", effects, sizeof(effects));
	effectsText = effects;
	// PreloadArchives= (performanceram.cpp).
	Ram_Settings(ini);
	if (!Chosen()) {
		return;
	}
	{
		std::lock_guard<std::mutex> hold(poolStart);
		if (!poolStarted) {
			poolStarted = true;
			Pool().Start(Helpers_Wanted());
		}
	}
	if (openGL && !DSurface::WindowedMode) {
		Install();
	}
}

bool Gpu_Renderer()
{
	return installed;
}

Platform::IDirectDraw * Make_Soft_DirectDraw(int width, int height)
{
	return new Soft_DirectDraw(width, height);
}

int Helpers()
{
	return Pool().Count();
}

void Parallel_Rows(int rows, void (*work)(int first, int last, void * context), void * context)
{
	if (rows <= 0) {
		return;
	}
	if (rows < 2 || !Pool().Run(rows, work, context)) {
		work(0, rows, context);
	}
}

void Gpu_Shutdown()
{
#ifdef _WIN32
	The_Renderer().Stop();
	if (modeChanged) {
		ChangeDisplaySettingsA(nullptr, 0);
		modeChanged = false;
	}
#endif
	Uninstall();
	{
		std::lock_guard<std::mutex> hold(poolStart);
		Pool().Stop();
		poolStarted = false;
	}
	openGL = false;
	vsync = true;
	threadsAsked = 0;
	laserGlow = 0;
	effectsText.clear();
	{
		std::lock_guard<std::mutex> hold(glowGuard);
		glowSurface = nullptr;
		glowFrame = false;
		glowPending.clear();
		glowShown.clear();
		glowLogged = false;
	}
	// The archives' blocks (performanceram.cpp).
	Ram_Shutdown();
}

bool Laser_Glow_On()
{
	return installed && laserGlow > 0;
}

namespace {

// The DirectDraw surface under a game surface (null for one that has none).
Platform::IDirectDrawSurface * Under(Surface * surface)
{
	if (surface == nullptr || !surface->IsDSurface()) {
		return nullptr;
	}
	return static_cast<DSurface *>(surface)->VideoSurfacePtr;
}

} // namespace

void Laser_Frame(Surface * surface)
{
	if (!Laser_Glow_On() && !World_On()) {
		return;
	}
	std::lock_guard<std::mutex> hold(glowGuard);
	glowSurface = Under(surface);
	glowFrame = glowSurface != nullptr;
	glowPending.clear();
}

void Laser_Glow(Surface * surface, Point2D const & start, Point2D const & end, ColorStruct const & color, float intensity)
{
	if (!Laser_Glow_On()) {
		return;
	}
	std::lock_guard<std::mutex> hold(glowGuard);
	if (!glowFrame || Under(surface) != glowSurface || glowPending.size() >= 4096) {
		return;
	}
	// The beam is drawn within ViewBounds, its points from that corner.
	float const left = static_cast<float>(std::max(DSurface::ViewBounds.X, 0));
	float const top = static_cast<float>(std::max(DSurface::ViewBounds.Y, 0));
	glowPending.push_back(Glow_Line{start.X + left, start.Y + top, end.X + left, end.Y + top, color.R / 255.0f,
		color.G / 255.0f, color.B / 255.0f, std::clamp(intensity, 0.0f, 1.0f)});
}

void Laser_Shown(Surface * from, RectangleStruct const & fromRect, RectangleStruct const & toRect)
{
	if ((!Laser_Glow_On() && !World_On()) || fromRect.Width <= 0 || fromRect.Height <= 0 || toRect.Width <= 0
		|| toRect.Height <= 0) {
		return;
	}
	Platform::DDRect const src{fromRect.X, fromRect.Y, fromRect.X + fromRect.Width, fromRect.Y + fromRect.Height};
	Platform::DDRect const dest{toRect.X, toRect.Y, toRect.X + toRect.Width, toRect.Y + toRect.Height};
	Commit_Glow(Under(from), src, dest, std::max(dest.Left, 0), std::max(dest.Top, 0), dest.Right, dest.Bottom);
}

std::vector<Glow_Line> Shown_Glow()
{
	return Glow_Now(nullptr);
}

void Hand_World(Surface * surface, std::vector<World_Sprite> && sprites, World_Picture const & frame)
{
	std::lock_guard<std::mutex> hold(glowGuard);
	if (!glowFrame || Under(surface) != glowSurface || glowSurface == nullptr) {
		return;
	}
	worldPending = std::move(sprites);
	worldFrame = frame;
	worldFrame.Sprites.clear();
	worldFrame.Shown = true;
}

World_Picture World_Now()
{
	return World_Now_Locked();
}

} // namespace Performance
} // namespace Library
