// The DirectSound shim's Windows path (wave 28e): platform/dsound.h
// (DirectSound_Create, the DirectSound object's and the buffers' methods).
// On Windows the default is checked against what DirectSound answers
// directly (dsound.dll's ordinal 1, the real object and buffer behind the
// adapters, platform/directxnative.h) and the effect each call leaves (a
// buffer's format, volume, pan, frequency, position and status), on this
// test's own window and buffers, all released. The prefix's DirectSound
// runs Wine's null sound path. On the host the host's "no driver".
// Expected values by hand.
#include "platform/dsound.h"

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include "platform/directxnative.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <mmsystem.h>
#include <dsound.h>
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

Platform::IDirectSound * handled = nullptr;

int Handler(void const *, Platform::IDirectSound ** object, void *)
{
	*object = handled;
	return 0x1234;
}

#ifdef _WIN32

void Buffers(Platform::IDirectSound * ds)
{
	// The primary buffer as the sound system makes it (DSBUFFERDESC of
	// 0x14 bytes, DSBCAPS_PRIMARYBUFFER) and its format.
	Platform::BufferDesc primaryDesc;
	primaryDesc.Flags = DSBCAPS_PRIMARYBUFFER;
	Platform::IDirectSoundBuffer * primary = nullptr;
	Check("CreateSoundBuffer primary", ds->CreateSoundBuffer(&primaryDesc, &primary, nullptr) == DS_OK && primary != nullptr);
	Platform::WaveFormatEx format;
	format.FormatTag = 1;
	format.Channels = 2;
	format.SamplesPerSec = 22050;
	format.BitsPerSample = 16;
	format.BlockAlign = 4;
	format.AvgBytesPerSec = 22050 * 4;
	if (primary != nullptr) {
		Check("SetFormat", primary->SetFormat(&format) == DS_OK);
		WAVEFORMATEX read;
		std::memset(&read, 0, sizeof(read));
		Platform::Native::Of(primary)->GetFormat(&read, sizeof(read), nullptr);
		Check("SetFormat set", read.nSamplesPerSec == 22050 && read.nChannels == 2 && read.wBitsPerSample == 16);
	}

	// A secondary buffer with volume, pan and frequency (DSBCAPS_CTRL*,
	// 0xE0), mono 11 kHz 8-bit.
	Platform::WaveFormatEx mono;
	mono.FormatTag = 1;
	mono.Channels = 1;
	mono.SamplesPerSec = 11025;
	mono.BitsPerSample = 8;
	mono.BlockAlign = 1;
	mono.AvgBytesPerSec = 11025;
	Platform::BufferDesc desc;
	desc.Flags = 0xE0;
	desc.BufferBytes = 8192;
	desc.Format = &mono;
	Platform::IDirectSoundBuffer * buffer = nullptr;
	Check("CreateSoundBuffer", ds->CreateSoundBuffer(&desc, &buffer, nullptr) == DS_OK && buffer != nullptr);
	if (buffer == nullptr) {
		if (primary != nullptr) {
			primary->Release();
		}
		return;
	}
	::IDirectSoundBuffer * const real = Platform::Native::Of(buffer);
	WAVEFORMATEX made;
	std::memset(&made, 0, sizeof(made));
	real->GetFormat(&made, sizeof(made), nullptr);
	Check("CreateSoundBuffer format", made.nSamplesPerSec == 11025 && made.nChannels == 1 && made.wBitsPerSample == 8);
	DSBCAPS caps;
	std::memset(&caps, 0, sizeof(caps));
	caps.dwSize = sizeof(caps);
	real->GetCaps(&caps);
	Check("CreateSoundBuffer size", caps.dwBufferBytes == 8192 && (caps.dwFlags & 0xE0) == 0xE0);

	Check("SetVolume", buffer->SetVolume(-1234) == DS_OK);
	LONG volume = 0;
	real->GetVolume(&volume);
	Check("SetVolume set", volume == -1234);
	Check("SetPan", buffer->SetPan(-500) == DS_OK);
	LONG pan = 0;
	real->GetPan(&pan);
	Check("SetPan set", pan == -500);
	Check("SetFrequency", buffer->SetFrequency(22050) == DS_OK);
	DWORD frequency = 0;
	real->GetFrequency(&frequency);
	Check("SetFrequency set", frequency == 22050);

	// Lock: one part, then a part wrapping round to the start.
	void * first = nullptr;
	void * second = reinterpret_cast<void *>(1);
	unsigned firstBytes = 0;
	unsigned secondBytes = 99;
	Check("Lock", buffer->Lock(0, 4096, &first, &firstBytes, &second, &secondBytes, 0) == DS_OK);
	Check("Lock one part", first != nullptr && firstBytes == 4096 && second == nullptr && secondBytes == 0);
	if (first != nullptr) {
		std::memset(first, 0x80, firstBytes);
		Check("Unlock", buffer->Unlock(first, firstBytes, second, secondBytes) == DS_OK);
	}
	Check("Lock wrapping", buffer->Lock(6144, 4096, &first, &firstBytes, &second, &secondBytes, 0) == DS_OK);
	Check("Lock two parts", firstBytes == 2048 && secondBytes == 2048 && second != nullptr);
	buffer->Unlock(first, firstBytes, second, secondBytes);

	// Position and status as DirectSound reports them directly.
	Check("SetCurrentPosition", buffer->SetCurrentPosition(1000) == DS_OK);
	unsigned play = 0;
	unsigned write = 0;
	DWORD directPlay = 0;
	DWORD directWrite = 0;
	Check("GetCurrentPosition", buffer->GetCurrentPosition(&play, &write) == DS_OK);
	real->GetCurrentPosition(&directPlay, &directWrite);
	Check("GetCurrentPosition as DirectSound", play == 1000 && play == directPlay && write == directWrite);
	unsigned status = 99;
	Check("GetStatus stopped", buffer->GetStatus(&status) == DS_OK && status == 0);
	Check("Play", buffer->Play(0, 0, DSBPLAY_LOOPING) == DS_OK);
	DWORD directStatus = 0;
	real->GetStatus(&directStatus);
	Check("GetStatus playing", buffer->GetStatus(&status) == DS_OK && status == directStatus
		&& (status & DSBSTATUS_PLAYING) != 0 && (status & DSBSTATUS_LOOPING) != 0);
	Check("Stop", buffer->Stop() == DS_OK);
	Check("GetStatus stopped again", buffer->GetStatus(&status) == DS_OK && status == 0);
	Check("Restore", buffer->Restore() == DS_OK);

	Check("buffer Release", buffer->Release() == 0);
	if (primary != nullptr) {
		Check("primary Play", primary->Play(0, 0, DSBPLAY_LOOPING) == DS_OK);
		primary->Stop();
		primary->Release();
	}
}

