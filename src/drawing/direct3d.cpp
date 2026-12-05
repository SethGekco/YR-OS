// The Direct3D layer (wave 24a). See drawing/direct3d.h.
#include "drawing/direct3d.h"

#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace {

// The surface capabilities per kind of texture (0x81FC60, three dwords).
unsigned const TextureCaps[3] = {
	Platform::DDSCAPS_TEXTURE | Platform::DDSCAPS_VIDEOMEMORY, // 0x5000
	Platform::DDSCAPS_VIDEOMEMORY | Platform::DDSCAPS_ZBUFFER, // 0x24000
	Platform::DDSCAPS_TEXTURE | Platform::DDSCAPS_VIDEOMEMORY, // 0x5000
};

} // namespace

namespace Direct3D {

bool IsUseable = false;                              // 0x8A0DF0
D3DTextureClass * GlowTexture = nullptr;             // 0x8A0E04
D3DTextureClass * ZBufferTexture = nullptr;          // 0x8A0E08
D3DTextureClass * ExtraTexture = nullptr;            // 0x8A0E0C
D3DTriangleList * Triangles = nullptr;               // 0x8A0E10
Platform::IDirectDrawSurface * AttachedTarget = nullptr; // 0x89F970

} // namespace Direct3D

// gamemd 0x4A3270 D3DTextureClass::D3DTextureClass(int, int, int) (?)
D3DTextureClass::D3DTextureClass(int width, int height, int kind)
{
	Type = kind;        // +0x00
	Surface = nullptr;  // +0x70
	Texture = nullptr;  // +0x74
	Description = Platform::DDSurfaceDesc{}; // +0x04, 0x1B dwords zeroed
	Description.Size = 0x6C;
	Description.Flags = Platform::DDSD_CAPS | Platform::DDSD_HEIGHT | Platform::DDSD_WIDTH; // 7
	if constexpr (Fixes::Enabled) {
		// FIX D3DTextureKindBound: the executable reads the caps of any
		// kind out of the three-entry table at 0x81FC60 (the callers pass 0
		// and 1; another kind reads the dwords after it); a kind outside
		// the table gets no caps instead.
		Description.Caps = kind >= 0 && kind < 3 ? TextureCaps[kind] : 0;
	} else {
		Description.Caps = TextureCaps[kind]; // 0x81FC60, unchecked
	}
	Description.Width = static_cast<unsigned>(width);   // +0x10
	Description.Height = static_cast<unsigned>(height); // +0x0C
	if (kind == KIND_ZBUFFER) {
		Description.Flags = 0x47;          // and DDSD_ZBUFFERBITDEPTH
		Description.RefreshRate = 0x10;    // +0x1C: dwZBufferBitDepth (the union at +0x18 of the description)
	}
	if (Platform::DirectDraw2 != nullptr // 0x8A0E00
		&& Platform::DirectDraw2->CreateSurface(&Description, &Surface, nullptr) != Platform::DD_OK) { // +0x18
		return;
	}
	Platform::IDirectDrawSurface * const surface = Surface;
	if (surface == nullptr) {
		return;
	}
	switch (kind) {
	case KIND_TEXTURE:
	case KIND_ZCOPY:
		Platform::QuerySurface(surface, Platform::IID_IDirect3DTexture2, reinterpret_cast<void **>(&Texture)); // +0x00; 0x7F8130
		break;
	case KIND_ZBUFFER: {
		Platform::DDBltFX fx; // 0x19 dwords zeroed
		fx.Size = 100;
		fx.FillColor = 0xFFFFFFFFu; // +0x50: dwFillDepth (the union)
		surface->Blt(nullptr, nullptr, nullptr, Platform::DDBLT_DEPTHFILL, &fx); // +0x14; answer not looked at
		break;
	}
	default:
		break;
	}
}

// gamemd 0x4A3370 D3DTextureClass::~D3DTextureClass() (?)
D3DTextureClass::~D3DTextureClass()
{
	if (Texture != nullptr) { // +0x74
		Texture->Release();   // +0x08
		Texture = nullptr;
	}
	if (Surface != nullptr) { // +0x70
		Surface->Release();
		Surface = nullptr;
	}
}

