#pragma once

// The game's VQA movie (0x554 bytes; the class name from the executable's
// log text "VQAClass::Advance_Frame"; YRpp has no declaration): a movie
// file opened through the VQA library (movie/vqalibrary.h), read through
// a CCFileClass (from disk or a MIX archive), its palette and frames handed
// to the game through the callbacks the VQA player (movie/vqaplayer.h)
// gives it. Names are by behavior.

#include "file/ccfileclass.h"
#include "movie/vqalibrary.h"

class MovieSubtitles;

class VQAClass
{
public:
	// The player's callbacks: the draw buffer is asked for (the answer)
	// and given back around each frame; the frame callback runs after
	// each frame is drawn.
	using LockCallback = void * (*)();
	using UnlockCallback = void (*)();
	using FrameCallback = void (*)();

	// (?) A movie of file `name` (copied, 263 bytes at most) with `flags`
	// (1: read it from a MIX archive, 2 and 4: option bits for the
	// library). The configuration starts as the library's default and
	// then: UserData this, the stream handler for files or archives, the
	// memory and event handlers, the clock (with option 4 the clock
	// without sound 0x412540, else the sound clock 0x4116A0) and the sound
	// handler 0x411820 (the lower range's audio/vqasound.h), 60
	// ticks a second, the draw and option flags from the options (Option)
	// and `flags`, `unknown6` and `unknown7` at +0x1A8 and +0x1AC.
	VQAClass(char const * name, int flags, LockCallback lock, UnlockCallback unlock, FrameCallback onFrame,
		int unknown6, int unknown7);

	// (?) The colour table is freed (VQA::FreeColorTable), then the file
	// object goes. The movie is not closed nor the stream buffer freed.
	~VQAClass();

	VQAClass(VQAClass const &) = delete;
	VQAClass & operator=(VQAClass const &) = delete;

	// (?) Reads the next `count` bytes of the file (0: the rest; no more
	// than is left) into the stream buffer, which the first call makes
	// (the file opened, its size taken, the buffer allocated; never
	// freed). -1 more is left, -2 the file is read through (and closed),
	// -3 no buffer, -4 the file did not open, -5 a short read (the file
	// closed, the position back to 0).
	int ReadChunk(int count);

	// (?) The movie is opened (VQA::Open): its frame count, colour mode
	// and size are kept, IsOpen set. False (IsOpen cleared) when the
	// library refuses.
	bool Open();

	// (?) The volume becomes `volume` unless that is -1; the old one is
	// answered.
	int SetVolume(int volume);

	// (?) The frames of `marker` are to play next, `count` times
	// (negative: forever), VQA::PlayMarker's mode 1. True when accepted.
	bool PlayMarker(int marker, int count);

	// (?) Frames `start` .. `end` are to play, `count` times; a start
	// outside the movie becomes 0, an end outside it the last frame. True
	// when accepted.
	bool PlayRange(int start, int end, int count);

	// (?) The movie seeks to `frame` (VQA::SeekFrame) unless it is there;
	// the frame is kept unless the seek answered -6.
	void GoToFrame(int frame);

	// (?) Plays to `frame` (-1: the last frame): unless the movie is at
	// it, the seek of GoToFrame (in line) and the frame kept whatever the
	// seek answered (the -6 test is dead); then Play(frame, false), and a
	// current frame at or past FrameCount (unsigned) becomes 0. No caller.
	// Named by behavior.
	void PlayTo(int frame);

	// (?) An open movie seeks back to SavedFrame, which becomes the
	// current frame; false when the seek answers -6. True when not open.
	bool RestoreFrame();

	// Plays up to frame `end` (outside the movie: the last frame) with the
	// message pump running: frames are drawn while the game window has the
	// focus (the palette set when it changed, the subtitles updated, the
	// frame callback run); without it the movie pauses and the loop sleeps
	// 33 ms at a time. 16-bit color modes 1 and 4 with a pixel format get
	// the color table and their drawers first. 1 when Escape stopped it
	// (not with `cannotSkip`), 0 at the end.
	int Play(int end, bool cannotSkip);

	// (?) The next frame, drawn as Play draws one (the first call sets
	// the stop frame and the 16-bit drawers): true when one was drawn;
	// `done` is set when the movie ended. A movie that lost the focus is
	// paused (see PausedOnce) unless a recording plays back or a special
	// dialog is up.
	bool AdvanceFrame(char * done);

	// (?) An open movie not paused yet is paused (VQA::Play mode 2);
	// Paused is set either way.
	void Pause();

	// (?) Paused is cleared.
	void Unpause();

	// (?) An open movie is closed (VQA::Close).
	void Close();

	// (?) The movie's play state goes back to the start (VQA::Reset), the
	// subtitles too.
	void Reset();

	// (?) The colour mode Open kept.
	int GetColorMode() const;

	// (?) The library is told where to draw (VQA::SetDrawBuffer; x and y
	// -1 become 0); a width or height of -1 is the one kept before,
	// another is kept. True when the library accepts.
	bool SetDrawBuffer(void * buffer, int width, int height, int x, int y);

	// (?) The pixel format for the colour table (-1: none).
	void SetPixelFormat(int format);

