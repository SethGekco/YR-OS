// The Direct3D shim's Windows path (wave 28e): platform/d3d.h's hooks
// (QueryDirectDraw, QuerySurface, AddAttachedSurface,
// DeleteAttachedSurface) and the interfaces they lead to (IDirectDraw2,
// IDirect3D2, the HAL device, its viewport, a texture). On Windows each is
// checked against what Direct3D answers directly (a device's description
// from a chain made without the shim) or the effect it leaves (an attached
// z-buffer, the pixels a triangle draws), on this test's own window and
// surfaces, all released. The prefix's null display driver gives Direct3D a
// HAL device that draws. On the host, and on a test's double, the host's
// answers. Expected values by hand.
#include "platform/d3d.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include "platform/directxnative.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

class DoubleDirectDraw final : public Platform::IDirectDraw
{
public:
	int CreateSurface(Platform::DDSurfaceDesc *, Platform::IDirectDrawSurface ** surface, void *) override
	{
		*surface = nullptr;
		return 1;
	}
};

class DoubleSurface final : public Platform::IDirectDrawSurface
{
public:
	unsigned Release() override { return 0; }
	int Blt(Platform::DDRect *, IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override { return 0; }
	int GetBltStatus(unsigned) override { return 0; }
	int GetSurfaceDesc(Platform::DDSurfaceDesc *) override { return 0; }
	int IsLost() override { return 0; }
	int Lock(Platform::DDRect *, Platform::DDSurfaceDesc *, unsigned, void *) override { return 0; }
	int Restore() override { return 0; }
	int SetClipper(Platform::IDirectDrawClipper *) override { return 0; }
	int Unlock(void *) override { return 0; }
};

// The hooks on a test's double answer as on the host.
void Host_Answers()
{
	DoubleDirectDraw dd;
	DoubleSurface surface;
	DoubleSurface other;
	void * object = &dd;
	Check("QueryDirectDraw stand-in",
		Platform::QueryDirectDraw(&dd, Platform::IID_IDirectDraw2, &object) == static_cast<int>(0x80004002u)
			&& object == nullptr);
	object = &dd;
	Check("QuerySurface stand-in",
		Platform::QuerySurface(&surface, Platform::IID_IDirect3DTexture2, &object) == static_cast<int>(0x80004002u)
			&& object == nullptr);
	Check("AddAttachedSurface stand-in", Platform::AddAttachedSurface(&surface, &other) == static_cast<int>(0x80004001u));
	Check("DeleteAttachedSurface stand-in",
		Platform::DeleteAttachedSurface(&surface, 0, &other) == static_cast<int>(0x80004001u));
}

#ifdef _WIN32

Platform::IDirectDrawSurface * Make(Platform::IDirectDraw2 * dd2, unsigned flags, unsigned caps, unsigned size)
{
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	desc.Flags = flags;
	desc.Width = size;
	desc.Height = size;
	desc.Caps = caps;
	desc.RefreshRate = 16; // dwZBufferBitDepth with DDSD_ZBUFFERBITDEPTH
	Platform::IDirectDrawSurface * surface = nullptr;
	Check("CreateSurface", dd2->CreateSurface(&desc, &surface, nullptr) == DD_OK && surface != nullptr);
	return surface;
}

bool Has_Z(Platform::IDirectDrawSurface * target, Platform::IDirectDrawSurface * z)
{
	DDSCAPS caps;
	caps.dwCaps = DDSCAPS_ZBUFFER;
	::IDirectDrawSurface * found = nullptr;
	Platform::Native::Of(target)->GetAttachedSurface(&caps, &found);
	bool const has = found != nullptr && found == Platform::Native::Of(z);
	if (found != nullptr) {
		found->Release();
	}
	return has;
}

// The HAL device's description as Direct3D answers it without the shim:
// a chain of its own, released before the shim's is made (one device a
// DirectDraw object).
bool Direct_Device_Caps(D3DDEVICEDESC & hal)
{
	static GUID const iidDirectDraw2 = {0xB3A6F3E0, 0x2B43, 0x11CF, {0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}};
	static GUID const iidDirect3D2 = {0x6AAE1EC1, 0x662A, 0x11D0, {0x88, 0x9D, 0x00, 0xAA, 0x00, 0xBB, 0xB7, 0x6A}};
	static GUID const halDevice = {0x84E63DE0, 0x46AA, 0x11CF, {0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E}};
	bool ok = false;
	::IDirectDraw * dd = nullptr;
	if (::DirectDrawCreate(nullptr, &dd, nullptr) != DD_OK) {
		return false;
	}
	dd->SetCooperativeLevel(nullptr, DDSCL_NORMAL);
	::IDirectDraw2 * dd2 = nullptr;
	::IDirect3D2 * d3d = nullptr;
	dd->QueryInterface(iidDirectDraw2, reinterpret_cast<void **>(&dd2));
	if (dd2 != nullptr) {
		dd2->QueryInterface(iidDirect3D2, reinterpret_cast<void **>(&d3d));
	}
	if (d3d != nullptr) {
		DDSURFACEDESC desc;
		std::memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);
		desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
		desc.dwWidth = 64;
		desc.dwHeight = 64;
		desc.ddsCaps.dwCaps = DDSCAPS_3DDEVICE | DDSCAPS_OFFSCREENPLAIN;
		::IDirectDrawSurface * target = nullptr;
		dd2->CreateSurface(&desc, &target, nullptr);
		::IDirect3DDevice2 * device = nullptr;
		if (target != nullptr) {
			d3d->CreateDevice(halDevice, target, &device);
		}
		if (device != nullptr) {
			D3DDEVICEDESC hel;
			std::memset(&hal, 0, sizeof(hal));
			std::memset(&hel, 0, sizeof(hel));
			hal.dwSize = 0xFC;
			hel.dwSize = 0xFC;
			ok = device->GetCaps(&hal, &hel) == D3D_OK;
			device->Release();
		}
		if (target != nullptr) {
			target->Release();
		}
		d3d->Release();
	}
	if (dd2 != nullptr) {
		dd2->Release();
	}
	dd->Release();
	return ok;
}