// gamemd 0x4A33A0 D3DTextureClass::Load(void const *) (?)
int D3DTextureClass::Load(void const * pixels)
{
	Platform::IDirectDrawSurface * const surface = Surface; // +0x70
	if (surface == nullptr) {
		return -1;
	}
	if (Type == KIND_ZCOPY) {
		D3DTextureClass * const zbuffer = Direct3D::ZBufferTexture; // 0x8A0E08
		if (zbuffer == nullptr || zbuffer->Surface == nullptr) {
			return -1;
		}
		Platform::DDRect source{0, 0, 0x100, 0x100};
		Platform::DDBltFX fx; // 0x19 dwords zeroed
		fx.Size = 100;
		return surface->Blt(nullptr, zbuffer->Surface, &source, Platform::DDBLT_ASYNC, &fx); // +0x14
	}
	Platform::DDSurfaceDesc locked; // 0x1B dwords zeroed
	locked.Size = 0x6C;
	if (surface->Lock(nullptr, &locked,
			Platform::DDLOCK_WAIT | Platform::DDLOCK_WRITEONLY | Platform::DDLOCK_NOSYSLOCK, nullptr) // +0x64; 0x821
		!= Platform::DD_OK) {
		return 1;
	}
	if (Type == KIND_TEXTURE) {
		if (pixels != nullptr) {
			// Quirk kept: Height rows of the lock's pitch are taken from
			// `pixels`, whatever the pitch of the caller's rows (rep movsd,
			// then the odd bytes).
			std::size_t const bytes = static_cast<std::size_t>(Description.Height) // +0x0C
				* static_cast<std::size_t>(static_cast<unsigned>(locked.Pitch));
			std::memcpy(locked.Surface, pixels, bytes);
		}
	} else if (Type == KIND_ZBUFFER && ZBuffer::Instance != nullptr && ABuffer::Instance != nullptr) { // 0x887644, 0x87E8A4
		unsigned const words = static_cast<unsigned>(locked.Pitch) >> 1;
		unsigned short * out = static_cast<unsigned short *>(locked.Surface);
		unsigned const rows = static_cast<unsigned>(ZBuffer::Instance->Height); // +0x2C
		for (unsigned row = 0; row < rows; ++row) {
			auto * depth = static_cast<unsigned short *>(
				ZBuffer::Instance->GetBuffer(0, static_cast<int>(row) - ZBuffer::Instance->Bounds.Y)); // 0x7BD130; +0x04
			auto * alpha = static_cast<unsigned short *>(
				ABuffer::Instance->GetBuffer(0, static_cast<int>(row) - ABuffer::Instance->Bounds.Y)); // 0x4114B0
			if (depth == nullptr || alpha == nullptr) {
				break;
			}
			for (unsigned n = 0; n < words; ++n) {
				*out++ = *alpha < 8 ? 0 : *depth;
				depth = ZBuffer::Instance->AdjustPointer(depth + 1);  // +0x1C, +0x20
				alpha = ABuffer::Instance->AdjustPointer(alpha + 1);
			}
		}
	}
	return surface->Unlock(nullptr) != Platform::DD_OK ? 2 : 0; // +0x80
}

// gamemd 0x4A35A0 D3DTriangle::SetColor(int, int, int) (?)
void D3DTriangle::SetColor(int red, int green, int blue)
{
	unsigned const color = 0xFF000000u | (static_cast<unsigned>(red) & 0xFF) << 16
		| (static_cast<unsigned>(green) & 0xFF) << 8 | (static_cast<unsigned>(blue) & 0xFF);
	Vertices[2].Color = color; // +0x50
	Vertices[1].Color = color; // +0x30
	Vertices[0].Color = color; // +0x10
	Vertices[2].Specular = 0xFF000000u; // +0x54
	Vertices[1].Specular = 0xFF000000u; // +0x34
	Vertices[0].Specular = 0xFF000000u; // +0x14
}

