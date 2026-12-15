#pragma once

// Platform shim, not a conversion: a development hook, like
// Debug::LogSink (runtime/debuglog.h). Not in the executable; null unless
// a tool installs one (app/recorder.cpp does when OPENYR_RECORD names a
// folder). On Windows the DirectDraw adapters (platform/ddraw.cpp) report
// each call they make to it, after the real call, on the calling thread;
// the game never sees it and nothing it answers changes the call. Empty
// on the host, where there are no adapters.

namespace Platform {

class IDirectDrawSurface;

namespace SurfaceTrace {

enum class Call : int
{
	MakeSurface = 1,    // an adapter made: Width, Height, Caps of its description
	ReleaseSurface = 2, // an adapter's Release, before it goes: Result = references left
	Blt = 3,            // Surface the destination, Other the source (null for a fill)
	Lock = 4,           // Pixels and Pitch of what the lock gave
	Unlock = 5,
	IsLost = 6,
	Restore = 7,
	GetDC = 8,
	ReleaseDC = 9,
	GetAttached = 10,   // Other the attached surface's adapter
	SetClipper = 11,
	WaitForVerticalBlank = 12, // Surface null
};

struct Report
{
	Call What = Call::Blt;
	IDirectDrawSurface const * Surface = nullptr;
	IDirectDrawSurface const * Other = nullptr;
	int Result = 0;      // the HRESULT (DD_OK = 0)
	unsigned Flags = 0;  // the call's flags
	// Blt: the destination's then the source's rectangle (left, top,
	// right, bottom; all -1 when the call gave none). Lock: the locked
	// rectangle in the first four.
	int Rect[8] = {-1, -1, -1, -1, -1, -1, -1, -1};
	void const * Pixels = nullptr; // Lock
	int Pitch = 0;                 // Lock
	int Width = 0;                 // MakeSurface
	int Height = 0;                // MakeSurface
	unsigned Caps = 0;             // MakeSurface
	int Bits = 0;                  // MakeSurface: bits per pixel
};

// Installed by a tool; null, nothing is reported.
extern void (*Sink)(Report const & report);

} // namespace SurfaceTrace

} // namespace Platform
