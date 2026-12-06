#include "platform/d3d.h"

#ifdef _WIN32
#include "platform/directxnative.h"

#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#include <d3d.h>
#endif

namespace Platform {

ClassID const IID_IDirectDraw2{0xB3A6F3E0, 0x2B43, 0x11CF, {0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}};
ClassID const IID_IDirect3D2{0x6AAE1EC1, 0x662A, 0x11D0, {0x88, 0x9D, 0x00, 0xAA, 0x00, 0xBB, 0xB7, 0x6A}};
ClassID const IID_IDirect3DHALDevice{0x84E63DE0, 0x46AA, 0x11CF, {0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E}};
ClassID const IID_IDirect3DTexture2{0x93281502, 0x8CF8, 0x11D0, {0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29}};

namespace {

#ifdef _WIN32

// The executable's Direct3D structures are the SDK's, word for word, in a
// 32-bit build: they are copied whole (D3DDEVICEDESC is longer in the SDK
// than DirectX 5's 0xFC bytes; Direct3D writes as many as `Size` says).
static_assert(sizeof(ClassID) == sizeof(GUID));
static_assert(sizeof(D3DViewport2) == sizeof(D3DVIEWPORT2));
static_assert(sizeof(D3DDeviceDesc) <= sizeof(D3DDEVICEDESC));

// DDERR_INVALIDOBJECT: an object this shim did not make (a test's double)
// given to a real one. Modelling: the game has only real objects.
HRESULT const NotReal = MAKE_DDHRESULT(130);

GUID Native_Id(ClassID const & id)
{
	GUID native;
	std::memcpy(&native, &id, sizeof(native));
	return native;
}

bool Same(ClassID const & a, ClassID const & b)
{
	return std::memcmp(&a, &b, sizeof(ClassID)) == 0;
}

class Texture2Adapter final : public IDirect3DTexture2
{
public:
	explicit Texture2Adapter(::IDirect3DTexture2 * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int GetHandle(IDirect3DDevice2 * device, unsigned * handle) override;

	::IDirect3DTexture2 * const Real;
};

class Viewport2Adapter final : public IDirect3DViewport2
{
public:
	explicit Viewport2Adapter(::IDirect3DViewport2 * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int SetViewport2(D3DViewport2 * data) override
	{
		D3DVIEWPORT2 native;
		std::memcpy(&native, data, sizeof(native));
		HRESULT const result = Real->SetViewport2(&native);
		std::memcpy(static_cast<void *>(data), &native, sizeof(native));
		return result;
	}

	::IDirect3DViewport2 * const Real;
};

::IDirect3DViewport2 * Real_Viewport(IDirect3DViewport2 * viewport)
{
	auto * const adapter = dynamic_cast<Viewport2Adapter *>(viewport);
	return adapter != nullptr ? adapter->Real : nullptr;
}

class Device2Adapter final : public IDirect3DDevice2
{
public:
	explicit Device2Adapter(::IDirect3DDevice2 * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int GetCaps(D3DDeviceDesc * hal, D3DDeviceDesc * hel) override
	{
		D3DDEVICEDESC nativeHal;
		D3DDEVICEDESC nativeHel;
		std::memset(&nativeHal, 0, sizeof(nativeHal));
		std::memset(&nativeHel, 0, sizeof(nativeHel));
		if (hal != nullptr) {
			std::memcpy(&nativeHal, hal, sizeof(*hal));
		}
		if (hel != nullptr) {
			std::memcpy(&nativeHel, hel, sizeof(*hel));
		}
		HRESULT const result = Real->GetCaps(hal != nullptr ? &nativeHal : nullptr, hel != nullptr ? &nativeHel : nullptr);
		if (hal != nullptr) {
			std::memcpy(static_cast<void *>(hal), &nativeHal, sizeof(*hal));
		}
		if (hel != nullptr) {
			std::memcpy(static_cast<void *>(hel), &nativeHel, sizeof(*hel));
		}
		return result;
	}

	int AddViewport(IDirect3DViewport2 * viewport) override
	{
		::IDirect3DViewport2 * const native = Real_Viewport(viewport);
		return native != nullptr || viewport == nullptr ? Real->AddViewport(native) : NotReal;
	}

	int BeginScene() override { return Real->BeginScene(); }

	int EndScene() override { return Real->EndScene(); }

	int SetCurrentViewport(IDirect3DViewport2 * viewport) override
	{
		::IDirect3DViewport2 * const native = Real_Viewport(viewport);
		return native != nullptr || viewport == nullptr ? Real->SetCurrentViewport(native) : NotReal;
	}

	int SetRenderTarget(IDirectDrawSurface * target, unsigned flags) override
	{
		::IDirectDrawSurface * const native = Native::Of(target);
		return native != nullptr || target == nullptr ? Real->SetRenderTarget(native, flags) : NotReal;
	}

	int SetRenderState(unsigned state, unsigned value) override
	{
		return Real->SetRenderState(static_cast<D3DRENDERSTATETYPE>(state), value);
	}

	int DrawPrimitive(unsigned primitive, unsigned vertexType, void * vertices, unsigned count, unsigned flags) override
	{
		return Real->DrawPrimitive(static_cast<D3DPRIMITIVETYPE>(primitive), static_cast<D3DVERTEXTYPE>(vertexType),
			vertices, count, flags);
	}

	::IDirect3DDevice2 * const Real;
};

int Texture2Adapter::GetHandle(IDirect3DDevice2 * device, unsigned * handle)
{
	auto * const adapter = dynamic_cast<Device2Adapter *>(device);
	if (adapter == nullptr) {
		return NotReal;
	}
	D3DTEXTUREHANDLE native = 0;
	HRESULT const result = Real->GetHandle(adapter->Real, &native);
	*handle = native;
	return result;
}

class Direct3D2Adapter final : public IDirect3D2
{
public:
	explicit Direct3D2Adapter(::IDirect3D2 * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int CreateViewport(IDirect3DViewport2 ** viewport, void * outer) override
	{
		::IDirect3DViewport2 * made = nullptr;
		HRESULT const result = Real->CreateViewport(&made, static_cast<IUnknown *>(outer));
		*viewport = made != nullptr ? new Viewport2Adapter(made) : nullptr;
		return result;
	}

	int CreateDevice(ClassID const & deviceId, IDirectDrawSurface * surface, IDirect3DDevice2 ** device) override
	{
		::IDirectDrawSurface * const native = Native::Of(surface);
		if (native == nullptr) {
			*device = nullptr;
			return NotReal;
		}
		GUID const id = Native_Id(deviceId);
		::IDirect3DDevice2 * made = nullptr;
		HRESULT const result = Real->CreateDevice(id, native, &made);
		*device = made != nullptr ? new Device2Adapter(made) : nullptr;
		return result;
	}

	::IDirect3D2 * const Real;
};

class DirectDraw2Adapter final : public IDirectDraw2
{
public:
	explicit DirectDraw2Adapter(::IDirectDraw2 * native) : Real(native) {}

