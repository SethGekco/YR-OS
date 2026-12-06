#pragma once

// Platform shim, not a conversion: the Bink video library (binkw32.dll)
// as the executable imports it, thirteen functions (import table 0x7E1590
// .. 0x7E15C0). There is no Bink library on the host: each call goes to
// the handler a test installs; without one it answers what Bink answers
// when there is no movie: BinkOpen null, so every movie fails to open and
// the game goes on without it. The other calls are only made with a movie
// a handler opened; without a handler they do nothing and answer 0 (see
// each one).
//
// On Windows (wave 28e), without a handler, each call is binkw32.dll's
// function of the executable's decorated name (_BinkOpen@8 and the rest),
// the library loaded by name (LoadLibraryA) the first time a call finds
// it. Bink_Set_Sound_System hands Bink its own BinkOpenDirectSound for
// this shim's Bink_Open_Direct_Sound, and the real DirectSound object
// (platform/dsound.h) for the adapter; Bink_DD_Surface_Type the real
// surface (platform/ddraw.h; a test's double answers -1). While binkw32.dll
// cannot be loaded (it is a file of the game, not of the build) each call
// answers as on the host.
namespace Platform {

// The head of an open Bink movie (HBINK) as binkw32 lays it out: the
// fields the game reads. A handler that opens a movie answers one; the
// game never frees it (BinkClose is told).
struct BinkMovie
{
	unsigned Width;        // +0x00
	unsigned Height;       // +0x04
	unsigned Frames;       // +0x08  how many frames
	unsigned FrameNum;     // +0x0C  the frame shown next, from 1
	unsigned LastFrameNum; // +0x10
	unsigned FrameRate;    // +0x14  FrameRate / FrameRateDiv frames a second
	unsigned FrameRateDiv; // +0x18
};

// The flags the game passes (Bink's names).
constexpr unsigned BinkFileHandle = 0x800000;  // BINKFILEHANDLE: BinkOpen's source is an open file
constexpr unsigned BinkCopyAll = 0x80000000;   // BINKCOPYALL: copy the whole frame, not the changes

// BinkOpen (0x7E159C): opens the movie `source` names, or with
// BinkFileHandle the file handle (Platform::File_Open's) cast to a
// pointer, read from where the file stands. Null when it cannot (the
// answer without a handler).
BinkMovie * Bink_Open(void const * source, unsigned flags);
extern BinkMovie * (*BinkOpenHandler)(void const * source, unsigned flags);

// BinkClose (0x7E15A4): the movie is closed (the handler is told; nothing
// without one).
void Bink_Close(BinkMovie * movie);
extern void (*BinkCloseHandler)(BinkMovie * movie);

// BinkGetError (0x7E1598): the reason the last call failed, a message;
// "no movie" without a handler.
char const * Bink_Get_Error();
extern char const * (*BinkGetErrorHandler)();

// BinkOpenDirectSound (0x7E1594): the sound system BinkSetSoundSystem is
// given (its address is passed, not called by the game). Null without a
// handler.
void * Bink_Open_Direct_Sound(unsigned long param);
extern void * (*BinkOpenDirectSoundHandler)(unsigned long param);

// BinkSetSoundSystem (0x7E1590): the movies' sound goes through `open`
// with `param` (the DirectSound object). Nonzero on success; 0 without a
// handler.
int Bink_Set_Sound_System(void * (*open)(unsigned long), unsigned long param);
extern int (*BinkSetSoundSystemHandler)(void * (*open)(unsigned long), unsigned long param);

// BinkSetVolume (0x7E15A0): the movie's sound at `volume` (0 .. 32768 is
// silent .. full). Nothing without a handler.
void Bink_Set_Volume(BinkMovie * movie, int volume);
extern void (*BinkSetVolumeHandler)(BinkMovie * movie, int volume);

// BinkDDSurfaceType (0x7E15A8): the pixel format of the DirectDraw surface
// as BinkCopyToBuffer's flags name it; -1 (a surface Bink cannot write)
// without a handler.
int Bink_DD_Surface_Type(void * surface);
extern int (*BinkDDSurfaceTypeHandler)(void * surface);

// BinkGoto (0x7E15AC): the movie moves to `frame` (with `flags`). Nothing
// without a handler.
void Bink_Goto(BinkMovie * movie, unsigned frame, int flags);
extern void (*BinkGotoHandler)(BinkMovie * movie, unsigned frame, int flags);

// BinkPause (0x7E15B0): paused (nonzero) or resumed; answers the pause
// state, 0 without a handler.
int Bink_Pause(BinkMovie * movie, int pause);
extern int (*BinkPauseHandler)(BinkMovie * movie, int pause);

// BinkNextFrame (0x7E15B4): on to the next frame (FrameNum moves on).
// Nothing without a handler.
void Bink_Next_Frame(BinkMovie * movie);
extern void (*BinkNextFrameHandler)(BinkMovie * movie);

// BinkCopyToBuffer (0x7E15B8): the decoded frame into the pixels at
// `dest` (rows of `pitch` bytes, `height` rows) at (x, y), in the format
// `flags` names. 0 without a handler (nothing copied).
int Bink_Copy_To_Buffer(BinkMovie * movie, void * dest, int pitch, unsigned height, unsigned x, unsigned y,
	unsigned flags);
extern int (*BinkCopyToBufferHandler)(BinkMovie * movie, void * dest, int pitch, unsigned height, unsigned x,
	unsigned y, unsigned flags);

// BinkDoFrame (0x7E15BC): the current frame is decoded. 0 without a
// handler.
int Bink_Do_Frame(BinkMovie * movie);
extern int (*BinkDoFrameHandler)(BinkMovie * movie);

// BinkWait (0x7E15C0): nonzero while it is too early for the next frame;
// 0 (the frame is due) without a handler.
int Bink_Wait(BinkMovie * movie);
extern int (*BinkWaitHandler)(BinkMovie * movie);

} // namespace Platform
