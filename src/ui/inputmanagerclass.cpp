#include "ui/inputmanagerclass.h"

#include "runtime/pending.h"

InputManagerClass * InputManagerClass::Instance = nullptr; // 0x87F770

// pending 0x54F720 InputManagerClass::DoSomething()
void InputManagerClass::DoSomething()
{
	Pending::Call<void>(0x54F720, this);
}