	// Of the interfaces the layer asks for, IDirect3D2 is the one this
	// shim declares; any other answers E_NOINTERFACE (Modelling: the game
	// asks for no other).
	int QueryInterface(ClassID const & interfaceId, void ** object) override
	{
		*object = nullptr;
		if (!Same(interfaceId, IID_IDirect3D2)) {
			return E_NOINTERFACE;
		}
		GUID const id = Native_Id(interfaceId);
		void * made = nullptr;
		HRESULT const result = Real->QueryInterface(id, &made);
		if (made != nullptr) {
			*object = static_cast<IDirect3D2 *>(new Direct3D2Adapter(static_cast<::IDirect3D2 *>(made)));
		}
		return result;
	}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int CreateSurface(DDSurfaceDesc * desc, IDirectDrawSurface ** surface, void * outer) override
	{
		DDSURFACEDESC native;
		static_assert(sizeof(native) == sizeof(*desc));
		std::memcpy(&native, desc, sizeof(native));
		::IDirectDrawSurface * made = nullptr;
		HRESULT const result = Real->CreateSurface(&native, &made, static_cast<IUnknown *>(outer));
		*surface = Native::Adopt(made);
		return result;
	}

	int GetCaps(DDCaps * driverCaps, DDCaps * helCaps) override
	{
		DDCAPS driver;
		DDCAPS hel;
		static_assert(sizeof(DDCaps) <= sizeof(DDCAPS));
		std::memset(&driver, 0, sizeof(driver));
		std::memset(&hel, 0, sizeof(hel));
		if (driverCaps != nullptr) {
			std::memcpy(&driver, driverCaps, sizeof(DDCaps));
		}
		if (helCaps != nullptr) {
			std::memcpy(&hel, helCaps, sizeof(DDCaps));
		}
		HRESULT const result = Real->GetCaps(driverCaps != nullptr ? &driver : nullptr, helCaps != nullptr ? &hel : nullptr);
		if (driverCaps != nullptr) {
			std::memcpy(static_cast<void *>(driverCaps), &driver, sizeof(DDCaps));
		}
		if (helCaps != nullptr) {
			std::memcpy(static_cast<void *>(helCaps), &hel, sizeof(DDCaps));
		}
		return result;
	}

