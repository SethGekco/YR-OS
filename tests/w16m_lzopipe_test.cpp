// LZOPipe and LZOStraw (wave 16b, middle range): the LZO block stream
// packed and unpacked through a pipe and a straw. Expected streams come
// from a model: the converted LZO1X-1 compressor (verified by its own
// tests) run block by block, each block behind its 4-byte header; the
// counts, headers and chain states by hand.
#include "runtime/fixes.h"
#include "runtime/lzo.h"
#include "runtime/lzopipe.h"

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Bytes = std::vector<unsigned char>;

// The end of a pipe chain: keeps what it is given.
class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		++Puts;
		if (source != nullptr && length > 0) {
			unsigned char const * from = static_cast<unsigned char const *>(source);
			Data.insert(Data.end(), from, from + length);
		}
		return length;
	}
	int Flush() override
	{
		++Flushes;
		return 7;
	}

	Bytes Data;
	int Puts = 0;
	int Flushes = 0;
};

// The start of a straw chain: hands out its bytes.
class Source : public Straw
{
public:
	explicit Source(Bytes data)
		: Data(std::move(data))
	{
	}
	int Get(void * buffer, int length) override
	{
		++Gets;
		int left = static_cast<int>(Data.size()) - At;
		int count = length < left ? length : left;
		if (count > 0) {
			std::memcpy(buffer, Data.data() + At, static_cast<size_t>(count));
			At += count;
		}
		return count < 0 ? 0 : count;
	}

	Bytes Data;
	int At = 0;
	int Gets = 0;
};

constexpr int Block = 256;

// 868 bytes: three whole blocks and 100 more, with repeats to pack.
Bytes Sample()
{
	Bytes data(3 * Block + 100);
	unsigned seed = 12345;
	for (size_t i = 0; i < data.size(); ++i) {
		if (i % 37 < 20) {
			seed = seed * 1103515245u + 12345u;
			data[i] = static_cast<unsigned char>(seed >> 16);
		} else {
			data[i] = static_cast<unsigned char>(i % 7);
		}
	}
	return data;
}

// The model: the stream of `data` cut into blocks of Block bytes.
Bytes Packed(Bytes const & data, std::vector<int> * packedSizes = nullptr)
{
	Bytes out;
	std::vector<unsigned char> work(LZO::WorkSize);
	for (size_t at = 0; at < data.size(); at += Block) {
		int length = static_cast<int>(data.size() - at) < Block ? static_cast<int>(data.size() - at) : Block;
		unsigned char packed[Block * 2];
		unsigned int size = 0;
		LZO::lzo1x_1_compress(data.data() + at, static_cast<unsigned>(length), packed, &size, work.data());
		out.push_back(static_cast<unsigned char>(size));
		out.push_back(static_cast<unsigned char>(size >> 8));
		out.push_back(static_cast<unsigned char>(length));
		out.push_back(static_cast<unsigned char>(length >> 8));
		out.insert(out.end(), packed, packed + size);
		if (packedSizes != nullptr) {
			packedSizes->push_back(static_cast<int>(size));
		}
	}
	return out;
}

void TestConstruction()
{
	LZOPipe pipe(0, Block);
	Check("pipe: fields", pipe.Control == 0 && pipe.Counter == 0 && pipe.BlockSize == Block
		&& pipe.SafetyMargin == Block && pipe.Buffer != nullptr && pipe.Buffer2 != nullptr
		&& pipe.BlockHeader.CompCount == 0xFFFF && pipe.ChainTo == nullptr && pipe.ChainFrom == nullptr);

	LZOStraw packing(0, Block);
	Check("straw 0: both buffers", packing.Buffer != nullptr && packing.Buffer2 != nullptr
		&& packing.BlockSize == Block && packing.SafetyMargin == Block && packing.Counter == 0);
	LZOStraw unpacking(1, Block);
	Check("straw 1: no Buffer2", unpacking.Buffer != nullptr && unpacking.Buffer2 == nullptr);
	LZOStraw other(2, Block);
	Check("straw 2: no Buffer2", other.Buffer2 == nullptr);

	// The destructors unchain (Pipe's and Straw's); held bytes are dropped.
	Sink sink;
	Pipe * held = new LZOPipe(0, Block);
	held->Put_To(&sink);
	Bytes data = Sample();
	Check("pipe: a short put is held", held->Put(data.data(), 10) == 0);
	delete held;
	Check("pipe destructor: unchained, nothing put", sink.ChainFrom == nullptr && sink.Data.empty()
		&& sink.Flushes == 0);

	Source source(data);
	Straw * straw = new LZOStraw(1, Block);
	straw->Get_From(&source);
	delete straw;
	Check("straw destructor: unchained", source.ChainFrom == nullptr);
}