// gamemd 0x4A35F0 D3DTriangle::SetVertex(int, float, float, float, float, float) (?)
void D3DTriangle::SetVertex(int index, float x, float y, float z, float u, float v)
{
	// The index is not checked, as in the executable (the drawers pass 0
	// to 2).
	Platform::D3DTLVertex & vertex = Vertices[index]; // index * 0x20
	vertex.X = x;
	vertex.Y = y;
	vertex.Z = z;
	vertex.U = u; // +0x18
	vertex.V = v; // +0x1C
	vertex.RHW = 1.0f; // +0x0C
}

// gamemd 0x4A3630 D3DTriangleList::D3DTriangleList() (?)
D3DTriangleList::D3DTriangleList()
{
	// +0x18000. Modelling: the executable leaves the triangles as the
	// allocation gave them; here they start zeroed (nothing reads one
	// before Add writes it).
	Count = 0;
}

// gamemd 0x4A3640 D3DTriangleList::~D3DTriangleList() (?)
D3DTriangleList::~D3DTriangleList()
{
	Count = 0; // +0x18000
}

// gamemd 0x4A3840 D3DTriangleList::Add(D3DTriangle const &) (?)
int D3DTriangleList::Add(D3DTriangle const & triangle)
{
	if (Count == 0x400) { // +0x18000
		return 1;
	}
	Triangles[Count] = triangle; // 0x18 dwords
	++Count;
	return 0;
}

// gamemd 0x4A3660 D3DTriangleList::Draw(IDirectDrawSurface *) (?)
int D3DTriangleList::Draw(Platform::IDirectDrawSurface * target)
{
	int const count = Count; // +0x18000
	Count = 0;
	D3DTextureClass * const glow = Direct3D::GlowTexture;       // 0x8A0E04
	D3DTextureClass * const zbuffer = Direct3D::ZBufferTexture; // 0x8A0E08
	if (target == nullptr || glow == nullptr || glow->Texture == nullptr || zbuffer == nullptr
		|| zbuffer->Surface == nullptr) {
		return -1;
	}
	if (Direct3D::AttachedTarget != target) { // 0x89F970
		if (Direct3D::AttachedTarget != nullptr) {
			int const detached = Platform::DeleteAttachedSurface(Direct3D::AttachedTarget, 0, zbuffer->Surface); // +0x20
			if (detached != Platform::DD_OK) {
				return detached;
			}
			Direct3D::AttachedTarget = nullptr; // the answer, 0
		}
		int const attached = Platform::AddAttachedSurface(target, Direct3D::ZBufferTexture->Surface); // +0x0C
		if (attached != Platform::DD_OK) {
			return attached;
		}
		int const set = Platform::Direct3DDevice->SetRenderTarget(target, 0); // 0x8A0DF8, +0x3C
		if (set != Platform::DD_OK) {
			return set;
		}
		Direct3D::AttachedTarget = target;
	}
	D3DTextureClass * const source = Direct3D::ExtraTexture != nullptr ? Direct3D::ExtraTexture : Direct3D::GlowTexture; // 0x8A0E0C
	unsigned handle = 0; // the argument's own stack slot in the executable
	int result = source->Texture->GetHandle(Platform::Direct3DDevice, &handle); // +0x0C
	if (result != Platform::DD_OK) {
		return result;
	}
	result = Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_TEXTUREHANDLE, handle); // +0x5C
	if (result != Platform::DD_OK) {
		return result;
	}
	result = Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_ZENABLE, 1);
	if (result != Platform::DD_OK) {
		return result;
	}
	result = Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_ZWRITEENABLE, 0);
	if (result != Platform::DD_OK) {
		return result;
	}
	// Each of these is made; their answers are OR'ed.
	int states = Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_TEXTUREMAG, Platform::D3DFILTER_LINEAR);
	states |= Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_SRCBLEND, Platform::D3DBLEND_ONE);
	states |= Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_DESTBLEND, Platform::D3DBLEND_ONE);
	states |= Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_SPECULARENABLE, 0);
	states |= Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_ALPHABLENDENABLE, 1);
	states |= Platform::Direct3DDevice->SetRenderState(Platform::D3DRENDERSTATE_CULLMODE, Platform::D3DCULL_NONE);
	if (states != 0) {
		return states;
	}
	result = 0;
	for (int i = 0; i < count; ++i) {
		result = Platform::Direct3DDevice->DrawPrimitive(Platform::D3DPT_TRIANGLELIST, Platform::D3DVT_TLVERTEX,
			Triangles[i].Vertices, 3, 0); // +0x74
		if (result != Platform::DD_OK) {
			break;
		}
	}
	return result;
}