	::IDirectDraw2 * const Real;
};

#endif

// Each default below is the real call on Windows, on an object DirectDraw
// made (platform/directxnative.h); on an object that is not real (a test's
// double) and on the host, the stand-in the header names.

int NoDirectDraw2(IDirectDraw * object, ClassID const & interfaceId, void ** object2)
{
#ifdef _WIN32
	// IUnknown::QueryInterface of the DirectDraw object: IDirectDraw2 is the
	// interface this shim declares; any other answers E_NOINTERFACE
	// (Modelling: the game asks for no other).
	if (::IDirectDraw * const real = Native::Of(object)) {
		*object2 = nullptr;
		if (!Same(interfaceId, IID_IDirectDraw2)) {
			return E_NOINTERFACE;
		}
		GUID const id = Native_Id(interfaceId);
		void * made = nullptr;
		HRESULT const result = real->QueryInterface(id, &made);
		if (made != nullptr) {
			*object2 = static_cast<IDirectDraw2 *>(new DirectDraw2Adapter(static_cast<::IDirectDraw2 *>(made)));
		}
		return result;
	}
#endif
	(void)object;
	(void)interfaceId;
	*object2 = nullptr;
	return E_NOINTERFACE;
}

int NoSurfaceInterface(IDirectDrawSurface * surface, ClassID const & interfaceId, void ** object)
{
#ifdef _WIN32
	// IUnknown::QueryInterface of a surface: IDirect3DTexture2 as above.
	if (::IDirectDrawSurface * const real = Native::Of(surface)) {
		*object = nullptr;
		if (!Same(interfaceId, IID_IDirect3DTexture2)) {
			return E_NOINTERFACE;
		}
		GUID const id = Native_Id(interfaceId);
		void * made = nullptr;
		HRESULT const result = real->QueryInterface(id, &made);
		if (made != nullptr) {
			*object = static_cast<IDirect3DTexture2 *>(new Texture2Adapter(static_cast<::IDirect3DTexture2 *>(made)));
		}
		return result;
	}
#endif
	(void)surface;
	(void)interfaceId;
	*object = nullptr;
	return E_NOINTERFACE;
}

int NoAttach(IDirectDrawSurface * surface, IDirectDrawSurface * attached)
{
#ifdef _WIN32
	if (::IDirectDrawSurface * const real = Native::Of(surface)) {
		::IDirectDrawSurface * const native = Native::Of(attached);
		return native != nullptr ? real->AddAttachedSurface(native) : NotReal;
	}
#endif
	(void)surface;
	(void)attached;
	return DDERR_UNSUPPORTED;
}

int NoDetach(IDirectDrawSurface * surface, unsigned flags, IDirectDrawSurface * attached)
{
#ifdef _WIN32
	if (::IDirectDrawSurface * const real = Native::Of(surface)) {
		::IDirectDrawSurface * const native = Native::Of(attached);
		return native != nullptr ? real->DeleteAttachedSurface(flags, native) : NotReal;
	}
#endif
	(void)surface;
	(void)flags;
	(void)attached;
	return DDERR_UNSUPPORTED;
}

} // namespace

int (*QueryDirectDraw)(IDirectDraw * object, ClassID const & interfaceId, void ** object2) = NoDirectDraw2;
int (*QuerySurface)(IDirectDrawSurface * surface, ClassID const & interfaceId, void ** object) = NoSurfaceInterface;
int (*AddAttachedSurface)(IDirectDrawSurface * surface, IDirectDrawSurface * attached) = NoAttach;
int (*DeleteAttachedSurface)(IDirectDrawSurface * surface, unsigned flags, IDirectDrawSurface * attached) = NoDetach;

IDirectDraw2 * DirectDraw2 = nullptr;            // 0x8A0E00
IDirect3D2 * Direct3D = nullptr;                 // 0x8A0DF4
IDirect3DDevice2 * Direct3DDevice = nullptr;     // 0x8A0DF8
IDirect3DViewport2 * Direct3DViewport = nullptr; // 0x8A0DFC

} // namespace Platform
