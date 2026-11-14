#pragma once

class FileClass;

// One entry of audio.idx: a sample's name and where it lies in audio.bag
// (YRpp Audio.h, struct AudioIDXEntry), 0x24 bytes.
struct AudioIDXEntry
{
	char Name[16];           // +0x00
	int Offset;              // +0x10
	int Size;                // +0x14
	unsigned int SampleRate; // +0x18
	unsigned int Flags;      // +0x1C  bit 0: stereo; bit 2: 16-bit; bit 3: IMA ADPCM
	unsigned int ChunkSize;  // +0x20
};
static_assert(sizeof(AudioIDXEntry) == 0x24);

// What the sound system is told about a sample (YRpp Audio.h, struct
// AudioSampleData), 32 bytes.
struct AudioSampleData
{
	// All eight words zero.
	void Clear();

	// Works ByteRate out again: BytesPerSample x NumChannels x SampleRate,
	// a quarter of that (an arithmetic shift) for Format 1 or 2.
	void UpdateByteRate();

	// How many bytes `ticks` thousandths of a second of sound are:
	// ByteRate times the low half of `ticks` (a 32-bit product that
	// wraps), over 1000, signed and toward zero.
	int BytesForTime(long long ticks) const;

	// How many thousandths of a second `bytes` bytes of sound are (the
	// bytes arrive in EDX): `bytes` times 1000 as a signed 64-bit product,
	// divided unsigned by ByteRate (sign-extended); 0 for a ByteRate of 0.
	unsigned long long TimeForBytes(int bytes) const;

	unsigned int Data = 0;           // +0x00
	unsigned int Format = 0;         // +0x04  0 PCM, 1 IMA ADPCM
	unsigned int SampleRate = 0;     // +0x08
	unsigned int NumChannels = 0;    // +0x0C
	unsigned int BytesPerSample = 0; // +0x10
	unsigned int ByteRate = 0;       // +0x14
	unsigned int BlockAlign = 0;     // +0x18
	unsigned int Flags = 0;          // +0x1C
};
static_assert(sizeof(AudioSampleData) == 0x20);

// The audio.idx index: the sorted sample entries and the files behind them
// (YRpp Audio.h, class AudioIDXData), 0x124 bytes; the one instance is at
// 0x87E294. YRpp's field names for +0x110 and +0x118 do not match what
// the converted functions do with them; those are named by behavior (?).
class AudioIDXData
{
public:
	// The one index (the pointer at 0x87E294), set when the sound system
	// starts (0x403ED0). Every AudioController points at this pointer.
	static AudioIDXData * Instance;

	AudioIDXData() = default;

	// The index for the bag `name` (a fastcall: `name` in ECX, `path` in
	// EDX): a new index (0x124 bytes, zeroed) when `name` with its
	// extension replaced by ".idx" exists and so does the same name with
	// ".bag": the bag becomes BagFile (a CCFileClass, opened for
	// reading), the index file (a CCFileClass on the stack) is opened and
	// its header read (12 bytes: a word, the version, the count of
	// entries), then the entries: for version 1 each 0x20 bytes with a
	// ChunkSize of 0, otherwise 0x24 bytes each in one read; then sorted
	// by name (the C library's qsort with _stricmp, 0x7C8B48). With a
	// `path`, Path is it without a last backslash, PathFound 1 when it
	// names a directory (FindFirstFileA / FindNextFileA,
	// platform/findfile.h), and Path ends with a backslash after all.
	// Null, with what was made freed, when a file is missing or a read
	// comes short. A name without an extension gets one added.
	static AudioIDXData * Create(char const * name, char const * path);

	// Deletes the two files and the entries. The executable's function
	// (0x401580) ends with operator delete of the object itself, so its
	// equivalent here is `delete data`, which runs this and frees it.
	~AudioIDXData();

	// Forgets the current sample's size and deletes its file.
	void ClearCurrentSample();

	// The index of the entry named `name` (case-insensitive binary search
	// over the sorted entries), or -1.
	int FindSampleIndex(char const * name) const;

	// The name of entry `index`, "Invalid" when out of range.
	char const * GetSampleName(int index) const;

	// The size of entry `index`, 0 when out of range.
	int GetSampleSize(int index) const;

	// Describes entry `index` (not range-checked): PCM or ADPCM from the
	// flags, mono or stereo, 8- or 16-bit (ADPCM is always 16), the chunk
	// size as the block alignment and a Data word of 4. ByteRate and Flags
	// are not written.
	void GetSampleInformation(int index, AudioSampleData * result) const;

	AudioIDXEntry * Samples = nullptr;        // +0x00
	int SampleCount = 0;                      // +0x04
	char Path[260] = {};                      // +0x08
	FileClass * BagFile = nullptr;            // +0x10C
	FileClass * CurrentSampleFile = nullptr;  // +0x110 (?) YRpp: ExternalFile
	int PathFound = 0;                        // +0x114
	int CurrentSampleSize = 0;                // +0x118 (?) YRpp: CurrentSampleFile
	int unknown_11C = 0;                      // +0x11C  YRpp: CurrentSampleSize
	int unknown_120 = 0;                      // +0x120
};