namespace Direct3D {

// gamemd 0x4C1600 Direct3D::Init() (?)
int Init()
{
	int result = Platform::QueryDirectDraw(Platform::DirectDraw, Platform::IID_IDirectDraw2, // 0x8A0094, +0x00; 0x7F7D50
		reinterpret_cast<void **>(&Platform::DirectDraw2)); // 0x8A0E00
	if (result != Platform::DD_OK) {
		return result;
	}
	result = Platform::DirectDraw2->QueryInterface(Platform::IID_IDirect3D2, // +0x00; 0x7F8070
		reinterpret_cast<void **>(&Platform::Direct3D)); // 0x8A0DF4
	if (result != Platform::DD_OK) {
		return result;
	}
	Platform::DDCaps caps; // 0x4F dwords zeroed
	caps.Size = 0x13C;
	if (Platform::DirectDraw2->GetCaps(&caps, nullptr) != Platform::DD_OK) { // +0x2C
		return -1;
	}
	unsigned const zbufferDepths = caps.Rest[0xC];   // +0x38 dwZBufferBitDepths
	unsigned const surfaceCaps = caps.Rest2[0x10];   // +0x84 ddsCaps.dwCaps
	if ((caps.Caps & Platform::DDCAPS_3D) == 0 || (zbufferDepths & Platform::DDBD_16) == 0
		|| (surfaceCaps & Platform::DDSCAPS_3DDEVICE) == 0 || (surfaceCaps & Platform::DDSCAPS_TEXTURE) == 0
		|| (surfaceCaps & Platform::DDSCAPS_ZBUFFER) == 0) {
		return -1;
	}
	return 0;
}

// gamemd 0x4C1440 Direct3D::Check_DirectDraw_Caps() (?)
int Check_DirectDraw_Caps()
{
	Platform::DDCaps caps; // 0x4F dwords zeroed
	caps.Size = 0x13C;
	int const result = Platform::DirectDraw2->GetCaps(&caps, nullptr); // 0x8A0E00, +0x2C
	if (result != Platform::DD_OK) {
		return result;
	}
	unsigned const zbufferDepths = caps.Rest[0xC]; // +0x38 dwZBufferBitDepths
	unsigned const surfaceCaps = caps.Rest2[0x10]; // +0x84 ddsCaps.dwCaps
	if ((caps.Caps & Platform::DDCAPS_3D) == 0 || (zbufferDepths & Platform::DDBD_16) == 0
		|| (surfaceCaps & Platform::DDSCAPS_3DDEVICE) == 0 || (surfaceCaps & Platform::DDSCAPS_TEXTURE) == 0) {
		return -1;
	}
	return (surfaceCaps & Platform::DDSCAPS_ZBUFFER) != 0 ? 0 : -1; // neg / sbb / neg / dec
}

// gamemd 0x4C14D0 Direct3D::Check_Device_Caps() (?)
int Check_Device_Caps()
{
	Platform::D3DDeviceDesc hal; // 0x3F dwords zeroed
	Platform::D3DDeviceDesc hel;
	hal.Size = 0xFC;
	hel.Size = 0xFC;
	int const result = Platform::Direct3DDevice->GetCaps(&hal, &hel); // 0x8A0DF8, +0x0C
	if (result != Platform::DD_OK) {
		return result;
	}
	unsigned const needed = Platform::D3DDD_COLORMODEL | Platform::D3DDD_DEVCAPS | Platform::D3DDD_LINECAPS
		| Platform::D3DDD_TRICAPS | Platform::D3DDD_DEVICERENDERBITDEPTH; // 0x1C3
	if ((hal.Flags & needed) != needed) {
		return -1;
	}
	if ((hal.ColorModel & 0xFF & Platform::D3DCOLOR_RGB) == 0) { // a byte test
		return -1;
	}
	if ((hal.DevCaps & Platform::D3DDEVCAPS_DRAWPRIMTLVERTEX) == 0
		|| (hal.DevCaps & Platform::D3DDEVCAPS_TEXTUREVIDEOMEMORY) == 0) {
		return -1;
	}
	if ((hal.DeviceRenderBitDepth & Platform::DDBD_16) == 0 || (hal.DeviceZBufferBitDepth & Platform::DDBD_16) == 0) {
		return -1;
	}
	if ((hal.TriCaps.ZCmpCaps & 0xFF & (Platform::D3DPCMPCAPS_LESS | Platform::D3DPCMPCAPS_LESSEQUAL)) == 0 // +0x70, a byte test
		|| (hal.TriCaps.SrcBlendCaps & 0xFF & Platform::D3DPBLENDCAPS_ONE) == 0  // +0x74
		|| (hal.TriCaps.DestBlendCaps & 0xFF & Platform::D3DPBLENDCAPS_ONE) == 0) { // +0x78
		return -1;
	}
	if (hal.MaxTextureWidth < 0x100) { // +0xB4
		return -1;
	}
	return hal.MaxTextureHeight < 0x100 ? -1 : 0; // +0xB8 (cmp, sbb)
}

// gamemd 0x4C16A0 Direct3D::Create_Device() (?)
int Create_Device()
{
	DSurface * const composite = static_cast<DSurface *>(DSurface::Composite); // 0x88731C
	if constexpr (Fixes::Enabled) {
		// FIX D3DNoCompositeSurface: the executable reads +0x1C of the
		// composite surface unchecked (a fault without one) and hands a
		// null DirectDraw surface to CreateDevice, describing it through
		// null later when that succeeds; -1 here instead.
		if (composite == nullptr || composite->VideoSurfacePtr == nullptr) {
			return -1;
		}
	}
	Platform::IDirectDrawSurface * const surface = composite->VideoSurfacePtr; // +0x1C, unchecked
	int result = Platform::Direct3D->CreateDevice(Platform::IID_IDirect3DHALDevice, surface, // 0x8A0DF4, +0x20; 0x7F80B0
		&Platform::Direct3DDevice); // 0x8A0DF8
	if (result != Platform::DD_OK) {
		return result;
	}
	if (Check_Device_Caps() != 0) { // 0x4C14D0
		return -1;
	}
	result = Platform::Direct3D->CreateViewport(&Platform::Direct3DViewport, nullptr); // +0x18; 0x8A0DFC
	if (result != Platform::DD_OK) {
		return result;
	}
	result = Platform::Direct3DDevice->AddViewport(Platform::Direct3DViewport); // +0x18
	if (result != Platform::DD_OK) {
		return result;
	}
	Platform::DDSurfaceDesc desc; // 0x1B dwords zeroed
	desc.Size = 0x6C;
	result = surface->GetSurfaceDesc(&desc); // +0x58
	if (result != Platform::DD_OK) {
		return result;
	}
	Platform::D3DViewport2 view; // 0xB dwords zeroed
	view.Size = 0x2C;
	view.Width = desc.Width;   // +0x0C
	view.Height = desc.Height; // +0x10
	// fild of the unsigned size as a 64-bit integer, fstp to a float.
	view.ClipWidth = FPU::Chop_To_Float(static_cast<double>(desc.Width));
	view.ClipHeight = FPU::Chop_To_Float(static_cast<double>(desc.Height));
	view.MaxZ = 1.0f; // 0x3F800000
	result = Platform::Direct3DViewport->SetViewport2(&view); // +0x44
	if (result != Platform::DD_OK) {
		return result;
	}
	result = Platform::Direct3DDevice->SetCurrentViewport(Platform::Direct3DViewport); // +0x34
	if (result != Platform::DD_OK) {
		return result;
	}

	void * const glowMemory = ::operator new(sizeof(D3DTextureClass), std::nothrow); // 0x7C8E17 with 0x78
	if (glowMemory == nullptr) {
		GlowTexture = nullptr;
		return 1;
	}
	// The executable also answers 1 when the constructor answers null
	// (it answers `this`: never).
	GlowTexture = new (glowMemory) D3DTextureClass(0x100, 0x100, D3DTextureClass::KIND_TEXTURE); // 0x4A3270
	auto * const pixels = static_cast<unsigned short *>(std::malloc(0x20000)); // 0x7C9430; never freed
	if (pixels == nullptr) {
		return 2;
	}
	unsigned short * out = pixels;
	for (int y = -0x80; y < 0x80; ++y) {
		for (int x = -0x80; x < 0x80; ++x) {
			double const distance = Math::sqrt(static_cast<double>(x * x + y * y)); // 0x4CAC40
			int value = 400 - FPU::Ftol(FPU::Chop_Multiply(distance, 3.0)); // 0x7E3D90; 0x7C5F00
			if (value < 0) {
				value = 0;
			} else if (value > 0xFF) {
				value = 0xFF;
			}
			*out++ = static_cast<unsigned short>(
				((value >> Drawing::BlueShiftRight) << Drawing::BlueShiftLeft)       // 0x8A0DDC, 0x8A0DD8
				| ((value >> Drawing::GreenShiftRight) << Drawing::GreenShiftLeft)   // 0x8A0DE4, 0x8A0DE0
				| ((value >> Drawing::RedShiftRight) << Drawing::RedShiftLeft));     // 0x8A0DD4, 0x8A0DD0
		}
	}
	if (GlowTexture->Load(pixels) != 0) { // 0x4A33A0
		return 3;
	}
	desc = Platform::DDSurfaceDesc{};
	desc.Size = 0x6C;
	result = surface->GetSurfaceDesc(&desc);
	if (result != Platform::DD_OK) {
		return result;
	}
	void * const zMemory = ::operator new(sizeof(D3DTextureClass), std::nothrow); // 0x78
	ZBufferTexture = zMemory != nullptr
		? new (zMemory) D3DTextureClass(static_cast<int>(desc.Width), static_cast<int>(desc.Height),
			D3DTextureClass::KIND_ZBUFFER)
		: nullptr; // 0x8A0E08
	void * const listMemory = ::operator new(sizeof(D3DTriangleList), std::nothrow); // 0x18004
	Triangles = listMemory != nullptr ? new (listMemory) D3DTriangleList : nullptr; // 0x4A3630; 0x8A0E10
	if (ZBufferTexture == nullptr || Triangles == nullptr) {
		return -1;
	}
	return 0;
}

// gamemd 0x4C19B0 Direct3D::Shutdown() (?)
void Shutdown()
{
	if (Triangles != nullptr) { // 0x8A0E10
		delete Triangles;       // 0x4A3640, 0x7C8B3D
		Triangles = nullptr;
	}
	D3DTextureClass ** const textures[] = {&ExtraTexture, &ZBufferTexture, &GlowTexture}; // 0x8A0E0C, 0x8A0E08, 0x8A0E04
	for (D3DTextureClass ** const texture : textures) {
		if (*texture != nullptr) {
			delete *texture; // 0x4A3370, 0x7C8B3D
			*texture = nullptr;
		}
	}
	if (Platform::Direct3DViewport != nullptr) { // 0x8A0DFC
		Platform::Direct3DViewport->Release();   // +0x08
		Platform::Direct3DViewport = nullptr;
	}
	if (Platform::Direct3DDevice != nullptr) { // 0x8A0DF8
		Platform::Direct3DDevice->Release();
		Platform::Direct3DDevice = nullptr;
	}
	if (Platform::Direct3D != nullptr) { // 0x8A0DF4
		Platform::Direct3D->Release();
		Platform::Direct3D = nullptr;
	}
	if (Platform::DirectDraw2 != nullptr) { // 0x8A0E00
		Platform::DirectDraw2->Release();
		Platform::DirectDraw2 = nullptr;
	}
}

} // namespace Direct3D
