#include "mapseed/rmgcache.h"

#include "platform/datetime.h"
#include "platform/file.h"
#include "platform/findfile.h"
#include "runtime/vectorclass.h"

// gamemd 0x595CE0 RMG::PruneMapCache() (?)
void RMG::PruneMapCache()
{
	// A DynamicVectorClass<_WIN32_FIND_DATAA *> on the stack (0x5AD9F0,
	// growing by 10); each match in a block of its own (operator new
	// 0x7C8E17, 0x140 bytes).
	DynamicVectorClass<Platform::FindData *> files;
	Platform::FindData * data = new Platform::FindData;
	void * const find = Platform::Find_First("rmcache\\*.mmp", data); // 0x82BB0C; FindFirstFileA
	if (find != Platform::Find_Invalid()) {
		files.AddItem(data); // a failure to grow is ignored (the block leaks)
		data = new Platform::FindData;
		while (Platform::Find_Next(find, data) != 0) { // FindNextFileA
			files.AddItem(data);
			data = new Platform::FindData;
		}
		Platform::Find_Close(find); // FindClose
	}
	delete data; // 0x7C8B3D: the block nothing was found into
	if (files.Count > 70) {
		for (;;) {
			int oldest = -1;
			unsigned time[2] = {0xFFFFFFFF, 0x7FFFFFFF};
			for (int i = 0; i < files.Count; ++i) {
				Platform::FindData const * const file = files.Items[i];
				unsigned const * candidate;
				if (file->LastAccessTime[1] != 0) { // +0x10
					candidate = file->LastAccessTime; // +0x0C
				} else if (file->CreationTime[1] != 0) { // +0x08
					candidate = file->CreationTime; // +0x04
				} else if (file->LastWriteTime[1] != 0) { // +0x18
					candidate = file->LastWriteTime; // +0x14
				} else {
					continue;
				}
				if (Platform::Compare_File_Time(candidate, time) == -1) { // CompareFileTime
					time[0] = candidate[0];
					time[1] = candidate[1];
					oldest = i;
				}
			}
			if (oldest == -1 || !Platform::File_Delete(files.Items[oldest]->FileName)) { // +0x2C; DeleteFileA
				break;
			}
			delete files.Items[oldest];
			files.RemoveItem(oldest); // inlined
			if (files.Count < 71) {
				break;
			}
		}
	}
	// The rest freed from the first (each removed in turn, inlined).
	while (files.Count != 0) {
		delete files.Items[0];
		files.RemoveItem(0);
	}
}
