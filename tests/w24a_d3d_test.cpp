// VERIFIES 0x4C1600
// VERIFIES 0x4C14D0
// VERIFIES 0x4C16A0
// VERIFIES 0x4C19B0
// VERIFIES 0x4A3270
// VERIFIES 0x4A3370
// VERIFIES 0x4A33A0
// VERIFIES 0x4A35A0
// VERIFIES 0x4A35F0
// VERIFIES 0x4A3630
// VERIFIES 0x4A3640
// VERIFIES 0x4A3660
// VERIFIES 0x4A3840
// VERIFIES 0x4A4850
// VERIFIES 0x4A4900
// VERIFIES 0x6BB8E0
//
// Wave 24a, fork A: the Direct3D layer (drawing/direct3d.h) over the shim
// of platform/d3d.h, the display mode list (Get_Display_Modes 0x4A4900
// and its callback 0x4A4850) and DirectDrawWrap::DisposeOfStuff tearing
// the layer down. Test doubles stand for every Direct3D interface; each
// records what it was asked. Expected values by hand from the disassembly
// (the glow's greys: 400 - (int)(sqrt(x * x + y * y) * 3) clamped, worked
// out per pixel below).
#include "drawing/direct3d.h"
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "platform/d3d.h"
#include "platform/ddrawmode.h"
#include "runtime/fixes.h"
#include "w13s_ddraw.h"

#include <cstdio>
#include <memory>
#include <string>
#include <utility>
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

bool Same(ClassID const & a, ClassID const & b)
{
	return a.Data1 == b.Data1 && a.Data2 == b.Data2 && a.Data3 == b.Data3
		&& std::equal(a.Data4, a.Data4 + 8, b.Data4);
}

// Every release, in order.
std::vector<std::string> releases;

struct FakeTexture2 : Platform::IDirect3DTexture2
{
	explicit FakeTexture2(char const * name) : Name(name) {}
	unsigned Release() override
	{
		releases.push_back(Name);
		return 0;
	}
	int GetHandle(Platform::IDirect3DDevice2 * device, unsigned * handle) override
	{
		++Handles;
		LastDevice = device;
		*handle = Handle;
		return HandleAnswer;
	}
	std::string Name;
	unsigned Handle = 0x77;
	int HandleAnswer = Platform::DD_OK;
	int Handles = 0;
	Platform::IDirect3DDevice2 * LastDevice = nullptr;
};

struct FakeViewport2 : Platform::IDirect3DViewport2
{
	unsigned Release() override
	{
		releases.push_back("viewport");
		return 0;
	}
	int SetViewport2(Platform::D3DViewport2 * data) override
	{
		++Sets;
		Data = *data;
		return SetAnswer;
	}
	Platform::D3DViewport2 Data;
	int Sets = 0;
	int SetAnswer = Platform::DD_OK;
};

struct FakeDevice2 : Platform::IDirect3DDevice2
{
	FakeDevice2()
	{
		// A device that has everything Check_Device_Caps asks for.
		Hal.Flags = 0x1C3;
		Hal.ColorModel = Platform::D3DCOLOR_RGB;
		Hal.DevCaps = 0x600;
		Hal.TriCaps.ZCmpCaps = 0x2;
		Hal.TriCaps.SrcBlendCaps = 0x2;
		Hal.TriCaps.DestBlendCaps = 0x2;
		Hal.DeviceRenderBitDepth = 0x400;
		Hal.DeviceZBufferBitDepth = 0x400;
		Hal.MaxTextureWidth = 0x100;
		Hal.MaxTextureHeight = 0x100;
	}
	unsigned Release() override
	{
		releases.push_back("device");
		return 0;
	}
	int GetCaps(Platform::D3DDeviceDesc * hal, Platform::D3DDeviceDesc * hel) override
	{
		++CapsCalls;
		HalSize = hal->Size;
		HelSize = hel->Size;
		if (CapsAnswer != Platform::DD_OK) {
			return CapsAnswer;
		}
		*hal = Hal;
		return Platform::DD_OK;
	}
	int AddViewport(Platform::IDirect3DViewport2 * viewport) override
	{
		Added = viewport;
		return AddAnswer;
	}
	int SetCurrentViewport(Platform::IDirect3DViewport2 * viewport) override
	{
		Current = viewport;
		return Platform::DD_OK;
	}
	int SetRenderTarget(Platform::IDirectDrawSurface * target, unsigned flags) override
	{
		++Targets;
		Target = target;
		TargetFlags = flags;
		return TargetAnswer;
	}
	int SetRenderState(unsigned state, unsigned value) override
	{
		States.emplace_back(state, value);
		return state == FailState ? FailAnswer : Platform::DD_OK;
	}
	int DrawPrimitive(unsigned primitive, unsigned vertexType, void * vertices, unsigned count, unsigned flags) override
	{
		Draws.push_back(vertices);
		LastPrimitive = primitive;
		LastVertexType = vertexType;
		LastCount = count;
		LastFlags = flags;
		return static_cast<int>(Draws.size()) == FailDraw ? 0x55 : Platform::DD_OK;
	}
	Platform::D3DDeviceDesc Hal;
	int CapsAnswer = Platform::DD_OK;
	int CapsCalls = 0;
	unsigned HalSize = 0;
	unsigned HelSize = 0;
	int AddAnswer = Platform::DD_OK;
	Platform::IDirect3DViewport2 * Added = nullptr;
	Platform::IDirect3DViewport2 * Current = nullptr;
	int Targets = 0;
	Platform::IDirectDrawSurface * Target = nullptr;
	unsigned TargetFlags = 0xFFFF;
	int TargetAnswer = Platform::DD_OK;
	std::vector<std::pair<unsigned, unsigned>> States;
	unsigned FailState = 0xFFFF;
	int FailAnswer = 0;
	std::vector<void *> Draws;
	int FailDraw = -1;
	unsigned LastPrimitive = 0;
	unsigned LastVertexType = 0;
	unsigned LastCount = 0;
	unsigned LastFlags = 0xFFFF;
};

