// The Blowfish pipe (wave 17b, lower range).
#include "runtime/blowstraw.h"

#include <cstring>
#include <new>

// gamemd 0x632F90 BlowPipe::~BlowPipe() (deleting)
BlowPipe::~BlowPipe()
{
	if (Engine != nullptr) {
		delete Engine; // 0x437FC0, then operator delete (0x7C8B3D)
	}
	Engine = nullptr;
	// Pipe::~Pipe (0x631C80) unchains.
}

// gamemd 0x438060 BlowPipe::Flush() (?)
int BlowPipe::Flush()
{
	int sent = 0;
	if (Counter > 0 && Engine != nullptr) { // +0x18; +0x0C
		// The tail passes as it is, not ciphered.
		sent = Pipe::Put(Buffer, Counter); // 0x631D10
	}
	Counter = 0;
	return Pipe::Flush() + sent; // 0x631D30
}

// gamemd 0x4380A0 BlowPipe::Put(void const *, int) (?)
int BlowPipe::Put(void const * source, int length)
{
	if (source == nullptr || length < 1 || Engine == nullptr) {
		return Pipe::Put(source, length); // 0x631D10
	}
	unsigned char const * from = static_cast<unsigned char const *>(source);
	auto const cipher = [this](void const * in, void * out) {
		if (Control == 1) { // +0x1C
			Engine->Decrypt(in, 8, out); // 0x438030
		} else {
			Engine->Encrypt(in, 8, out); // 0x438000
		}
	};
	int sent = 0;
	if (Counter != 0) {
		// The waiting block is filled first.
		int const count = 8 - Counter < length ? 8 - Counter : length;
		std::memmove(Buffer + Counter, from, static_cast<std::size_t>(count)); // 0x7CA090
		Counter += count;
		from += count;
		length -= count;
		if (Counter == 8) {
			cipher(Buffer, Buffer);
			sent = Pipe::Put(Buffer, 8);
			Counter = 0;
		}
	}
	// Whole blocks are ciphered from the source into the block and sent.
	unsigned blocks = static_cast<unsigned>(length) >> 3;
	if (blocks != 0) {
		length -= static_cast<int>(blocks * 8);
		do {
			cipher(from, Buffer);
			sent += Pipe::Put(Buffer, 8);
			from += 8;
		} while (--blocks != 0);
	}
	if (length > 0) {
		std::memmove(Buffer, from, static_cast<std::size_t>(length));
		Counter = length;
	}
	return sent;
}

// gamemd 0x4381D0 BlowPipe::Key(void const *, int) (?)
void BlowPipe::Key(void const * key, int length)
{
	if (Engine == nullptr) {
		Engine = new (std::nothrow) BlowfishEngine; // 0x7C8E17, 0x437F50
	}
	if (Engine != nullptr) {
		Engine->SetKey(key, length); // 0x437FD0
	}
}
