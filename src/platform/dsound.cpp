// The DirectSound shim (see platform/dsound.h).

#include "platform/dsound.h"

#ifdef _WIN32
#include "platform/directxnative.h"
#include "platform/systemcall.h"

#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
#endif

namespace Platform {

IDirectSound * DirectSound = nullptr;         // 0x87E89C
IDirectSoundBuffer * PrimaryBuffer = nullptr; // 0x87E8A0

int (*DirectSoundCreateHandler)(void const * guid, IDirectSound ** object, void * outer) = nullptr;

#ifdef _WIN32

namespace {

static_assert(sizeof(Caps) == sizeof(DSCAPS));

// WAVEFORMATEX: the same fields; the SDK's packing is its own, so they are
// copied one by one.
WAVEFORMATEX Native_Format(WaveFormatEx const & format)
{
	WAVEFORMATEX native;
	std::memset(&native, 0, sizeof(native));
	native.wFormatTag = format.FormatTag;
	native.nChannels = format.Channels;
	native.nSamplesPerSec = format.SamplesPerSec;
	native.nAvgBytesPerSec = format.AvgBytesPerSec;
	native.nBlockAlign = format.BlockAlign;
	native.wBitsPerSample = format.BitsPerSample;
	native.cbSize = format.ExtraSize;
	return native;
}

class BufferAdapter final : public IDirectSoundBuffer
{
public:
	explicit BufferAdapter(::IDirectSoundBuffer * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int GetStatus(unsigned * status) override
	{
		DWORD native = 0;
		HRESULT const result = Real->GetStatus(status != nullptr ? &native : nullptr);
		if (status != nullptr) {
			*status = native;
		}
		return result;
	}

	int Play(unsigned reserved, unsigned priority, unsigned flags) override
	{
		return Real->Play(reserved, priority, flags);
	}

	int SetFormat(WaveFormatEx const * format) override
	{
		if (format == nullptr) {
			return Real->SetFormat(nullptr);
		}
		WAVEFORMATEX const native = Native_Format(*format);
		return Real->SetFormat(&native);
	}

	int SetVolume(int volume) override { return Real->SetVolume(volume); }

	int SetPan(int pan) override { return Real->SetPan(pan); }

	int SetFrequency(unsigned frequency) override { return Real->SetFrequency(frequency); }

	int Stop() override { return Real->Stop(); }

	int Restore() override { return Real->Restore(); }

	int GetCurrentPosition(unsigned * play, unsigned * write) override
	{
		DWORD nativePlay = 0;
		DWORD nativeWrite = 0;
		HRESULT const result
			= Real->GetCurrentPosition(play != nullptr ? &nativePlay : nullptr, write != nullptr ? &nativeWrite : nullptr);
		if (play != nullptr) {
			*play = nativePlay;
		}
		if (write != nullptr) {
			*write = nativeWrite;
		}
		return result;
	}

	int Lock(unsigned offset, unsigned bytes, void ** ptr1, unsigned * bytes1, void ** ptr2, unsigned * bytes2,
		unsigned flags) override
	{
		DWORD native1 = 0;
		DWORD native2 = 0;
		HRESULT const result = Real->Lock(offset, bytes, ptr1, bytes1 != nullptr ? &native1 : nullptr, ptr2,
			bytes2 != nullptr ? &native2 : nullptr, flags);
		if (bytes1 != nullptr) {
			*bytes1 = native1;
		}
		if (bytes2 != nullptr) {
			*bytes2 = native2;
		}
		return result;
	}

	int SetCurrentPosition(unsigned position) override { return Real->SetCurrentPosition(position); }

	int Unlock(void * ptr1, unsigned bytes1, void * ptr2, unsigned bytes2) override
	{
		return Real->Unlock(ptr1, bytes1, ptr2, bytes2);
	}

	::IDirectSoundBuffer * const Real;
};

class DirectSoundAdapter final : public IDirectSound
{
public:
	explicit DirectSoundAdapter(::IDirectSound * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int CreateSoundBuffer(BufferDesc const * desc, IDirectSoundBuffer ** buffer, void * outer) override
	{
		// The executable's DSBUFFERDESC is DirectX 3's (`Size` 0x14), which
		// DirectSound reads as far as `Size` says.
		DSBUFFERDESC native;
		std::memset(&native, 0, sizeof(native));
		WAVEFORMATEX format;
		native.dwSize = desc->Size;
		native.dwFlags = desc->Flags;
		native.dwBufferBytes = desc->BufferBytes;
		native.dwReserved = desc->Reserved;
		if (desc->Format != nullptr) {
			format = Native_Format(*desc->Format);
			native.lpwfxFormat = &format;
		}
		::IDirectSoundBuffer * made = nullptr;
		HRESULT const result = Real->CreateSoundBuffer(&native, &made, static_cast<IUnknown *>(outer));
		*buffer = made != nullptr ? new BufferAdapter(made) : nullptr;
		return result;
	}

	int GetCaps(Caps * caps) override
	{
		DSCAPS native;
		std::memcpy(&native, caps, sizeof(native));
		HRESULT const result = Real->GetCaps(&native);
		std::memcpy(static_cast<void *>(caps), &native, sizeof(native));
		return result;
	}

	int SetCooperativeLevel(void * window, unsigned level) override
	{
		return Real->SetCooperativeLevel(static_cast<HWND>(window), level);
	}

	::IDirectSound * const Real;
};

// DirectSoundCreate as the executable imports it: dsound.dll's ordinal 1
// (the import at 0x7E1050). Looked up once; dsound.dll stays loaded, as a
// static import would.
using DirectSoundCreateProc = HRESULT(OPENYR_SYSTEM_CALL *)(GUID const * guid, ::IDirectSound ** object, IUnknown * outer);

DirectSoundCreateProc Direct_Sound_Create()
{
	static DirectSoundCreateProc const proc = [] {
		HMODULE const module = ::LoadLibraryA("dsound.dll");
		return module != nullptr
			? reinterpret_cast<DirectSoundCreateProc>(reinterpret_cast<void *>(::GetProcAddress(module, MAKEINTRESOURCEA(1))))
			: nullptr;
	}();
	return proc;
}

} // namespace

namespace Native {

::IDirectSound * Of(Platform::IDirectSound * object)
{
	auto * const adapter = dynamic_cast<DirectSoundAdapter *>(object);
	return adapter != nullptr ? adapter->Real : nullptr;
}

::IDirectSoundBuffer * Of(Platform::IDirectSoundBuffer * buffer)
{
	auto * const adapter = dynamic_cast<BufferAdapter *>(buffer);
	return adapter != nullptr ? adapter->Real : nullptr;
}

} // namespace Native

#endif

int DirectSound_Create(void const * guid, IDirectSound ** object, void * outer)
{
	if (DirectSoundCreateHandler != nullptr) {
		return DirectSoundCreateHandler(guid, object, outer);
	}
#ifdef _WIN32
	// The real DirectSound (the caller, 0x40948E, pushes no GUID: the
	// default device, and no outer object).
	if (DirectSoundCreateProc const create = Direct_Sound_Create()) {
		::IDirectSound * made = nullptr;
		HRESULT const result
			= create(static_cast<GUID const *>(guid), object != nullptr ? &made : nullptr, static_cast<IUnknown *>(outer));
		if (object != nullptr) {
			*object = made != nullptr ? new DirectSoundAdapter(made) : nullptr;
		}
		return result;
	}
#endif
	if (object != nullptr) {
		*object = nullptr;
	}
	return DSERR_NODRIVER;
}

int IDirectSoundBuffer::GetCurrentPosition(unsigned *, unsigned *)
{
	return DSERR_GENERIC;
}

int IDirectSoundBuffer::Lock(unsigned, unsigned, void **, unsigned *, void **, unsigned *, unsigned)
{
	return DSERR_GENERIC;
}

int IDirectSoundBuffer::SetCurrentPosition(unsigned)
{
	return DSERR_GENERIC;
}

int IDirectSoundBuffer::Unlock(void *, unsigned, void *, unsigned)
{
	return DSERR_GENERIC;
}

} // namespace Platform