void Real_DirectSound()
{
	// DirectSoundCreate as the executable imports it (ordinal 1), directly.
	HMODULE const module = ::LoadLibraryA("dsound.dll");
	auto const create = reinterpret_cast<HRESULT(WINAPI *)(GUID const *, ::IDirectSound **, IUnknown *)>(
		reinterpret_cast<void *>(::GetProcAddress(module, MAKEINTRESOURCEA(1))));
	Check("ordinal 1 is DirectSoundCreate",
		create != nullptr && reinterpret_cast<void *>(create) == reinterpret_cast<void *>(::GetProcAddress(module, "DirectSoundCreate")));
	::IDirectSound * direct = nullptr;
	HRESULT const directResult = create != nullptr ? create(nullptr, &direct, nullptr) : E_FAIL;
	DSCAPS directCaps;
	std::memset(&directCaps, 0, sizeof(directCaps));
	directCaps.dwSize = sizeof(directCaps);
	if (direct != nullptr) {
		direct->GetCaps(&directCaps);
		direct->Release();
	}

	Platform::IDirectSound * ds = nullptr;
	Check("DirectSound_Create", Platform::DirectSound_Create(nullptr, &ds, nullptr) == directResult && directResult == DS_OK
		&& ds != nullptr && Platform::Native::Of(ds) != nullptr);
	if (ds == nullptr) {
		return;
	}
	HWND const window = ::CreateWindowExA(0, "STATIC", "w28e", WS_POPUP, 0, 0, 100, 100, nullptr, nullptr,
		::GetModuleHandleA(nullptr), nullptr);
	Check("SetCooperativeLevel", ds->SetCooperativeLevel(window, DSSCL_PRIORITY) == DS_OK);
	Platform::Caps caps;
	Check("GetCaps", ds->GetCaps(&caps) == DS_OK);
	Check("GetCaps as DirectSound", caps.Size == 0x60 && caps.Words[0] == directCaps.dwFlags
		&& caps.Words[2] == directCaps.dwMaxSecondarySampleRate);
	Platform::Caps wrong;
	wrong.Size = 4;
	Check("GetCaps refused as DirectSound refuses", ds->GetCaps(&wrong) == DSERR_INVALIDPARAM);

	Buffers(ds);

	Check("Release", ds->Release() == 0);
	::DestroyWindow(window);
}

#endif

} // namespace

int main()
{
	// An installed handler comes first.
	Platform::DirectSoundCreateHandler = Handler;
	Platform::IDirectSound * object = nullptr;
	Check("handler first", Platform::DirectSound_Create(nullptr, &object, nullptr) == 0x1234 && object == nullptr);
	Platform::DirectSoundCreateHandler = nullptr;

#ifdef _WIN32
	Real_DirectSound();
#else
	// No DirectSound on the host: "no driver", the object null.
	object = reinterpret_cast<Platform::IDirectSound *>(&failures);
	Check("host no driver", Platform::DirectSound_Create(nullptr, &object, nullptr) == static_cast<int>(0x88780078u)
		&& object == nullptr);
#endif
	Check("no sound objects left", Platform::DirectSound == nullptr && Platform::PrimaryBuffer == nullptr);

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28e_dsound: ok\n");
	return 0;
}
