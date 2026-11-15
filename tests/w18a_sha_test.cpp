// The SHA pipe's hashing (wave 18a, foundation pass): SHA-1 digests of
// the standard messages (empty, "abc", the 56-byte two-block one, a
// million 'a's) and of the bytes 0..255 three times put in pieces of every
// size around a block (1, 63, 64, 65, ...); the digest cached and answered
// again, forgotten when more is put; the waiting bytes; Put handing the
// bytes on down the chain. Expected digests from Python's hashlib.sha1.
// VERIFIES 0x69E9B0
// VERIFIES 0x69E9E0
// VERIFIES 0x69D8C0
// VERIFIES 0x69D960
// VERIFIES 0x69D9E0
// VERIFIES 0x69DB30
#include "runtime/shapipe.h"

#include <cstdio>
#include <algorithm>
#include <cstring>
#include <string>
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

std::string Hex(unsigned char const * digest)
{
	std::string out;
	char two[3];
	for (int i = 0; i < 20; ++i) {
		std::snprintf(two, sizeof(two), "%02x", digest[i]);
		out += two;
	}
	return out;
}

std::string Digest(SHAPipe & pipe)
{
	unsigned char digest[20] = {};
	int const size = pipe.Result(digest);
	return size == 20 ? Hex(digest) : "size " + std::to_string(size);
}

// The end of a chain: keeps what it is given.
class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		Data.append(static_cast<char const *>(source), static_cast<std::size_t>(length));
		return length;
	}
	std::string Data;
};

} // namespace

int main()
{
	{
		SHAPipe pipe;
		Check("empty", Digest(pipe) == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
	}
	{
		SHAPipe pipe;
		Check("abc: Put answers the chain's (none: the length)", pipe.Put("abc", 3) == 3);
		Check("abc: waiting", pipe.SHA.PartialCount == 3 && pipe.SHA.Length == 0 && !pipe.SHA.IsCached);
		Check("abc", Digest(pipe) == "a9993e364706816aba3e25717850c26c9cd0d89d");
		Check("abc: cached, the state kept", pipe.SHA.IsCached && pipe.SHA.PartialCount == 3
			&& pipe.SHA.Acc[0] == 0x67452301u);
		Check("abc: again", Digest(pipe) == "a9993e364706816aba3e25717850c26c9cd0d89d");
		pipe.Put("de", 2);
		Check("abcde: the cache forgotten", !pipe.SHA.IsCached
			&& Digest(pipe) == "03de6c570bfe24bfc328ccd7ca46b76eadaf4334");
	}
	{
		// 56 bytes: the padding needs a second block.
		SHAPipe pipe;
		char const * const text = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
		pipe.Put(text, 56);
		Check("56 bytes", Digest(pipe) == "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
	}
	{
		SHAPipe pipe;
		std::string const million(1000000, 'a');
		pipe.Put(million.data(), static_cast<int>(million.size()));
		Check("a million 'a's: whole blocks, nothing waiting", pipe.SHA.Length == 1000000 && pipe.SHA.PartialCount == 0);
		Check("a million 'a's", Digest(pipe) == "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
	}
	// The bytes 0..255 three times, in pieces of each size.
	std::vector<unsigned char> bytes;
	for (int round = 0; round < 3; ++round) {
		for (int i = 0; i < 256; ++i) {
			bytes.push_back(static_cast<unsigned char>(i));
		}
	}
	for (int piece : {1, 7, 55, 56, 63, 64, 65, 127, 128, 129, 768}) {
		SHAPipe pipe;
		for (std::size_t at = 0; at < bytes.size(); at += static_cast<std::size_t>(piece)) {
			int const length = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(piece), bytes.size() - at));
			pipe.Put(bytes.data() + at, length);
		}
		Check("in pieces", Digest(pipe) == "ac2a264c8ec1f4232a40854e8239bc3a697ab1d2");
		Check("in pieces: the counts", pipe.SHA.Length + pipe.SHA.PartialCount == 768);
	}
	{
		// Put hands the bytes on unchanged, answering the chain's count.
		SHAPipe pipe;
		Sink sink;
		pipe.Put_To(&sink);
		Check("chained: the sink's answer", pipe.Put("abc", 3) == 3 && sink.Data == "abc");
		Check("chained: hashed too", Digest(pipe) == "a9993e364706816aba3e25717850c26c9cd0d89d");
		pipe.Put_To(nullptr);
	}
	{
		// Nothing put (length 0) changes nothing but the cache.
		SHAPipe pipe;
		pipe.Put("abc", 3);
		Digest(pipe);
		pipe.Put("", 0);
		Check("an empty put forgets the cache", !pipe.SHA.IsCached && pipe.SHA.PartialCount == 3);
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