struct FakeD3D2 : Platform::IDirect3D2
{
	unsigned Release() override
	{
		releases.push_back("d3d");
		return 0;
	}
	int CreateViewport(Platform::IDirect3DViewport2 ** viewport, void * outer) override
	{
		ViewportOuter = outer;
		*viewport = &Viewport;
		return ViewportAnswer;
	}
	int CreateDevice(ClassID const & deviceId, Platform::IDirectDrawSurface * surface,
		Platform::IDirect3DDevice2 ** device) override
	{
		DeviceId = deviceId;
		DeviceSurface = surface;
		*device = &Device;
		return DeviceAnswer;
	}
	FakeViewport2 Viewport;
	FakeDevice2 Device;
	int ViewportAnswer = Platform::DD_OK;
	int DeviceAnswer = Platform::DD_OK;
	void * ViewportOuter = reinterpret_cast<void *>(1);
	ClassID DeviceId{};
	Platform::IDirectDrawSurface * DeviceSurface = nullptr;
};

// The DirectDraw 2 interface: hands out FakeDDSurfaces of the size asked
// (rows of exactly two bytes per pixel) and keeps them.
struct FakeDD2 : Platform::IDirectDraw2
{
	FakeDD2()
	{
		Caps.Caps = Platform::DDCAPS_3D;
		Caps.Rest[0xC] = Platform::DDBD_16;                                     // +0x38
		Caps.Rest2[0x10] = Platform::DDSCAPS_3DDEVICE | Platform::DDSCAPS_TEXTURE | Platform::DDSCAPS_ZBUFFER; // +0x84
	}
	int QueryInterface(ClassID const & interfaceId, void ** object) override
	{
		Asked = interfaceId;
		*object = QueryAnswer == Platform::DD_OK ? static_cast<Platform::IDirect3D2 *>(&D3D) : nullptr;
		return QueryAnswer;
	}
	unsigned Release() override
	{
		releases.push_back("dd2");
		return 0;
	}
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		Descs.push_back(*desc);
		Outer = outer;
		if (CreateAnswer != Platform::DD_OK) {
			return CreateAnswer;
		}
		Surfaces.push_back(std::make_unique<FakeDDSurface>(static_cast<int>(desc->Width),
			static_cast<int>(desc->Height), static_cast<int>(desc->Width) * 2));
		*surface = Surfaces.back().get();
		return Platform::DD_OK;
	}
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		CapsSize = driverCaps->Size;
		HelNull = helCaps == nullptr;
		if (CapsAnswer != Platform::DD_OK) {
			return CapsAnswer;
		}
		*driverCaps = Caps;
		return Platform::DD_OK;
	}
	FakeD3D2 D3D;
	ClassID Asked{};
	int QueryAnswer = Platform::DD_OK;
	std::vector<Platform::DDSurfaceDesc> Descs;
	std::vector<std::unique_ptr<FakeDDSurface>> Surfaces;
	void * Outer = reinterpret_cast<void *>(1);
	int CreateAnswer = Platform::DD_OK;
	Platform::DDCaps Caps;
	int CapsAnswer = Platform::DD_OK;
	unsigned CapsSize = 0;
	bool HelNull = false;
};

// The hooks' doubles.
FakeDD2 * nextDD2 = nullptr;
ClassID hookAsked{};
Platform::IDirectDraw * hookObject = nullptr;
std::vector<std::unique_ptr<FakeTexture2>> textures;
std::vector<ClassID> surfaceAsked;
std::vector<std::pair<Platform::IDirectDrawSurface *, Platform::IDirectDrawSurface *>> attaches;
std::vector<std::pair<Platform::IDirectDrawSurface *, Platform::IDirectDrawSurface *>> detaches;
unsigned detachFlags = 0xFFFF;

int QueryDD(Platform::IDirectDraw * object, ClassID const & interfaceId, void ** object2)
{
	hookObject = object;
	hookAsked = interfaceId;
	*object2 = nextDD2;
	return nextDD2 != nullptr ? Platform::DD_OK : Platform::E_NOINTERFACE;
}

int QuerySurface(Platform::IDirectDrawSurface * surface, ClassID const & interfaceId, void ** object)
{
	(void)surface;
	surfaceAsked.push_back(interfaceId);
	textures.push_back(std::make_unique<FakeTexture2>("texture"));
	*object = static_cast<Platform::IDirect3DTexture2 *>(textures.back().get());
	return Platform::DD_OK;
}

int Attach(Platform::IDirectDrawSurface * surface, Platform::IDirectDrawSurface * attached)
{
	attaches.emplace_back(surface, attached);
	return Platform::DD_OK;
}

int Detach(Platform::IDirectDrawSurface * surface, unsigned flags, Platform::IDirectDrawSurface * attached)
{
	detaches.emplace_back(surface, attached);
	detachFlags = flags;
	return Platform::DD_OK;
}

