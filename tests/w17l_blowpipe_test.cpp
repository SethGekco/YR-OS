// VERIFIES 0x438060
// VERIFIES 0x4380A0
// VERIFIES 0x4381D0
// The Blowfish pipe (wave 17b, lower range): BlowPipe's Key, Put and
// Flush before a pipe that records what reaches it, with a stand-in cipher
// (registered for the cipher's class id, as in w13a_mixfile_test) that
// xors each byte with the key's first byte (deciphering) or that plus one
// (enciphering). Expected values by hand from the disassembly.
#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "runtime/blowstraw.h"
#include "runtime/pipe.h"

#include <cstdio>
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

struct FakeCipher : IBlowfish
{
	int Refs = 0;
	int Keys = 0;
	unsigned char Key0 = 0;
	int Decrypts = 0;
	int Encrypts = 0;

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (Platform_SameId(id, BlowfishEngine::IID_IBlowfish) || Platform_SameId(id, LocomotionClass::IID_IUnknown)) {
			*out = static_cast<IBlowfish *>(this);
			++Refs;
			return 0;
		}
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return static_cast<unsigned long>(++Refs); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return static_cast<unsigned long>(--Refs); }
	long OPENYR_SYSTEM_CALL SetKey(int, void const * key) override
	{
		++Keys;
		Key0 = static_cast<unsigned char const *>(key)[0];
		return 0;
	}
	long OPENYR_SYSTEM_CALL Encrypt(int length, void const * source, void * dest) override
	{
		++Encrypts;
		for (int i = 0; i < length; ++i) {
			static_cast<unsigned char *>(dest)[i] = static_cast<unsigned char>(static_cast<unsigned char const *>(source)[i] ^ (Key0 + 1));
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Decrypt(int length, void const * source, void * dest) override
	{
		++Decrypts;
		for (int i = 0; i < length; ++i) {
			static_cast<unsigned char *>(dest)[i] = static_cast<unsigned char>(static_cast<unsigned char const *>(source)[i] ^ Key0);
		}
		return 0;
	}
};

std::vector<FakeCipher *> made;

long MakeCipher(ClassID const & interfaceId, void ** out)
{
	FakeCipher * const cipher = new FakeCipher;
	made.push_back(cipher);
	return cipher->QueryInterface(interfaceId, out);
}

// The end of the chain: keeps what it is given, answers a count of its
// own choosing so the sums show.
class Sink : public Pipe
{
public:
	int Put(void const * source, int length) override
	{
		++Puts;
		for (int i = 0; source != nullptr && i < length; ++i) {
			Bytes.push_back(static_cast<unsigned char const *>(source)[i]);
		}
		return length * 10;
	}
	int Flush() override
	{
		++Flushes;
		return 1000;
	}
	std::vector<unsigned char> Bytes;
	int Puts = 0;
	int Flushes = 0;
};

void Run()
{
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	made.clear();
	unsigned char data[48];
	for (int i = 0; i < 48; ++i) {
		data[i] = static_cast<unsigned char>(0x40 + i);
	}

	// Without a key: a plain pipe.
	{
		Sink sink;
		BlowPipe pipe(1);
		pipe.Put_To(&sink);
		Check("no key: passed on as it is", pipe.Put(data, 5) == 50 && sink.Bytes.size() == 5 && sink.Bytes[0] == 0x40);
		Check("no key: flush, nothing waits", pipe.Flush() == 1000 && sink.Bytes.size() == 5);
		pipe.Put_To(nullptr);
	}

	Sink sink;
	BlowPipe pipe(1);
	pipe.Put_To(&sink);
	unsigned char const key[0x38] = {0x0F};
	pipe.Key(key, 0x38);
	Check("key: the first makes the cipher", made.size() == 1 && pipe.Engine != nullptr && made[0]->Keys == 1);
	pipe.Key(key, 0x38);
	Check("key: a second, the same cipher", made.size() == 1 && made[0]->Keys == 2);
	FakeCipher & cipher = *made[0];

	// No source or length: Pipe::Put (the next pipe's answer).
	int const before = sink.Puts;
	Check("put: no length goes on as it is", pipe.Put(data, 0) == 0 && sink.Puts == before + 1);
	Check("put: no source goes on as it is", pipe.Put(nullptr, 3) == 30 && sink.Puts == before + 2);
	sink.Bytes.clear();

	// 3 bytes: kept. 7 more: the block filled (5) and sent, 2 kept.
	Check("put: a short piece waits", pipe.Put(data, 3) == 0 && sink.Bytes.empty() && pipe.Counter == 3);
	Check("put: the block filled and sent", pipe.Put(data + 3, 7) == 80 && sink.Bytes.size() == 8
		&& cipher.Decrypts == 1 && sink.Bytes[0] == (0x40 ^ 0x0F) && sink.Bytes[7] == (0x47 ^ 0x0F)
		&& pipe.Counter == 2 && pipe.Buffer[0] == 0x48 && pipe.Buffer[1] == 0x49);
	// 6 + 16 + 3: the block (6 more) sent, two whole blocks, 3 kept.
	sink.Bytes.clear();
	Check("put: the block, two whole blocks, a tail", pipe.Put(data + 10, 25) == 240
		&& sink.Bytes.size() == 24 && cipher.Decrypts == 4 && sink.Bytes[0] == (0x48 ^ 0x0F)
		&& sink.Bytes[8] == (0x50 ^ 0x0F) && sink.Bytes[23] == (0x5F ^ 0x0F) && pipe.Counter == 3
		&& pipe.Buffer[0] == 0x60 && pipe.Buffer[2] == 0x62);
	// Flush: the tail goes as it is, then the next pipe flushes.
	sink.Bytes.clear();
	Check("flush: the tail as it is, plus the next pipe's flush", pipe.Flush() == 1030 && sink.Bytes.size() == 3
		&& sink.Bytes[0] == 0x60 && sink.Bytes[2] == 0x62 && pipe.Counter == 0 && sink.Flushes == 1
		&& cipher.Decrypts == 4);
	Check("flush: again, nothing waits", pipe.Flush() == 1000 && sink.Bytes.size() == 3 && sink.Flushes == 2);

	// Exactly a block: ciphered from the source, nothing kept.
	sink.Bytes.clear();
	Check("put: exactly a block", pipe.Put(data, 8) == 80 && sink.Bytes.size() == 8 && pipe.Counter == 0
		&& sink.Bytes[1] == (0x41 ^ 0x0F));

	// Enciphering.
	Sink other;
	BlowPipe encipher(0);
	encipher.Put_To(&other);
	encipher.Key(key, 0x38);
	Check("encipher: slot 6", encipher.Put(data, 9) == 80 && made.size() == 2 && made[1]->Encrypts == 1
		&& other.Bytes[0] == (0x40 ^ 0x10) && encipher.Counter == 1);

	// The holders let go here, so that the release shows before the pipes
	// go (their destructor, 0x632F90, real since wave 18a, is
	// w18a_blowpipe_test's).
	delete pipe.Engine;
	pipe.Engine = nullptr;
	delete encipher.Engine;
	encipher.Engine = nullptr;
	encipher.Put_To(nullptr);
	pipe.Put_To(nullptr);
	Check("the ciphers released with their holders", made[0]->Refs == 0 && made[1]->Refs == 0);
}

} // namespace

int main()
{
	Run();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
