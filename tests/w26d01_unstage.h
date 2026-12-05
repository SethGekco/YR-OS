#pragma once

// For a test that stages a global Dictionary (OwnerDraw::Dialogs,
// PCX::Instance.Pictures) with buckets or nodes of its own: the dictionary
// is left without a table, a size or a count at exit, before its
// destructor (the executable's exit routine) runs on it. A function given
// to atexit after the global was built runs before the global's
// destructor; registered once however often it is asked.
#include "ui/ownerdraw.h"
#include "ui/pcx.h"

#include <cstdlib>

template<class Dict>
void Unstage_Table(Dict & table)
{
	table.Table = nullptr;
	table.TableSize = 0;
	table.Count = 0;
}

inline void Unstage_Dialogs_At_Exit()
{
	static bool const registered = std::atexit([] { Unstage_Table(OwnerDraw::Dialogs); }) == 0;
	(void)registered;
}

inline void Unstage_Pictures_At_Exit()
{
	static bool const registered = std::atexit([] { Unstage_Table(PCX::Instance.Pictures); }) == 0;
	(void)registered;
}
