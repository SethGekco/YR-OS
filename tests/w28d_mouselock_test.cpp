// The mouse lock on Windows (wave 28d): Platform::Mouse_Lock and
// Mouse_Unlock wait on and release the mouse mutex
// (WWMouseClass::MutexHandle, 0xB78168) as the executable does
// (WaitForSingleObject for ten seconds, ReleaseMutex), through
// WWMouseClass::LockMutex and UnlockMutex. On Windows the mutex is
// checked from a second thread: held after the lock, free after the
// unlock; on the host the counts. Expected values by hand.
#include "platform/mouse.h"
#include "ui/wwmouseclass.h"
#include "w28d_common.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

using W28d::Check;
using W28d::Mutate;

namespace {

#ifdef _WIN32

// Another thread's try at the mutex: its wait's answer (taken mutexes are
// given back at once).
DWORD WINAPI Try(void * mutex)
{
	DWORD const result = ::WaitForSingleObject(static_cast<HANDLE>(mutex), 0);
	if (result == WAIT_OBJECT_0) {
		::ReleaseMutex(static_cast<HANDLE>(mutex));
	}
	return result;
}

DWORD Try_From_Another_Thread(HANDLE mutex)
{
	HANDLE const thread = ::CreateThread(nullptr, 0, &Try, mutex, 0, nullptr);
	::WaitForSingleObject(thread, 10000);
	DWORD result = 0xDEAD;
	::GetExitCodeThread(thread, &result);
	::CloseHandle(thread);
	return result;
}

#endif

// VERIFIES 0x7BA2C0
// VERIFIES 0x7BA2F0
void TestLock()
{
	void * const saved = WWMouseClass::MutexHandle;
	WWMouseClass mouse;
#ifdef _WIN32
	HANDLE const mutex = ::CreateMutexA(nullptr, FALSE, nullptr);
	WWMouseClass::MutexHandle = mutex;
#endif
	int const depth = Platform::Mouse_LockDepth;
	int const taken = Platform::Mouse_LocksTaken;
	mouse.LockMutex();
	Check("lock: counted", Platform::Mouse_LockDepth == depth + 1 && Platform::Mouse_LocksTaken == taken + 1);
#ifdef _WIN32
	Check("lock: the mutex held", Try_From_Another_Thread(mutex) == WAIT_TIMEOUT + Mutate);
#endif
	mouse.UnlockMutex();
	Check("unlock: counted", Platform::Mouse_LockDepth == depth);
#ifdef _WIN32
	Check("unlock: the mutex free", Try_From_Another_Thread(mutex) == WAIT_OBJECT_0);
	Check("lock: the wait's answer", Platform::Mouse_Lock(mutex) == WAIT_OBJECT_0 && Platform::Mouse_Unlock(mutex) != 0);
	Check("lock: no mutex, WAIT_FAILED", Platform::Mouse_Lock(nullptr) == WAIT_FAILED && Platform::Mouse_Unlock(nullptr) == 0);
	::CloseHandle(mutex);
#else
	Check("host: the answers", Platform::Mouse_Lock(nullptr) == 0u + Mutate && Platform::Mouse_Unlock(nullptr) == 1);
#endif
	WWMouseClass::MutexHandle = saved;
}

} // namespace

int main()
{
	TestLock();
	return W28d::Result("w28d_mouselock_test");
}
