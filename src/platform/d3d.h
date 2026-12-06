#pragma once

// Platform shim, not a conversion: the pieces of Direct3D (DirectX 5
// Immediate Mode: IDirectDraw2, IDirect3D2, IDirect3DDevice2,
// IDirect3DViewport2, IDirect3DTexture2) the converted Direct3D layer
// (drawing/direct3d.h, wave 24a) calls. Designed like platform/ddraw.h:
// the interfaces are abstract classes whose methods carry the COM names
// and their offsets in the COM vtable; only the methods the converted code
// calls are declared. Each method but Release answers DDERR_UNSUPPORTED
// (E_NOTIMPL) and stores nothing unless a test double overrides it.
//
// There is no Direct3D on the host. The layer starts from the DirectDraw
// object (Platform::DirectDraw), asking it for IDirectDraw2; platform/
// ddraw.h does not declare IUnknown::QueryInterface (nor two surface
// methods), so those calls go through the hooks below, as platform/
// ddrawmode.h does for its methods. By default the QueryInterface hooks
// answer E_NOINTERFACE with a null object: the Direct3D layer fails by
// default and no Direct3D object is ever made. MERGE: declare them in
// platform/ddraw.h's interfaces and call them instead.
//
// On Windows (wave 28e) the hooks' defaults, on a DirectDraw object or
// surface the real DirectDraw made (platform/ddraw.h), make the real call,
// in place of the host's E_NOINTERFACE (the game can tell the two apart):
// IDirectDraw2 and IDirect3DTexture2 are asked for as the layer asks, and
// what Direct3D answers (IDirectDraw2, IDirect3D2, the device, viewport
// and texture) are adapters to the real interfaces of mingw's d3d.h, each
// holding one reference. Asked for an interface this shim does not
// declare, the real path answers E_NOINTERFACE without asking (Modelling:
// the game asks for none). An object that is not real given to a real one
// answers DDERR_INVALIDOBJECT; the hooks on a test's double answer as the
// host.

#include "core/basicstructures.h"
#include "platform/ddraw.h"