void TestPipePacking()
{
	Bytes data = Sample();
	std::vector<int> sizes;
	Bytes expected = Packed(data, &sizes);
	Check("model: four blocks, all packed smaller", sizes.size() == 4 && sizes[0] < Block && sizes[3] < 100);

	LZOPipe pipe(0, Block);
	Sink sink;
	pipe.Put_To(&sink);

	Check("put 100: held", pipe.Put(data.data(), 100) == 0 && pipe.Counter == 100 && sink.Data.empty());
	// 156 finish the first block, 256 go straight, 188 are held.
	int second = pipe.Put(data.data() + 100, 600);
	Check("put 600: two blocks", second == 4 + sizes[0] + 4 + sizes[1] && pipe.Counter == 188);
	int third = pipe.Put(data.data() + 700, 168);
	Check("put 168: one block, 100 held", third == 4 + sizes[2] && pipe.Counter == 100);
	Check("put: the last header", pipe.BlockHeader.CompCount == sizes[2] && pipe.BlockHeader.UncompCount == Block);
	int flushed = pipe.Flush();
	Check("flush: the tail as a block plus the sink's answer", flushed == 4 + sizes[3] + 7 && pipe.Counter == 0
		&& sink.Flushes == 1);
	Check("flush: the tail's header", pipe.BlockHeader.CompCount == sizes[3] && pipe.BlockHeader.UncompCount == 100);
	Check("packed stream as the model", sink.Data == expected);

	Check("flush: nothing held", pipe.Flush() == 7 && sink.Flushes == 2);

	// Without a source or a positive length: Pipe::Put.
	int puts = sink.Puts;
	Check("put null: passed on", pipe.Put(nullptr, 5) == 5 && sink.Puts == puts + 1);
	Check("put 0: passed on", pipe.Put(data.data(), 0) == 0 && sink.Puts == puts + 2);
	Check("put negative: passed on", pipe.Put(data.data(), -3) == -3 && sink.Puts == puts + 3);
	Check("passed on: nothing kept", sink.Data == expected && pipe.Counter == 0);

	// Unchained: the blocks are dropped but counted.
	LZOPipe alone(0, Block);
	Check("unchained: counted", alone.Put(data.data(), Block) == 4 + sizes[0]);
}

void TestPipeUnpacking()
{
	Bytes data = Sample();
	Bytes stream = Packed(data);

	LZOPipe pipe(1, Block);
	Sink sink;
	pipe.Put_To(&sink);
	int total = 0;
	int step = 1;
	for (size_t at = 0; at < stream.size();) {
		int count = static_cast<int>(stream.size() - at) < step ? static_cast<int>(stream.size() - at) : step;
		total += pipe.Put(stream.data() + at, count);
		at += static_cast<size_t>(count);
		step = step % 11 + 2;
	}
	Check("unpacked: the bytes", sink.Data == data);
	Check("unpacked: the count", total == static_cast<int>(data.size()));
	Check("unpacked: no block open", pipe.Counter == 0 && pipe.BlockHeader.CompCount == 0xFFFF);
	Check("flush: nothing held", pipe.Flush() == 7);

	// All at once.
	Sink whole;
	LZOPipe once(1, Block);
	once.Put_To(&whole);
	Check("unpacked at once", once.Put(stream.data(), static_cast<int>(stream.size())) == static_cast<int>(data.size())
		&& whole.Data == data);

	// Flush with part of a header: put as it is.
	Sink partial;
	LZOPipe header(1, Block);
	header.Put_To(&partial);
	Check("3 header bytes: held", header.Put(stream.data(), 3) == 0 && header.Counter == 3);
	Check("flush: the 3 bytes", header.Flush() == 3 + 7 && partial.Data == Bytes(stream.begin(), stream.begin() + 3)
		&& header.Counter == 0 && header.BlockHeader.CompCount == 0xFFFF);

	// Flush inside a block: the header and the packed bytes so far.
	Sink inside;
	LZOPipe block(1, Block);
	block.Put_To(&inside);
	Check("header and 10 bytes: held", block.Put(stream.data(), 14) == 0 && block.Counter == 10);
	Check("flush: header and 10 packed bytes", block.Flush() == 4 + 10 + 7
		&& inside.Data == Bytes(stream.begin(), stream.begin() + 14));
	Check("flush: block closed", block.Counter == 0 && block.BlockHeader.CompCount == 0xFFFF);

	// A header too big for the buffers: the executable overruns them;
	// with the fix it stops the pipe.
	if constexpr (Fixes::Enabled) {
		Sink damaged;
		LZOPipe broken(1, Block);
		broken.Put_To(&damaged);
		unsigned char const bad[8] = {0x58, 0x02, 0x0A, 0x00, 1, 2, 3, 4}; // 600 packed bytes
		Check("guard: nothing taken (fix)", broken.Put(bad, 8) == 0 && broken.Counter == 0 && damaged.Data.empty());
		Check("guard: still stopped (fix)", broken.Put(bad + 4, 4) == 0 && broken.Counter == 0);
		unsigned char const tall[4] = {0x10, 0x00, 0x01, 0x02}; // 16 packed, 513 unpacked
		LZOPipe tallPipe(1, Block);
		Check("guard: too many unpacked bytes (fix)", tallPipe.Put(tall, 4) == 0 && tallPipe.Put(bad, 8) == 0
			&& tallPipe.Counter == 0);
	}
}

