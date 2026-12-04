#pragma once

// (?) The process's OLE session: a static object whose initializer
// (0x77B8A0) calls OleInitialize(0) before WinMain runs, and whose exit
// routine (0x77B8C0, the import thunk OLE32.DLL::OleUninitialize itself,
// `jmp [0x7E15D0]`) closes it after WinMain has returned. WinMain's own OleInitialize is
// therefore the second (S_FALSE). Named by behavior.
struct OleStartup
{
	OleStartup();
	~OleStartup();

	static OleStartup Instance;
};
