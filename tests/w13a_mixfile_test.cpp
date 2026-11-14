// The archive constructor and the straws it reads through (wave 13a,
// foundation): the Blowfish cipher holder, the Blowfish straw, the
// public-key straw and the random straw.
// VERIFIES 0x5B3C20 (MixFileClass::MixFileClass)
// VERIFIES 0x437F50 (BlowfishEngine::BlowfishEngine (?))
// VERIFIES 0x437FC0 (BlowfishEngine::~BlowfishEngine (?))
// VERIFIES 0x5B4610 (BlowfishEngine::~BlowfishEngine, deleting (?))
// VERIFIES 0x437FD0 (BlowfishEngine::SetKey (?))
// VERIFIES 0x438000 (BlowfishEngine::Encrypt (?))
// VERIFIES 0x438030 (BlowfishEngine::Decrypt (?))
// VERIFIES 0x5B45C0 (BlowStraw::~BlowStraw)
// VERIFIES 0x438210 (BlowStraw::Get)
// VERIFIES 0x438300 (BlowStraw::Key)
// VERIFIES 0x633050 (PKStraw::PKStraw)
// VERIFIES 0x633370 (PKStraw::~PKStraw)
// VERIFIES 0x6330C0 (PKStraw::Get_From)
// VERIFIES 0x633360 (PKStraw::Get_From, reference)
// VERIFIES 0x633110 (PKStraw::Key)
// VERIFIES 0x633130 (PKStraw::Get)
// VERIFIES 0x65C890 (HashRandom::HashRandom (?))
// VERIFIES 0x65C8B0 (HashRandom::Next (?))
// VERIFIES 0x6616B0 (RandomStraw::RandomStraw)
// VERIFIES 0x661C10 (RandomStraw::Get)
//
// Expected values by hand from the disassembly, except the random bytes:
// those are from a model, the mixing function as the game's Randomizer
// constructor (0x65C6D0, converted and pinned before) computes it, and the
// same values from a Python model of 0x65C8B0's instructions (0xAD2EAA18
// for (0, 0), 0x667051BB for (0, 1), 0xF37CE8EF for (5, 7)). The cipher
// is a fake COM class registered with the platform's class registry; the
// public-key cipher (0x632740 / 0x632870, converted in wave 13b) runs for
// real; its two number routines (0x5C6940 set, 0x5C8500 exponentiation)
// are handlers.
#include "file/filestraw.h"
#include "file/rawfileclass.h"
#include "locomotion/locomotionclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "runtime/blowstraw.h"
#include "runtime/pending.h"
#include "runtime/pkey.h"
#include "runtime/pkstraw.h"
#include "runtime/randomizer.h"
#include "runtime/randomstraw.h"

#include <cstdio>
#include <cstring>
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

// A cipher that xors every byte with the first key byte (a different
// constant each way, so the direction shows), and counts its calls and
// references.
struct FakeCipher : IBlowfish
{
	int Refs = 0;
	int Keys = 0;
	int KeyLength = 0;
	unsigned char Key0 = 0;
	int Decrypts = 0;
	int Encrypts = 0;
	int LastLength = 0;