void TestStrawPacking()
{
	Bytes data = Sample();
	Bytes expected = Packed(data);

	Source source(data);
	LZOStraw straw(0, Block);
	straw.Get_From(&source);
	Bytes out;
	unsigned char chunk[50];
	for (;;) {
		int got = straw.Get(chunk, 50);
		if (got == 0) {
			break;
		}
		out.insert(out.end(), chunk, chunk + got);
	}
	Check("straw packed: as the model", out == expected);
	Check("straw packed: drained", straw.Counter == 0 && source.At == static_cast<int>(data.size()));

	// One Get across blocks.
	Source again(data);
	LZOStraw big(0, Block);
	big.Get_From(&again);
	Bytes all(expected.size() + 10);
	Check("straw packed at once", big.Get(all.data(), static_cast<int>(all.size())) == static_cast<int>(expected.size())
		&& Bytes(all.begin(), all.begin() + static_cast<long>(expected.size())) == expected);

	int gets = again.Gets;
	Check("get null: 0", big.Get(nullptr, 5) == 0 && big.Get(all.data(), 0) == 0 && again.Gets == gets);

	// A control other than 0 or 1: the executable packs through a null
	// Buffer2; with the fix nothing is handed out.
	if constexpr (Fixes::Enabled) {
		Source other(data);
		LZOStraw odd(2, Block);
		odd.Get_From(&other);
		Check("guard: control 2 reads nothing (fix)", odd.Get(all.data(), 10) == 0 && other.At == 0);
	}
}

void TestStrawUnpacking()
{
	Bytes data = Sample();
	Bytes stream = Packed(data);

	Source source(stream);
	LZOStraw straw(1, Block);
	straw.Get_From(&source);
	Bytes out;
	unsigned char chunk[77];
	for (;;) {
		int got = straw.Get(chunk, 77);
		if (got == 0) {
			break;
		}
		out.insert(out.end(), chunk, chunk + got);
	}
	Check("straw unpacked: the bytes", out == data);
	Check("straw unpacked: the last header", straw.BlockHeader.UncompCount == 100 && straw.Counter == 0);

	// A stream cut inside its last block: the whole blocks only.
	Bytes cut(stream.begin(), stream.end() - 5);
	Source shortSource(cut);
	LZOStraw shortStraw(1, Block);
	shortStraw.Get_From(&shortSource);
	Bytes all(data.size());
	Check("cut stream: three blocks", shortStraw.Get(all.data(), static_cast<int>(all.size())) == 3 * Block
		&& Bytes(all.begin(), all.begin() + 3 * Block) == Bytes(data.begin(), data.begin() + 3 * Block));

	// A cut header.
	Source headerOnly(Bytes(stream.begin(), stream.begin() + 3));
	LZOStraw headerStraw(1, Block);
	headerStraw.Get_From(&headerOnly);
	Check("cut header: nothing", headerStraw.Get(all.data(), 10) == 0);

	// More unpacked bytes than Buffer holds: the executable hands out
	// bytes from past it; with the fix the read ends.
	if constexpr (Fixes::Enabled) {
		unsigned char const tall[8] = {0x04, 0x00, 0x01, 0x02, 0x11, 0x00, 0x00, 0x00}; // 513 unpacked
		Source tallSource(Bytes(tall, tall + 8));
		LZOStraw tallStraw(1, Block);
		tallStraw.Get_From(&tallSource);
		Check("guard: too many unpacked bytes (fix)", tallStraw.Get(all.data(), 10) == 0 && tallSource.At == 4);
	}
}

} // namespace

int main()
{
	// VERIFIES 0x55C2B0
	// VERIFIES 0x55C310
	// VERIFIES 0x55C6D0
	// VERIFIES 0x55C720
	// VERIFIES 0x55C780
	// VERIFIES 0x55C990
	TestConstruction();
	// VERIFIES 0x55C350
	// VERIFIES 0x55C5E0
	TestPipePacking();
	TestPipeUnpacking();
	// VERIFIES 0x55C7C0
	TestStrawPacking();
	TestStrawUnpacking();
	if (failures == 0) {
		std::printf("all passed\n");
		return 0;
	}
	std::printf("%d failure(s)\n", failures);
	return 1;
}
