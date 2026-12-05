#pragma once

// The Direct3D layer (wave 24a): the DirectX 5 device the executable can
// draw glowing animation rings and laser beams with (AnimClass::DrawIt,
// LaserDrawClass::DrawHouseColor, GScreenClass::vt_entry_44 read
// Direct3D::IsUseable). WinMain tries it only when DSurface::AllowDirect3D
// is set, and nothing in the executable sets that flag (it is .bss, zero,
// and only ever cleared), so in the game none of this runs; it is
// converted for completeness over the shim of platform/d3d.h, which fails
// by default. Free functions at 0x4C14D0 to 0x4C1A8A and the texture and
// triangle classes at 0x4A3270 to 0x4A3880, named by behavior.

#include "platform/d3d.h"

// (?) A Direct3D texture (0x78 bytes, operator new): a DirectDraw surface
// made from the description at +0x04 and, for the texture kinds, its
// IDirect3DTexture2. Named by behavior.
class D3DTextureClass
{
public:
	// (?) The kinds of surface: 0 a texture, 1 a z-buffer, 2 a texture the
	// z-buffer is copied into by a blit (Load). Named by behavior.
	enum Kind
	{
		KIND_TEXTURE = 0,
		KIND_ZBUFFER = 1,
		KIND_ZCOPY = 2,
	};

	// (?) 0x4A3270, a thiscall answering `this`: the description zeroed
	// (Size 0x6C, flags caps, height and width), `width` x `height`, caps
	// from the table at 0x81FC60 (texture and video memory 0x5000; the
	// z-buffer video memory and z-buffer 0x24000, with
	// DDSD_ZBUFFERBITDEPTH and 16 bits). The surface is made through
	// Platform::DirectDraw2 when there is one (a failure leaves the object
	// so, without a surface); then the texture kinds ask the surface for
	// its IDirect3DTexture2 and the z-buffer is filled with depth
	// 0xFFFFFFFF (a DDBLT_DEPTHFILL blit; its answer is not looked at).
	// Named by behavior.
	D3DTextureClass(int width, int height, int kind);

	// (?) 0x4A3370: the texture interface and then the surface released
	// and forgotten. Named by behavior.
	~D3DTextureClass();

	D3DTextureClass(D3DTextureClass const &) = delete;
	D3DTextureClass & operator=(D3DTextureClass const &) = delete;

	// (?) 0x4A33A0: the surface's pixels written: -1 without a surface. A
	// z-copy (kind 2) is a blit (DDBLT_ASYNC, a zeroed DDBLTFX of size 100)
	// of the first 256 x 256 of Direct3D::ZBufferTexture's surface (-1
	// when there is none) into this one, its answer answered. Otherwise
	// the surface is locked (whole, DDLOCK_WAIT | WRITEONLY | NOSYSLOCK:
	// 1 when that fails); a texture gets Height x pitch bytes of `pixels`
	// (none when null; quirk kept: the copy takes the lock's pitch for the
	// rows of `pixels` too); a z-buffer, while ZBuffer::Instance and
	// ABuffer::Instance exist, gets ZBuffer::Instance's rows (Height of
	// them, from its top: GetBuffer(0, row - Bounds.Y)) of pitch / 2 words
	// each, a word 0 where the alpha buffer's word is below 8 (both rings
	// wrapped at their tails; a row with a null pointer stops the copy).
	// Then unlocked: 2 when that fails, else 0. Named by behavior.
	int Load(void const * pixels);

	int Type = 0;                                         // +0x00 a Kind
	Platform::DDSurfaceDesc Description;                  // +0x04
	Platform::IDirectDrawSurface * Surface = nullptr;     // +0x70
	Platform::IDirect3DTexture2 * Texture = nullptr;      // +0x74
};

// (?) One triangle of three transformed and lit vertices (0x60 bytes, a
// Direct3D triangle list's entry). The drawers fill one on the stack and
// add it to Direct3D::Triangles. Named by behavior.
struct D3DTriangle
{
	// (?) 0x4A35A0: every vertex's colour 0xFF000000 | r << 16 | g << 8
	// | b (the low byte of each) and specular colour 0xFF000000. Named by
	// behavior.
	void SetColor(int red, int green, int blue);

	// (?) 0x4A35F0: vertex `index` at (x, y, z) with texture coordinates
	// (u, v) and an RHW of 1.0. Named by behavior.
	void SetVertex(int index, float x, float y, float z, float u, float v);

	Platform::D3DTLVertex Vertices[3]; // +0x00, +0x20, +0x40
};
static_assert(sizeof(D3DTriangle) == 0x60);

// (?) The frame's triangles (0x18004 bytes, operator new): up to 0x400
// triangles and their count. Named by behavior.
class D3DTriangleList
{
public:
	// (?) 0x4A3630 (a thiscall answering `this`): no triangles. Named by
	// behavior.
	D3DTriangleList();

	// (?) 0x4A3640: the count set to 0. Named by behavior.
	~D3DTriangleList();

	// (?) 0x4A3840: `triangle` copied in: 1 (nothing added) when 0x400 are
	// there already, else 0. Named by behavior.
	int Add(D3DTriangle const & triangle);

