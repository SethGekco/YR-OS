// The public-key pipe (wave 18b, upper range): the chaining through the
// Blowfish pipe (no flush of the pipe let go, the pipe taken from its old
// writer), a plain pipe without a public key, and the key exchange both
// ways with the small RSA key of w13u_pkey (n = 100003 * 160009, e = 65537,
// d = 0x39C5FAAF1; 33 bits: 4 plain bytes a block, 5 ciphered): the
// enciphered key at the head, then the data through Blowfish, and the
// deciphering pipe collecting the key over two puts and giving the data
// back. The ciphers themselves are converted and pinned elsewhere; the
// expected streams come from a PKey and a BlowPipe used by hand, the
// Blowfish cipher a stand-in registered for its class id (as in
// w17l_blowpipe) that xors each byte with the key's first byte and 0x5A
// both ways. The rest by hand from the disassembly.
// VERIFIES 0x632D10
// VERIFIES 0x632DC0
// VERIFIES 0x632FE0
// VERIFIES 0x632FF0
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "runtime/bufferpipe.h"
#include "runtime/pkey.h"
#include "runtime/pkpipe.h"
#include "runtime/straw.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void SetWords(unsigned char * number, unsigned int low, unsigned int high)
{
	unsigned int const words[2] = {low, high};
	std::memcpy(number, words, sizeof(words));
}

PKey MakeKey(unsigned int exponentLow, unsigned int exponentHigh)
{
	PKey key{};
	key.BitPrecision = 33;
	SetWords(key.Modulus, 0xB9C1AEBBu, 0x3u);
	SetWords(key.Exponent, exponentLow, exponentHigh);
	return key;
}

struct FakeCipher : IBlowfish
{
	unsigned char Key0 = 0;
	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (Platform_SameId(id, BlowfishEngine::IID_IBlowfish) || Platform_SameId(id, LocomotionClass::IID_IUnknown)) {
			*out = static_cast<IBlowfish *>(this);
			return 0;
		}
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return 1; }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return 1; }
	long OPENYR_SYSTEM_CALL SetKey(int, void const * key) override
	{
		Key0 = static_cast<unsigned char const *>(key)[0];
		return 0;
	}
	void Xor(int length, void const * source, void * dest) const
	{
		for (int i = 0; i < length; ++i) {
			static_cast<unsigned char *>(dest)[i]
				= static_cast<unsigned char>(static_cast<unsigned char const *>(source)[i] ^ Key0 ^ 0x5A);
		}
	}
	long OPENYR_SYSTEM_CALL Encrypt(int length, void const * source, void * dest) override
	{
		Xor(length, source, dest);
		return 0;
	}
	long OPENYR_SYSTEM_CALL Decrypt(int length, void const * source, void * dest) override
	{
		Xor(length, source, dest);
		return 0;
	}
};

long MakeCipher(ClassID const & interfaceId, void ** out)
{
	return (new FakeCipher)->QueryInterface(interfaceId, out); // kept for the run
}

// A random straw that answers 0x11, 0x12, ... and records the asks.
struct Dice : Straw
{
	int Get(void * buffer, int length) override
	{
		++Asked;
		LastLength = length;
		auto * const out = static_cast<unsigned char *>(buffer);
		for (int i = 0; i < length; ++i) {
			out[i] = static_cast<unsigned char>(0x11 + i);
		}
		return length;
	}
	int Asked = 0;
	int LastLength = 0;
};

// A pipe that counts its flushes and how it was let go.
struct Counting : Pipe
{
	int Flush() override
	{
		++Flushes;
		return Pipe::Flush();
	}
	void Put_To(Pipe * pipe) override
	{
		++PutTos;
		LastPutTo = pipe;
		Pipe::Put_To(pipe);
	}
	int Flushes = 0;
	int PutTos = 0;
	Pipe * LastPutTo = reinterpret_cast<Pipe *>(1);
};

