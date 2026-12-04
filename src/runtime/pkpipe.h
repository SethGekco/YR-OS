#pragma once

#include "runtime/blowstraw.h"
#include "runtime/pipe.h"

class PKey;
class Straw;

// The pipe form of PKStraw: Blowfish-ciphered data whose Blowfish key
// travels at its head under the public-key cipher (PKey). Enciphering, the
// first Put draws a random Blowfish key from the random straw, sends that
// key enciphered with the public key, keys the Blowfish pipe with it and
// sends everything after through the Blowfish pipe. Deciphering, the first
// bytes put are collected as the ciphered key (BytesLeft of them, into
// Buffer); once they are all in, the key is deciphered and keys the
// Blowfish pipe, and the rest goes through it. Without a public key it is
// a plain pipe. Class name from the executable's RTTI (vtable 0x7EFDAC:
// the destructor, Pipe::Flush, Pipe::End, Put_To, Put, Put_To by
// reference); the fields are named by behavior, as PKStraw's. Nothing in
// the executable makes one: its constructor (0x632CB0) and key setter
// (Key, 0x632D60) are called by nothing (both converted in wave 25b).
class PKPipe : public Pipe
{
public:
	enum : int
	{
		Encipher = 0, // (?)
		Decipher = 1, // (?)
	};

	// `control` is Decipher or Encipher (the Blowfish pipe deciphers for
	// any control but 0); `random` supplies the Blowfish keys made when
	// enciphering. Nothing is chained: until Put_To, Put drops the bytes
	// (Pipe::Put with no next pipe).
	PKPipe(int control, Straw * random);

	// The Blowfish pipe's destructor and Pipe's run after the body.
	~PKPipe() override;

	// Puts the Blowfish pipe behind this one and `pipe` behind the
	// Blowfish pipe.
	void Put_To(Pipe * pipe) override;

	// Slot 5: the same for a reference.
	virtual void Put_To(Pipe & pipe);

	// Sends `length` bytes on; the key exchange happens on the first call
	// with a public key. Answers what the pipes after it took (the ciphered
	// key included).
	int Put(void const * source, int length) override;

	// (?) Sets the public key (0x632D60; nothing in the executable calls
	// it): no key first flushes the pipe (slot 1) and ends the key
	// exchange; a key restarts it and, deciphering (Control 1), expects a
	// whole ciphered key (Counter and BytesLeft EncryptedKeyLength's
	// answer, in line). Named by behavior, after PKStraw::Key.
	void Key(PKey const * key);

	// The length of the ciphered Blowfish key: whole cipher blocks for 0x38
	// bytes. 0 without a public key. Alone at 0x632F30, which nothing
	// calls; Key holds it in line.
	int EncryptedKeyLength() const;

	// The plain bytes enciphered for the key: whole plain blocks for 0x38
	// bytes. 0 without a public key. Inlined into Put; alone at 0x632F60,
	// which nothing calls.
	int PlainKeyLength() const;

	bool IsGettingKey = true;           // +0x0C (?) the key exchange is still to come
	Straw * Rand;                       // +0x10 (?) the random straw
	BlowPipe Crypt;                     // +0x14 (?) 0x20 bytes
	int Control;                        // +0x34 (?) Decipher or Encipher
	PKey const * CipherKey = nullptr;   // +0x38 (?) the public key
	unsigned char Buffer[0x100] = {};   // +0x3C (?) the key exchange's bytes
	int Counter = 0;                    // +0x13C (?) ciphered key bytes in all
	int BytesLeft = 0;                  // +0x140 (?) of those still to come
};