	// (?) 0x4A3660: the triangles drawn into `target` and forgotten. The
	// count is read and set to 0 first. -1 without a target, without
	// Direct3D::GlowTexture or its texture interface, or without
	// Direct3D::ZBufferTexture or its surface. When `target` is not the
	// surface the z-buffer is attached to (Direct3D::AttachedTarget), the
	// z-buffer comes off the old one (DeleteAttachedSurface) and onto
	// `target` (AddAttachedSurface) and the device renders into it
	// (SetRenderTarget); each failure is answered. The texture
	// (Direct3D::ExtraTexture's when there is one, else GlowTexture's)
	// gives its handle (a failure answered), and the render states are
	// set: the texture handle, then z test on and z writes off (each
	// failure answered), then linear magnification, additive blending
	// (one, one), no specular, blending on and no culling, the six answers
	// OR'ed (nonzero: answered). Then each triangle is drawn
	// (DrawPrimitive, a list of three TL vertices) until one fails; the
	// last answer is answered (0 with no triangles). Named by behavior.
	int Draw(Platform::IDirectDrawSurface * target);

	D3DTriangle Triangles[0x400]; // +0x00
	int Count = 0;                // +0x18000
};
static_assert(sizeof(D3DTriangleList) == 0x18004);

namespace Direct3D {

// YRpp Unsorted::bDirect3DIsUseable: the drawers may add triangles and
// the layers draw them. Only ever cleared (WinMain).
extern bool IsUseable; // 0x8A0DF0

// (?) The textures and the triangle list Create_Device makes: a 256 x 256
// radial glow (0x8A0E04), the z-buffer the size of the composite surface
// (0x8A0E08), a texture used instead of the glow when there is one
// (0x8A0E0C; nothing makes it) and the frame's triangles (0x8A0E10).
// Named by behavior.
extern D3DTextureClass * GlowTexture;    // 0x8A0E04
extern D3DTextureClass * ZBufferTexture; // 0x8A0E08
extern D3DTextureClass * ExtraTexture;   // 0x8A0E0C
extern D3DTriangleList * Triangles;      // 0x8A0E10

// (?) The render target the z-buffer is attached to (0x89F970): set and
// read only by D3DTriangleList::Draw. Named by behavior.
extern Platform::IDirectDrawSurface * AttachedTarget; // 0x89F970

// (?) 0x4C1600: the Direct3D object got from DirectDraw: 0 when the
// hardware can do what the layer needs. The DirectDraw object
// (Platform::DirectDraw, unchecked) is asked for IDirectDraw2
// (Platform::DirectDraw2) and that for IDirect3D2 (Platform::Direct3D);
// a failure is answered. Then the driver's capabilities (GetCaps, a DDCAPS
// of 0x13C bytes, no emulation's): 0 when they were had and say 3D, 16-bit
// z-buffers and surfaces that can be 3D devices, textures and z-buffers;
// else -1. Named by behavior.
int Init();

// (?) 0x4C1440: Init's capability test on its own: the driver's
// capabilities (Platform::DirectDraw2, unchecked; GetCaps +0x2C, a DDCAPS
// of 0x13C bytes, no emulation's); GetCaps's failure is answered as it
// is (Init answers -1). Then -1 unless they say 3D, 16-bit z-buffers and
// surfaces that can be 3D devices and textures; 0 when z-buffers too,
// else -1. Nothing calls it. Named by behavior.
int Check_DirectDraw_Caps();

// (?) 0x4C14D0: the device's capabilities checked: the device
// (Platform::Direct3DDevice) describes the hardware and the emulation
// (two D3DDEVICEDESC of 0xFC bytes); a failure is answered. -1 unless the
// hardware's description has its colour model, device, line, triangle and
// render-depth parts, an RGB colour model, TL-vertex primitives and
// textures in video memory, 16-bit rendering and z-buffers, the "less" or
// "less or equal" z tests, "one" source and destination blending and
// textures of 256 x 256 at least; else 0. Named by behavior.
int Check_Device_Caps();

// (?) 0x4C16A0: the device made: the HAL device rendering into
// DSurface::Composite's DirectDraw surface (read unchecked; a failure
// answered; FIX D3DNoCompositeSurface: -1 without it), its caps
// checked (-1 when they fall short), a viewport made and added to it,
// set to the surface's size (its description; clip width and height the
// same as floats, z from 0 to 1) and made current (each failure
// answered). Then the textures: the glow (256 x 256, 1 when it cannot
// be made, 2 without memory for its pixels: a grey of
// 400 - (int)(sqrt(x * x + y * y) * 3.0) clamped to 0..255 for x and y
// from -128 to 127, in the screen's pixel format through the Drawing
// shifts; the pixels are never freed, as in the executable), loaded (3
// when that fails); the z-buffer the size of the surface (its
// description asked again: a failure answered) and the triangle list.
// -1 when either of those is missing, else 0. Named by behavior.
int Create_Device();

// (?) 0x4C19B0: everything the layer made deleted and released, each
// pointer cleared: the triangle list, the extra, z-buffer and glow
// textures, the viewport, the device, the Direct3D object and the
// DirectDraw 2 interface. Named by behavior.
void Shutdown();

} // namespace Direct3D
