#pragma once

// The VQA movie library the executable links (0x7BE640 .. 0x7C3D60, and
// the 16-bit colour table helpers at 0x748220 .. 0x7483A1 beside its pixel
// drawers): a movie is opened into a handle (VQAHandle, 0x7DC bytes, made
// by VQA::Open through the configuration's memory handler), played frame
// by frame and closed again. The game reaches it through VQAClass
// (movie/vqaclass.h). The configuration and the handle are declared as far
// as converted code reads them; the names are by behavior (the executable
// names none of this; YRpp has none of it).
//
// The library's register conventions: the handle in ECX, the next
// argument in EDX, the rest on the stack (a __fastcall); the handlers in
// the configuration are __cdecl and take the handle first.

struct VQAHandle;

// The stream handler (VQAConfig::StreamHandler): `command` 3 opens the
// file named by `buffer`, 4 closes it, 5 reads `size` bytes into `buffer`,
// 7 and 8 seek, 9 writes the size to `buffer`. 0 is success.
using VQAStreamHandler = int (*)(VQAHandle * handle, int command, void * buffer, int size);
// The memory handler (VQAConfig::MemoryHandler): `command` 2 allocates
// `size` bytes, 3 frees `block`; others answer `block` or null.
using VQAMemoryHandler = void * (*)(VQAHandle * handle, int command, void * block, int size);
// The event handler (VQAConfig::EventHandler): `command` 2 is a new
// palette at `data`, 3 is a frame of `size` bytes at `data` to translate,
// 6 asks for the draw buffer (the answer), 7 gives it back.
using VQAEventHandler = void * (*)(VQAHandle * handle, int command, void * data, int size);
// The clock (VQAConfig::Timer): ticks at VQAConfig::TimerRate per second.
using VQATimer = unsigned (*)(VQAHandle * handle);
// A frame drawer the library calls through (VQAHandle Drawer1, Drawer2).
// Opaque here: the drawers are not converted, and only the no-op one
// (VQA::NoDrawer) is named.
using VQADrawer = void (*)();

// How a movie is played (34 ints; VQAClass keeps one at +0x178, the handle
// a copy at +0x40). The defaults (VQA::DefaultConfig) are in the comments.
struct VQAConfig
{
	VQAStreamHandler StreamHandler = nullptr; // +0x00  null
	VQAMemoryHandler MemoryHandler = nullptr; // +0x04  null
	VQAEventHandler EventHandler = nullptr;   // +0x08  null
	int Unknown0C = 0;                        // +0x0C  0
	VQATimer Timer = nullptr;                 // +0x10  null
	int Unknown14 = 0;                        // +0x14  0
	void * SoundHandler = nullptr;            // +0x18  null (?) VQAClass puts an audio function here
	void * Unknown1C = nullptr;               // +0x1C  null; VQAClass points it at a byte
	int Unknown20 = -1;                       // +0x20  -1
	int Unknown24 = -1;                       // +0x24  -1
	int Unknown28 = -1;                       // +0x28  -1
	int Unknown2C = -1;                       // +0x2C  -1
	int Unknown30 = -1;                       // +0x30  -1
	int Unknown34 = -1;                       // +0x34  -1
	int TimerRate = 0;                        // +0x38  0; the timer's ticks per second
	int Unknown3C = 0;                        // +0x3C  0
	unsigned DrawFlags = 0;                   // +0x40  0
	unsigned OptionFlags = 1;                 // +0x44  1
	int Unknown48 = 6;                        // +0x48  6
	int Unknown4C = 3;                        // +0x4C  3
	int Unknown50 = 0;                        // +0x50  0
	int Unknown54 = 0;                        // +0x54  0
	int Unknown58 = -1;                       // +0x58  -1
	int Unknown5C = 0x800;                    // +0x5C  0x800
	int Unknown60 = -1;                       // +0x60  -1
	int Volume = 0x7FFF7FFF;                  // +0x64  0x7FFF7FFF
	int Unknown68 = 0;                        // +0x68  0
	void * UserData = nullptr;                // +0x6C  null; the handlers' owner (VQAClass)
	int Unknown70 = -1;                       // +0x70  -1
	int Unknown74 = 0;                        // +0x74  0
	int Unknown78 = 0;                        // +0x78  0
	int Unknown7C = 0;                        // +0x7C  0
	int Unknown80 = 0;                        // +0x80  0
	int SoundLatency = 0;                     // +0x84  0
};