void Use_Hooks()
{
	Platform::QueryDirectDraw = &QueryDD;
	Platform::QuerySurface = &QuerySurface;
	Platform::AddAttachedSurface = &Attach;
	Platform::DeleteAttachedSurface = &Detach;
}

void Forget_Objects()
{
	Platform::DirectDraw2 = nullptr;
	Platform::Direct3D = nullptr;
	Platform::Direct3DDevice = nullptr;
	Platform::Direct3DViewport = nullptr;
	Direct3D::GlowTexture = nullptr;
	Direct3D::ZBufferTexture = nullptr;
	Direct3D::ExtraTexture = nullptr;
	Direct3D::Triangles = nullptr;
	Direct3D::AttachedTarget = nullptr;
}

void TestDefaults()
{
	// The shim fails by default: no IDirectDraw2, nothing made.
	FakeDirectDraw ddraw;
	Platform::DirectDraw = &ddraw;
	int const answer = Direct3D::Init();
	Check("default: E_NOINTERFACE", answer == Platform::E_NOINTERFACE);
	Check("default: no DirectDraw 2", Platform::DirectDraw2 == nullptr && Platform::Direct3D == nullptr);
	Check("default: IsUseable clear", !Direct3D::IsUseable);
	void * object = &ddraw;
	Check("default surface query", Platform::QuerySurface(nullptr, Platform::IID_IDirect3DTexture2, &object)
		== Platform::E_NOINTERFACE && object == nullptr);
	Check("default attach", Platform::AddAttachedSurface(nullptr, nullptr) == Platform::DDERR_UNSUPPORTED
		&& Platform::DeleteAttachedSurface(nullptr, 0, nullptr) == Platform::DDERR_UNSUPPORTED);
	Platform::DirectDraw = nullptr;
}

void TestInit()
{
	Use_Hooks();
	FakeDirectDraw ddraw;
	Platform::DirectDraw = &ddraw;
	FakeDD2 dd2;
	nextDD2 = &dd2;
	Check("init: 0", Direct3D::Init() == 0);
	Check("init: asked the DirectDraw object for IDirectDraw2", hookObject == &ddraw
		&& Same(hookAsked, Platform::IID_IDirectDraw2) && hookAsked.Data1 == 0xB3A6F3E0u);
	Check("init: asked IDirectDraw2 for IDirect3D2", Same(dd2.Asked, Platform::IID_IDirect3D2)
		&& dd2.Asked.Data1 == 0x6AAE1EC1u);
	Check("init: the objects kept", Platform::DirectDraw2 == &dd2 && Platform::Direct3D == &dd2.D3D);
	Check("init: caps of 0x13C, no emulation's", dd2.CapsSize == 0x13C && dd2.HelNull);

	// Each capability missing: -1.
	unsigned const surfaceBits[] = {Platform::DDSCAPS_3DDEVICE, Platform::DDSCAPS_TEXTURE, Platform::DDSCAPS_ZBUFFER};
	for (unsigned bit : surfaceBits) {
		dd2.Caps.Rest2[0x10] &= ~bit;
		Check("init: a surface cap missing", Direct3D::Init() == -1);
		dd2.Caps.Rest2[0x10] |= bit;
	}
	dd2.Caps.Caps = 0;
	Check("init: no 3D", Direct3D::Init() == -1);
	dd2.Caps.Caps = Platform::DDCAPS_3D;
	dd2.Caps.Rest[0xC] = 0x200;
	Check("init: no 16-bit z-buffer", Direct3D::Init() == -1);
	dd2.Caps.Rest[0xC] = Platform::DDBD_16;
	dd2.CapsAnswer = 0x123;
	Check("init: GetCaps failing: -1", Direct3D::Init() == -1);
	dd2.CapsAnswer = Platform::DD_OK;
	dd2.QueryAnswer = 0x4567;
	Check("init: IDirect3D2 refused: answered", Direct3D::Init() == 0x4567);
	Forget_Objects();
	nextDD2 = nullptr;
	Platform::DirectDraw = nullptr;
}

void TestDeviceCaps()
{
	FakeDevice2 device;
	Platform::Direct3DDevice = &device;
	Check("device caps: 0", Direct3D::Check_Device_Caps() == 0);
	Check("device caps: both of 0xFC", device.HalSize == 0xFC && device.HelSize == 0xFC);
	Platform::D3DDeviceDesc const good = device.Hal;
	auto const without = [&](auto change) {
		device.Hal = good;
		change(device.Hal);
		return Direct3D::Check_Device_Caps();
	};
	Check("device caps: a flag missing", without([](Platform::D3DDeviceDesc & d) { d.Flags = 0x1C2; }) == -1);
	Check("device caps: not RGB", without([](Platform::D3DDeviceDesc & d) { d.ColorModel = 0x101; }) == -1);
	Check("device caps: no TL vertices", without([](Platform::D3DDeviceDesc & d) { d.DevCaps = 0x200; }) == -1);
	Check("device caps: no video textures", without([](Platform::D3DDeviceDesc & d) { d.DevCaps = 0x400; }) == -1);
	Check("device caps: no 16-bit render", without([](Platform::D3DDeviceDesc & d) { d.DeviceRenderBitDepth = 0x800; }) == -1);
	Check("device caps: no 16-bit z", without([](Platform::D3DDeviceDesc & d) { d.DeviceZBufferBitDepth = 0; }) == -1);
	Check("device caps: z test less-equal is enough",
		without([](Platform::D3DDeviceDesc & d) { d.TriCaps.ZCmpCaps = 0x8; }) == 0);
	Check("device caps: no z test", without([](Platform::D3DDeviceDesc & d) { d.TriCaps.ZCmpCaps = 0x105; }) == -1);
	Check("device caps: no source one", without([](Platform::D3DDeviceDesc & d) { d.TriCaps.SrcBlendCaps = 0x1; }) == -1);
	Check("device caps: no dest one", without([](Platform::D3DDeviceDesc & d) { d.TriCaps.DestBlendCaps = 0x4; }) == -1);
	Check("device caps: narrow textures", without([](Platform::D3DDeviceDesc & d) { d.MaxTextureWidth = 0xFF; }) == -1);
	Check("device caps: short textures", without([](Platform::D3DDeviceDesc & d) { d.MaxTextureHeight = 0xFF; }) == -1);
	device.Hal = good;
	device.CapsAnswer = 0x9999;
	Check("device caps: GetCaps failing answered", Direct3D::Check_Device_Caps() == 0x9999);
	Platform::Direct3DDevice = nullptr;
}

