#pragma once

#include "runtime/blowstraw.h"
#include "runtime/straw.h"

class PKey;

// A straw that reads (or writes) Blowfish-ciphered data whose Blowfish key
// travels at its head under the public-key cipher (PKey). Deciphering, the
// first Get reads the ciphered key from the source, deciphers it with the
// public key and keys the Blowfish straw with it; everything after comes
// through the Blowfish straw. Enciphering, the first Get draws a random
// Blowfish key from the random straw, hands out that key enciphered with
// the public key, then the source's bytes enciphered with Blowfish.
// Without a public key it is a plain straw. Class name from the
// executable's RTTI (vtable 0x7EFDE0); the fields are named by behavior.
class PKStraw : public Straw
{
public:
	enum : int
	{
		Encipher = 0, // (?)
		Decipher = 1, // (?)
	};

	// `control` is Decipher or Encipher; `random` supplies the Blowfish
	// keys made when enciphering. The Blowfish straw is chained to itself
	// until Get_From gives this straw a source (see the definition).
	PKStraw(int control, Straw * random);

	// The Blowfish straw's destructor and Straw's run after the body.
	~PKStraw() override;

	// Puts `source` behind the Blowfish straw, and the Blowfish straw
	// behind this one.
	void Get_From(Straw * source) override;

	// Slot 3: the same for a reference.
	virtual void Get_From(Straw & source);

	// Up to `length` bytes; the key exchange happens on the first call with
	// a public key. Deciphering, 0 when the source has fewer bytes than a
	// whole ciphered key.
	int Get(void * buffer, int length) override;

	// Sets the public key; a key restarts the key exchange.
	void Key(PKey const * key);

	// The length of the ciphered Blowfish key at the head of the data:
	// whole cipher blocks for 0x38 bytes. 0 without a public key. Inlined
	// into Get; the executable also has it alone at 0x633300, which
	// nothing calls.
	int EncryptedKeyLength() const;

	// The plain bytes enciphered for the key: whole plain blocks for 0x38
	// bytes. 0 without a public key. Inlined into Get; alone at 0x633330,
	// which nothing calls.
	int PlainKeyLength() const;

	bool IsGettingKey = true;           // +0x0C (?) the key exchange is still to come
	Straw * Rand;                       // +0x10 (?) the random straw
	BlowStraw Crypt;                    // +0x14 (?) 0x20 bytes
	int Control;                        // +0x34 (?) Decipher or Encipher
	PKey const * CipherKey = nullptr;   // +0x38 (?) the public key
	unsigned char Buffer[0x100] = {};   // +0x3C (?) the key exchange's bytes
	int Counter = 0;                    // +0x13C (?) bytes in Buffer
	int BytesLeft = 0;                  // +0x140 (?) of those not handed out yet
};
