#include "platform/ddraw.h"
#include "platform/surfacetrace.h"

#ifdef _WIN32
#include "platform/directxnative.h"

#include <cstddef>
#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#endif

namespace Platform {

namespace SurfaceTrace {

void (*Sink)(Report const & report) = nullptr;

} // namespace SurfaceTrace

IDirectDraw * DirectDraw = nullptr;       // 0x8A0094
IDirectDrawClipper * Clipper = nullptr;   // 0x8A0DCC
DDPixelFormat PrimaryPixelFormat;          // 0x8A0948

#ifdef _WIN32

// The executable's DirectDraw structures are the SDK's, word for word, in
// a 32-bit build: they are copied whole.
static_assert(sizeof(DDSurfaceDesc) == sizeof(DDSURFACEDESC));
static_assert(offsetof(DDSurfaceDesc, Surface) == offsetof(DDSURFACEDESC, lpSurface));
static_assert(offsetof(DDSurfaceDesc, PixelFormat) == offsetof(DDSURFACEDESC, ddpfPixelFormat));
static_assert(offsetof(DDSurfaceDesc, Caps) == offsetof(DDSURFACEDESC, ddsCaps));
static_assert(sizeof(DDRect) == sizeof(RECT));
static_assert(sizeof(DDCaps) <= sizeof(DDCAPS));

namespace {

// DDERR_INVALIDOBJECT: a surface or clipper this shim did not make (a
// test's double) given to a real one. Modelling: the game has only real
// objects.
HRESULT const NotReal = MAKE_DDHRESULT(130);

RECT Native_Rect(DDRect const & rect)
{
	RECT native;
	std::memcpy(&native, &rect, sizeof(native));
	return native;
}

// SurfaceTrace's report of a call `surface` made (platform/surfacetrace.h).
SurfaceTrace::Report Trace(SurfaceTrace::Call what, IDirectDrawSurface const * surface, int result)
{
	SurfaceTrace::Report report;
	report.What = what;
	report.Surface = surface;
	report.Result = result;
	return report;
}

void Trace_Rect(int * to, DDRect const * rect)
{
	if (rect != nullptr) {
		std::memcpy(to, rect, 4 * sizeof(int));
	}
}

int Tell(SurfaceTrace::Report const & report)
{
	if (SurfaceTrace::Sink != nullptr) {
		SurfaceTrace::Sink(report);
	}
	return report.Result;
}

class ClipperAdapter final : public IDirectDrawClipper
{
public:
	explicit ClipperAdapter(::IDirectDrawClipper * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int SetHWnd(unsigned flags, void * window) override
	{
		return Real->SetHWnd(flags, static_cast<HWND>(window));
	}

	::IDirectDrawClipper * const Real;
};

class SurfaceAdapter final : public IDirectDrawSurface
{
public:
	explicit SurfaceAdapter(::IDirectDrawSurface * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		if (SurfaceTrace::Sink != nullptr) {
			Tell(Trace(SurfaceTrace::Call::ReleaseSurface, this, static_cast<int>(left)));
		}
		delete this;
		return left;
	}

	int Blt(DDRect * destRect, IDirectDrawSurface * source, DDRect * sourceRect, unsigned flags, DDBltFX * fx) override
	{
		::IDirectDrawSurface * nativeSource = nullptr;
		if (source != nullptr) {
			nativeSource = Native::Of(source);
			if (nativeSource == nullptr) {
				return NotReal;
			}
		}
		RECT dest;
		RECT from;
		if (destRect != nullptr) {
			dest = Native_Rect(*destRect);
		}
		if (sourceRect != nullptr) {
			from = Native_Rect(*sourceRect);
		}
		// DDBLTFX: the game fills its size (100) and the fill colour; the
		// words between stay zero.
		DDBLTFX nativeFX;
		std::memset(&nativeFX, 0, sizeof(nativeFX));
		if (fx != nullptr) {
			nativeFX.dwSize = fx->Size;
			nativeFX.dwFillColor = fx->FillColor;
		}
		HRESULT const result = Real->Blt(destRect != nullptr ? &dest : nullptr, nativeSource,
			sourceRect != nullptr ? &from : nullptr, flags, fx != nullptr ? &nativeFX : nullptr);
		if (SurfaceTrace::Sink != nullptr) {
			SurfaceTrace::Report report = Trace(SurfaceTrace::Call::Blt, this, result);
			report.Other = source;
			report.Flags = flags;
			Trace_Rect(report.Rect, destRect);
			Trace_Rect(report.Rect + 4, sourceRect);
			Tell(report);
		}
		return result;
	}

	int GetAttachedSurface(DDSCaps * caps, IDirectDrawSurface ** attached) override
	{
		DDSCAPS nativeCaps;
		nativeCaps.dwCaps = caps->Caps;
		::IDirectDrawSurface * found = nullptr;
		HRESULT const result = Real->GetAttachedSurface(&nativeCaps, &found);
		*attached = Native::Adopt(found);
		if (SurfaceTrace::Sink != nullptr) {
			SurfaceTrace::Report report = Trace(SurfaceTrace::Call::GetAttached, this, result);
			report.Other = *attached;
			report.Flags = caps->Caps;
			Tell(report);
		}
		return result;
	}

	int GetBltStatus(unsigned flags) override { return Real->GetBltStatus(flags); }

	int GetSurfaceDesc(DDSurfaceDesc * desc) override
	{
		DDSURFACEDESC native;
		std::memcpy(&native, desc, sizeof(native));
		HRESULT const result = Real->GetSurfaceDesc(&native);
		std::memcpy(static_cast<void *>(desc), &native, sizeof(native));
		return result;
	}