void TestChain()
{
	Dice dice;
	PKPipe pipe(PKPipe::Decipher, &dice);
	Check("made: fields", pipe.IsGettingKey && pipe.Rand == &dice && pipe.Control == PKPipe::Decipher
		&& pipe.Crypt.Control == 1 && pipe.CipherKey == nullptr && pipe.Counter == 0 && pipe.BytesLeft == 0
		&& pipe.ChainTo == nullptr && pipe.Crypt.ChainTo == nullptr && pipe.Crypt.ChainFrom == nullptr);
	PKPipe other(5, &dice);
	Check("made: any control but 0 deciphers in Blowfish", other.Crypt.Control == 1);
	PKPipe encipher(PKPipe::Encipher, &dice);
	Check("made: enciphering", encipher.Crypt.Control == 0);

	pipe.Put_To(nullptr);
	Check("put to nothing: nothing chained (the Blowfish pipe has no next one either)", pipe.ChainTo == nullptr
		&& pipe.Crypt.ChainFrom == nullptr);

	Counting first;
	pipe.Put_To(&first);
	Check("put to: the Blowfish pipe in between", pipe.ChainTo == &pipe.Crypt && pipe.Crypt.ChainFrom == &pipe
		&& pipe.Crypt.ChainTo == &first && first.ChainFrom == &pipe.Crypt);

	// A second pipe already written to by a third: the third lets go of
	// it; the first is let go without a flush.
	Counting second;
	Counting writer;
	writer.Put_To(&second);
	writer.PutTos = 0;
	Pipe & secondRef = second;
	pipe.Put_To(secondRef); // slot 5
	Check("put to (reference): the old writer told to let go", writer.PutTos == 1 && writer.LastPutTo == nullptr
		&& writer.ChainTo == nullptr);
	Check("put to: the new pipe behind the Blowfish pipe", pipe.Crypt.ChainTo == &second
		&& second.ChainFrom == &pipe.Crypt);
	Check("put to: the old pipe let go, not flushed", first.ChainFrom == nullptr && first.Flushes == 0);
	pipe.Put_To(&second);
	Check("put to: the same pipe again changes nothing", pipe.Crypt.ChainTo == &second && writer.PutTos == 1);

	// The deleting destructor: the Blowfish pipe unchains as every pipe
	// does: the pipe after it gets the Blowfish pipe's writer (this pipe)
	// as its writer, and this pipe is told to put to it, which it already
	// does. Quirk kept: the pipe after it is left naming the deleted pipe
	// (compared only, never read).
	PKPipe * const dying = new PKPipe(PKPipe::Encipher, &dice);
	Counting last;
	dying->Put_To(&last);
	Pipe const * const was = dying;
	delete dying;
	Check("destroyed: the pipe after it names the deleted pipe", last.ChainFrom == was && last.ChainTo == nullptr);
	last.ChainFrom = nullptr; // or its own destructor would call the deleted pipe
}

void TestPlain()
{
	Dice dice;
	PKPipe pipe(PKPipe::Encipher, &dice);
	unsigned char out[32] = {};
	BufferPipe sink(out, sizeof(out));
	unsigned char const data[5] = {1, 2, 3, 4, 5};
	Check("no chain: the bytes dropped, counted", pipe.Put(data, 5) == 5);
	pipe.Put_To(&sink);
	Check("no key: plain", pipe.Put(data, 5) == 5 && sink.Index == 5 && std::memcmp(out, data, 5) == 0
		&& dice.Asked == 0);
	PKey const key = MakeKey(65537, 0);
	pipe.CipherKey = &key;
	Check("no source: plain", pipe.Put(nullptr, 5) == 0 && pipe.IsGettingKey && dice.Asked == 0);
	Check("no length: plain", pipe.Put(data, 0) == 0 && pipe.IsGettingKey && dice.Asked == 0);
}

