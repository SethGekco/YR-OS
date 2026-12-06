#pragma once

// Platform shim, not a conversion: the pieces of DirectSound the converted
// sound code calls (the executable links dsound.dll by ordinal: 1,
// DirectSoundCreate, at 0x7E1050, and uses the IDirectSound and
// IDirectSoundBuffer interfaces of DirectX 3). The interfaces are abstract
// classes whose methods carry the COM names; only the methods the converted
// code calls are declared, each with its offset in the COM vtable. There is
// no DirectSound on the host: DirectSound_Create answers "no driver" until
// a test installs a handler, and the DirectSound object and the primary
// buffer stay null, which the sound code reads as "no sound".
//
// On Windows (wave 28e) DirectSound_Create's default is the real
// DirectSoundCreate, dsound.dll's ordinal 1 as the executable imports it,
// in place of the host's "no driver" (the game can tell the two apart):
// the object and the buffers it makes are adapters to the real ones (each
// holding one reference; Release lets go of it and of the adapter), whose
// methods make the real call with the caller's arguments. The DSERR_GENERIC
// answers of the not-pure methods are then only a test double's.

namespace Platform {

// HRESULTs (32 bits; `long` is 64-bit on the host, so these are `int`).
constexpr int DS_OK = 0;
constexpr int DSERR_NODRIVER = static_cast<int>(0x88780078u);
constexpr int DSERR_GENERIC = static_cast<int>(0x80004005u);

// IDirectSoundBuffer::Play's flag and GetStatus's bits.
constexpr unsigned DSBPLAY_LOOPING = 0x1;
constexpr unsigned DSBSTATUS_PLAYING = 0x1;
constexpr unsigned DSBSTATUS_BUFFERLOST = 0x2;

// WAVEFORMATEX, 0x12 bytes in the executable (packed; the host's layout
// is its own).
struct WaveFormatEx
{
	unsigned short FormatTag = 0;      // +0x00  1: PCM
	unsigned short Channels = 0;       // +0x02
	unsigned SamplesPerSec = 0;        // +0x04
	unsigned AvgBytesPerSec = 0;       // +0x08
	unsigned short BlockAlign = 0;     // +0x0C
	unsigned short BitsPerSample = 0;  // +0x0E
	unsigned short ExtraSize = 0;      // +0x10  cbSize
};

// DSBUFFERDESC (0x14 bytes in the executable).
struct BufferDesc
{
	unsigned Size = 0x14;               // +0x00
	unsigned Flags = 0;                 // +0x04  DSBCAPS_*
	unsigned BufferBytes = 0;           // +0x08
	unsigned Reserved = 0;              // +0x0C
	WaveFormatEx * Format = nullptr;    // +0x10
};
constexpr unsigned DSBCAPS_PRIMARYBUFFER = 0x1;

// DSCAPS (0x60 bytes: the size and 0x17 more words).
struct Caps
{
	unsigned Size = 0x60;               // +0x00
	unsigned Words[0x17] = {};          // +0x04
};

// DSSCL_PRIORITY, the cooperative level the sound system asks for.
constexpr unsigned DSSCL_PRIORITY = 2;

class IDirectSoundBuffer
{
public:
	virtual ~IDirectSoundBuffer() = default;
	virtual unsigned Release() = 0;                     // +0x08
	virtual int GetStatus(unsigned * status) = 0;       // +0x24
	// +0x30: plays from the current position; `reserved` and `priority`
	// are 0, `flags` DSBPLAY_LOOPING or 0.
	virtual int Play(unsigned reserved, unsigned priority, unsigned flags) = 0;
	virtual int SetFormat(WaveFormatEx const * format) = 0; // +0x38
	virtual int SetVolume(int volume) = 0;              // +0x3C  hundredths of a decibel, -10,000 .. 0
	virtual int SetPan(int pan) = 0;                    // +0x40  -10,000 (left) .. 10,000 (right)
	virtual int SetFrequency(unsigned frequency) = 0;   // +0x44  samples a second
	virtual int Stop() = 0;                             // +0x48
	virtual int Restore() = 0;                          // +0x50

	// Wave 16b, for the channels' Start, their filling and the sound
	// thread (audio/dsounddriver.h). Not pure, so that the fake buffers
	// of earlier waves need not have them: without an override each one
	// answers DSERR_GENERIC and writes nothing.
	//
	// +0x10: the play and write cursors (byte offsets into the buffer).
	virtual int GetCurrentPosition(unsigned * play, unsigned * write);
	// +0x2C: `bytes` bytes from `offset` made writable: the first part at
	// `*ptr1` (`*bytes1` long), the part that wrapped round to the
	// buffer's start at `*ptr2` (`*bytes2`; null and 0 without one).
	virtual int Lock(unsigned offset, unsigned bytes, void ** ptr1, unsigned * bytes1, void ** ptr2,
		unsigned * bytes2, unsigned flags);
	// +0x34: the play cursor moved to `position`.
	virtual int SetCurrentPosition(unsigned position);
	// +0x4C: the parts Lock handed out given back with what was written.
	virtual int Unlock(void * ptr1, unsigned bytes1, void * ptr2, unsigned bytes2);
};

class IDirectSound
{
public:
	virtual ~IDirectSound() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x0C: a new buffer as `desc` describes into `*buffer` (`outer` is
	// null).
	virtual int CreateSoundBuffer(BufferDesc const * desc, IDirectSoundBuffer ** buffer, void * outer) = 0;
	virtual int GetCaps(Caps * caps) = 0;                                   // +0x10
	virtual int SetCooperativeLevel(void * window, unsigned level) = 0;      // +0x18
};

// DirectSoundCreate (dsound.dll ordinal 1, the import at 0x7E1050): a new
// DirectSound object for the device `guid` names (null: the default one)
// in `*object`. DSERR_NODRIVER, with `*object` null, without a handler.
int DirectSound_Create(void const * guid, IDirectSound ** object, void * outer);
extern int (*DirectSoundCreateHandler)(void const * guid, IDirectSound ** object, void * outer);

// The sound system's DirectSound object and its primary buffer (the
// executable's globals at 0x87E89C and 0x87E8A0). Null until something
// makes them: no sound.
extern IDirectSound * DirectSound;         // 0x87E89C
extern IDirectSoundBuffer * PrimaryBuffer; // 0x87E8A0

} // namespace Platform
