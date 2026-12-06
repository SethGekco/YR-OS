#pragma once

// Platform shim, not a conversion: the pieces of DirectDraw the converted
// DSurface code calls (the executable links ddraw.dll and uses the
// IDirectDraw / IDirectDrawSurface interfaces of DirectX 1-6, with the
// 0x6C-byte DDSURFACEDESC). The interfaces are abstract classes whose
// methods carry the COM names; only the methods the converted code calls
// are declared, each with its offset in the COM vtable. There is no
// DirectDraw on the host: `Platform::DirectDraw` stays null until a test
// or a later display layer installs an object.
//
// On Windows (wave 28e) the DirectDraw object DirectDrawCreate's default
// makes (platform/ddrawmode.h) is the real one of ddraw.dll, and so is
// every surface and clipper it makes: each is an adapter holding one
// reference to the real COM object (platform/directxnative.h), whose
// methods make the real call with the caller's arguments (the structures
// are the SDK's, word for word, in a 32-bit build) and whose Release
// lets go of that reference and of the adapter. The DDERR_UNSUPPORTED
// answers below are then only a test double's.

namespace Platform {

// HRESULTs the converted code compares with (32 bits; `long` is 64-bit on
// the host, so these are `int`).
constexpr int DD_OK = 0;
constexpr int DDERR_SURFACELOST = static_cast<int>(0x887601C2u);
constexpr int DDERR_UNSUPPORTED = static_cast<int>(0x80004001u); // E_NOTIMPL

// DDSURFACEDESC flags and capabilities the code sets.
constexpr unsigned DDSD_CAPS = 0x1;
constexpr unsigned DDSD_HEIGHT = 0x2;
constexpr unsigned DDSD_WIDTH = 0x4;
constexpr unsigned DDSD_BACKBUFFERCOUNT = 0x20;
constexpr unsigned DDSCAPS_BACKBUFFER = 0x4;
constexpr unsigned DDSCAPS_COMPLEX = 0x8;
constexpr unsigned DDSCAPS_FLIP = 0x10;
constexpr unsigned DDSCAPS_OFFSCREENPLAIN = 0x40;
constexpr unsigned DDSCAPS_PRIMARYSURFACE = 0x200;
constexpr unsigned DDSCAPS_SYSTEMMEMORY = 0x800;
constexpr unsigned DDSCAPS_3DDEVICE = 0x2000;
constexpr unsigned DDSCAPS_VIDEOMEMORY = 0x4000;

// Lock, GetBltStatus and Blt flags.
constexpr unsigned DDLOCK_WAIT = 0x1;
constexpr unsigned DDGBS_CANBLT = 0x1;
constexpr unsigned DDGBS_ISBLTDONE = 0x2;
constexpr unsigned DDBLT_COLORFILL = 0x400;
constexpr unsigned DDBLT_WAIT = 0x1000000;

// DDPIXELFORMAT, 0x20 bytes.
struct DDPixelFormat
{
	unsigned Size = 0;          // +0x00
	unsigned Flags = 0;         // +0x04
	unsigned FourCC = 0;        // +0x08
	unsigned RGBBitCount = 0;   // +0x0C
	unsigned RBitMask = 0;      // +0x10
	unsigned GBitMask = 0;      // +0x14
	unsigned BBitMask = 0;      // +0x18
	unsigned RGBAlphaBitMask = 0; // +0x1C
};

// DDCOLORKEY, 8 bytes.
struct DDColorKey
{
	unsigned Low = 0;  // +0x00
	unsigned High = 0; // +0x04
};

// DDSURFACEDESC, 0x6C bytes in the executable (`Size` says 0x6C; the
// host's pointer makes this struct larger). Value-initialized it is the
// executable's `rep stos` zeroing.
struct DDSurfaceDesc
{
	unsigned Size = 0;            // +0x00 dwSize
	unsigned Flags = 0;           // +0x04 dwFlags
	unsigned Height = 0;          // +0x08 dwHeight
	unsigned Width = 0;           // +0x0C dwWidth
	int Pitch = 0;                // +0x10 lPitch
	unsigned BackBufferCount = 0; // +0x14 dwBackBufferCount
	unsigned RefreshRate = 0;     // +0x18
	unsigned AlphaBitDepth = 0;   // +0x1C
	unsigned Reserved = 0;        // +0x20
	void * Surface = nullptr;     // +0x24 lpSurface
	DDColorKey DestOverlay;       // +0x28
	DDColorKey DestBlt;           // +0x30
	DDColorKey SourceOverlay;     // +0x38
	DDColorKey SourceBlt;         // +0x40
	DDPixelFormat PixelFormat;    // +0x48
	unsigned Caps = 0;            // +0x68 ddsCaps.dwCaps
};

// DDSCAPS, 4 bytes.
struct DDSCaps
{
	unsigned Caps = 0; // +0x00 dwCaps
};

// DDCAPS, 0x13C bytes (DirectX 5 and later: `Size` says 0x13C); the code
// reads only dwCaps. Value-initialized it is the executable's zeroing.
struct DDCaps
{
	unsigned Size = 0;          // +0x00 dwSize
	unsigned Caps = 0;          // +0x04 dwCaps
	unsigned Rest[0xD] = {};    // +0x08 .. +0x3B
	// Game::SendStatisticsPacket (0x6C6F50) reports it (wave 19b).
	unsigned VidMemTotal = 0;   // +0x3C dwVidMemTotal
	// Game::Machine_Rating (0x5355D0) reads it (wave 23a).
	unsigned VidMemFree = 0;    // +0x40 dwVidMemFree
	unsigned Rest2[0x3E] = {};  // +0x44 .. +0x13B
};
static_assert(sizeof(DDCaps) == 0x13C);

// The Windows RECT DirectDraw takes: right and bottom exclusive.
struct DDRect
{
	int Left = 0;
	int Top = 0;
	int Right = 0;
	int Bottom = 0;
};

// DDBLTFX, 100 bytes; the code fills only the size and the fill colour.
struct DDBltFX
{
	unsigned Size = 0;       // +0x00 dwSize
	unsigned FillColor = 0;  // +0x50 dwFillColor (the 19 words between are zero)
};

// The methods added for DSurface::Create_Primary (0x4BA770; wave 17a:
// CreateClipper, GetCaps, GetAttachedSurface, SetHWnd) are not pure: the
// test doubles made before them do not answer them. Without an override
// each answers DDERR_UNSUPPORTED (E_NOTIMPL) and stores nothing.

class IDirectDrawClipper
{
public:
	virtual ~IDirectDrawClipper() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x20: the clipper follows `window`'s client area (`flags` 0).
	virtual int SetHWnd(unsigned flags, void * window)
	{
		(void)flags;
		(void)window;
		return DDERR_UNSUPPORTED;
	}
};

class IDirectDrawSurface
{
public:
	virtual ~IDirectDrawSurface() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x14: copies `sourceRect` of `source` (null with a colour fill) to
	// `destRect` of this surface.
	virtual int Blt(DDRect * destRect, IDirectDrawSurface * source, DDRect * sourceRect, unsigned flags,
		DDBltFX * fx) = 0;
	// +0x30: the surface attached to this one with capabilities `caps` (a
	// flipping chain's back buffer: DDSCAPS_BACKBUFFER), with a reference.
	virtual int GetAttachedSurface(DDSCaps * caps, IDirectDrawSurface ** attached)
	{
		(void)caps;
		(void)attached;
		return DDERR_UNSUPPORTED;
	}
	virtual int GetBltStatus(unsigned flags) = 0;          // +0x34
	virtual int GetSurfaceDesc(DDSurfaceDesc * desc) = 0;  // +0x58
	virtual int IsLost() = 0;                              // +0x60
	// +0x64: `desc` gets the surface's description with `Surface` pointing
	// at the pixels of `rect` (null: the whole surface).
	virtual int Lock(DDRect * rect, DDSurfaceDesc * desc, unsigned flags, void * event) = 0;
	virtual int Restore() = 0;                             // +0x6C
	virtual int SetClipper(IDirectDrawClipper * clipper) = 0; // +0x70
	virtual int Unlock(void * pixels) = 0;                 // +0x80
	// +0x44: a GDI device context for the surface into `dc` (wave 26,
	// DSurface::GetDC); not pure, unsupported by default.
	virtual int GetDC(void ** dc)
	{
		(void)dc;
		return DDERR_UNSUPPORTED;
	}
	// +0x68: lets go of a device context GetDC gave.
	virtual int ReleaseDC(void * dc)
	{
		(void)dc;
		return DDERR_UNSUPPORTED;
	}
};

class IDirectDraw
{
public:
	virtual ~IDirectDraw() = default;
	// +0x10: a new clipper (`flags` 0) into `clipper`.
	virtual int CreateClipper(unsigned flags, IDirectDrawClipper ** clipper, void * outer)
	{
		(void)flags;
		(void)clipper;
		(void)outer;
		return DDERR_UNSUPPORTED;
	}
	// +0x18: a new surface as `desc` describes it.
	virtual int CreateSurface(DDSurfaceDesc * desc, IDirectDrawSurface ** surface, void * outer) = 0;
	// +0x2C: the hardware's capabilities into `driverCaps` and the
	// emulation's into `helCaps` (either may be null).
	virtual int GetCaps(DDCaps * driverCaps, DDCaps * helCaps)
	{
		(void)driverCaps;
		(void)helCaps;
		return DDERR_UNSUPPORTED;
	}
	// +0x58: waits for the vertical blank as `flags` says (1,
	// DDWAITVB_BLOCKBEGIN: its start).
	virtual int WaitForVerticalBlank(unsigned flags, void * event)
	{
		(void)flags;
		(void)event;
		return DDERR_UNSUPPORTED;
	}
};

// The DirectDraw object (YRpp DirectDrawWrap::lpDD, 0x8A0094) and the
// primary surface's clipper (0x8A0DCC). Null until something makes them.
extern IDirectDraw * DirectDraw;       // 0x8A0094
extern IDirectDrawClipper * Clipper;   // 0x8A0DCC

// (?) The primary surface's pixel format (0x8A0948, DDPIXELFORMAT's eight
// words), copied by DSurface::Create_Primary (0x4BA770) from the surface's
// description; its masks (+0x10 .. +0x18, 0x8A0958 .. 0x8A0960) give the
// Drawing shifts. Named by behavior.
extern DDPixelFormat PrimaryPixelFormat; // 0x8A0948

} // namespace Platform
