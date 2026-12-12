#include "runtime/blowstraw.h"

#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"

#include <cstring>
#include <new>

ClassID const BlowfishEngine::CLSID_Blowfish{0x1440AD10u, 0x6AA8, 0x11D1, {0xB6, 0xF9, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const BlowfishEngine::IID_IBlowfish{0xE0113100u, 0x6A7C, 0x11D1, {0xB6, 0xF9, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// gamemd 0x437F50 BlowfishEngine::BlowfishEngine() (?)
BlowfishEngine::BlowfishEngine()
{
	Interface = nullptr;
	void * unknown = nullptr;
	// CLSCTX 7: in-process, local or remote server; IUnknown is the id at
	// 0x817BC0.
	long result = Platform_CoCreateInstance(CLSID_Blowfish, nullptr, 7, LocomotionClass::IID_IUnknown, &unknown); // 0x7E15FC
	// An HRESULT is a 32-bit value: failures are negative as an int.
	if (static_cast<int>(result) >= 0) {
		result = Platform_OleRun(unknown); // 0x7E1600
		// The IUnknown is asked through slots 0 and 2, which every
		// interface shares; the registered creator answers a cipher.
		IBlowfish * const object = static_cast<IBlowfish *>(unknown);
		if (static_cast<int>(result) >= 0) {
			void * answer = nullptr;
			result = object->QueryInterface(IID_IBlowfish, &answer);
			Interface = static_cast<IBlowfish *>(answer);
		}
		object->Release();
	}
	// A failure other than E_NOINTERFACE (0x80004002) is raised
	// (_com_issue_error, 0x7DC720, which throws); the holder is left as the
	// failure left it, empty.
	if (static_cast<int>(result) < 0 && result != static_cast<long>(0x80004002u)) {
		if constexpr (Fixes::Enabled) {
			// FIX BlowfishCreateRaise: the executable raises the failure
			// (an unregistered class, REGDB_E_CLASSNOTREG, among them)
			// through the COM error handler (0x7DC720, a _com_error
			// nothing catches); this leaves the holder empty, and the
			// methods below skip the missing cipher under their fixes.
			return;
		}
		ComSupport::Issue_Error(result); // 0x7DC720
	}
}

// gamemd 0x437FC0 BlowfishEngine::~BlowfishEngine() (?)
// gamemd 0x5B4610 BlowfishEngine::~BlowfishEngine() (deleting) (?)
BlowfishEngine::~BlowfishEngine()
{
	if (Interface != nullptr) {
		Interface->Release(); // slot 2
	}
}

// gamemd 0x437FD0 BlowfishEngine::SetKey(void const *, int) (?)
long BlowfishEngine::SetKey(void const * key, int length)
{
	if (Interface == nullptr) {
		if constexpr (Fixes::Enabled) {
			// FIX BlowfishSetKeyNoCipher: the executable raises E_POINTER
			// (0x80004003) through the COM error handler (0x7DC720) for an
			// empty holder; this drops the key and answers E_POINTER.
			return ComSupport::PointerError;
		}
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	return Interface->SetKey(length, key); // slot 3
}

// gamemd 0x438000 BlowfishEngine::Encrypt(void const *, int, void *) (?)
int BlowfishEngine::Encrypt(void const * source, int length, void * dest)
{
	if (Interface == nullptr) {
		if constexpr (Fixes::Enabled) {
			// FIX BlowfishEncryptNoCipher: the executable raises E_POINTER
			// through the COM error handler (0x7DC720) for an empty holder;
			// this leaves the bytes as they are and answers the length.
			return length;
		}
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	Interface->Encrypt(length, source, dest); // slot 6
	return length;
}

// gamemd 0x438030 BlowfishEngine::Decrypt(void const *, int, void *) (?)
int BlowfishEngine::Decrypt(void const * source, int length, void * dest)
{
	if (Interface == nullptr) {
		if constexpr (Fixes::Enabled) {
			// FIX BlowfishDecryptNoCipher: the executable raises E_POINTER
			// through the COM error handler (0x7DC720) for an empty holder;
			// this leaves the bytes as they are and answers the length.
			return length;
		}
		ComSupport::Issue_Error(ComSupport::PointerError); // 0x7DC720
	}
	Interface->Decrypt(length, source, dest); // slot 7
	return length;
}

// gamemd 0x5B45C0 BlowStraw::~BlowStraw() (deleting)
BlowStraw::~BlowStraw()
{
	if (Engine != nullptr) {
		delete Engine; // 0x437FC0, then operator delete (0x7C8B3D)
	}
	Engine = nullptr;
	// Straw::~Straw unchains.
}

// gamemd 0x438210 BlowStraw::Get(void *, int)
int BlowStraw::Get(void * buffer, int length)
{
	if (buffer == nullptr || length < 1) {
		return 0;
	}
	if (Engine == nullptr) {
		return Straw::Get(buffer, length);
	}
	unsigned char * out = static_cast<unsigned char *>(buffer);
	int total = 0;
	while (true) {
		if (Counter > 0) {
			// What is left of the block sits at its end.
			int const count = length < Counter ? length : Counter;
			std::memmove(out, Buffer + (8 - Counter), count); // 0x7CA090
			Counter -= count;
			out += count;
			length -= count;
			total += count;
		}
		if (length == 0) {
			break;
		}
		int const got = Straw::Get(Buffer, 8);
		if (got == 0) {
			break;
		}
		if (got == 8) {
			if (Control == 1) {
				Engine->Decrypt(Buffer, 8, Buffer);
			} else {
				Engine->Encrypt(Buffer, 8, Buffer);
			}
		} else {
			// Quirk kept: a short tail is not run through the cipher. It is
			// moved to the end of the block (the regions may overlap; the
			// executable's memcpy copies backwards then).
			std::memmove(Buffer + (8 - got), Buffer, got);
		}
		Counter = got;
		if (length <= 0) {
			break;
		}
	}
	return total;
}

// gamemd 0x438300 BlowStraw::Key(void const *, int)
void BlowStraw::Key(void const * key, int length)
{
	if (Engine == nullptr) {
		Engine = new (std::nothrow) BlowfishEngine; // 0x7C8E17, 0x437F50
	}
	if (Engine != nullptr) {
		Engine->SetKey(key, length);
	}
}
