#include "runtime/pkstraw.h"

#include "runtime/pkey.h"

#include <cstring>

namespace {

// The Blowfish key's length in bytes (the most the cipher takes).
constexpr int BlowfishKeyLength = 0x38;

} // namespace

// gamemd 0x633050 PKStraw::PKStraw(int, Straw *)
PKStraw::PKStraw(int control, Straw * random)
	: Rand(random)
	, Crypt(control != 0 ? 1 : 0)
	, Control(control)
{
	// Through this class's slot 1. Quirk kept: the Blowfish straw has no
	// source yet and is chained to itself; a Get before Get_From gives it
	// a source recurses without end, as in the executable.
	Get_From(&Crypt);
}

// gamemd 0x633370 PKStraw::~PKStraw() (deleting)
PKStraw::~PKStraw()
{
	// Nothing of its own. Crypt's destructor (0x5B45C0's body, inlined)
	// lets go of the cipher and unchains; Straw's then unchains this one.
	// As in the executable, a source chained behind the Blowfish straw is
	// left pointing at this straw (its ChainFrom); see MixFileClass's
	// constructor.
}

// gamemd 0x6330C0 PKStraw::Get_From(Straw *)
void PKStraw::Get_From(Straw * source)
{
	if (Crypt.ChainTo == source) {
		return;
	}
	if (source != nullptr && source->ChainFrom != nullptr) {
		source->ChainFrom->Get_From(nullptr); // slot 1
		source->ChainFrom = nullptr;
	}
	if (Crypt.ChainTo != nullptr) {
		Crypt.ChainTo->ChainFrom = nullptr;
	}
	Crypt.ChainTo = source;
	Crypt.ChainFrom = this;
	ChainTo = &Crypt;
	if (source != nullptr) {
		// Quirk kept: the source names this straw, not the Blowfish straw
		// that reads from it, as its reader.
		source->ChainFrom = this;
	}
}

// gamemd 0x633360 PKStraw::Get_From(Straw &)
void PKStraw::Get_From(Straw & source)
{
	Get_From(&source); // slot 1
}

// gamemd 0x633110 PKStraw::Key(PKey const *)
void PKStraw::Key(PKey const * key)
{
	CipherKey = key;
	if (key != nullptr) {
		IsGettingKey = true;
	}
	Counter = 0;
	BytesLeft = 0;
}

// gamemd 0x633300 PKStraw::EncryptedKeyLength() const (?)
int PKStraw::EncryptedKeyLength() const
{
	if (CipherKey == nullptr) {
		return 0;
	}
	int const plain = CipherKey->PlainBlockSize();
	return (0x37 / plain + 1) * (plain + 1);
}

// gamemd 0x633330 PKStraw::PlainKeyLength() const (?)
int PKStraw::PlainKeyLength() const
{
	if (CipherKey == nullptr) {
		return 0;
	}
	int const plain = CipherKey->PlainBlockSize();
	return (0x37 / plain + 1) * plain;
}

// gamemd 0x633130 PKStraw::Get(void *, int)
int PKStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1 || CipherKey == nullptr) {
		return Straw::Get(buffer, length);
	}
	unsigned char * out = static_cast<unsigned char *>(buffer);
	int total = 0;
	if (IsGettingKey) {
		unsigned char block[0x100];
		if (Control == Decipher) {
			// The ciphered key comes raw (the Blowfish straw has no key yet).
			int const got = Straw::Get(block, EncryptedKeyLength());
			if (got != EncryptedKeyLength()) {
				return 0;
			}
			CipherKey->Decrypt(block, got, Buffer);
			Crypt.Key(Buffer, BlowfishKeyLength);
		} else {
			std::memset(block, 0, sizeof(block));
			Rand->Get(block, BlowfishKeyLength); // slot 2
			Counter = BytesLeft = CipherKey->Encrypt(block, PlainKeyLength(), Buffer);
			Crypt.Key(block, BlowfishKeyLength);
		}
		IsGettingKey = false;
	}
	if (BytesLeft > 0) {
		int const count = length < BytesLeft ? length : BytesLeft;
		std::memmove(out, Buffer + (Counter - BytesLeft), count); // 0x7CA090
		out += count;
		BytesLeft -= count;
		length -= count;
		total = count;
	}
	return total + Straw::Get(out, length);
}