// The 5-6-5 shifts.
void Shifts565()
{
	Drawing::RedShiftRight = 3;
	Drawing::RedShiftLeft = 11;
	Drawing::GreenShiftRight = 2;
	Drawing::GreenShiftLeft = 5;
	Drawing::BlueShiftRight = 3;
	Drawing::BlueShiftLeft = 0;
}

void TestCreateDevice()
{
	Use_Hooks();
	Shifts565();
	FakeDD2 dd2;
	Platform::DirectDraw2 = &dd2;
	Platform::Direct3D = &dd2.D3D;
	FakeDDSurface screen(800, 600);
	DSurface composite(&screen);
	Surface * const oldComposite = DSurface::Composite;
	DSurface::Composite = &composite;

	Check("device: 0", Direct3D::Create_Device() == 0);
	FakeD3D2 & d3d = dd2.D3D;
	Check("device: the HAL device into the composite's surface", Same(d3d.DeviceId, Platform::IID_IDirect3DHALDevice)
		&& d3d.DeviceId.Data1 == 0x84E63DE0u && d3d.DeviceSurface == &screen && Platform::Direct3DDevice == &d3d.Device);
	Check("device: caps checked", d3d.Device.CapsCalls == 1);
	Check("device: the viewport made and added", Platform::Direct3DViewport == &d3d.Viewport && d3d.ViewportOuter == nullptr
		&& d3d.Device.Added == &d3d.Viewport && d3d.Device.Current == &d3d.Viewport);
	Platform::D3DViewport2 const & view = d3d.Viewport.Data;
	Check("device: the viewport's extent", d3d.Viewport.Sets == 1 && view.Size == 0x2C && view.X == 0 && view.Y == 0
		&& view.Width == 800 && view.Height == 600 && view.ClipX == 0.0f && view.ClipY == 0.0f
		&& view.ClipWidth == 800.0f && view.ClipHeight == 600.0f && view.MinZ == 0.0f && view.MaxZ == 1.0f);

	// The glow: a 256 x 256 texture in video memory.
	Check("device: two surfaces made", dd2.Descs.size() == 2 && dd2.Outer == nullptr);
	Platform::DDSurfaceDesc const & glowDesc = dd2.Descs[0];
	Check("glow: the description", glowDesc.Size == 0x6C && glowDesc.Flags == 7 && glowDesc.Width == 256
		&& glowDesc.Height == 256 && glowDesc.Caps == 0x5000 && glowDesc.RefreshRate == 0);
	D3DTextureClass * const glow = Direct3D::GlowTexture;
	Check("glow: kept", glow != nullptr && glow->Type == 0 && glow->Surface == dd2.Surfaces[0].get()
		&& glow->Texture == textures.at(0).get() && Same(surfaceAsked.at(0), Platform::IID_IDirect3DTexture2)
		&& surfaceAsked.at(0).Data1 == 0x93281502u);
	FakeDDSurface & glowSurface = *dd2.Surfaces[0];
	Check("glow: locked 0x821, unlocked", glowSurface.Locks == 1 && glowSurface.LastLockFlags == 0x821
		&& glowSurface.Unlocks == 1 && glowSurface.LastUnlocked == nullptr);
	// Pixel (x, y) of the glow is word (x + 128, y + 128).
	auto const glowAt = [&](int x, int y) { return glowSurface.Word(x + 128, y + 128); };
	Check("glow: centre 400 -> 255", glowAt(0, 0) == 0xFFFF);
	Check("glow: corner 181.02 * 3 -> 0", glowAt(-128, -128) == 0);
	Check("glow: (50, 0) 150 -> 250", glowAt(50, 0) == 0xFFDF);
	Check("glow: (0, -128) 384 -> 16", glowAt(0, -128) == 0x1082);
	Check("glow: (-60, 80) 300 -> 100", glowAt(-60, 80) == 0x632C);
	Check("glow: (-100, -50) 335.41 -> 65", glowAt(-100, -50) == 0x4208);
	Check("glow: (127, 127) 538.8 -> 0", glowAt(127, 127) == 0);

	// The z-buffer the size of the screen, filled with the farthest depth.
	Platform::DDSurfaceDesc const & zDesc = dd2.Descs[1];
	Check("z-buffer: the description", zDesc.Size == 0x6C && zDesc.Flags == 0x47 && zDesc.Width == 800
		&& zDesc.Height == 600 && zDesc.Caps == 0x24000 && zDesc.RefreshRate == 16);
	D3DTextureClass * const zbuffer = Direct3D::ZBufferTexture;
	FakeDDSurface & zSurface = *dd2.Surfaces[1];
	Check("z-buffer: kept, no texture", zbuffer != nullptr && zbuffer->Type == 1 && zbuffer->Surface == &zSurface
		&& zbuffer->Texture == nullptr && textures.size() == 1);
	Check("z-buffer: the depth fill", zSurface.Blts == 1 && zSurface.LastFlags == 0x2000000 && zSurface.HadFX
		&& zSurface.LastFXSize == 100 && zSurface.LastFill == 0xFFFFFFFFu && zSurface.LastSource == nullptr);
	Check("device: the triangle list", Direct3D::Triangles != nullptr && Direct3D::Triangles->Count == 0);

	// Torn down: everything deleted and released, in order.
	releases.clear();
	screen.Releases = 0;
	Direct3D::Shutdown();
	std::vector<std::string> const order = {"texture", "viewport", "device", "d3d", "dd2"};
	Check("shutdown: the releases in order", releases == order);
	Check("shutdown: the texture surfaces released", glowSurface.Releases == 1 && zSurface.Releases == 1);
	Check("shutdown: everything forgotten", Direct3D::GlowTexture == nullptr && Direct3D::ZBufferTexture == nullptr
		&& Direct3D::Triangles == nullptr && Platform::Direct3DViewport == nullptr
		&& Platform::Direct3DDevice == nullptr && Platform::Direct3D == nullptr && Platform::DirectDraw2 == nullptr);
	releases.clear();
	Direct3D::Shutdown();
	Check("shutdown: nothing twice", releases.empty());

	// Failures.
	Platform::DirectDraw2 = &dd2;
	Platform::Direct3D = &dd2.D3D;
	d3d.DeviceAnswer = 0x31;
	Check("device: CreateDevice answered", Direct3D::Create_Device() == 0x31);
	d3d.DeviceAnswer = Platform::DD_OK;
	d3d.Device.Hal.MaxTextureWidth = 0x80;
	Check("device: short caps: -1", Direct3D::Create_Device() == -1);
	d3d.Device.Hal.MaxTextureWidth = 0x100;
	d3d.ViewportAnswer = 0x32;
	Check("device: CreateViewport answered", Direct3D::Create_Device() == 0x32);
	d3d.ViewportAnswer = Platform::DD_OK;
	d3d.Device.AddAnswer = 0x33;
	Check("device: AddViewport answered", Direct3D::Create_Device() == 0x33);
	d3d.Device.AddAnswer = Platform::DD_OK;
	d3d.Viewport.SetAnswer = 0x34;
	Check("device: SetViewport2 answered", Direct3D::Create_Device() == 0x34);
	d3d.Viewport.SetAnswer = Platform::DD_OK;
	screen.DescAnswer = 0x35;
	Check("device: the description answered", Direct3D::Create_Device() == 0x35);
	screen.DescAnswer = Platform::DD_OK;
	// A glow that is not made (CreateSurface fails) cannot load: 3, the
	// glow kept, no z-buffer made.
	Direct3D::GlowTexture = nullptr;
	dd2.Surfaces.clear();
	dd2.Descs.clear();
	Direct3D::ZBufferTexture = nullptr;
	Direct3D::Triangles = nullptr;
	dd2.CreateAnswer = 0x36;
	Check("device: the glow not loaded: 3", Direct3D::Create_Device() == 3 && Direct3D::GlowTexture != nullptr
		&& Direct3D::GlowTexture->Surface == nullptr && Direct3D::ZBufferTexture == nullptr);
	delete Direct3D::GlowTexture;
	Direct3D::GlowTexture = nullptr;
	dd2.CreateAnswer = Platform::DD_OK;

	// No composite surface: the executable faults; FIX D3DNoCompositeSurface
	// answers -1.
	if constexpr (Fixes::Enabled) {
		DSurface::Composite = nullptr;
		Check("device: no composite: -1 (fix)", Direct3D::Create_Device() == -1);
	}
	composite.VideoSurfacePtr = nullptr; // the screen is the test's
	DSurface::Composite = oldComposite;
	Forget_Objects();
	textures.clear();
	surfaceAsked.clear();
}