namespace Platform {

// HRESULTs (32 bits; `long` is 64-bit on the host).
constexpr int E_NOINTERFACE = static_cast<int>(0x80004002u);

// The interface and device ids the layer passes (the executable's .rdata).
extern ClassID const IID_IDirectDraw2;        // 0x7F7D50 {B3A6F3E0-2B43-11CF-A2DE-00AA00B93356}
extern ClassID const IID_IDirect3D2;          // 0x7F8070 {6AAE1EC1-662A-11D0-889D-00AA00BBB76A}
extern ClassID const IID_IDirect3DHALDevice;  // 0x7F80B0 {84E63DE0-46AA-11CF-816F-0000C020156E}
extern ClassID const IID_IDirect3DTexture2;   // 0x7F8130 {93281502-8CF8-11D0-89AB-00A0C9054129}

// DDCAPS bits, DDSCAPS bits, DDBD bit depths, DDSD flags, Lock and Blt
// flags the layer tests or sets (those platform/ddraw.h lacks).
constexpr unsigned DDCAPS_3D = 0x1;
constexpr unsigned DDBD_16 = 0x400;
constexpr unsigned DDSCAPS_TEXTURE = 0x1000;
constexpr unsigned DDSCAPS_ZBUFFER = 0x20000;
constexpr unsigned DDSD_ZBUFFERBITDEPTH = 0x40;
constexpr unsigned DDLOCK_WRITEONLY = 0x20;
constexpr unsigned DDLOCK_NOSYSLOCK = 0x800;
constexpr unsigned DDBLT_ASYNC = 0x200;
constexpr unsigned DDBLT_DEPTHFILL = 0x2000000;

// D3DDEVICEDESC flags and capabilities Check_Device_Caps tests.
constexpr unsigned D3DDD_COLORMODEL = 0x1;
constexpr unsigned D3DDD_DEVCAPS = 0x2;
constexpr unsigned D3DDD_LINECAPS = 0x40;
constexpr unsigned D3DDD_TRICAPS = 0x80;
constexpr unsigned D3DDD_DEVICERENDERBITDEPTH = 0x100;
constexpr unsigned D3DCOLOR_RGB = 0x2;
constexpr unsigned D3DDEVCAPS_TEXTUREVIDEOMEMORY = 0x200;
constexpr unsigned D3DDEVCAPS_DRAWPRIMTLVERTEX = 0x400;
constexpr unsigned D3DPCMPCAPS_LESS = 0x2;
constexpr unsigned D3DPCMPCAPS_LESSEQUAL = 0x8;
constexpr unsigned D3DPBLENDCAPS_ONE = 0x2;

// D3DPRIMCAPS, 0x38 bytes.
struct D3DPrimCaps
{
	unsigned Size = 0;               // +0x00
	unsigned MiscCaps = 0;           // +0x04
	unsigned RasterCaps = 0;         // +0x08
	unsigned ZCmpCaps = 0;           // +0x0C
	unsigned SrcBlendCaps = 0;       // +0x10
	unsigned DestBlendCaps = 0;      // +0x14
	unsigned AlphaCmpCaps = 0;       // +0x18
	unsigned ShadeCaps = 0;          // +0x1C
	unsigned TextureCaps = 0;        // +0x20
	unsigned TextureFilterCaps = 0;  // +0x24
	unsigned TextureBlendCaps = 0;   // +0x28
	unsigned TextureAddressCaps = 0; // +0x2C
	unsigned StippleWidth = 0;       // +0x30
	unsigned StippleHeight = 0;      // +0x34
};
static_assert(sizeof(D3DPrimCaps) == 0x38);

// D3DDEVICEDESC of DirectX 5, 0xFC bytes (`Size` says 0xFC).
// Value-initialized it is the executable's `rep stos` zeroing.
struct D3DDeviceDesc
{
	unsigned Size = 0;                  // +0x00
	unsigned Flags = 0;                 // +0x04 the D3DDD bits of the fields filled
	unsigned ColorModel = 0;            // +0x08 dcmColorModel (D3DCOLOR_RGB 2)
	unsigned DevCaps = 0;               // +0x0C
	unsigned TransformCaps[2] = {};     // +0x10 dtcTransformCaps
	unsigned Clipping = 0;              // +0x18 bClipping
	unsigned LightingCaps[4] = {};      // +0x1C dlcLightingCaps
	D3DPrimCaps LineCaps;               // +0x2C
	D3DPrimCaps TriCaps;                // +0x64
	unsigned DeviceRenderBitDepth = 0;  // +0x9C DDBD bits
	unsigned DeviceZBufferBitDepth = 0; // +0xA0 DDBD bits
	unsigned MaxBufferSize = 0;         // +0xA4
	unsigned MaxVertexCount = 0;        // +0xA8
	unsigned MinTextureWidth = 0;       // +0xAC
	unsigned MinTextureHeight = 0;      // +0xB0
	unsigned MaxTextureWidth = 0;       // +0xB4
	unsigned MaxTextureHeight = 0;      // +0xB8
	unsigned Rest[0x10] = {};           // +0xBC .. +0xFB (stipple sizes and the rest)
};
static_assert(sizeof(D3DDeviceDesc) == 0xFC);

// D3DVIEWPORT2, 0x2C bytes.
struct D3DViewport2
{
	unsigned Size = 0;       // +0x00 dwSize
	unsigned X = 0;          // +0x04
	unsigned Y = 0;          // +0x08
	unsigned Width = 0;      // +0x0C
	unsigned Height = 0;     // +0x10
	float ClipX = 0.0f;      // +0x14
	float ClipY = 0.0f;      // +0x18
	float ClipWidth = 0.0f;  // +0x1C
	float ClipHeight = 0.0f; // +0x20
	float MinZ = 0.0f;       // +0x24
	float MaxZ = 0.0f;       // +0x28
};
static_assert(sizeof(D3DViewport2) == 0x2C);

// D3DTLVERTEX, 0x20 bytes: a transformed and lit vertex.
struct D3DTLVertex
{
	float X = 0.0f;         // +0x00 sx
	float Y = 0.0f;         // +0x04 sy
	float Z = 0.0f;         // +0x08 sz
	float RHW = 0.0f;       // +0x0C rhw
	unsigned Color = 0;     // +0x10 D3DCOLOR (ARGB)
	unsigned Specular = 0;  // +0x14
	float U = 0.0f;         // +0x18 tu
	float V = 0.0f;         // +0x1C tv
};
static_assert(sizeof(D3DTLVertex) == 0x20);

// The render states, primitive and vertex types the layer passes.
constexpr unsigned D3DRENDERSTATE_TEXTUREHANDLE = 1;
constexpr unsigned D3DRENDERSTATE_ZENABLE = 7;
constexpr unsigned D3DRENDERSTATE_ZWRITEENABLE = 14;
constexpr unsigned D3DRENDERSTATE_TEXTUREMAG = 17;
constexpr unsigned D3DRENDERSTATE_SRCBLEND = 19;
constexpr unsigned D3DRENDERSTATE_DESTBLEND = 20;
constexpr unsigned D3DRENDERSTATE_CULLMODE = 22;
constexpr unsigned D3DRENDERSTATE_ALPHABLENDENABLE = 27;
constexpr unsigned D3DRENDERSTATE_SPECULARENABLE = 29;
constexpr unsigned D3DFILTER_LINEAR = 2;
constexpr unsigned D3DBLEND_ONE = 2;
constexpr unsigned D3DCULL_NONE = 1;
constexpr unsigned D3DPT_TRIANGLELIST = 4;
constexpr unsigned D3DVT_TLVERTEX = 3;

class IDirect3DTexture2
{
public:
	virtual ~IDirect3DTexture2() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x0C: the texture's handle for `device` into `handle`.
	virtual int GetHandle(class IDirect3DDevice2 * device, unsigned * handle)
	{
		(void)device;
		(void)handle;
		return DDERR_UNSUPPORTED;
	}
};

class IDirect3DViewport2
{
public:
	virtual ~IDirect3DViewport2() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x44: the viewport's extent and depth range.
	virtual int SetViewport2(D3DViewport2 * data)
	{
		(void)data;
		return DDERR_UNSUPPORTED;
	}
};

class IDirect3DDevice2
{
public:
	virtual ~IDirect3DDevice2() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x0C: the hardware's description into `hal`, the emulation's into
	// `hel`.
	virtual int GetCaps(D3DDeviceDesc * hal, D3DDeviceDesc * hel)
	{
		(void)hal;
		(void)hel;
		return DDERR_UNSUPPORTED;
	}
	// +0x18
	virtual int AddViewport(IDirect3DViewport2 * viewport)
	{
		(void)viewport;
		return DDERR_UNSUPPORTED;
	}
	// +0x28 and +0x2C
	virtual int BeginScene() { return DDERR_UNSUPPORTED; }
	virtual int EndScene() { return DDERR_UNSUPPORTED; }
	// +0x34
	virtual int SetCurrentViewport(IDirect3DViewport2 * viewport)
	{
		(void)viewport;
		return DDERR_UNSUPPORTED;
	}
	// +0x3C: renders into `target` from now on (`flags` 0).
	virtual int SetRenderTarget(IDirectDrawSurface * target, unsigned flags)
	{
		(void)target;
		(void)flags;
		return DDERR_UNSUPPORTED;
	}
	// +0x5C
	virtual int SetRenderState(unsigned state, unsigned value)
	{
		(void)state;
		(void)value;
		return DDERR_UNSUPPORTED;
	}
	// +0x74: `count` vertices of `vertexType` at `vertices` drawn as
	// `primitive`.
	virtual int DrawPrimitive(unsigned primitive, unsigned vertexType, void * vertices, unsigned count, unsigned flags)
	{
		(void)primitive;
		(void)vertexType;
		(void)vertices;
		(void)count;
		(void)flags;
		return DDERR_UNSUPPORTED;
	}
};

class IDirect3D2
{
public:
	virtual ~IDirect3D2() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x18: a new viewport into `viewport`.
	virtual int CreateViewport(IDirect3DViewport2 ** viewport, void * outer)
	{
		(void)viewport;
		(void)outer;
		return DDERR_UNSUPPORTED;
	}
	// +0x20: a device of class `deviceId` rendering into `surface`.
	virtual int CreateDevice(ClassID const & deviceId, IDirectDrawSurface * surface, IDirect3DDevice2 ** device)
	{
		(void)deviceId;
		(void)surface;
		(void)device;
		return DDERR_UNSUPPORTED;
	}
};

class IDirectDraw2
{
public:
	virtual ~IDirectDraw2() = default;
	// +0x00: the interface `interfaceId` of this object into `object` (the
	// layer asks for IID_IDirect3D2, an IDirect3D2).
	virtual int QueryInterface(ClassID const & interfaceId, void ** object)
	{
		(void)interfaceId;
		*object = nullptr;
		return E_NOINTERFACE;
	}
	virtual unsigned Release() = 0; // +0x08
	// +0x18: a new surface as `desc` describes it.
	virtual int CreateSurface(DDSurfaceDesc * desc, IDirectDrawSurface ** surface, void * outer)
	{
		(void)desc;
		(void)surface;
		(void)outer;
		return DDERR_UNSUPPORTED;
	}
	// +0x2C: as IDirectDraw::GetCaps.
	virtual int GetCaps(DDCaps * driverCaps, DDCaps * helCaps)
	{
		(void)driverCaps;
		(void)helCaps;
		return DDERR_UNSUPPORTED;
	}
};

// IUnknown::QueryInterface (+0x00) of the DirectDraw object: the layer asks
// it for IID_IDirectDraw2 (an IDirectDraw2). By default the answer is
// E_NOINTERFACE with `*object` null.
extern int (*QueryDirectDraw)(IDirectDraw * object, ClassID const & interfaceId, void ** object2);

// IUnknown::QueryInterface (+0x00) of a DirectDraw surface: the layer asks
// a texture's surface for IID_IDirect3DTexture2. By default E_NOINTERFACE
// with `*object` null.
extern int (*QuerySurface)(IDirectDrawSurface * surface, ClassID const & interfaceId, void ** object);

// IDirectDrawSurface::AddAttachedSurface (+0x0C) and DeleteAttachedSurface
// (+0x20, `flags` 0): the z-buffer surface attached to a render target and
// taken off again. By default each answers DDERR_UNSUPPORTED and does
// nothing.
extern int (*AddAttachedSurface)(IDirectDrawSurface * surface, IDirectDrawSurface * attached);
extern int (*DeleteAttachedSurface)(IDirectDrawSurface * surface, unsigned flags, IDirectDrawSurface * attached);

// The Direct3D objects (YRpp has no names for them): the DirectDraw 2
// interface of Platform::DirectDraw, the Direct3D object, the HAL device
// rendering into the composite surface and its viewport. Null until the
// layer makes them (never, without a test double).
extern IDirectDraw2 * DirectDraw2;          // 0x8A0E00
extern IDirect3D2 * Direct3D;               // 0x8A0DF4
extern IDirect3DDevice2 * Direct3DDevice;   // 0x8A0DF8
extern IDirect3DViewport2 * Direct3DViewport; // 0x8A0DFC

} // namespace Platform