void Draw(Platform::IDirect3D2 * d3d, Platform::IDirectDraw2 * dd2, Platform::IDirectDrawSurface * target,
	Platform::IDirectDrawSurface * z)
{
	Platform::IDirect3DDevice2 * device = nullptr;
	Check("CreateDevice", d3d->CreateDevice(Platform::IID_IDirect3DHALDevice, target, &device) == DD_OK && device != nullptr);
	if (device == nullptr) {
		return;
	}
	D3DDEVICEDESC direct;
	bool const haveDirect = Direct_Device_Caps(direct);
	Check("device caps directly", haveDirect);
	Platform::D3DDeviceDesc hal{};
	Platform::D3DDeviceDesc hel{};
	hal.Size = 0xFC;
	hel.Size = 0xFC;
	Check("device GetCaps", device->GetCaps(&hal, &hel) == DD_OK);
	Check("device GetCaps as Direct3D", haveDirect && hal.Flags == direct.dwFlags && hal.DevCaps == direct.dwDevCaps
		&& hal.ColorModel == static_cast<unsigned>(direct.dcmColorModel)
		&& hal.TriCaps.ZCmpCaps == direct.dpcTriCaps.dwZCmpCaps
		&& hal.DeviceRenderBitDepth == direct.dwDeviceRenderBitDepth && hal.Size == 0xFC);

	Platform::IDirect3DViewport2 * viewport = nullptr;
	Check("CreateViewport", d3d->CreateViewport(&viewport, nullptr) == DD_OK && viewport != nullptr);
	if (viewport != nullptr) {
		Check("AddViewport", device->AddViewport(viewport) == DD_OK);
		Platform::D3DViewport2 view;
		view.Size = 0x2C;
		view.Width = 64;
		view.Height = 64;
		view.ClipX = -1.0f;
		view.ClipY = 1.0f;
		view.ClipWidth = 2.0f;
		view.ClipHeight = 2.0f;
		view.MinZ = 0.0f;
		view.MaxZ = 1.0f;
		Check("SetViewport2", viewport->SetViewport2(&view) == DD_OK);
		Platform::D3DViewport2 wrong = view;
		wrong.Size = 0;
		Check("SetViewport2 refused as Direct3D refuses", viewport->SetViewport2(&wrong) == DDERR_INVALIDPARAMS);
		Check("SetCurrentViewport", device->SetCurrentViewport(viewport) == DD_OK);
	}
	Check("SetRenderTarget", device->SetRenderTarget(target, 0) == DD_OK);

	// A texture's handle for the device.
	Platform::IDirectDrawSurface * texture = Make(dd2, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT, DDSCAPS_TEXTURE, 64);
	if (texture != nullptr) {
		void * object = nullptr;
		Check("QuerySurface", Platform::QuerySurface(texture, Platform::IID_IDirect3DTexture2, &object) == DD_OK
			&& object != nullptr);
		auto * const texture2 = static_cast<Platform::IDirect3DTexture2 *>(object);
		if (texture2 != nullptr) {
			unsigned handle = 0;
			Check("GetHandle", texture2->GetHandle(device, &handle) == DD_OK && handle != 0);
			Check("TEXTUREHANDLE", device->SetRenderState(Platform::D3DRENDERSTATE_TEXTUREHANDLE, handle) == DD_OK);
			Check("TEXTUREHANDLE 0", device->SetRenderState(Platform::D3DRENDERSTATE_TEXTUREHANDLE, 0) == DD_OK);
			Check("texture Release", texture2->Release() >= 1);
		}
		object = texture;
		Check("QuerySurface another interface",
			Platform::QuerySurface(texture, Platform::IID_IDirectDraw2, &object) == E_NOINTERFACE && object == nullptr);
		Check("texture surface Release", texture->Release() == 0);
	}

	// A red triangle over the whole target, without z.
	Check("ZENABLE", device->SetRenderState(Platform::D3DRENDERSTATE_ZENABLE, 0) == DD_OK);
	Check("CULLMODE", device->SetRenderState(Platform::D3DRENDERSTATE_CULLMODE, Platform::D3DCULL_NONE) == DD_OK);
	Platform::D3DTLVertex vertices[3];
	float const corners[3][2] = {{-10.0f, -10.0f}, {200.0f, -10.0f}, {-10.0f, 200.0f}};
	for (int i = 0; i < 3; ++i) {
		vertices[i].X = corners[i][0];
		vertices[i].Y = corners[i][1];
		vertices[i].Z = 0.5f;
		vertices[i].RHW = 1.0f;
		vertices[i].Color = 0xFFFF0000;
	}
	Check("BeginScene", device->BeginScene() == DD_OK);
	Check("DrawPrimitive",
		device->DrawPrimitive(Platform::D3DPT_TRIANGLELIST, Platform::D3DVT_TLVERTEX, vertices, 3, 0) == DD_OK);
	Check("EndScene", device->EndScene() == DD_OK);
	DDSURFACEDESC locked;
	std::memset(&locked, 0, sizeof(locked));
	locked.dwSize = sizeof(locked);
	::IDirectDrawSurface * const real = Platform::Native::Of(target);
	if (real->Lock(nullptr, &locked, DDLOCK_WAIT, nullptr) == DD_OK) {
		unsigned pixel = 0;
		std::memcpy(&pixel, static_cast<char *>(locked.lpSurface) + 20 * locked.lPitch + 20 * 4, 4);
		real->Unlock(locked.lpSurface);
		Check("the triangle is drawn", (pixel & 0x00FFFFFF) == 0x00FF0000);
	} else {
		Check("target Lock", false);
	}

	if (viewport != nullptr) {
		viewport->Release();
	}
	Check("device Release", device->Release() == 0);
	(void)z;
}

