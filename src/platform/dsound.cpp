// The DirectSound shim (see platform/dsound.h).

#include "platform/dsound.h"

namespace Platform {

IDirectSound * DirectSound = nullptr;         // 0x87E89C
IDirectSoundBuffer * PrimaryBuffer = nullptr; // 0x87E8A0

int (*DirectSoundCreateHandler)(void const * guid, IDirectSound ** object, void * outer) = nullptr;

int DirectSound_Create(void const * guid, IDirectSound ** object, void * outer)
{
	if (DirectSoundCreateHandler != nullptr) {
		return DirectSoundCreateHandler(guid, object, outer);
	}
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