void TestTextureLoad()
{
	Use_Hooks();
	FakeDD2 dd2;
	Platform::DirectDraw2 = &dd2;

	// No surface: -1. No DirectDraw 2: no surface either.
	Platform::DirectDraw2 = nullptr;
	{
		D3DTextureClass none(4, 4, 0);
		Check("texture: no DirectDraw 2, no surface", none.Surface == nullptr && none.Texture == nullptr
			&& none.Description.Width == 4 && none.Description.Caps == 0x5000);
		Check("texture: load without a surface: -1", none.Load(nullptr) == -1);
	}
	Platform::DirectDraw2 = &dd2;

	// A texture: Height rows of the lock's pitch copied.
	{
		D3DTextureClass texture(2, 2, 0);
		FakeDDSurface & surface = *dd2.Surfaces.back();
		unsigned short const pixels[4] = {1, 2, 3, 4};
		Check("texture: loaded", texture.Load(pixels) == 0);
		Check("texture: the pixels", surface.Word(0, 0) == 1 && surface.Word(1, 0) == 2 && surface.Word(0, 1) == 3
			&& surface.Word(1, 1) == 4);
		Check("texture: null pixels: just the lock", texture.Load(nullptr) == 0 && surface.Locks == 2 && surface.Unlocks == 2);
		surface.LockAnswer = 0x40;
		Check("texture: lock failing: 1", texture.Load(pixels) == 1 && surface.Unlocks == 2);
		surface.LockAnswer = Platform::DD_OK;
		releases.clear();
	}
	Check("texture: the destructor releases texture then surface", releases.size() == 1 && releases[0] == "texture"
		&& dd2.Surfaces.back()->Releases == 1);

	// A z-buffer: the depth buffer's words, 0 where the alpha is below 8.
	// Row r of the texture is buffer row r - Bounds.Y: with Bounds.Y -1,
	// buffer row 1 then row 2 (past the tail: wrapped to row 0). The depth
	// ring starts one word in (BufferOffset 2), so its runs wrap too:
	// depth words 5, 6, 7, 0 then 1, 2, 3, 4; alpha words 4 to 7 then 0
	// to 3. By hand: alpha 7 at words 2 and 5 blanks out[1] and out[6].
	ZBuffer depth(RectangleStruct{0, 0, 4, 2});
	ABuffer alpha(RectangleStruct{0, 0, 4, 2});
	auto * const depthWords = static_cast<unsigned short *>(depth.BufferHead);
	auto * const alphaWords = static_cast<unsigned short *>(alpha.BufferHead);
	for (int i = 0; i < 8; ++i) {
		depthWords[i] = static_cast<unsigned short>(0x100 + i);
		alphaWords[i] = static_cast<unsigned short>(i == 2 || i == 5 ? 7 : 8);
	}
	depth.Bounds.Y = -1;
	alpha.Bounds.Y = -1;
	depth.BufferOffset = 2;
	{
		D3DTextureClass zbuffer(4, 2, 1);
		FakeDDSurface & surface = *dd2.Surfaces.back();
		Check("z texture: the depth fill blit", surface.Blts == 1 && surface.LastFlags == Platform::DDBLT_DEPTHFILL
			&& surface.LastFXSize == 100 && surface.LastFill == 0xFFFFFFFFu);
		Check("z texture: no texture interface", zbuffer.Texture == nullptr && zbuffer.Description.Flags == 0x47
			&& zbuffer.Description.RefreshRate == 16 && zbuffer.Description.Caps == 0x24000);
		// Without the buffers: locked and unlocked, nothing copied.
		surface.FillWords(0xAAAA);
		Check("z texture: no buffers", zbuffer.Load(nullptr) == 0 && surface.Word(0, 0) == 0xAAAA && surface.Locks == 1
			&& surface.Unlocks == 1);
		ZBuffer::Instance = &depth;
		Check("z texture: no alpha buffer: nothing", zbuffer.Load(nullptr) == 0 && surface.Word(0, 0) == 0xAAAA);
		ABuffer::Instance = &alpha;
		Check("z texture: loaded", zbuffer.Load(nullptr) == 0);
		unsigned short const expected[8] = {0x105, 0, 0x107, 0x100, 0x101, 0x102, 0, 0x104};
		bool ok = true;
		for (int i = 0; i < 8; ++i) {
			ok = ok && surface.Word(i % 4, i / 4) == expected[i];
		}
		Check("z texture: the words", ok);
		surface.LockAnswer = 0x41;
		Check("z texture: lock failing: 1", zbuffer.Load(nullptr) == 1);
		surface.LockAnswer = Platform::DD_OK;
		ZBuffer::Instance = nullptr;
		ABuffer::Instance = nullptr;
	}
	depth.ReleaseSurface();
	alpha.ReleaseSurface();

	// A z-copy: the z-buffer's 256 x 256 blitted in.
	{
		D3DTextureClass copy(256, 256, 2);
		FakeDDSurface & surface = *dd2.Surfaces.back();
		Check("z-copy: a texture", copy.Texture != nullptr);
		Check("z-copy: no z-buffer: -1", copy.Load(nullptr) == -1);
		D3DTextureClass zbuffer(256, 256, 1);
		Direct3D::ZBufferTexture = &zbuffer;
		surface.BltAnswer = 0x61;
		Check("z-copy: the blit's answer", copy.Load(nullptr) == 0x61 && surface.Blts == 1
			&& surface.LastSource == zbuffer.Surface && surface.LastFlags == Platform::DDBLT_ASYNC
			&& surface.LastFXSize == 100 && surface.LastFill == 0 && surface.LastSourceRect.Left == 0
			&& surface.LastSourceRect.Top == 0 && surface.LastSourceRect.Right == 256
			&& surface.LastSourceRect.Bottom == 256 && surface.Locks == 0);
		Direct3D::ZBufferTexture = nullptr;
	}
	Forget_Objects();
	textures.clear();
	surfaceAsked.clear();
}