void Real_Direct3D()
{
	Platform::IDirectDraw * dd = nullptr;
	Check("DirectDrawCreate", Platform::DirectDrawCreate(&dd) == DD_OK && dd != nullptr);
	if (dd == nullptr) {
		return;
	}
	Check("SetCooperativeLevel", Platform::SetCooperativeLevel(dd, nullptr, DDSCL_NORMAL) == DD_OK);

	void * object = nullptr;
	Check("QueryDirectDraw", Platform::QueryDirectDraw(dd, Platform::IID_IDirectDraw2, &object) == DD_OK && object != nullptr);
	auto * const dd2 = static_cast<Platform::IDirectDraw2 *>(object);
	object = dd;
	Check("QueryDirectDraw another interface",
		Platform::QueryDirectDraw(dd, Platform::IID_IDirect3D2, &object) == E_NOINTERFACE && object == nullptr);
	if (dd2 == nullptr) {
		Platform::ReleaseDirectDraw(dd);
		return;
	}

	Platform::DDCaps caps{};
	caps.Size = 0x13C;
	DDCAPS direct;
	std::memset(&direct, 0, sizeof(direct));
	direct.dwSize = 0x13C;
	Check("GetCaps", dd2->GetCaps(&caps, nullptr) == DD_OK && Platform::Native::Of(dd)->GetCaps(&direct, nullptr) == DD_OK);
	Check("GetCaps as DirectDraw", caps.Caps == direct.dwCaps && (caps.Caps & DDCAPS_3D) != 0);

	Check("Direct3D null", Platform::Direct3D == nullptr);
	Check("QueryInterface", dd2->QueryInterface(Platform::IID_IDirect3D2, &object) == DD_OK && object != nullptr);
	auto * const d3d = static_cast<Platform::IDirect3D2 *>(object);
	Check("QueryInterface another interface",
		dd2->QueryInterface(Platform::IID_IDirectDraw2, &object) == E_NOINTERFACE && object == nullptr);

	Platform::IDirectDrawSurface * target = Make(dd2, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT,
		DDSCAPS_3DDEVICE | DDSCAPS_OFFSCREENPLAIN, 64);
	Platform::IDirectDrawSurface * z = Make(dd2, DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_ZBUFFERBITDEPTH,
		DDSCAPS_ZBUFFER | DDSCAPS_VIDEOMEMORY, 64);
	if (target != nullptr && z != nullptr) {
		Check("AddAttachedSurface", Platform::AddAttachedSurface(target, z) == DD_OK);
		Check("the z-buffer is attached", Has_Z(target, z));
		Check("DeleteAttachedSurface", Platform::DeleteAttachedSurface(target, 0, z) == DD_OK);
		Check("the z-buffer is taken off", !Has_Z(target, z));
		DoubleSurface doubled;
		Check("AddAttachedSurface of a double", Platform::AddAttachedSurface(target, &doubled) == static_cast<int>(0x88760082u));
		if (d3d != nullptr) {
			Draw(d3d, dd2, target, z);
		}
	}
	if (z != nullptr) {
		Check("z Release", z->Release() == 0);
	}
	if (target != nullptr) {
		Check("target Release", target->Release() == 0);
	}
	if (d3d != nullptr) {
		d3d->Release();
	}
	dd2->Release();
	Check("ReleaseDirectDraw", Platform::ReleaseDirectDraw(dd) == 0);
}

#endif

} // namespace

int main()
{
	Host_Answers();
#ifdef _WIN32
	Real_Direct3D();
#endif
	Check("no Direct3D objects", Platform::DirectDraw2 == nullptr && Platform::Direct3D == nullptr
		&& Platform::Direct3DDevice == nullptr && Platform::Direct3DViewport == nullptr);

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28e_d3d: ok\n");
	return 0;
}