// A marker: a stretch of frames the movie names (VQA::PlayMarker).
struct VQAMarker
{
	unsigned short Start; // +0x00
	unsigned short End;   // +0x02
};

// An open movie (0x7DC bytes, made by VQA::Open; not converted). The
// fields converted code reads or writes, in address order; the gaps are
// not declared.
struct VQAHandle
{
	unsigned short Width = 0;     // +0x02  (?) the picture's width (VQAClass::Open)
	unsigned short Height = 0;    // +0x04  (?) its height
	void * Buffer = nullptr;      // +0x08  the draw buffer (VQA::SetDrawBuffer)
	unsigned short ColorMode = 0; // +0x0C  (?) VQAClass::Open keeps it as the colour mode
	int Frames = 0;               // +0x10  the frame count
	int Unknown14 = 0;            // +0x14
	int Unknown18 = 0;            // +0x18
	int Unknown20 = 0;            // +0x20
	int Unknown24 = 0;            // +0x24
	int Unknown28 = 0;            // +0x28
	int Unknown2C = 0;            // +0x2C
	int MemoryUsed = 0;           // +0x30  (?) the bytes taken through the memory handler (MakeDrawBuffer adds its buffer's)
	int Unknown38 = 0;            // +0x38
	VQAConfig Config;             // +0x40  the configuration it was opened with
	unsigned short HeaderFrames = 0; // +0xEC  the file header's frame count
	unsigned short ImageWidth = 0;   // +0xEE
	unsigned short ImageHeight = 0;  // +0xF0
	unsigned char BlockWidth = 0;    // +0xF2
	unsigned char BlockHeight = 0;   // +0xF3
	unsigned short X = 0;            // +0xFA  the header's place for the picture
	unsigned short Y = 0;            // +0xFC
	unsigned char HeaderColorMode = 0; // +0x108  1 and 4 are 16-bit pixels
	int StopFrame = 0;            // +0x11C  the frame play stops after (VQA::SetStop)
	int Marker = 0;               // +0x120  the marker played (VQA::PlayMarker)
	int LoopCount = 0;            // +0x124
	int RangeStart = 0;           // +0x128
	int RangeEnd = 0;             // +0x12C
	int QueuedEnd = 0;            // +0x130  (?) the next range's end (mode 1)
	int QueuedCount = 0;          // +0x134  (?) the next range's loop count (mode 1)
	int Unknown138 = 0;           // +0x138
	int Unknown13C = 0;           // +0x13C
	int Unknown140 = 0;           // +0x140
	int Unknown144 = 0;           // +0x144
	unsigned TimeBase = 0;        // +0x148  added to the clock (VQA::GetTime)
	unsigned Flags = 0;           // +0x150  0x10 a draw buffer is set, 0x20 the library made it (MakeDrawBuffer), 0x80 (?) playing
	void * OwnBuffer = nullptr;   // +0x158  (?) the draw buffer MakeDrawBuffer made
	unsigned OwnWidth = 0;        // +0x15C  (?) its width
	unsigned OwnHeight = 0;       // +0x160  (?) and height
	void * DrawBuffer = nullptr;  // +0x1A8
	unsigned DrawWidth = 0;       // +0x1AC
	unsigned DrawHeight = 0;      // +0x1B0
	int DrawX = 0;                // +0x1B4
	int DrawY = 0;                // +0x1B8
	int DrawOffset = 0;           // +0x1BC  where in the buffer the picture starts
	int Mark6D0 = 0;              // +0x6D0  (?) cleared by VQA::ClearMark
	int Unknown708 = 0;           // +0x708
	int Unknown70C = 0;           // +0x70C
	int Unknown710 = 0;           // +0x710
	unsigned short MarkerCount = 0; // +0x714
	unsigned short MarkerFlags = 0; // +0x716  (?) bits 0 and 1: the markers start key frames (IsMarkerStart)
	VQAMarker * Markers = nullptr;  // +0x71C
	unsigned short GroupCount = 0;     // +0x758  (?) how many frame groups GroupStarts lists
	unsigned short * GroupStarts = nullptr; // +0x760  (?) each group's first frame, ascending
	unsigned * FrameOffsets = nullptr; // +0x764  each frame's place in the file, in words (low 28 bits)
	VQADrawer Drawer1 = nullptr;  // +0x784
	VQADrawer Drawer2 = nullptr;  // +0x788
	int Unknown7A0 = 0;           // +0x7A0
	int Unknown7A4 = 0;           // +0x7A4
	unsigned Unknown7BC = 0;      // +0x7BC
	int Unknown7C4 = 0;           // +0x7C4
};