	int IsLost() override { return Tell(Trace(SurfaceTrace::Call::IsLost, this, Real->IsLost())); }

	int Lock(DDRect * rect, DDSurfaceDesc * desc, unsigned flags, void * event) override
	{
		RECT area;
		if (rect != nullptr) {
			area = Native_Rect(*rect);
		}
		DDSURFACEDESC native;
		std::memcpy(&native, desc, sizeof(native));
		HRESULT const result = Real->Lock(rect != nullptr ? &area : nullptr, &native, flags, static_cast<HANDLE>(event));
		std::memcpy(static_cast<void *>(desc), &native, sizeof(native));
		if (SurfaceTrace::Sink != nullptr) {
			SurfaceTrace::Report report = Trace(SurfaceTrace::Call::Lock, this, result);
			report.Flags = flags;
			Trace_Rect(report.Rect, rect);
			if (result == DD_OK) {
				report.Pixels = native.lpSurface;
				report.Pitch = native.lPitch;
			}
			Tell(report);
		}
		return result;
	}

	int Restore() override { return Tell(Trace(SurfaceTrace::Call::Restore, this, Real->Restore())); }

	int SetClipper(IDirectDrawClipper * clipper) override
	{
		::IDirectDrawClipper * native = nullptr;
		if (clipper != nullptr) {
			auto * const adapter = dynamic_cast<ClipperAdapter *>(clipper);
			if (adapter == nullptr) {
				return NotReal;
			}
			native = adapter->Real;
		}
		return Tell(Trace(SurfaceTrace::Call::SetClipper, this, Real->SetClipper(native)));
	}

	int Unlock(void * pixels) override { return Tell(Trace(SurfaceTrace::Call::Unlock, this, Real->Unlock(pixels))); }

	int GetDC(void ** dc) override
	{
		HDC native = nullptr;
		HRESULT const result = Real->GetDC(&native);
		*dc = native;
		return Tell(Trace(SurfaceTrace::Call::GetDC, this, result));
	}

	int ReleaseDC(void * dc) override
	{
		return Tell(Trace(SurfaceTrace::Call::ReleaseDC, this, Real->ReleaseDC(static_cast<HDC>(dc))));
	}

	::IDirectDrawSurface * const Real;
};

class DirectDrawAdapter final : public IDirectDraw
{
public:
	explicit DirectDrawAdapter(::IDirectDraw * native) : Real(native) {}

	int CreateClipper(unsigned flags, IDirectDrawClipper ** clipper, void * outer) override
	{
		::IDirectDrawClipper * made = nullptr;
		HRESULT const result = Real->CreateClipper(flags, &made, static_cast<IUnknown *>(outer));
		*clipper = made != nullptr ? new ClipperAdapter(made) : nullptr;
		return result;
	}

	int CreateSurface(DDSurfaceDesc * desc, IDirectDrawSurface ** surface, void * outer) override
	{
		DDSURFACEDESC native;
		std::memcpy(&native, desc, sizeof(native));
		::IDirectDrawSurface * made = nullptr;
		HRESULT const result = Real->CreateSurface(&native, &made, static_cast<IUnknown *>(outer));
		*surface = Native::Adopt(made);
		return result;
	}

	int GetCaps(DDCaps * driverCaps, DDCaps * helCaps) override
	{
		// The real structure is DirectX 7's; DirectDraw writes as many
		// bytes as `Size` (0x13C) says.
		DDCAPS driver;
		DDCAPS hel;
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

	int WaitForVerticalBlank(unsigned flags, void * event) override
	{
		SurfaceTrace::Report report = Trace(SurfaceTrace::Call::WaitForVerticalBlank, nullptr,
			Real->WaitForVerticalBlank(flags, static_cast<HANDLE>(event)));
		report.Flags = flags;
		return Tell(report);
	}

	::IDirectDraw * const Real;
};

} // namespace

namespace Native {

Platform::IDirectDraw * Adopt(::IDirectDraw * native)
{
	return native != nullptr ? new DirectDrawAdapter(native) : nullptr;
}

::IDirectDraw * Of(Platform::IDirectDraw * object)
{
	auto * const adapter = dynamic_cast<DirectDrawAdapter *>(object);
	return adapter != nullptr ? adapter->Real : nullptr;
}

Platform::IDirectDrawSurface * Adopt(::IDirectDrawSurface * native)
{
	if (native == nullptr) {
		return nullptr;
	}
	auto * const adapter = new SurfaceAdapter(native);
	if (SurfaceTrace::Sink != nullptr) {
		SurfaceTrace::Report report = Trace(SurfaceTrace::Call::MakeSurface, adapter, DD_OK);
		DDSURFACEDESC desc;
		std::memset(&desc, 0, sizeof(desc));
		desc.dwSize = sizeof(desc);
		report.Result = native->GetSurfaceDesc(&desc);
		if (report.Result == DD_OK) {
			report.Width = static_cast<int>(desc.dwWidth);
			report.Height = static_cast<int>(desc.dwHeight);
			report.Caps = desc.ddsCaps.dwCaps;
			report.Bits = static_cast<int>(desc.ddpfPixelFormat.dwRGBBitCount);
			report.Pitch = desc.lPitch;
		}
		Tell(report);
	}
	return adapter;
}

::IDirectDrawSurface * Of(Platform::IDirectDrawSurface * surface)
{
	auto * const adapter = dynamic_cast<SurfaceAdapter *>(surface);
	return adapter != nullptr ? adapter->Real : nullptr;
}

} // namespace Native

#endif

} // namespace Platform
