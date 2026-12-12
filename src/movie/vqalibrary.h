#pragma once

// The VQA movie library the executable links (0x7BE640 .. 0x7C3D60, and
// the 16-bit colour table helpers at 0x748220 .. 0x7483A1 beside its pixel
// drawers): a movie is opened into a handle (VQAHandle, 0x7DC bytes, made
// by VQA::Open through the configuration's memory handler), played frame
// by frame and closed again. The game reaches it through VQAClass
// (movie/vqaclass.h). The configuration and the handle are declared as far
// in full (wave 16b); the names are by behavior (the executable names none
// of this; YRpp has none of it). Blocks that hold pointers (the handle,
// the codebook and frame buffers, the custom chunk slots) are asked of the
// memory handler at this build's sizes; MemoryUsed counts the
// executable's (0x7DC, 0x18, 0x2C and 0xC bytes a header).
//
// The library's register conventions: the handle in ECX, the next
// argument in EDX, the rest on the stack (a __fastcall); the handlers in
// the configuration are __cdecl and take the handle first.

struct VQAHandle;

// The stream handler (VQAConfig::StreamHandler): `command` 3 opens the
// file named by `buffer`, 4 closes it, 5 reads `size` bytes into `buffer`,
// 7 seeks by `size` (`buffer` is the origin: 0 the start, 1 the current
// place), 8 seeks the same way and checks a byte is there, 9 writes the
// file's size to the int at `buffer`. 0 is success.
using VQAStreamHandler = int (*)(VQAHandle * handle, int command, void * buffer, int size);
// The memory handler (VQAConfig::MemoryHandler): `command` 2 allocates
// `size` bytes, 3 frees `block`, 4 and 5 lock and unlock it, 6 stores the
// most it may hand out in the int at `block` (-1: no limit); others answer
// `block` or null.
using VQAMemoryHandler = void * (*)(VQAHandle * handle, int command, void * block, int size);
// The event handler (VQAConfig::EventHandler): `command` 2 is a new
// palette at `data` (`size` bytes), 3 a codebook of `size` bytes at `data`
// to translate, 4 and 5 a marker's first and last frame (`data` the frame,
// `size` the marker), 6 asks for the draw buffer (the answer), 7 gives it
// back; a custom chunk's id is a command too (its data and size).
using VQAEventHandler = void * (*)(VQAHandle * handle, int command, void * data, int size);
// The clock (VQAConfig::Timer): ticks at VQAConfig::TimerRate per second.
using VQATimer = unsigned (*)(VQAHandle * handle);
// The sound handler (VQAConfig::SoundHandler): `command` 1 says the movie
// has no sound, 2 opens the sound (`data` a VQAAudioFormat, `size` 0x10),
// 3 closes it, 4 starts it, 5 queues `size` bytes at `data`, 6 pauses, 7
// stops. Negative answers other than -1 are failures.
using VQASoundHandler = int (*)(VQAHandle * handle, int command, void * data, int size);
// (?) Asked before each frame is drawn (VQAConfig::Unknown0C): a non-zero
// answer stops play (-2). The handle is null when frames are skipped.
using VQAFrameCallback = int (*)(VQAHandle * handle, int frame);
// (?) A second clock read by VQA::Play (VQAConfig::Unknown14).
using VQAClock = int (*)(VQAHandle * handle);
// A frame drawer: the codebook, the frame's block pointers, the place in
// the draw buffer, the blocks across and down and the buffer's width.
using VQADrawer = void (*)(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);

