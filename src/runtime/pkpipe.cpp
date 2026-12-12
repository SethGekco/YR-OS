// The public-key pipe (wave 18b, upper range).
#include "runtime/pkpipe.h"

#include "runtime/fixes.h"
#include "runtime/pkey.h"
#include "runtime/straw.h"

#include <cstring>

namespace {

// The Blowfish key's length in bytes (the most the cipher takes).
constexpr int BlowfishKeyLength = 0x38;

} // namespace

// gamemd 0x632CB0 PKPipe::PKPipe(int, Straw *)
// Called by nothing: the fields set in place, the Blowfish pipe's
// constructor inlined.
PKPipe::PKPipe(int control, Straw * random)
	: Rand(random)
	, Crypt(control != 0 ? 1 : 0)
	, Control(control)
{
}

// gamemd 0x632FF0 PKPipe::~PKPipe() (deleting)
PKPipe::~PKPipe()
{
	// Nothing of its own. Crypt's destructor (BlowPipe's body, inlined)
	// lets go of the cipher and unchains; Pipe's then unchains this one.
}

// gamemd 0x632D10 PKPipe::Put_To(Pipe *)
void PKPipe::Put_To(Pipe * pipe)
{
	if (Crypt.ChainTo == pipe) { // +0x18
		return;
	}
	if (pipe != nullptr && pipe->ChainFrom != nullptr) {
		pipe->ChainFrom->Put_To(nullptr); // slot 3
		pipe->ChainFrom = nullptr;
	}
	if (Crypt.ChainTo != nullptr) {
		// Unlike Pipe::Put_To, the old pipe is not flushed.
		Crypt.ChainTo->ChainFrom = nullptr;
	}
	Crypt.ChainTo = pipe;
	if (pipe != nullptr) {
		pipe->ChainFrom = &Crypt;
	}
	Crypt.ChainFrom = this; // +0x1C
	ChainTo = &Crypt;
}

// gamemd 0x632FE0 PKPipe::Put_To(Pipe &)
void PKPipe::Put_To(Pipe & pipe)
{
	Put_To(&pipe); // slot 3
}

// gamemd 0x632D60 PKPipe::Key(PKey const *) (?)
void PKPipe::Key(PKey const * key)
{
	if (key == nullptr) {
		Flush(); // slot 1
		IsGettingKey = false; // +0x0C
	}
	CipherKey = key; // +0x38
	if (key != nullptr) {
		IsGettingKey = true;
		if (Control == 1) { // +0x34
			Counter = BytesLeft = EncryptedKeyLength(); // +0x13C, +0x140; in line
		}
	}
}

// gamemd 0x632F30 PKPipe::EncryptedKeyLength() const (?)
int PKPipe::EncryptedKeyLength() const
{
	if (CipherKey == nullptr) {
		return 0;
	}
	int const plain = CipherKey->PlainBlockSize(); // +0x200
	return (0x37 / plain + 1) * (plain + 1);
}

// gamemd 0x632F60 PKPipe::PlainKeyLength() const (?)
int PKPipe::PlainKeyLength() const
{
	if (CipherKey == nullptr) {
		return 0;
	}
	int const plain = CipherKey->PlainBlockSize(); // +0x200
	return (0x37 / plain + 1) * plain;
}

// gamemd 0x632DC0 PKPipe::Put(void const *, int)
int PKPipe::Put(void const * source, int length)
{
	if (source == nullptr || length < 1 || CipherKey == nullptr) {
		return Pipe::Put(source, length); // 0x631D10
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	int sent = 0;
	if (IsGettingKey) {
		// The Blowfish key (0x40 dwords on the stack).
		unsigned char key[0x100];
		if (Control == Encipher) {
			std::memset(key, 0, sizeof(key));
			Rand->Get(key, BlowfishKeyLength); // slot 2
			int const ciphered = CipherKey->Encrypt(key, PlainKeyLength(), Buffer); // 0x632740
			sent = Pipe::Put(Buffer, ciphered);
		} else {
			// The ciphered key collects in Buffer until all of it is in.
			int const count = BytesLeft < length ? BytesLeft : length;
			std::memmove(Buffer + (Counter - BytesLeft), from, static_cast<std::size_t>(count)); // 0x7CA090
			BytesLeft -= count;
			length -= count;
			from += count;
			if (BytesLeft != 0) {
				return Pipe::Put(from, length) + sent;
			}
			// The key block is not cleared on this path: key bytes Decrypt
			// does not write are stale stack words.
			if constexpr (Fixes::Enabled) {
				// FIX PKPipeKeyStale: the executable leaves the key bytes
				// Decrypt does not write as stale stack words (garbage C++
				// cannot reproduce); this zeroes them.
				std::memset(key, 0, sizeof(key));
			}
			CipherKey->Decrypt(Buffer, Counter, key); // 0x632870
		}
		Crypt.Key(key, BlowfishKeyLength); // 0x4381D0
		IsGettingKey = false;
	}
	return Pipe::Put(from, length) + sent;
}
