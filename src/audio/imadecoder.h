#pragma once

// An IMA ADPCM stream decoder (wave 25a): hand-written assembly at 0x7C6270
// to 0x7C6B70 (cdecl, no source), read from the disassembly. Nothing in the
// executable calls these four functions or holds their addresses (the
// game's sounds go through the DirectSound decoders of
// audio/dsounddriver.h and the movies through VQA::DecodeIMA); they are
// kept as the executable has them. Names chosen by behavior (?): YRpp
// names none of this.
//
// Each source byte holds two 4-bit codes, the low nibble first. A code's
// step difference is step >> 3, plus step when bit 2 is set, step >> 1
// for bit 1 and step >> 2 for bit 0, negated for bit 3; the sample is
// the last one plus the difference, held to -0x8000 .. 0x7FFF; the step
// index moves by IndexTable[code], held to 0 .. 88, and the next step is
// StepTable[index].

// (?) One channel's state in an IMAStreamTag (0x14 bytes; the first channel
// at +0x10, the second at +0x24).
struct IMAChannelTag
{
	unsigned int Nibbles;        // +0x00  codes decoded this call; bit 0 set: the next code is the high nibble of Byte
	int Sample;                  // +0x04  the last sample
	int Difference;              // +0x08  the last step difference
	unsigned short Byte;         // +0x0C  the last source byte read
	unsigned short Code;         // +0x0E  the last code
	unsigned short Step;         // +0x10  the step
	unsigned short Index;        // +0x12  the step index (IMADecoder::Decode_Fast: the index times 32)
};

// (?) A stream's decoder state (0x3C bytes as far as the decoders reach).
struct IMAStreamTag
{
	void const * Source;         // +0x00  the packed codes
	void * Dest;                 // +0x04  the samples made
	int unknown_08;              // +0x08
	int unknown_0C;              // +0x0C
	IMAChannelTag Channel[2];    // +0x10, +0x24
	unsigned short Bits;         // +0x38  8 or 16 bits a sample
	unsigned short Channels;     // +0x3A  1 or 2
};

namespace IMADecoder {

// The step index moves (0x8758C4, 16 shorts) and the 89 steps (0x8758E4).
extern short const IndexTable[16];        // 0x8758C4
extern unsigned short const StepTable[89]; // 0x8758E4

// Decode_Fast's tables, built ahead of time from the two above: the step
// difference and the next index times 32 for index i and code c at
// i * 16 + c (0x8759B4, 0x876FF4), and each byte's low and high nibble
// times 2 (0x877B14, 0x877C14).
extern int const FastDifference[89 * 16];             // 0x8759B4
extern unsigned short const FastNextIndex[89 * 16];   // 0x876FF4
extern unsigned char const LowNibble[256];            // 0x877B14
extern unsigned char const HighNibble[256];           // 0x877C14

// (?) Both channels started over for Decode (0x7C6270): the index 0, the
// step 7, the sample 0 and no codes decoded. The other fields are left.
void Init_Stream(IMAStreamTag * stream);

// (?) `count` bytes of samples made at Dest from the codes at Source
// (0x7C62AC); returns `count`. Each call starts on a new source byte
// (Nibbles cleared for both channels). One channel: count samples of 8
// bits (count >> 1 of 16), each byte's two codes in turn. Two channels
// (Channels == 2): the first reads the even source bytes and writes the
// even samples, the second the odd ones, count >> 1 samples each (8
// bits: count / 2). A 16-bit sample is written whole, an 8-bit one as
// its high byte with the sign bit flipped. The counters are taken down
// before they are tested: no samples, or an odd count of them for two
// channels, runs on far past the buffers (FIX IMADecodeCounts, see
// IMADecoder::Decode).
int Decode(IMAStreamTag * stream, unsigned int count);

// (?) The state Decode_Fast reads cleared (0x7C6730): both channels' index
// and sample 0; the steps and counters are left.
void Init_Fast(IMAStreamTag * stream);

// (?) As Decode for one channel of 16-bit samples only (0x7C6752), from the
// tables above: eight samples a source dword, the rest ((count >> 1) & 7)
// after; a source not on a 4-byte boundary (and a count of 16 or more)
// first decodes 6, 4 or 2 samples to reach one. Keeps the first channel's
// Sample and Index (the index times 32) for the next call; returns
// `count`. Any other format decodes nothing (the executable returns
// whatever EAX held; 0 here). A negative count runs on far past the
// buffers (FIX IMADecodeFastCount, see IMADecoder::Decode_Fast).
int Decode_Fast(IMAStreamTag * stream, int count);

} // namespace IMADecoder