void TestExchange()
{
	PKey const publicKey = MakeKey(65537, 0);
	PKey const privateKey = MakeKey(0x9C5FAAF1u, 0x3u);
	Check("key: 56 plain bytes in 14 blocks", (0x37 / publicKey.PlainBlockSize() + 1) * publicKey.PlainBlockSize() == 56);

	unsigned char data[20];
	for (int i = 0; i < 20; ++i) {
		data[i] = static_cast<unsigned char>(0xA0 + i);
	}

	// Enciphering.
	Dice dice;
	PKPipe sender(PKPipe::Encipher, &dice);
	sender.CipherKey = &publicKey;
	unsigned char stream[128];
	std::memset(stream, 0xEE, sizeof(stream));
	BufferPipe wire(stream, sizeof(stream));
	sender.Put_To(&wire);
	int const sent = sender.Put(data, 20);

	// By hand: the key 0x11 .. 0x48 (zeros after it), its 70 ciphered
	// bytes, then two Blowfish blocks of the data (the last 4 bytes wait).
	unsigned char blowKey[0x100] = {};
	for (int i = 0; i < 0x38; ++i) {
		blowKey[i] = static_cast<unsigned char>(0x11 + i);
	}
	unsigned char cipheredKey[0x100] = {};
	int const keyLength = publicKey.Encrypt(blowKey, 56, cipheredKey);
	unsigned char blocks[32] = {};
	BufferPipe blocksSink(blocks, sizeof(blocks));
	BlowPipe blow(0);
	blow.Put_To(&blocksSink);
	blow.Key(blowKey, 0x38);
	int const blockBytes = blow.Put(data, 20);

	Check("encipher: the key drawn once, 0x38 bytes", dice.Asked == 1 && dice.LastLength == 0x38);
	Check("encipher: 70 ciphered key bytes", keyLength == 70);
	Check("encipher: the answer counts both", sent == keyLength + blockBytes && blockBytes == 16);
	Check("encipher: the ciphered key at the head", wire.Index == 86 && std::memcmp(stream, cipheredKey, 70) == 0);
	Check("encipher: then the Blowfish blocks", std::memcmp(stream + 70, blocks, 16) == 0 && stream[86] == 0xEE
		&& stream[70] == (data[0] ^ 0x11 ^ 0x5A));
	Check("encipher: the exchange done", !sender.IsGettingKey && sender.Counter == 0 && sender.BytesLeft == 0);
	Check("encipher: the key kept in the buffer", std::memcmp(sender.Buffer, cipheredKey, 70) == 0);
	// A second put goes straight through Blowfish (the 4 waiting bytes
	// and 4 more make a block).
	Check("encipher: later puts only through Blowfish", sender.Put(data, 4) == 8 && dice.Asked == 1 && wire.Index == 94);

	// Deciphering: the 70 key bytes come over two puts.
	PKPipe receiver(PKPipe::Decipher, &dice);
	receiver.CipherKey = &privateKey;
	receiver.Counter = 70;
	receiver.BytesLeft = 70;
	unsigned char plain[64];
	std::memset(plain, 0xEE, sizeof(plain));
	BufferPipe out(plain, sizeof(plain));
	receiver.Put_To(&out);
	Check("decipher: part of the key, nothing out", receiver.Put(stream, 30) == 0 && receiver.BytesLeft == 40
		&& receiver.IsGettingKey && out.Index == 0);
	Check("decipher: the collected bytes", std::memcmp(receiver.Buffer, stream, 30) == 0);
	int const got = receiver.Put(stream + 30, 40 + 16);
	Check("decipher: the rest of the key, then the data", got == 16 && !receiver.IsGettingKey
		&& receiver.BytesLeft == 0 && out.Index == 16);
	unsigned char backKey[0x100] = {};
	Check("by hand: the key deciphers", privateKey.Decrypt(cipheredKey, 70, backKey) == 56
		&& std::memcmp(backKey, blowKey, 0x38) == 0);
	unsigned char backData[32] = {};
	BufferPipe backSink(backData, sizeof(backData));
	BlowPipe unblow(1);
	unblow.Put_To(&backSink);
	unblow.Key(blowKey, 0x38);
	Check("by hand: the blocks decipher", unblow.Put(blocks, 16) == 16 && std::memcmp(backData, data, 16) == 0);
	Check("decipher: the data back", std::memcmp(plain, data, 16) == 0);
	Check("decipher: no random key drawn", dice.Asked == 1);
}

} // namespace

int main()
{
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	TestChain();
	TestPlain();
	TestExchange();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