	long QueryInterface(ClassID const & id, void ** out) override
	{
		if (Platform_SameId(id, BlowfishEngine::IID_IBlowfish) || Platform_SameId(id, LocomotionClass::IID_IUnknown)) {
			*out = static_cast<IBlowfish *>(this);
			++Refs;
			return 0;
		}
		*out = nullptr;
		return static_cast<long>(0x80004002u);
	}
	unsigned long AddRef() override { return static_cast<unsigned long>(++Refs); }
	unsigned long Release() override { return static_cast<unsigned long>(--Refs); } // leaked, never deleted
	long SetKey(int length, void const * key) override
	{
		++Keys;
		KeyLength = length;
		Key0 = static_cast<unsigned char const *>(key)[0];
		return 0;
	}
	long Encrypt(int length, void const * source, void * dest) override
	{
		++Encrypts;
		LastLength = length;
		for (int i = 0; i < length; ++i) {
			static_cast<unsigned char *>(dest)[i] = static_cast<unsigned char>(static_cast<unsigned char const *>(source)[i] ^ (Key0 + 1));
		}
		return 0;
	}
	long Decrypt(int length, void const * source, void * dest) override
	{
		++Decrypts;
		LastLength = length;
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

void WriteFile(char const * name, std::vector<unsigned char> const & bytes)
{
	RawFileClass file(name);
	file.Open(FileAccessMode::Write);
	file.WriteBytes(bytes.data(), static_cast<int>(bytes.size()));
	file.Close();
}

void RemoveFile(char const * name)
{
	RawFileClass file(name);
	file.DeleteFile();
}

void PutInt(std::vector<unsigned char> & bytes, int value, int size)
{
	for (int i = 0; i < size; ++i) {
		bytes.push_back(static_cast<unsigned char>(static_cast<unsigned>(value) >> (8 * i)));
	}
}

bool Listed(MixFileClass const * archive)
{
	for (GenericNode * node = MixFileClass::MIXes.First(); IsLinked(node); node = node->Next()) {
		if (node == archive) {
			return true;
		}
	}
	return false;
}

// A straw over a fixed block of bytes, counting its calls.
struct BytesStraw : Straw
{
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Calls = 0;

	int Get(void * buffer, int length) override
	{
		++Calls;
		if (buffer == nullptr) {
			return 0;
		}
		int count = 0;
		while (count < length && Position < Bytes.size()) {
			static_cast<unsigned char *>(buffer)[count++] = Bytes[Position++];
		}
		return count;
	}
};

PKey MakeKey(int bits)
{
	PKey key{};
	key.BitPrecision = bits;
	return key;
}

// The number setter (0x5C6940): all dwords zero, then the first the value.
void InstallNumberSet()
{
	Pending::Install(0x5C6940, [](unsigned int * number, unsigned int value, int precision) {
		std::memset(number, 0, static_cast<std::size_t>(precision) * 4);
		number[0] = value;
	});
}

void TestEngine()
{
	// Nothing registered: the holder stays empty (the original throws).
	Platform_ClearComClasses();
	{
		BlowfishEngine empty;
		Check("engine: no class, empty", empty.Interface == nullptr);
		unsigned char block[8] = {1, 2, 3, 4, 5, 6, 7, 8};
		Check("engine: no class, SetKey answers E_POINTER", empty.SetKey(block, 8) == static_cast<long>(0x80004003u));
		Check("engine: no class, Encrypt answers the length, bytes kept",
			empty.Encrypt(block, 8, block) == 8 && block[0] == 1 && block[7] == 8);
		Check("engine: no class, Decrypt the same", empty.Decrypt(block, 5, block) == 5 && block[4] == 5);
	}

	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	made.clear();
	BlowfishEngine * const engine = new BlowfishEngine;
	Check("engine: made through the registry", made.size() == 1 && engine->Interface == made[0]);
	Check("engine: one reference kept (IUnknown released)", made[0]->Refs == 1);
	unsigned char const key[3] = {0x40, 1, 2};
	Check("engine: SetKey through slot 3", engine->SetKey(key, 3) == 0 && made[0]->Keys == 1 && made[0]->KeyLength == 3
		&& made[0]->Key0 == 0x40);
	unsigned char block[4] = {0, 1, 2, 3};
	Check("engine: Encrypt through slot 6, answers the length",
		engine->Encrypt(block, 4, block) == 4 && made[0]->Encrypts == 1 && block[0] == 0x41 && block[3] == (3 ^ 0x41));
	Check("engine: Decrypt through slot 7",
		engine->Decrypt(block, 4, block) == 4 && made[0]->Decrypts == 1 && block[0] == (0x41 ^ 0x40));
	FakeCipher * const cipher = made[0];
	delete engine; // 0x5B4610
	Check("engine: released when deleted", cipher->Refs == 0);
}

void TestRandom()
{
	HashRandom random(0, 0);
	Randomizer const model(0);
	Check("hash random: (0, 0)", random.Next() == 0xAD2EAA18u && model.Table[0] == 0xAD2EAA18u);
	Check("hash random: the counter advances", random.Index == 1 && random.Seed == 0 && random.Next() == 0x667051BBu);
	HashRandom other(5, 7);
	Check("hash random: (5, 7)", other.Seed == 5 && other.Index == 7 && other.Next() == 0xF37CE8EFu && other.Index == 8);

	RandomStraw * const straw = new RandomStraw; // leaked
	Check("random straw: made cleared", straw->SeedBits == 0 && straw->Current == 0 && straw->Random[31].Seed == 0
		&& straw->Random[31].Index == 0 && straw->ChainTo == nullptr);
	unsigned char bytes[66] = {};
	Check("random straw: answers the length", straw->Get(bytes, 66) == 66);
	bool ok = true;
	for (int i = 0; i < 66; ++i) {
		unsigned char const expected = static_cast<unsigned char>(model.Table[i / 32]);
		ok = ok && bytes[i] == expected;
	}
	Check("random straw: one number per byte, round robin over 32", ok && bytes[0] == 0x18 && bytes[32] == 0xBB);
	Check("random straw: the position wraps", straw->Current == 2 && straw->Random[0].Index == 3 && straw->Random[2].Index == 2);

	// No buffer or no length: the source's answer.
	BytesStraw source;
	source.Bytes = {9, 9, 9};
	straw->Get_From(&source);
	Check("random straw: no buffer, the source asked", straw->Get(nullptr, 3) == 0 && source.Calls == 1);
	Check("random straw: no length, the source asked", straw->Get(bytes, 0) == 0 && source.Calls == 2);
	straw->Get_From(nullptr);

	Check("random straw: the game's one", RandomStraw::CryptRandom.Current == 0 && RandomStraw::CryptRandom.ChainTo == nullptr);
}

void TestBlowStraw()
{
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	made.clear();
	BytesStraw source;
	for (int i = 0; i < 22; ++i) {
		source.Bytes.push_back(static_cast<unsigned char>(0x10 + i));
	}
	BlowStraw * const straw = new BlowStraw(1); // leaked until the destructor check
	straw->Get_From(&source);
	unsigned char out[32] = {};
	Check("blow straw: no buffer", straw->Get(nullptr, 4) == 0 && source.Calls == 0);
	Check("blow straw: no length", straw->Get(out, 0) == 0 && source.Calls == 0);
	Check("blow straw: no key, plain", straw->Get(out, 3) == 3 && out[0] == 0x10 && out[2] == 0x12 && source.Calls == 1);

	unsigned char const key[0x38] = {0x0F};
	straw->Key(key, 0x38);
	Check("blow straw: the first key makes the cipher", made.size() == 1 && straw->Engine != nullptr
		&& made[0]->Keys == 1 && made[0]->KeyLength == 0x38);
	straw->Key(key, 0x38);
	Check("blow straw: a second key, the same cipher", made.size() == 1 && made[0]->Keys == 2);

	// 19 bytes left: two whole blocks deciphered, then a tail of three.
	// Read 5: one block of 8, 3 kept.
	Check("blow straw: 5 bytes from one block", straw->Get(out, 5) == 5 && made[0]->Decrypts == 1
		&& made[0]->LastLength == 8 && out[0] == (0x13 ^ 0x0F) && out[4] == (0x17 ^ 0x0F) && straw->Counter == 3);
	Check("blow straw: the rest of the block, then the next",
		straw->Get(out, 6) == 6 && out[0] == (0x18 ^ 0x0F) && out[2] == (0x1A ^ 0x0F) && out[3] == (0x1B ^ 0x0F)
			&& made[0]->Decrypts == 2 && straw->Counter == 5);
	// 5 of the second block left, then the source's last 3 bytes: a short
	// tail passes as it is, from the block's end.
	Check("blow straw: the block, then a raw tail", straw->Get(out, 10) == 8 && out[4] == (0x22 ^ 0x0F)
		&& out[5] == 0x23 && out[6] == 0x24 && out[7] == 0x25 && made[0]->Decrypts == 2 && straw->Counter == 0);
	Check("blow straw: dry", straw->Get(out, 4) == 0);

	// Enciphering uses slot 6.
	BytesStraw plain;
	plain.Bytes = {1, 2, 3, 4, 5, 6, 7, 8};
	BlowStraw encipher(0);
	encipher.Get_From(&plain);
	encipher.Key(key, 0x38);
	Check("blow straw: enciphering", encipher.Get(out, 8) == 8 && made.size() == 2 && made[1]->Encrypts == 1
		&& out[0] == (1 ^ 0x10) && out[7] == (8 ^ 0x10));

	FakeCipher * const cipher = made[0];
	delete straw; // 0x5B45C0 with the deleting flag
	Check("blow straw: the destructor releases the cipher and unchains", cipher->Refs == 0 && source.ChainFrom == nullptr);
}

void TestPKStraw()
{
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	made.clear();
	BytesStraw random;
	for (int i = 0; i < 0x40; ++i) {
		random.Bytes.push_back(static_cast<unsigned char>(0xA0 + i));
	}
	{
		PKStraw straw(PKStraw::Decipher, &random);
		Check("pk: made deciphering", straw.Control == 1 && straw.Crypt.Control == 1 && straw.IsGettingKey
			&& straw.CipherKey == nullptr && straw.Rand == &random && straw.Counter == 0 && straw.BytesLeft == 0);
		Check("pk: the Blowfish straw chained to itself", straw.Crypt.ChainTo == &straw.Crypt
			&& straw.Crypt.ChainFrom == &straw && straw.ChainTo == &straw.Crypt && straw.ChainFrom == nullptr);
		PKStraw other(7, &random);
		Check("pk: any other control enciphers, the Blowfish straw's is 1", other.Control == 7 && other.Crypt.Control == 1);
		PKStraw encipher(PKStraw::Encipher, &random);
		Check("pk: the Blowfish straw enciphers", encipher.Crypt.Control == 0);
	}

	// Get_From: the source goes behind the Blowfish straw and names this
	// straw as its reader; an earlier reader of the source lets go.
	BytesStraw source;
	source.Bytes = {1, 2, 3, 4, 5, 6, 7, 8, 9};
	BytesStraw reader;
	reader.Get_From(&source);
	PKStraw straw(PKStraw::Decipher, &random);
	straw.Get_From(&source);
	Check("pk: Get_From", straw.Crypt.ChainTo == &source && straw.Crypt.ChainFrom == &straw && straw.ChainTo == &straw.Crypt
		&& source.ChainFrom == &straw && reader.ChainTo == nullptr);
	unsigned char out[96] = {};
	Check("pk: no key, plain", straw.Get(out, 4) == 4 && out[0] == 1 && out[3] == 4);
	BytesStraw second;
	second.Bytes = {0x55};
	straw.Get_From(static_cast<Straw &>(second)); // slot 3
	Check("pk: Get_From by reference", straw.Crypt.ChainTo == &second && second.ChainFrom == &straw);
	straw.Get_From(&second);
	Check("pk: Get_From the same source, nothing", straw.Crypt.ChainTo == &second);

	// Key: sets the key and restarts the exchange; a null key keeps the flag.
	PKey const key = MakeKey(64); // 7 plain bytes a block, 8 a cipher block
	straw.IsGettingKey = false;
	straw.Counter = 5;
	straw.BytesLeft = 3;
	straw.Key(nullptr);
	Check("pk: null key", straw.CipherKey == nullptr && !straw.IsGettingKey && straw.Counter == 0 && straw.BytesLeft == 0);
	straw.Key(&key);
	Check("pk: key", straw.CipherKey == &key && straw.IsGettingKey);
	Check("pk: key lengths", straw.EncryptedKeyLength() == 64 && straw.PlainKeyLength() == 56);

	// Deciphering: the ciphered key comes raw, then the data through
	// Blowfish keyed with the deciphered key.
	std::vector<unsigned char> deciphered;
	int decipherCalls = 0;
	// PKey::Decrypt: one exponentiation a cipher block of 8 bytes; the
	// first 7 bytes of each answer are the plain text.
	InstallNumberSet();
	Pending::Handler decipher(0x5C8500, [&](unsigned int * answer, unsigned int const * base, unsigned int const * exponent,
		unsigned int const * modulus, int precision) {
		++decipherCalls;
		unsigned char const * bytes = reinterpret_cast<unsigned char const *>(base);
		deciphered.insert(deciphered.end(), bytes, bytes + 8);
		Check("pk: deciphered with the key", modulus == reinterpret_cast<unsigned int const *>(key.Modulus)
			&& exponent == reinterpret_cast<unsigned int const *>(key.Exponent) && precision == 0x40
			&& bytes[8] == 0);
		std::memset(answer, 0x33, 0x100);
		return 0;
	});
	BytesStraw data;
	for (int i = 0; i < 64; ++i) {
		data.Bytes.push_back(static_cast<unsigned char>(i));
	}
	for (int i = 0; i < 8; ++i) {
		data.Bytes.push_back(static_cast<unsigned char>(0x80 + i));
	}
	straw.Get_From(&data);
	Check("pk: no buffer, plain", straw.Get(nullptr, 3) == 0 && straw.IsGettingKey && data.Calls == 0);
	Check("pk: deciphering", straw.Get(out, 6) == 6 && decipherCalls == 8 && deciphered.size() == 64
		&& deciphered[63] == 63 && !straw.IsGettingKey && straw.Buffer[0] == 0x33);
	Check("pk: the Blowfish key", made.size() == 1 && made[0]->Keys == 1 && made[0]->KeyLength == 0x38 && made[0]->Key0 == 0x33);
	Check("pk: the data deciphered", out[0] == (0x80 ^ 0x33) && out[5] == (0x85 ^ 0x33) && straw.Crypt.Counter == 2);
	Check("pk: the exchange once", straw.Get(out, 4) == 2 && decipherCalls == 8 && out[1] == (0x87 ^ 0x33));

	// A source shorter than the ciphered key: 0, the exchange still to come.
	PKStraw shortStraw(PKStraw::Decipher, &random);
	BytesStraw few;
	few.Bytes = {1, 2, 3};
	shortStraw.Get_From(&few);
	shortStraw.Key(&key);
	Check("pk: short key", shortStraw.Get(out, 4) == 0 && decipherCalls == 8 && shortStraw.IsGettingKey);

	// Enciphering: a random Blowfish key, enciphered with the public key
	// and handed out first, then the data enciphered with Blowfish.
	// PKey::Encrypt: one exponentiation a plain block of 7 bytes; each
	// answer's first 8 bytes are handed out (0xC0, 0xC1, ... over all).
	std::vector<unsigned char> keyBytes;
	int encipherCalls = 0;
	bool restZero = true;
	Pending::Handler encipherKey(0x5C8500, [&](unsigned int * answer, unsigned int const * base, unsigned int const * exponent,
		unsigned int const * modulus, int) {
		unsigned char const * bytes = reinterpret_cast<unsigned char const *>(base);
		keyBytes.insert(keyBytes.end(), bytes, bytes + 7);
		restZero = restZero && bytes[7] == 0 && bytes[0xFF] == 0;
		Check("pk: enciphered with the key", modulus == reinterpret_cast<unsigned int const *>(key.Modulus)
			&& exponent == reinterpret_cast<unsigned int const *>(key.Exponent));
		std::memset(answer, 0, 0x100);
		for (int i = 0; i < 8; ++i) {
			reinterpret_cast<unsigned char *>(answer)[i] = static_cast<unsigned char>(0xC0 + encipherCalls * 8 + i);
		}
		++encipherCalls;
		return 0;
	});
	PKStraw encipher(PKStraw::Encipher, &random);
	BytesStraw plain;
	plain.Bytes = {1, 2, 3, 4, 5, 6, 7, 8};
	encipher.Get_From(&plain);
	encipher.Key(&key);
	Check("pk: enciphering, part of the key", encipher.Get(out, 10) == 10 && encipherCalls == 8 && out[0] == 0xC0
		&& out[9] == 0xC9 && encipher.Counter == 64 && encipher.BytesLeft == 54);
	Check("pk: the random key: 0x38 bytes, each number's rest zero", keyBytes.size() == 0x38 && keyBytes[0] == 0xA0
		&& keyBytes[0x37] == 0xD7 && restZero && random.Position == 0x38);
	Check("pk: Blowfish keyed with the random key", made.size() == 2 && made[1]->Key0 == 0xA0 && made[1]->KeyLength == 0x38);
	Check("pk: the rest of the key, then the data", encipher.Get(out, 60) == 60 && out[0] == 0xCA && out[53] == 0xFF
		&& out[54] == (1 ^ 0xA1) && out[59] == (6 ^ 0xA1) && encipher.BytesLeft == 0 && made[1]->Encrypts == 1);

	// The destructor: the cipher released, the links undone.
	FakeCipher * const cipher = made[1];
	{
		PKStraw * const dying = new PKStraw(PKStraw::Encipher, &random);
		BytesStraw behind;
		behind.Bytes = {1, 2, 3, 4, 5, 6, 7, 8};
		dying->Get_From(&behind);
		dying->Key(&key);
		dying->Get(out, 4);
		FakeCipher * const third = made.back();
		Check("pk: a third cipher", made.size() == 3 && third->Refs == 1);
		delete dying; // 0x633370 with the deleting flag
		Check("pk: the destructor releases the cipher", third->Refs == 0);
		// As in the executable, the source still names the dead straw.
		behind.ChainFrom = nullptr;
	}
	Check("pk: others untouched", cipher->Refs == 1);
}

void TestArchive()
{
	Platform_ClearComClasses();
	MixFileClass * const missing = new MixFileClass("w13a_missing.mix", nullptr);
	Check("mix: missing file, named, not listed", std::strcmp(missing->FileName, "w13a_missing.mix") == 0
		&& !Listed(missing) && missing->Headers == nullptr && missing->CountFiles == 0 && !missing->Blowfish);
	delete missing;

	// The old format: count 2, size 100, two entries.
	std::vector<unsigned char> old;
	PutInt(old, 2, 2);
	PutInt(old, 100, 4);
	int const entries[6] = {-5, 0, 40, 77, 40, 60};
	for (int value : entries) {
		PutInt(old, value, 4);
	}
	for (int i = 0; i < 100; ++i) {
		old.push_back(static_cast<unsigned char>(i));
	}
	WriteFile("w13a_old.mix", old);
	MixFileClass * const first = new MixFileClass("w13a_old.mix", nullptr);
	Check("mix: old format", first->CountFiles == 2 && first->FileSize == 100 && first->Headers != nullptr
		&& first->Headers[0].ID == -5 && first->Headers[0].Size == 40 && first->Headers[1].ID == 77
		&& first->Headers[1].Offset == 40 && first->Headers[1].Size == 60);
	Check("mix: old format, the body after the directory", first->FileStartOffset == 30 && !first->Blowfish
		&& !first->Encryption);
	Check("mix: old format, listed last", Listed(first) && MixFileClass::MIXes.Last() == first);

	// The new format, not enciphered: flags 0x00010000, then the header.
	std::vector<unsigned char> fresh;
	PutInt(fresh, 0x00010000, 4);
	PutInt(fresh, 1, 2);
	PutInt(fresh, 12, 4);
	PutInt(fresh, 0x1234, 4);
	PutInt(fresh, 0, 4);
	PutInt(fresh, 12, 4);
	for (int i = 0; i < 12; ++i) {
		fresh.push_back(0);
	}
	WriteFile("w13a_new.mix", fresh);
	MixFileClass * const second = new MixFileClass("w13a_new.mix", nullptr);
	Check("mix: new format", second->Blowfish && !second->Encryption && second->CountFiles == 1
		&& second->FileSize == 12 && second->Headers[0].ID == 0x1234 && second->FileStartOffset == 22);
	Check("mix: listed after the first", MixFileClass::MIXes.Last() == second && first->Next() == second);

	// A negative count: the directory cannot be allocated; not listed.
	std::vector<unsigned char> bad;
	PutInt(bad, 0xFFFF, 2);
	PutInt(bad, 7, 4);
	WriteFile("w13a_bad.mix", bad);
	MixFileClass * const third = new MixFileClass("w13a_bad.mix", nullptr);
	Check("mix: negative count", third->CountFiles == -1 && third->FileSize == 7 && third->Headers == nullptr
		&& !Listed(third));
	delete third;

	// Enciphered: the flag word (bits 16 and 17), the ciphered key (the
	// key: 64 bits, 64 bytes ciphered), then the header and directory
	// through Blowfish: two whole blocks deciphered, a two-byte tail raw.
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	made.clear();
	PKey const key = MakeKey(64);
	int decipherCalls = 0;
	InstallNumberSet();
	Pending::Handler decipher(0x5C8500, [&](unsigned int * answer, unsigned int const *, unsigned int const *,
		unsigned int const * modulus, int) {
		++decipherCalls;
		Check("mix: the key passed on", modulus == reinterpret_cast<unsigned int const *>(key.Modulus));
		std::memset(answer, 0x5A, 0x100);
		return 0;
	});
	std::vector<unsigned char> plainHeader;
	PutInt(plainHeader, 1, 2);
	PutInt(plainHeader, 300, 4);
	PutInt(plainHeader, 0x0BADF00D, 4);
	PutInt(plainHeader, 8, 4);
	PutInt(plainHeader, 300, 4);
	std::vector<unsigned char> secret;
	PutInt(secret, 0x00030000, 4);
	for (int i = 0; i < 64; ++i) {
		secret.push_back(static_cast<unsigned char>(i));
	}
	for (std::size_t i = 0; i < plainHeader.size(); ++i) {
		secret.push_back(i < 16 ? static_cast<unsigned char>(plainHeader[i] ^ 0x5A) : plainHeader[i]);
	}
	WriteFile("w13a_secret.mix", secret);
	MixFileClass * const fourth = new MixFileClass("w13a_secret.mix", &key);
	Check("mix: enciphered, flags", fourth->Blowfish && fourth->Encryption && decipherCalls == 8);
	Check("mix: enciphered, the header and directory", fourth->CountFiles == 1 && fourth->FileSize == 300
		&& fourth->Headers != nullptr && fourth->Headers[0].ID == 0x0BADF00D && fourth->Headers[0].Offset == 8
		&& fourth->Headers[0].Size == 300);
	Check("mix: enciphered, the cipher", made.size() == 1 && made[0]->Keys == 1 && made[0]->Key0 == 0x5A
		&& made[0]->Decrypts == 2 && made[0]->Refs == 0);
	Check("mix: enciphered, the body after what was read", fourth->FileStartOffset == 4 + 64 + 18 && Listed(fourth));

	delete first;
	delete second;
	delete fourth;
	Check("mix: the list empty again", MixFileClass::MIXes.First() == nullptr || !IsLinked(MixFileClass::MIXes.First()));
	RemoveFile("w13a_old.mix");
	RemoveFile("w13a_new.mix");
	RemoveFile("w13a_bad.mix");
	RemoveFile("w13a_secret.mix");
}

} // namespace

int main()
{
	TestEngine();
	TestRandom();
	TestBlowStraw();
	TestPKStraw();
	TestArchive();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