// How a movie is played (34 ints; VQAClass keeps one at +0x178, the handle
// a copy at +0x40). The defaults (VQA::DefaultConfig) are in the comments.
struct VQAConfig
{
	VQAStreamHandler StreamHandler = nullptr; // +0x00  null (VQA::Open: VQA::FileStream)
	VQAMemoryHandler MemoryHandler = nullptr; // +0x04  null (VQA::Open: VQA::DefaultMemoryHandler)
	VQAEventHandler EventHandler = nullptr;   // +0x08  null
	VQAFrameCallback Unknown0C = nullptr;     // +0x0C  null
	VQATimer Timer = nullptr;                 // +0x10  null
	VQAClock Unknown14 = nullptr;             // +0x14  null
	VQASoundHandler SoundHandler = nullptr;   // +0x18  null; VQAClass puts an audio function here
	void * Unknown1C = nullptr;               // +0x1C  null; the draw buffer to use (VQAClass points it at a byte)
	int Unknown20 = -1;                       // +0x20  -1; the draw buffer's width
	int Unknown24 = -1;                       // +0x24  -1; and height
	int Unknown28 = -1;                       // +0x28  -1; the picture's place in it
	int Unknown2C = -1;                       // +0x2C  -1
	int Unknown30 = -1;                       // +0x30  -1; the frames a second (-1: the header's)
	int Unknown34 = -1;                       // +0x34  -1; the frames a second the clock counts (-1 or 0: the header's)
	int TimerRate = 0;                        // +0x38  0; the timer's ticks per second
	int Unknown3C = 0;                        // +0x3C  0
	unsigned DrawFlags = 0;                   // +0x40  0
	unsigned OptionFlags = 1;                 // +0x44  1; 1 sound, 2 (?) frame-locked clock, 0x20 markers cached, 0x40 the second sound track, 0x100 the cache sized by the file, 0x200 (?) audio waits
	int Unknown48 = 6;                        // +0x48  6; the frame buffers
	int Unknown4C = 3;                        // +0x4C  3; the codebook buffers (0 or less: worked out)
	int Unknown50 = 0;                        // +0x50  0
	void * Unknown54 = nullptr;               // +0x54  null; a sound buffer of the caller's
	int Unknown58 = -1;                       // +0x58  -1; the sound buffer's size (-1: a second and a half)
	int Unknown5C = 0x800;                    // +0x5C  0x800; the size of a sound buffer slot
	int Unknown60 = -1;                       // +0x60  -1
	int Volume = 0x7FFF7FFF;                  // +0x64  0x7FFF7FFF
	int Unknown68 = 0;                        // +0x68  0
	void * UserData = nullptr;                // +0x6C  null; the handlers' owner (VQAClass)
	int Unknown70 = -1;                       // +0x70  -1; a marker to play from the start (VQA::Open)
	int Unknown74 = 0;                        // +0x74  0; its loop count
	int Unknown78 = 0;                        // +0x78  0; VQA::FileStream keeps its file descriptor here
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

// What VQA::OpenAudio hands the sound handler (command 2): 0x10 bytes in
// the executable, the two callbacks its sound code calls.
struct VQAAudioFormat
{
	unsigned short Rate = 0;  // +0x00
	unsigned char Channels = 0; // +0x02
	unsigned char Bits = 0;   // +0x03
	int Unknown04 = 0;        // +0x04  (?) left unset by the executable
	int (*Fill)(VQAHandle * handle) = nullptr;              // +0x08  VQA::FillAudio
	int (*Release)(VQAHandle * handle, void * buffer) = nullptr; // +0x0C  VQA::ReleaseAudio
};

// A codebook buffer (a 0x18-byte header and the codebook after it, made
// by VQA::AllocBuffers; a ring).
struct VQACodebookNode
{
	unsigned char * Data = nullptr;   // +0x00  the codebook (right after the header)
	VQACodebookNode * Next = nullptr; // +0x04
	VQACodebookNode * Prev = nullptr; // +0x08
	unsigned Flags = 0;               // +0x0C  2 compressed, 4 unpacked into the shared buffer, 8 to be translated
	int Offset = 0;                   // +0x10  where in Data the compressed codebook starts
	int Size = 0;                     // +0x14  its size
};

// A frame buffer (a 0x2C-byte header, the block pointers and the palette
// after it, made by VQA::AllocBuffers; a ring).
struct VQAFrameNode
{
	unsigned char * Data = nullptr;        // +0x00  the block pointers (right after the header)
	VQACodebookNode * Codebook = nullptr;  // +0x04  the codebook the frame is drawn with
	unsigned char * Palette = nullptr;     // +0x08  the palette (after the pointers)
	VQAFrameNode * Next = nullptr;         // +0x0C
	VQAFrameNode * Prev = nullptr;         // +0x10
	unsigned Flags = 0;                    // +0x14  1 loaded, 2 key frame, 4 a palette, 8 the palette compressed, 0x10 the pointers compressed, 0x20 drawn by the second drawer, 0x40 unpacked into the shared buffer, 0x80 (?) held, 0x100 / 0x200 a marker starts / ends, 0x400 custom chunks, 0x800 (?) loaded again
	unsigned SavedFlags = 0;               // +0x18  the flags before the frame was let go
	int Frame = 0;                         // +0x1C
	int PointerOffset = 0;                 // +0x20  where in Data the compressed pointers start
	int PaletteOffset = 0;                 // +0x24  where in Palette the compressed palette starts
	int PaletteSize = 0;                   // +0x28
};

// The custom chunk tables (MFCI / MSCI chunks): 0x18-byte frame entries
// and 0x10-byte type entries as the file has them, and the buffers kept
// per type (0xC bytes each in the executable).
struct VQAChunkFrame
{
	unsigned Frame;      // +0x00
	unsigned Type;       // +0x04  the type's id
	unsigned Unknown[4]; // +0x08
};
struct VQAChunkType
{
	unsigned Id;        // +0x00  the chunk id (also the event command)
	unsigned Value4;    // +0x04  MFCT: the frames between buffers; MSCT: the buffer size
	unsigned Value8;    // +0x08  MFCT: the buffer size
	unsigned ValueC;    // +0x0C
};
struct VQAChunkBuffer
{
	unsigned char * Data = nullptr; // +0x00
	int Size = 0;                   // +0x04  the bytes read
	int Frame = -1;                 // +0x08  the frame they came with
};
struct VQAChunkSlot
{
	int Count = 0;                     // +0x00
	int Next = 0;                      // +0x04  the buffer read into next
	VQAChunkBuffer * Buffers = nullptr; // +0x08
};

// An open movie (0x7DC bytes in the executable, made by VQA::Open through
// the configuration's memory handler, which is asked for this build's size
// while MemoryUsed counts the executable's). The fields in address order;
// the gaps are not read by the executable. Packed to two bytes, as the
// executable's is (the header's MaxCodebookSize and AudioPreload sit at
// +0x10A and +0x10E).
#pragma pack(push, 2)
struct VQAHandle
{
	unsigned short Version = 0;   // +0x00  the header's version
	unsigned short Width = 0;     // +0x02  the picture's width (VQAClass::Open)
	unsigned short Height = 0;    // +0x04  its height
	unsigned short unknown_06 = 0; // +0x06  (?) no reader; keeps Buffer at +0x08 under the packing
	void * Buffer = nullptr;      // +0x08  the draw buffer (VQA::SetDrawBuffer)
	unsigned short ColorMode = 0; // +0x0C  the header's colour mode (VQAClass::Open keeps it)
	unsigned short FrameRate = 0; // +0x0E  the header's frames a second
	int Frames = 0;               // +0x10  the frame count
	int Unknown14 = 0;            // +0x14  (?) the frames loaded ahead
	int Unknown18 = 0;            // +0x18  (?) the frames drawn
	int Unknown1C = 0;            // +0x1C  (?) the frames skipped forward
	int Unknown20 = 0;            // +0x20  (?) the clock when play started
	int Unknown24 = 0;            // +0x24  (?) the clock when play paused
	int Unknown28 = 0;            // +0x28  (?) the second clock's last reading
	int Unknown2C = 0;            // +0x2C  (?) its longest step
	int MemoryUsed = 0;           // +0x30  the bytes taken through the memory handler
	int SoundStream = 0;          // +0x34  (?) the index of its entry in the sound streams' table (VQASound::Open writes it; one entry here, so 0)
	int Unknown38 = 0;            // +0x38  (?) the silent sound slots played
	unsigned short AudioRate = 0;   // +0x3C  the sound played: the samples a second
	unsigned char AudioChannels = 0; // +0x3E
	unsigned char AudioBits = 0;    // +0x3F
	VQAConfig Config;             // +0x40  the configuration it was opened with
	char NameTail[32] = {};       // +0xC8  the file name's last 31 characters
	// The VQHD chunk (+0xE8 .. +0x111).
	unsigned short HeaderVersion = 0; // +0xE8
	unsigned short HeaderFlags = 0;   // +0xEA  1 sound, 2 a second sound track, 4 (?) partial frames, 8 (?) sound can be seeked, 0x10 (?) loop frames
	unsigned short HeaderFrames = 0;  // +0xEC  the file header's frame count
	unsigned short ImageWidth = 0;    // +0xEE
	unsigned short ImageHeight = 0;   // +0xF0
	unsigned char BlockWidth = 0;     // +0xF2
	unsigned char BlockHeight = 0;    // +0xF3
	unsigned char HeaderRate = 0;     // +0xF4  frames a second
	unsigned char CodebookParts = 0;  // +0xF5  the frames a codebook is spread over (0: CINF says)
	unsigned short HeaderColors = 0;  // +0xF6
	unsigned short MaxBlocks = 0;     // +0xF8  the most codebook entries
	unsigned short X = 0;             // +0xFA  the header's place for the picture
	unsigned short Y = 0;             // +0xFC
	unsigned short MaxPointerSize = 0; // +0xFE
	unsigned short HeaderAudioRate = 0;     // +0x100
	unsigned char HeaderAudioChannels = 0;  // +0x102
	unsigned char HeaderAudioBits = 0;      // +0x103
	unsigned short AltAudioRate = 0;        // +0x104  the second sound track
	unsigned char AltAudioChannels = 0;     // +0x106
	unsigned char AltAudioBits = 0;         // +0x107
	unsigned char HeaderColorMode = 0;      // +0x108  1 and 4 are 16-bit pixels
	unsigned char Header109 = 0;            // +0x109
	unsigned MaxCodebookSize = 0;           // +0x10A
	unsigned AudioPreload = 0;              // +0x10E  the sound bytes stored ahead of the frames
	unsigned char ClipData[10] = {};        // +0x112  the CLIP chunk
	int StopFrame = 0;            // +0x11C  the frame play stops after (VQA::SetStop)
	int Marker = 0;               // +0x120  the marker played (VQA::PlayMarker)
	int LoopCount = 0;            // +0x124
	int RangeStart = 0;           // +0x128
	int RangeEnd = 0;             // +0x12C
	int QueuedEnd = 0;            // +0x130  (?) the next range's end (mode 1)
	int QueuedCount = 0;          // +0x134  (?) the next range's loop count (mode 1)
	int Unknown138 = 0;           // +0x138  (?) the next range's end, for the clock
	int Unknown13C = 0;           // +0x13C  (?) its start
	int Unknown140 = 0;           // +0x140  (?) the range the clock plays: its end
	int Unknown144 = 0;           // +0x144  (?) and its start
	unsigned TimeBase = 0;        // +0x148  added to the clock (VQA::GetTime)
	unsigned unknown_14C = 0;     // +0x14C  (?) nothing converted reads it
	unsigned Flags = 0;           // +0x150  1 sound waits, 2 drawing done, 4 loading done, 8 playing, 0x10 a draw buffer is set, 0x20 the library made it (MakeDrawBuffer), 0x40 paused, 0x80 a range looped, 0x100 a queued range, 0x200 / 0x400 (?) sound held, 0x800 (?) ahead of the clock
	unsigned AllocFlags = 0;      // +0x154  1 the shared codebook, 2 the shared pointers, 4 the cache were made
	void * OwnBuffer = nullptr;   // +0x158  the draw buffer MakeDrawBuffer made
	unsigned OwnWidth = 0;        // +0x15C  its width
	unsigned OwnHeight = 0;       // +0x160  and height
	VQACodebookNode * CodebookLoad = nullptr;    // +0x164  the codebook buffer read into next
	VQACodebookNode * CodebookCurrent = nullptr; // +0x168  the codebook frames are loaded with
	VQACodebookNode * CodebookDrawn = nullptr;   // +0x16C  the codebook of the frame loaded last
	VQAFrameNode * FrameLoad = nullptr;          // +0x170  the frame buffer read into next
	int CodebookPartsRead = 0;    // +0x174
	int CodebookBytesRead = 0;    // +0x178
	int CodebookExpected = 0;     // +0x17C  the bytes a codebook in parts will take
	int LoadFrame = 0;            // +0x180  the frame read next
	int LastLoaded = 0;           // +0x184  the frame read last
	int FrameWaits = 0;           // +0x188  the times a frame buffer was still in use
	int AudioWaits = 0;           // +0x18C  the times the sound buffer was full
	int FrameBytes = 0;           // +0x190  the bytes of the frame read last
	int LargestFrame = 0;         // +0x194
	unsigned ChunkId = 0;         // +0x198  the chunk header read last
	unsigned ChunkSizeBE = 0;     // +0x19C
	VQAFrameNode * DrawNode = nullptr; // +0x1A0  the frame drawn next
	unsigned DrawFlags2 = 0;      // +0x1A4  1 the palette at +0x1C4 is new, 2 (?) step a frame, 4 (?) step back, 8 hold the frame, 0x10 (?) the frame was held
	void * DrawBuffer = nullptr;  // +0x1A8
	unsigned DrawWidth = 0;       // +0x1AC
	unsigned DrawHeight = 0;      // +0x1B0
	int DrawX = 0;                // +0x1B4
	int DrawY = 0;                // +0x1B8
	int DrawOffset = 0;           // +0x1BC  where in the buffer the picture starts
	int PaletteSize = 0;          // +0x1C0
	unsigned char Palette[0x300] = {}; // +0x1C4
	unsigned char Unknown4C4[0x200] = {}; // +0x4C4  not read by the executable
	int BlocksAcross = 0;         // +0x6C4
	int BlocksDown = 0;           // +0x6C8
	int BlockCount = 0;           // +0x6CC
	int Mark6D0 = 0;              // +0x6D0  the frame shown last (cleared by VQA::ClearMark)
	int Unknown6D4 = 0;           // +0x6D4
	int DrawMisses = 0;           // +0x6D8  the times the frame to draw was not loaded
	VQAFrameNode * Presented = nullptr; // +0x6DC  the frame drawn last
	int PresentedFrame = 0;       // +0x6E0
	VQAFrameNode * FrameNodes = nullptr;    // +0x6E4  the frame buffer ring
	unsigned char * SharedPointers = nullptr; // +0x6E8
	VQACodebookNode * CodebookNodes = nullptr; // +0x6EC  the codebook ring
	unsigned char * SharedCodebook = nullptr; // +0x6F0
	unsigned char * Cache = nullptr; // +0x6F4  the marker cache (OptionFlags 0x20)
	int CacheSize = 0;            // +0x6F8
	int CacheStart = 0;           // +0x6FC  the file place the cache starts at
	int CacheFill = 0;            // +0x700
	int CacheRead = 0;            // +0x704
	int Unknown708 = 0;           // +0x708  the cache's first frame
	int Unknown70C = 0;           // +0x70C  its last frame
	int Unknown710 = 0;           // +0x710  the marker it holds
	unsigned short MarkerCount = 0; // +0x714  the LINH chunk (+0x714 .. +0x71B)
	unsigned short MarkerFlags = 0; // +0x716  (?) bits 0 and 1: the markers start key frames (IsMarkerStart)
	unsigned char LinhRest[4] = {}; // +0x718
	VQAMarker * Markers = nullptr;  // +0x71C
	unsigned ChunkFrameCount = 0;   // +0x720  the MFCH chunk (+0x720 .. +0x72F)
	unsigned ChunkTypeCount = 0;    // +0x724
	unsigned char MfhcRest[8] = {}; // +0x728
	VQAChunkFrame * ChunkFrames = nullptr; // +0x730
	VQAChunkType * ChunkTypes = nullptr;   // +0x734
	VQAChunkSlot * ChunkSlots = nullptr;   // +0x738
	unsigned StreamTypeCount = 0;   // +0x73C  the MSCH chunk (+0x73C .. +0x743)
	unsigned char MshcRest[4] = {}; // +0x740
	VQAChunkType * StreamTypes = nullptr;  // +0x744
	VQAChunkSlot * StreamSlots = nullptr;  // +0x748
	unsigned short CodebookInfoCount = 0;  // +0x74C  the CINH chunk (+0x74C .. +0x753)
	unsigned short CodebookInfoParts = 0;  // +0x74E
	unsigned char CinhRest[4] = {};        // +0x750
	unsigned char * CodebookInfo = nullptr; // +0x754  6-byte entries: the first frame (word), the size (dword)
	unsigned short GroupCount = 0;     // +0x758  the PINH chunk (+0x758 .. +0x75F): how many frame groups GroupStarts lists
	unsigned char PinhRest[6] = {};    // +0x75A
	unsigned short * GroupStarts = nullptr; // +0x760  each group's first frame, ascending
	unsigned * FrameOffsets = nullptr; // +0x764  each frame's place in the file, in words (low 28 bits; 0x40000000 a key frame)
	int CodebookSize = 0;         // +0x768  a codebook buffer's size
	int PointerSize = 0;          // +0x76C  a frame's pointer room
	int PaletteRoom = 0;          // +0x770  a frame's palette room
	int SharedCodebookSize = 0;   // +0x774
	int SharedPointerSize = 0;    // +0x778
	int (*Loader)(VQAHandle * handle) = nullptr;    // +0x77C  advances to the next frame (VQA::StepFrame, VQA::StepAndDraw)
	int (*Presenter)(VQAHandle * handle) = nullptr; // +0x780  shows it (VQA::PresentFrame, VQA::PresentPalette)
	VQADrawer Drawer1 = nullptr;  // +0x784
	VQADrawer Drawer2 = nullptr;  // +0x788
	unsigned char * AudioBuffer = nullptr; // +0x78C  the sound ring
	unsigned AudioWrite = 0;      // +0x790  where sound is written next
	unsigned char * AudioSlotFull = nullptr;  // +0x794  a byte a slot: 1 holds sound
	unsigned short * AudioSlotPlays = nullptr; // +0x798  a word a slot: the silent plays to release first
	unsigned AudioSlots = 0;      // +0x79C
	int Unknown7A0 = 0;           // +0x7A0  the slot played next
	int Unknown7A4 = 0;           // +0x7A4  the slot released next (-1 none)
	unsigned char * AudioChunk = nullptr; // +0x7A8  a frame's sound, before it goes into the ring
	unsigned AudioChunkRead = 0;  // +0x7AC  the bytes of it already used
	unsigned AudioChunkSize = 0;  // +0x7B0
	unsigned AudioChunkRoom = 0;  // +0x7B4
	unsigned char * AudioSilence = nullptr; // +0x7B8  a silent slot
	unsigned Unknown7BC = 0;      // +0x7BC  sound flags: 0x40 playing, 0x80 a silent slot played, 0x100 the last sound is in, 0x200 drained, 0x400 (?) about to run dry, 0x40000000 the decoder is set up, 0x80000000 the sound was opened
	unsigned AudioReleaseAt = 0;  // +0x7C0  the ring place released next
	int Unknown7C4 = 0;           // +0x7C4  the ring place played next
	unsigned Unknown7C8 = 0;      // +0x7C8
	unsigned AudioBytesPerSecond = 0; // +0x7CC
	unsigned char AdpcmState[12] = {}; // +0x7D0  the IMA decoder's state: per channel a dword sample and a word step index
};
#pragma pack(pop)

namespace VQA {

// (?) `config` gets the default configuration (the 34 ints at 0x84E738,
// the initializers of VQAConfig).
void DefaultConfig(VQAConfig * config);

// (?) The handle's +0x6D0 is set to -1 (VQA::Play and VQA::SeekFrame call
// this first), which is also the answer. Named by behavior.
int ClearMark(VQAHandle * handle);

// (?) The two frame drawers are set; a null one becomes NoDrawer. -1.
int SetDrawers(VQAHandle * handle, VQADrawer drawer1, VQADrawer drawer2);

// (?) The drawer that draws nothing (0x7BF220, a bare ret; a ledger
// function since wave 25b).
void NoDrawer(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);

// (?) 0x7BF230: the presenter Open sets before it picks the real one
// (`or eax, -1; ret`): shows nothing, answers -1.
int NoPresenter(VQAHandle * handle);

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

// The library's small queries no caller in the executable reaches (wave
// 26, w26b14; each a __fastcall, the handle in ECX, a second pointer in
// EDX; named by behavior):
// (?) The LINH chunk's marker count (0x7C35B0; the word zero-extended).
int GetMarkerCount(VQAHandle * handle);
// (?) The cache's frames and marker forgotten (0x7C3670: Unknown710,
// Unknown708 and Unknown70C -1). -1.
int ForgetCache(VQAHandle * handle);
// (?) The library's version texts: "5.0" (0x7C36C0) and "VQA playback
// 5.0 (Oct 30 2001 17:30:47)" (0x7C3740).
char const * Version();
char const * VersionText();
// (?) The picture's size (0x7C36D0): the CLIP chunk's first two words
// when its first is not 0, else Width and Height. -1.
int GetImageSize(VQAHandle * handle, int * width, int * height);
// (?) How many of the Frames frames FrameOffsets marks as key frames
// (bit 0x40000000; 0x7C3820).
int GetKeyFrameCount(VQAHandle * handle);
// (?) The header's place for the picture (0x7C3840: X and Y). -1.
int GetPosition(VQAHandle * handle, int * x, int * y);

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
// With no groups at all the word before the table is read (group -1;
// FIX VqaFrameGroupNoGroups stores nothing).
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

// Opening (wave 16b): `name` is opened through the configuration's stream
// handler (VQA::FileStream when it has none; the memory handler defaults
// to VQA::DefaultMemoryHandler), the handle allocated (0x7DC bytes counted)
// and filled from the header chunks up to FINF, the buffers made, the
// sound opened, play set to the whole movie (or the configuration's
// marker) and the first frames loaded. -1 with `*handle` set; else
// -0x11 no configuration, -0xF no timer, -0x10 no timer rate, -8 no
// memory, -3 the file did not open (or the blocks did not fit), -4 a read
// failed, -7 not a VQA, -6 a skip failed, -0x15 sound without a sound
// handler, -0xD the sound did not open, -0x17 the marker or range was
// refused. `name` in ECX, `config` in EDX.
int Open(char const * name, VQAConfig * config, VQAHandle ** handle);

// The sound is closed, the buffers freed, the file closed and the handle
// freed (through its own memory handler).
void Close(VQAHandle * handle);

// Plays: `mode` 0 until the movie ends, 1 a frame, 2 pauses (`flags` 2
// steps a frame while paused), 3 stops. The frame shown, -2 at the end,
// -10 waiting for the clock or sound, -14 paused, -9 a frame not loaded.
// `flags` 1 and 2 step a frame forward and back.
int Play(VQAHandle * handle, int mode, int flags);

// Play moves to `frame` (its key frame read and the frames up to it
// loaded): the frame, or -6 past the stop frame or without a frame table,
// or a load's failure. The second argument is not read.
int SeekFrame(VQAHandle * handle, int frame, int unknown);

// The default stream handler (0x7BF240): the file through the C runtime's
// descriptors (platform/crtfile.h), kept in Config.Unknown78. Commands as
// VQAStreamHandler; 1 and 2 do nothing (0), 6 fails (1).
int FileStream(VQAHandle * handle, int command, void * buffer, int size);

// Not a ledger function (0x7BF3A0): the stream handler VQA::LoadFrame
// swaps in while it reads from the marker cache: 5 reads from the cache,
// 7 and 8 move in it (from its start, 0, or from the current place, 1).
int CacheStream(VQAHandle * handle, int command, void * buffer, int size);

// (?) The buffers of an open movie (after the FINF chunk of `size` bytes,
// which is not read here): the shared codebook, the codebook ring
// (Config.Unknown4C buffers, worked out when 0 or less), the shared block
// pointers, the frame ring (Config.Unknown48 buffers), the sound ring and
// the frame table. -1; -8 no memory (what was made is freed), -3 the
// header's codebook is too big, -0x12 no room for sound. Named by behavior.
int AllocBuffers(VQAHandle * handle, int size);

// (?) Everything AllocBuffers and the header chunks allocated is freed.
void FreeBuffers(VQAHandle * handle);

// (?) The block counts are worked out and the drawers and the frame
// steppers chosen for the block size, the colour mode and the draw flags.
// -1. Named by behavior.
int SetupBlocks(VQAHandle * handle);

// (?) The chunk readers of VQA::Open (each `size` the chunk's, in EDX):
// CLIP, LINF (the markers), MFCI and MSCI (the custom chunk tables), CINF
// (where codebooks start) and PINF (the frame groups). -1, -2 a header
// read failed, -4 a wrong chunk or a failed read, -8 no memory.
int ReadClip(VQAHandle * handle, int size);
int ReadMarkers(VQAHandle * handle, int size);
int ReadChunkInfo(VQAHandle * handle, int size);
int ReadStreamInfo(VQAHandle * handle, int size);
int ReadCodebookInfo(VQAHandle * handle, int size);
int ReadGroupInfo(VQAHandle * handle, int size);

// (?) The codebook group `frame` lies in, from the CINF table: its index;
// `*first` the group before's first frame (the group's own for group 0),
// `*last` the frame before the group's first. Named by behavior.
//
// With no CINF entries the entries before the table are read (FIX
// VQACodebookGroupNoTable stores nothing and answers -1).
int CodebookGroup(VQAHandle const * handle, int frame, int * first, int * last);

// (?) The custom chunks read with `frame` are handed to the event handler
// (their type's id as the command). Named by behavior.
void ChunkEvents(VQAHandle * handle, int frame);

// (?) `node` is drawn into the draw buffer (the event handler's, command
// 6, else DrawBuffer) with Drawer1, or Drawer2 for a 0x20 frame; a
// codebook to translate goes to the event handler first (command 3).
void DrawFrame(VQAHandle * handle, VQAFrameNode * node);

// (?) The frame steppers (Loader): StepFrame moves DrawNode on (for
// PresentFrame to draw); StepAndDraw draws it at once (DrawFlags 1). -1,
// or AdvanceFrame's answer. Named by behavior.
int StepFrame(VQAHandle * handle);
int StepAndDraw(VQAHandle * handle);

// (?) Which frame the clock says to show: -1 with DrawNode moved there
// (skipped frames hand over their palettes and events), -10 too early,
// -9 the frame is not loaded, -2 the frame callback said stop. Named by
// behavior.
int AdvanceFrame(VQAHandle * handle);

// (?) The frame the clock is at (`now`), the playing range's loop taken
// into account (the clock moved back a loop when it passed the range's
// end). Named by behavior.
int TargetFrame(VQAHandle * handle, VQAConfig const * config, VQAFrameNode ** drawNode, VQAFrameNode * node, unsigned now);

// (?) DrawNode's codebook, palette and pointers are unpacked (LCW).
void UnpackFrame(VQAHandle * handle);

// (?) The presenters (Presenter): the frame drawn last (Presented) gets
// its palette to the event handler (command 2) and, for PresentFrame, is
// drawn; then the frame callback. -1, -2 when it said stop.
int PresentFrame(VQAHandle * handle);
int PresentPalette(VQAHandle * handle);

// (?) The frame drawn last gets its marker events and is presented; it is
// let go unless held (DrawFlags2 8). The presenter's answer.
int FinishFrame(VQAHandle * handle);

// (?) The loaders: LoadFrame reads the next frame into FrameLoad (from
// the marker cache when the frame is in it; `flags` 1 skips palettes, 2
// sound, 4 pointers, 8 codebook parts, 0x10 whole codebooks, 0x20 keeps
// the codebook); ReadFrame reads its chunks, looping ranges. -1, -2 the
// end, -9 the frame buffer is in use, -11 the sound buffer is full, -4 /
// -6 a read / skip failed. Named by behavior.
int LoadFrame(VQAHandle * handle, int flags);
int ReadFrame(VQAHandle * handle, int flags);

// (?) The frame buffers are filled ahead (Unknown14 counts them). -1, or
// LoadFrame's failure.
int Preload(VQAHandle * handle);

// (?) The file is moved to the key frame (or frame group) before `frame`
// and the frames from there loaded without drawing; `full` starts the
// codebooks and the frame count anew. -1, -6. Named by behavior.
int SeekGroup(VQAHandle * handle, int frame, int full);

// (?) The codebook and sound state for play from `frame`, and the frames
// before it read (`parts` the codebook's frames, `audio` reads the sound
// ahead, `full` starts the sound anew); `*sameCodebook` whether the
// codebook in use stays. -1, -6. Named by behavior.
int SeekPrepare(VQAHandle * handle, int frame, int parts, bool audio, bool full, bool * sameCodebook);

// (?) A VQFR / VQFL frame's sub-chunks (`size` bytes). -1, -2, -4, -6.
int ReadFrameChunks(VQAHandle * handle, int size, int flags);

// (?) The chunk readers of the frame loop (`size` the chunk's): CBFZ,
// CBP0, CBPZ (codebooks), CPLZ (a compressed palette), SND0, SND1 and
// SND2 (sound: raw, Westwood ADPCM, IMA ADPCM). -1, -4, -6.
int ReadCodebookCompressed(VQAHandle * handle, int size);
int ReadCodebookPart(VQAHandle * handle, int size);
int ReadCodebookPartCompressed(VQAHandle * handle, int size);
int ReadPaletteCompressed(VQAHandle * handle, int size);
int ReadSound(VQAHandle * handle, int size);
int ReadSoundWW(VQAHandle * handle, int size);
int ReadSoundIMA(VQAHandle * handle, int size);

// (?) The sound: OpenAudio hands the sound handler the format and the two
// callbacks (-1; -0xD without a sound buffer, or the handler's failure);
// CloseAudio stops and closes it; StartAudio, PauseAudio and StopAudio
// (handler commands 4, 6, 7; Unknown7BC 0x40 is set or cleared); CopyAudio
// moves AudioChunk into the ring (-1, -11 when its slots are still full).
int OpenAudio(VQAHandle * handle);
void CloseAudio(VQAHandle * handle);
void StartAudio(VQAHandle * handle);
void PauseAudio(VQAHandle * handle);
void StopAudio(VQAHandle * handle);
int CopyAudio(VQAHandle * handle);

// Not ledger functions (0x7BD470, 0x7BD5C0): the callbacks OpenAudio
// hands the sound handler. FillAudio queues the next slot (or silence;
// command 5) and answers the bytes queued; ReleaseAudio frees the slot
// `buffer` was played from (-1; -0x13 a buffer it did not queue, -0x14
// none queued).
int FillAudio(VQAHandle * handle);
int ReleaseAudio(VQAHandle * handle, void * buffer);

// (?) The IMA ADPCM state (12 bytes: per channel a sample and a step
// index) is cleared.
void ResetAdpcm(unsigned char * state);

// (?) The decoders: DecodeWW (Westwood ADPCM, 0x7C7F20) makes `size`
// 8-bit samples from `source` and answers the bytes of it read (0 for a
// null pointer or no samples); DecodeIMA (0x7C7371) makes `size` bytes of
// 16-bit samples (`bits` 16; `channels` 1 or 2) from 4-bit codes, the
// state carried in `state`.
//
// Modelling: DecodeWW takes the bytes `source` holds (`available`, not an
// argument of the executable's) for FIX VqaWWBounds; the executable
// writes past `size` and reads past the data on a damaged chunk.
int DecodeWW(void const * source, void * destination, int size, int available);
void DecodeIMA(void const * source, void * destination, int bits, int channels, int size, unsigned char * state);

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

// The frame drawers (movie/vqadrawers.cpp; SetupBlocks picks two by the
// block size, the color mode and DrawFlags). All take the codebook, the
// frame's block pointers, the draw buffer, the blocks across and down and
// the buffer's width in pixels.
//
// (?) Whole blocks from a byte table: the pointers are a table of low bytes
// (one per block, row by row) followed by a table of high bytes; the two
// make the block's code. A code with the high byte 0xFF (8-bit) or bit 15
// (16-bit) is a solid block of one color, any other one the index of a
// codebook entry.
void DrawBlocks4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x8(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks8x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x4Half(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x4HalfOdd(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x4Table(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x4TableInterlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x4Raw(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawBlocks4x2Raw(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);

// (?) 16-bit blocks from a word stream: per word, the top three bits say
// what the block is (0 a codebook entry, 0x2000 an entry whose pixels of
// 0x8000 are left as they were, 0x4000 left as it was; other words are
// read and do nothing), the low 13 bits the entry.
void DrawWords4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawWords4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
// (?) The same with 4x4 blocks of which rows 0 and 2 are drawn (the
// entry's rows 0 and 2), every pixel with bit 15 left as it was (the
// game's VQAClass sets it for color mode 4 with movie option 11).
void DrawWords4x4Interlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);

// (?) The partial-frame drawers (reached only through the drawer
// pointers; see movie/vqadrawers.cpp for what each word does): 16-bit
// runs of 4x4 blocks (top nibble kinds) with raw colors (0x7C39C0), table
// colors (0x7483B0, the game's VQAClass) and interlaced (0x748750); 16-bit
// codes (top three bits) of 4x4 (0x7C3EB0), 4x2 (0x7C43A0) and interlaced
// 4x4 blocks (0x748C30, VQAClass); 8-bit blocks of 4x4 leaving color 0
// (0x7C4730), opaque (0x7C4B80), at half size (0x7C4F90), and of 4x2
// (0x7C53A0, opaque 0x7C57D0).
void DrawRuns4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawRuns4x4Table(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawRuns4x4TableInterlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawCodes4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawCodes4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawCodes4x4Interlaced(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawPartial4x4(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawPartial4x4Opaque(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawPartial4x4Half(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawPartial4x2(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);
void DrawPartial4x2Opaque(void const * codebook, void const * pointers, void * buffer, int blocksAcross, int blocksDown, int width);

} // namespace VQA