	// (?) With a pixel format, the `bytes` bytes of 16-bit pixels at
	// `pixels` are translated (VQA::TranslateColors); SavedFrame becomes
	// the current frame either way.
	void TranslateColors(unsigned short * pixels, unsigned bytes);

	// The movie's width and height (Open).
	int GetWidth() const;
	int GetHeight() const;

	// (?) No caller (0x759790): the movie's palette (+0x204) made the
	// screen's (Set_Palette, a jump with the palette in ECX).
	void ApplyPalette();

	// (?) No caller (0x759810): the open movie's header version (the
	// handle's first word), -1 without a handle.
	int GetVersion() const;

	// (?) No caller (0x759F90, 0x759FA0): the player's Lock and Unlock
	// callbacks run (jumps through +0x540 and +0x544).
	void * LockBuffer();
	void UnlockBuffer();

	// (?) No caller (0x759670): a stream handler over the stream buffer
	// ReadChunk fills (VQAStreamHandler's commands): 1 .. 4 answer 0; 5
	// copies `size` bytes at StreamRead into `buffer` and moves StreamRead
	// on (1, nothing copied, when that passes StreamSize); 7 seeks
	// StreamRead by `size` from `buffer` (0 the start, 1 the current
	// place, 2 the end: StreamSize - size - 1; 0, another mode 1); 6 and
	// the rest answer 1. Its trampoline BufferStream (0x75A2D0, a
	// __fastcall: the handle in ECX, the command in EDX) is the handler
	// nothing installs.
	int BufferHandler(int command, void * buffer, int size);
	static int BufferStream(VQAHandle * handle, int command, void * buffer, int size);

	// (?) No caller (0x759200): one Windows message handled: the pump's
	// count goes up, and when one waits (Peek_Message, not removed) it is
	// taken (Get_Message), translated and dispatched. False when that
	// message was WM_QUIT (left undispatched), else true.
	static bool PumpMessage();

	// (?) The stream handler for a file on disk (VQAStreamHandler's
	// commands): 3 opens `buffer` (the name), 4 closes, 5 reads `size`
	// bytes (1 when fewer came), 7 seeks to `size` from `buffer` (the seek
	// mode; 1 when the position is 0), 8 checks that the byte before
	// `size` (or at it, coming back) can be read, 9 writes the file's size
	// to `buffer`. 1 and 2 answer 0, the rest 1.
	int FileHandler(int command, void * buffer, int size);

	// (?) The same for a movie in a MIX archive: command 3 opens the
	// archive holding this movie (MixFileClass::Offset) and seeks to the
	// movie in it.
	int MixHandler(int command, void * buffer, int size);

	// The handlers the configuration is given (__cdecl; the VQAClass is
	// the handle's UserData). Only Memory (0x75A2F0) is a ledger function.
	static int FileStream(VQAHandle * handle, int command, void * buffer, int size);  // 0x75A100
	static int MixStream(VQAHandle * handle, int command, void * buffer, int size);   // 0x75A2B0
	static void * Memory(VQAHandle * handle, int command, void * block, int size);    // 0x75A2F0
	static void * Event(VQAHandle * handle, int command, void * data, int size);      // 0x75A350

	// (?) The movie options (18 bits at 0xB45BA8): all cleared, then
	// option 6 set.
	static void ClearOptions();
	// (?) Option `option` is set.
	static void SetOption(int option);
	// (?) Option `option` is cleared (0x75A7F0, no caller).
	static void ClearOption(int option);
	// (?) Option `option` flipped (0x75A830, no caller): true when it is
	// set now.
	static bool ToggleOption(int option);
	// (?) Whether option `option` is set.
	static bool Option(int option);
	static unsigned char Options[3]; // 0xB45BA8
	// (?) Set when AdvanceFrame first paused a movie for the focus; never
	// cleared.
	static bool PausedOnce; // 0xB45BA4

	MovieSubtitles * Subtitles = nullptr; // +0x000  set by the VQA player
	CCFileClass File;                     // +0x004
	bool FileOpen = false;                // +0x070
	char Name[263]{};                     // +0x071
	VQAConfig Config;                     // +0x178
	VQAHandle * Handle = nullptr;         // +0x200
	unsigned char Palette[0x300]{};       // +0x204
	int CurrentFrame = 0;                 // +0x504
	int FrameCount = 0;                   // +0x508
	int ColorMode = 0;                    // +0x50C
	int PixelFormat = -1;                 // +0x510
	bool IsOpen = false;                  // +0x514
	int Width = 0;                        // +0x518
	int Height = 0;                       // +0x51C
	int DrawWidth = 0;                    // +0x520
	int DrawHeight = 0;                   // +0x524
	bool PaletteChanged = false;          // +0x528
	int Flags = 0;                        // +0x52C
	unsigned StreamSize = 0;              // +0x530
	unsigned StreamPos = 0;               // +0x534
	unsigned StreamRead = 0;              // +0x538
	char * StreamBuffer = nullptr;        // +0x53C
	LockCallback Lock = nullptr;          // +0x540
	UnlockCallback Unlock = nullptr;      // +0x544
	FrameCallback OnFrame = nullptr;      // +0x548
	int SavedFrame = 0;                   // +0x54C
	bool Paused = false;                  // +0x550
	bool AdvanceStarted = false;          // +0x551
};