namespace VQA {

// (?) `config` gets the default configuration (the 34 ints at 0x84E738,
// the initializers of VQAConfig).
void DefaultConfig(VQAConfig * config);

// (?) The handle's +0x6D0 is set to -1 (VQA::Play and VQA::SeekFrame call
// this first). Named by behavior.
void ClearMark(VQAHandle * handle);

// (?) The two frame drawers are set; a null one becomes NoDrawer. -1.
int SetDrawers(VQAHandle * handle, VQADrawer drawer1, VQADrawer drawer2);

// Not a ledger function: the drawer that draws nothing (0x7BF220, a bare
// ret).
void NoDrawer();

// (?) Where the picture is drawn: a `width` x `height` buffer (0: the
// image's own size), the picture at (x, y) within it (both negative: the
// header's place when DrawFlags has 0x8, else centered; DrawFlags 0x40
// halves everything, 0x20 and 0x30 count from the right and bottom). -1,
// or -0x18 when the place is outside the buffer (the place is kept
// anyway). A non-null `buffer` becomes the draw buffer; Flags gets 0x10.
int SetDrawBuffer(VQAHandle * handle, void * buffer, unsigned width, unsigned height, int x, int y);

// (?) Plays the frames of `marker` (VQA::PlayRange with its start and
// end), the marker remembered. -0x17 for a marker the movie lacks.
int PlayMarker(VQAHandle * handle, int marker, int count, int mode);

// (?) Plays frames `start` .. `end`, `count` times (negative: forever).
// `mode` 0 plays them next, 1 queues them after the range playing, 2 seeks
// to `start` now (VQA::SeekFrame). -1, or -0x17 for frames out of order or
// outside the movie, a bad mode, or a failed seek.
int PlayRange(VQAHandle * handle, int start, int end, int count, int mode);

// (?) Play state back to the start: the whole movie, no marker, no loops,
// no ranges queued. -1.
int Reset(VQAHandle * handle);

// (?) Play stops after `frame` (1 .. the header's count): the old stop
// frame is answered; -1 (nothing set) otherwise.
int SetStop(VQAHandle * handle, int frame);

// (?) The block size and the header's colour mode. -1.
int GetBlockInfo(VQAHandle * handle, int * blockWidth, int * blockHeight, int * colorMode);

// (?) The most bytes any marker's frames take in the file: from the
// marker's first frame to the frame after its last (to `streamEnd`, when
// positive, for a marker ending on the last frame). 0 without markers.
int LargestMarkerSpan(VQAHandle const * handle, int streamEnd);

// (?) The clock is set so that GetTime answers `time` now.
void SetTime(VQAHandle * handle, unsigned time);

// (?) The clock moves on by `ticks`.
void AddTime(VQAHandle * handle, int ticks);

// (?) The movie's clock in 60ths of a second: TimeBase plus the timer's
// ticks scaled from TimerRate (unsigned, the product wrapping in 32 bits).
unsigned GetTime(VQAHandle * handle);

// (?) The same as GetTime, a second copy that reads TimerRate before
// asking the timer (VQAClass::Play and AdvanceFrame call this one).
unsigned GetPlayTime(VQAHandle * handle);

// (?) The memory handler a configuration without one gets (VQA::Open puts
// it at +0x04 of the handle's copy): command 2 is malloc(size), 3
// free(block) (null), 4 and 5 (lock and unlock) answer `block`, 6 stores
// -1 (no limit) in the int at `block`; anything else, and 6, answers
// null. The handle is not used. Named by behavior.
void * DefaultMemoryHandler(VQAHandle * handle, int command, void * block, int size);

// (?) The FINF chunk of `size` bytes (in EDX; the handle in ECX): with a
// frame table (FrameOffsets) it is read there ((size + 1) & ~1 bytes,
// stream command 5), else skipped (command 7 from the current place,
// whence 1). -1; -4 when the read failed, -6 when the skip did. Named by
// behavior.
int ReadFrameInfo(VQAHandle * handle, int size);

// (?) Whether `frame` (in EDX) starts a marker's frames: frame 0 always;
// another only with markers whose flags (MarkerFlags bits 0 and 1) say
// so, when one of them starts there. 1 or 0. Named by behavior.
int IsMarkerStart(VQAHandle const * handle, int frame);

// (?) The group of frames `frame` (in EDX) lies in (GroupStarts: the first
// group whose start is at or before it and whose successor starts after
// it; the last group when none): `*first` (when given) its first frame,
// `*last` (when given) the frame before the next group's start, or Frames
// for the last group. Named by behavior.
//
// Changed: with no groups at all the executable reads the word before
// the table (group -1); nothing is stored here.
void FrameGroup(VQAHandle const * handle, int frame, int * first, int * last);

// (?) Prepares the draw buffer before play (VQA::Play): its size is the
// configuration's (+0x20, +0x24) when both are set (not -1), else the
// image's (plus the header's place with DrawFlags 0x8). The
// configuration's buffer (+0x1C) is taken when there is one; without one,
// DrawFlags 0x1 has the library make it (memory handler command 2,
// width x height bytes, twice that for 16-bit colour modes 1 and 4;
// counted in MemoryUsed, locked (command 4) and zero-filled, kept as
// OwnBuffer with its size, Flags 0x20), and without that flag the answer
// is -9. VQA::SetDrawBuffer then gets the buffer, the size and the
// configuration's place (+0x28, +0x2C); Flags 0x10. -1; -8 when the
// buffer cannot be had. Named by behavior.
int MakeDrawBuffer(VQAHandle * handle);

// Not converted (pending seams, runtime/pending.h): opening (the handle
// is allocated through the configuration's memory handler, the file read
// through its stream handler), closing, playing and seeking.
int Open(char const * name, VQAConfig * config, VQAHandle ** handle);
void Close(VQAHandle * handle);
int Play(VQAHandle * handle, int mode, int unknown);
int SeekFrame(VQAHandle * handle, int frame, int unknown);

// (?) The 15-bit to 16-bit colour table (0xB1D14C): 0x8000 entries
// (0x1FFFC bytes allocated), entry (r << 10) | (g << 5) | b. Null until
// built.
extern unsigned short * ColorTable;

// (?) The colour table is built anew (the old one freed) for pixel
// `format`: entry (r << 10) | (g << 5) | b becomes
// (r << R) | (g << G) | (b << B) with (R, G, B) = (10, 5, 0), (11, 6, 1),
// (11, 6, 0) and (11, 5, 0) for formats 0 .. 3. False when the allocation
// fails or the format is another (the new table is kept unfilled then).
bool BuildColorTable(int format);

// (?) The colour table is freed.
void FreeColorTable();

// (?) `count` pixels at `pixels` are translated through the colour table.
void TranslateColors(unsigned short * pixels, int count);

} // namespace VQA