void TestTriangles()
{
	D3DTriangle triangle;
	triangle.SetColor(0x1FF, 0x80, 0x3);
	Check("color: ARGB from the low bytes", triangle.Vertices[0].Color == 0xFFFF8003u
		&& triangle.Vertices[1].Color == 0xFFFF8003u && triangle.Vertices[2].Color == 0xFFFF8003u);
	Check("color: specular", triangle.Vertices[0].Specular == 0xFF000000u && triangle.Vertices[2].Specular == 0xFF000000u);
	triangle.SetVertex(1, 1.5f, 2.5f, 0.01f, 0.25f, 0.75f);
	Platform::D3DTLVertex const & v = triangle.Vertices[1];
	Check("vertex: set", v.X == 1.5f && v.Y == 2.5f && v.Z == 0.01f && v.U == 0.25f && v.V == 0.75f && v.RHW == 1.0f);
	Check("vertex: the others alone", triangle.Vertices[0].X == 0.0f && triangle.Vertices[2].RHW == 0.0f);

	auto * const list = new D3DTriangleList;
	Check("list: empty", list->Count == 0);
	Check("list: added", list->Add(triangle) == 0 && list->Count == 1 && list->Triangles[0].Vertices[1].Y == 2.5f);
	list->Count = 0x3FF;
	Check("list: the last one", list->Add(triangle) == 0 && list->Count == 0x400);
	Check("list: full: 1", list->Add(triangle) == 1 && list->Count == 0x400);
	list->~D3DTriangleList();
	Check("list: the destructor counts 0", list->Count == 0);
	::operator delete(list);
}

