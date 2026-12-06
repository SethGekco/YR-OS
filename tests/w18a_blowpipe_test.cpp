// The Blowfish pipe's destructor (wave 18a, foundation pass): deleted
// through a Pipe pointer (the deleting destructor, slot 0), it lets go of
// its cipher (the holder deleted: the stand-in cipher, registered for the
// cipher's class id as in w17l_blowpipe_test, sees its last reference
// released) and unchains itself (the pipe before it then writes to the one
// after it). Without a key there is no cipher and only the unchaining.
// Expected values by hand from the pseudocode.
// VERIFIES 0x632F90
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
	long OPENYR_SYSTEM_CALL SetKey(int, void const *) override { return 0; }
	long OPENYR_SYSTEM_CALL Encrypt(int, void const *, void *) override { return 0; }
	long OPENYR_SYSTEM_CALL Decrypt(int, void const *, void *) override { return 0; }
};

std::vector<FakeCipher *> made;

long MakeCipher(ClassID const & interfaceId, void ** out)
{
	FakeCipher * const cipher = new FakeCipher;
	made.push_back(cipher);
	return cipher->QueryInterface(interfaceId, out);
}

} // namespace

int main()
{
	Platform_RegisterComClass(BlowfishEngine::CLSID_Blowfish, MakeCipher);
	unsigned char const key[8] = {1, 2, 3, 4, 5, 6, 7, 8};

	// With a key, in the middle of a chain.
	{
		Pipe before;
		Pipe after;
		BlowPipe * const pipe = new BlowPipe(1);
		before.Put_To(pipe);
		pipe->Put_To(&after);
		pipe->Key(key, 8);
		Check("keyed: one cipher, held", made.size() == 1 && made[0]->Refs == 1 && pipe->Engine != nullptr);
		delete static_cast<Pipe *>(pipe);
		Check("keyed: the cipher released with its holder", made[0]->Refs == 0);
		Check("keyed: unchained", before.ChainTo == &after && after.ChainFrom == &before);
		before.Put_To(nullptr);
	}

	// Without a key: no cipher, only the unchaining.
	{
		Pipe before;
		Pipe after;
		BlowPipe * const pipe = new BlowPipe(0);
		before.Put_To(pipe);
		pipe->Put_To(&after);
		delete static_cast<Pipe *>(pipe);
		Check("plain: no cipher made", made.size() == 1);
		Check("plain: unchained", before.ChainTo == &after && after.ChainFrom == &before);
		before.Put_To(nullptr);
	}

	// At the end of a chain, as a local.
	{
		Pipe before;
		{
			BlowPipe pipe(1);
			before.Put_To(&pipe);
			pipe.Key(key, 8);
		}
		Check("local: the second cipher released", made.size() == 2 && made[1]->Refs == 0);
		Check("local: the pipe before it writes to nothing", before.ChainTo == nullptr);
	}

	Platform_ClearComClasses();
	for (FakeCipher * cipher : made) {
		delete cipher;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
