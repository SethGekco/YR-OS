#pragma once

// The LZO1X compressor the saved games go through (CStreamClass packs every
// 64 KB block of a save with it): an early LZO 1.x LZO1X-1, with a rolling
// three-byte hash over a dictionary of 0x4000 positions, and its fast
// decompressor. The names are the LZO library's, chosen by behavior: the
// executable has no names for them.
namespace LZO {

// The dictionary the compressor works in: 0x4000 positions (the executable
// passes a 0x10000-byte block of 32-bit pointers; host pointers may be
// wider, so its size is counted here).
constexpr unsigned DictionaryEntries = 0x4000;
constexpr unsigned long WorkSize = DictionaryEntries * sizeof(unsigned char const *);

// The most a compressed block of `length` bytes can take (LZO's bound: a
// sixteenth more, 64 and the 3-byte end marker).
constexpr unsigned long Worst_Size(unsigned long length)
{
	return length + length / 16 + 64 + 3;
}

// Packs `length` bytes of `in` into `out` and stores the packed size in
// `*outLength`: below 14 bytes one literal run, else the compressor's
// stream; then the end marker (0x11 0x00 0x00) in both cases (nothing but
// the marker for no bytes). `work` is a dictionary of WorkSize bytes.
// Answers 0.
int lzo1x_1_compress(unsigned char const * in, unsigned int length, unsigned char * out, unsigned int * outLength,
	void * work);

// The compressor proper for 14 bytes or more: the matches and literal runs
// of `in`, the last run included, without the end marker; the size in
// `*outLength`. Answers 0.
int lzo1x_1_do_compress(unsigned char const * in, unsigned int length, unsigned char * out, unsigned int * outLength,
	void * work);

// Unpacks the LZO1X stream of `length` bytes at `in` into `out` up to its
// end marker; the bytes made in `*outLength`. 0 when the stream ended
// exactly at `length` bytes, -1 otherwise. `work` is not used.
//
// The executable trusts the stream: it neither reads `*outLength` (it
// clears it first) nor checks either end (what it does with a damaged
// stream is undefined). With FIX LzoDamagedStream `*outLength` as given
// is the room at `out`, and a stream that would read past its `length`
// bytes or write past that room stops there and answers -1.
int lzo1x_decompress(unsigned char const * in, unsigned int length, unsigned char * out, unsigned int * outLength,
	void * work);

} // namespace LZO