void TestDraw()
{
	Use_Hooks();
	FakeDD2 dd2;
	Platform::DirectDraw2 = &dd2;
	FakeDevice2 & device = dd2.D3D.Device;
	Platform::Direct3DDevice = &device;
	auto * const list = new D3DTriangleList;
	D3DTriangle triangle;
	list->Add(triangle);
	list->Add(triangle);
	FakeDDSurface target(8, 8);
	FakeDDSurface other(8, 8);

	Check("draw: no glow: -1", list->Draw(&target) == -1 && list->Count == 0);
	D3DTextureClass glow(256, 256, 0);
	D3DTextureClass zbuffer(8, 8, 1);
	Direct3D::GlowTexture = &glow;
	Check("draw: no z-buffer: -1", list->Draw(&target) == -1);
	Direct3D::ZBufferTexture = &zbuffer;
	Check("draw: no target: -1", list->Draw(nullptr) == -1);

	list->Add(triangle);
	list->Add(triangle);
	Check("draw: 0", list->Draw(&target) == 0 && list->Count == 0);
	Check("draw: the z-buffer attached to the target", attaches.size() == 1 && attaches[0].first == &target
		&& attaches[0].second == zbuffer.Surface && detaches.empty());
	Check("draw: the render target", device.Targets == 1 && device.Target == &target && device.TargetFlags == 0
		&& Direct3D::AttachedTarget == &target);
	auto * const glowTexture = static_cast<FakeTexture2 *>(glow.Texture);
	Check("draw: the glow's handle", glowTexture->Handles == 1 && glowTexture->LastDevice == &device);
	std::vector<std::pair<unsigned, unsigned>> const states = {
		{1, 0x77}, {7, 1}, {14, 0}, {17, 2}, {19, 2}, {20, 2}, {29, 0}, {27, 1}, {22, 1}};
	Check("draw: the render states", device.States == states);
	Check("draw: two triangle lists", device.Draws.size() == 2 && device.Draws[0] == list->Triangles[0].Vertices
		&& device.Draws[1] == list->Triangles[1].Vertices && device.LastPrimitive == 4 && device.LastVertexType == 3
		&& device.LastCount == 3 && device.LastFlags == 0);

	// The same target again: no attaching; nothing to draw: 0.
	device.States.clear();
	device.Draws.clear();
	Check("draw: again, empty", list->Draw(&target) == 0 && attaches.size() == 1 && device.Targets == 1
		&& device.Draws.empty() && device.States.size() == 9);

	// Another target: off the old one, onto the new one.
	list->Add(triangle);
	Check("draw: another target", list->Draw(&other) == 0 && detaches.size() == 1 && detaches[0].first == &target
		&& detaches[0].second == zbuffer.Surface && detachFlags == 0 && attaches.size() == 2
		&& attaches[1].first == &other && Direct3D::AttachedTarget == &other && device.Target == &other);

	// The extra texture's handle when there is one.
	D3DTextureClass extra(16, 16, 0);
	Direct3D::ExtraTexture = &extra;
	list->Draw(&other);
	auto * const extraTexture = static_cast<FakeTexture2 *>(extra.Texture);
	Check("draw: the extra texture's handle", extraTexture->Handles == 1 && glowTexture->Handles == 3);
	Direct3D::ExtraTexture = nullptr;

	// Failures.
	glowTexture->HandleAnswer = 0x70;
	device.States.clear();
	Check("draw: the handle refused", list->Draw(&other) == 0x70 && device.States.empty());
	glowTexture->HandleAnswer = Platform::DD_OK;
	device.FailState = 7;
	device.FailAnswer = 0x71;
	Check("draw: z test refused", list->Draw(&other) == 0x71 && device.States.size() == 2);
	device.FailState = 20;
	device.FailAnswer = 0x10;
	device.States.clear();
	list->Add(triangle);
	device.Draws.clear();
	Check("draw: a blending state refused: the OR, nothing drawn", list->Draw(&other) == 0x10
		&& device.States.size() == 9 && device.Draws.empty() && list->Count == 0);
	device.FailState = 0xFFFF;
	list->Add(triangle);
	list->Add(triangle);
	list->Add(triangle);
	device.FailDraw = 2;
	Check("draw: a triangle refused: answered, the rest not drawn", list->Draw(&other) == 0x55
		&& device.Draws.size() == 2);
	device.FailDraw = -1;
	device.TargetAnswer = 0x72;
	Check("draw: the render target refused", list->Draw(&target) == 0x72);

	delete list;
	Forget_Objects();
	attaches.clear();
	detaches.clear();
	// The textures' doubles outlive the textures (cleared by main).
}

