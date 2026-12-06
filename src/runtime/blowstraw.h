#pragma once

#include "core/basicstructures.h"
#include "platform/systemcall.h"
#include "runtime/pipe.h"
#include "runtime/straw.h"

// (?) The interface of the Blowfish cipher the game uses for the keys of
// its archives: a COM object of class {1440AD10-6AA8-11D1-B6F9-
// 00A024DDAFD1} (0x7E9500) asked for the interface {E0113100-6A7C-11D1-
// B6F9-00A024DDAFD1} (0x818C08). No class of the executable answers that
// class id: the cipher is an outside component, Blowfish.dll (registered
// by WinMain when the class is not), made through the platform's class
// registry (src/platform/com.h): a creator registered there (the tests'),
// else the system's CoCreateInstance on Windows. The slots are therefore
// binary COM: the system's calling convention (OPENYR_SYSTEM_CALL) and the
// component's slot numbers. Named by behavior, like the slots: the game
// calls slot 3 with a key, 6 and 7 with a block of bytes.
class IBlowfish
{
public:
	virtual long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & interfaceId, void ** out) = 0; // slot 0 (+0x00)
	virtual unsigned long OPENYR_SYSTEM_CALL AddRef() = 0;                                        // slot 1 (+0x04)
	virtual unsigned long OPENYR_SYSTEM_CALL Release() = 0;                                       // slot 2 (+0x08)
	// Slot 3 (+0x0C): sets the key, `length` bytes at `key`.
	virtual long OPENYR_SYSTEM_CALL SetKey(int length, void const * key) = 0;
	// Slots 4 and 5 (+0x10, +0x14): never called by the game; they hold
	// slots 6 and 7 where the component has them. A stand-in need not
	// define them: they answer E_NOTIMPL.
	virtual long OPENYR_SYSTEM_CALL Slot4() { return static_cast<long>(0x80004001u); }
	virtual long OPENYR_SYSTEM_CALL Slot5() { return static_cast<long>(0x80004001u); }
	// Slot 6 (+0x18): enciphers `length` bytes from `source` into `dest`
	// (the game passes the same block for both).
	virtual long OPENYR_SYSTEM_CALL Encrypt(int length, void const * source, void * dest) = 0;
	// Slot 7 (+0x1C): deciphers them.
	virtual long OPENYR_SYSTEM_CALL Decrypt(int length, void const * source, void * dest) = 0;

protected:
	~IBlowfish() = default;
};

// (?) The holder of that interface (4 bytes: the interface pointer), a COM
// smart pointer the Blowfish straw makes on its first key. Named by
// behavior.
class BlowfishEngine
{
public:
	// Creates the cipher: asks the class registry for an object of the
	// cipher's class as IUnknown, runs it (OleRun), and asks it for the
	// cipher's interface, then drops the IUnknown reference. A failure
	// leaves the holder empty.
	BlowfishEngine();

	// Releases the interface when there is one (the pointer is left as it
	// is).
	~BlowfishEngine();

	BlowfishEngine(BlowfishEngine const &) = delete;
	BlowfishEngine & operator=(BlowfishEngine const &) = delete;

	// Slot 3 with the key; its HRESULT is the answer. 0x80004003 (E_POINTER)
	// when the holder is empty (see the definition).
	long SetKey(void const * key, int length);

	// Slots 6 and 7 on `length` bytes from `source` into `dest`; the answer
	// is `length`, whatever the cipher said.
	int Encrypt(void const * source, int length, void * dest);
	int Decrypt(void const * source, int length, void * dest);

	static ClassID const CLSID_Blowfish; // 0x7E9500 (?)
	static ClassID const IID_IBlowfish;  // 0x818C08 (?)

	IBlowfish * Interface = nullptr; // +0x00
};

// A straw that passes the bytes it reads from its source through the
// Blowfish cipher, eight at a time: a full block of eight is deciphered (or
// enciphered), a shorter tail at the end of the source passes as it is.
// Without a key it is a plain straw. Class name from the executable's RTTI
// (vtable 0x7EDF40: the destructor, Straw::Get_From, Get); the fields are
// named by behavior. The constructor is inlined into its one user, the
// PKStraw constructor (0x633050), and carries no marker.
class BlowStraw : public Straw
{
public:
	// 1 deciphers, anything else enciphers.
	explicit BlowStraw(int control)
		: Control(control)
	{
	}

	// Lets go of the cipher (its holder deleted), then unchains.
	~BlowStraw() override;

	// Up to `length` bytes, through the cipher once it has a key. Stops
	// short when the source runs dry. 0 without a buffer or a positive
	// length.
	int Get(void * buffer, int length) override;

	// Makes the cipher on the first call (left without one when the
	// holder cannot be allocated) and hands it the key, `length` bytes.
	void Key(void const * key, int length);

	BlowfishEngine * Engine = nullptr; // +0x0C (?) made by the first Key
	unsigned char Buffer[8] = {};      // +0x10 (?) the block being handed out
	int Counter = 0;                   // +0x18 (?) bytes of the block not handed out yet (its last ones)
	int Control;                       // +0x1C (?) 1 deciphers, else enciphers
};

// The pipe form of BlowStraw: the bytes put through it go to the next pipe
// eight at a time through the Blowfish cipher, and a tail of fewer than
// eight waits in the block until more come or the pipe is flushed (then it
// passes as it is). Without a key it is a plain pipe. Class name from the
// executable's RTTI (vtable 0x7EFDC8: the destructor, Flush, Pipe::End,
// Pipe::Put_To, Put); the fields are named by behavior, as BlowStraw's.
// The constructor is inlined into its one user (the PKPipe constructor,
// 0x632CB0, not a ledger function; 0x632DC0 is PKPipe::Put) and carries
// no marker.
class BlowPipe : public Pipe
{
public:
	// 1 deciphers, anything else enciphers.
	explicit BlowPipe(int control)
		: Control(control)
	{
	}

	// Lets go of the cipher (its holder deleted), then unchains (Pipe's
	// destructor), as BlowStraw's.
	~BlowPipe() override;

	// (?) Puts the block's waiting tail through (not ciphered) when there
	// is a cipher, empties the block, then flushes the pipes after it;
	// answers the bytes both passed on.
	int Flush() override;

	// (?) With a cipher, fills the waiting block first (sent on when it
	// reaches eight bytes), then ciphers and sends each whole block of the
	// rest, and keeps the tail in the block; answers what the next pipe
	// took. Without a source, a positive length or a cipher, Pipe::Put.
	int Put(void const * source, int length) override;

	// (?) Makes the cipher on the first call (left without one when the
	// holder cannot be allocated) and hands it the key, `length` bytes; as
	// BlowStraw::Key.
	void Key(void const * key, int length);

	BlowfishEngine * Engine = nullptr; // +0x0C (?) made by the first Key
	unsigned char Buffer[8] = {};      // +0x10 (?) the block being filled
	int Counter = 0;                   // +0x18 (?) bytes waiting in the block
	int Control;                       // +0x1C (?) 1 deciphers, else enciphers
};

