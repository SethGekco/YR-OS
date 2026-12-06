#pragma once

// A Blowfish cipher class for tests that read enciphered archives (wave
// 24b, lower range). The executable raises the creation's failure when no
// cipher class is registered (BlowfishEngine::BlowfishEngine, 0x437F50:
// _com_issue_error, 0x7DC720), so every test that reaches the Blowfish
// straw registers this one. It passes the bytes through unchanged, which is
// what the archives the tests write expect (they are "enciphered" with an
// identity cipher). The objects are leaked for the run, as the creators of
// the other tests' ciphers do.

#include "locomotion/locomotionclass.h"
#include "platform/com.h"
#include "runtime/blowstraw.h"

#include <cstring>

namespace W24lPassCipher {

struct Cipher : IBlowfish
{
	int Refs = 0;
	int Keys = 0;

	long OPENYR_SYSTEM_CALL QueryInterface(ClassID const & id, void ** out) override
	{
		if (Platform_SameId(id, BlowfishEngine::IID_IBlowfish) || Platform_SameId(id, LocomotionClass::IID_IUnknown)) {
			*out = static_cast<IBlowfish *>(this);
			++Refs;
			return 0;
		}
		*out = nullptr;
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	unsigned long OPENYR_SYSTEM_CALL AddRef() override { return static_cast<unsigned long>(++Refs); }
	unsigned long OPENYR_SYSTEM_CALL Release() override { return static_cast<unsigned long>(--Refs); } // leaked, never deleted
	long OPENYR_SYSTEM_CALL SetKey(int, void const *) override
	{
		++Keys;
		return 0;
	}
	long OPENYR_SYSTEM_CALL Encrypt(int length, void const * source, void * dest) override
	{
		std::memmove(dest, source, static_cast<std::size_t>(length));
		return 0;
	}
	long OPENYR_SYSTEM_CALL Decrypt(int length, void const * source, void * dest) override
	{
		std::memmove(dest, source, static_cast<std::size_t>(length));
		return 0;
	}
};

inline long Make(ClassID const & interfaceId, void ** out)
{
	return (new Cipher)->QueryInterface(interfaceId, out);
}

// Registers the pass-through cipher under the game's cipher class id;
// call it again after Platform_ClearComClasses.
inline void Register()
{
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, Make);
}

} // namespace W24lPassCipher