// The display modes the enumeration hook hands out.
std::vector<Platform::DDSurfaceDesc> modes;
int enumAnswer = Platform::DD_OK;
unsigned enumFlags = 0xFFFF;
bool enumNullDesc = false;

int Enumerate(Platform::IDirectDraw * object, unsigned flags, Platform::DDSurfaceDesc * desc, void * context,
	Platform::EnumModesCallback callback)
{
	(void)object;
	enumFlags = flags;
	enumNullDesc = desc == nullptr;
	for (Platform::DDSurfaceDesc & mode : modes) {
		if (callback(&mode, context) == 0) {
			break;
		}
	}
	return enumAnswer;
}

Platform::DDSurfaceDesc Mode(unsigned width, unsigned height, unsigned bits)
{
	Platform::DDSurfaceDesc desc;
	desc.Size = 0x6C;
	desc.Width = width;
	desc.Height = height;
	desc.PixelFormat.RGBBitCount = bits;
	return desc;
}

void TestDisplayModes()
{
	Check("modes: no DirectDraw: null", Get_Display_Modes(640, 480, 1024, 768, 16) == nullptr);
	FakeDirectDraw ddraw;
	Platform::DirectDraw = &ddraw;
	auto const oldEnum = Platform::EnumDisplayModes;
	Platform::EnumDisplayModes = &Enumerate;
	Check("modes: none listed: null", Get_Display_Modes(640, 480, 1024, 768, 16) == nullptr && enumFlags == 0
		&& enumNullDesc);
	modes = {Mode(1024, 768, 16), Mode(800, 600, 32), Mode(640, 400, 16), Mode(800, 600, 16), Mode(1280, 1024, 16),
		Mode(320, 200, 16), Mode(1024, 600, 16), Mode(640, 480, 16), Mode(1152, 864, 16), Mode(640, 480, 8),
		Mode(1600, 1200, 16), Mode(1024, 480, 16)};
	int * const sizes = Get_Display_Modes(640, 480, 1024, 768, 16);
	int const expected[] = {640, 480, 800, 600, 1024, 480, 1024, 600, 1024, 768, 0};
	bool ok = sizes != nullptr;
	for (int i = 0; ok && i < 11; ++i) {
		ok = sizes[i] == expected[i];
	}
	Check("modes: the matches sorted, then 0 (twelve listed: the vector grew)", ok);
	::operator delete(sizes);
	Check("modes: none in range: null", Get_Display_Modes(2000, 2000, 4096, 4096, 16) == nullptr);
	enumAnswer = 0x50;
	Check("modes: the enumeration failing: null", Get_Display_Modes(640, 480, 1024, 768, 16) == nullptr);
	enumAnswer = Platform::DD_OK;

	// The callback: a copy added, 1 always; a vector that cannot grow
	// takes nothing.
	DynamicVectorClass<Platform::DDSurfaceDesc *> list(0, nullptr);
	Platform::DDSurfaceDesc mode = Mode(1, 2, 3);
	Check("collect: 1", Collect_Display_Mode(&mode, &list) == 1 && list.Count == 1 && list.Items[0] != &mode
		&& list.Items[0]->Width == 1 && list.Items[0]->Height == 2 && list.Items[0]->PixelFormat.RGBBitCount == 3);
	::operator delete(list.Items[0]);
	list.Count = 0;
	DynamicVectorClass<Platform::DDSurfaceDesc *> fixed(0, nullptr);
	fixed.CapacityIncrement = 0;
	Check("collect: no growth: nothing, still 1", Collect_Display_Mode(&mode, &fixed) == 1 && fixed.Count == 0);

	modes.clear();
	Platform::EnumDisplayModes = oldEnum;
	Platform::DirectDraw = nullptr;
}

void TestDispose()
{
	// With AllowDirect3D set the layer goes first, even when the surfaces
	// were disposed of already.
	FakeDD2 dd2;
	Platform::DirectDraw2 = &dd2;
	Direct3D::Triangles = new D3DTriangleList;
	DSurface::AllowDirect3D = true;
	DirectDrawWrap::Disposed = true;
	releases.clear();
	DirectDrawWrap::DisposeOfStuff();
	Check("dispose: the layer torn down", Direct3D::Triangles == nullptr && Platform::DirectDraw2 == nullptr
		&& releases.size() == 1 && releases[0] == "dd2");
	// Without it: untouched.
	DSurface::AllowDirect3D = false;
	Platform::DirectDraw2 = &dd2;
	releases.clear();
	DirectDrawWrap::DisposeOfStuff();
	Check("dispose: no Direct3D: left alone", Platform::DirectDraw2 == &dd2 && releases.empty());
	Platform::DirectDraw2 = nullptr;
	DirectDrawWrap::Disposed = false;
}

} // namespace

int main()
{
	TestDefaults();
	TestInit();
	TestDeviceCaps();
	TestCreateDevice();
	TestTextureLoad();
	TestTriangles();
	TestDraw();
	textures.clear();
	surfaceAsked.clear();
	TestDisplayModes();
	TestDispose();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w24a_d3d: all passed\n");
	return 0;
}
