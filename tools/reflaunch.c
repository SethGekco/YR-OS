/* reflaunch.exe GAME [ARGS]: the launcher's part for the original game
 * executable, so tools/launch.sh can run it beside openyr.exe for
 * reference pictures. As app/main.cpp does inside openyr.exe: the mutex
 * the game looks for, the event it sets once up, and message 0xBEEF to
 * its main thread with a file mapping holding "UIDATA,3DDATA,MAPS" (made
 * inheritable, so the handle is the same in the game).
 *
 * OPENYR_SEED=n (decimal or 0x hexadecimal, not 0): the game is started
 * suspended and n written to 0xA8ED98 (the executable's fixed seed, 0 in
 * its image and written by nothing), which a skirmish or campaign then
 * takes for its seed instead of the tick count, as openyr.exe does with
 * the same variable.
 *
 *   i686-w64-mingw32-gcc -O2 -s -o reflaunch.exe tools/reflaunch.c
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char ** argv)
{
	static char const data[] = "UIDATA,3DDATA,MAPS";
	SECURITY_ATTRIBUTES inherit = {sizeof inherit, NULL, TRUE};
	char line[4096] = "";
	STARTUPINFOA start;
	PROCESS_INFORMATION game;
	HANDLE mutex, event, section;
	void * view;
	int i;
	DWORD code = 1;

	if (argc < 2) {
		return 2;
	}
	for (i = 1; i < argc; ++i) {
		if (strlen(line) + strlen(argv[i]) + 4 >= sizeof line) {
			return 2;
		}
		strcat(line, i == 1 ? "\"" : " ");
		strcat(line, argv[i]);
		if (i == 1) {
			strcat(line, "\"");
		}
	}
	mutex = CreateMutexA(NULL, FALSE, "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E");
	event = CreateEventA(NULL, FALSE, FALSE, "D6E7FC97-64F9-4d28-B52C-754EDF721C6F");
	section = CreateFileMappingA(INVALID_HANDLE_VALUE, &inherit, PAGE_READWRITE, 0, sizeof data, NULL);
	if (mutex == NULL || event == NULL || section == NULL) {
		return 3;
	}
	view = MapViewOfFile(section, FILE_MAP_WRITE, 0, 0, sizeof data);
	if (view == NULL) {
		return 3;
	}
	memcpy(view, data, sizeof data);
	UnmapViewOfFile(view);
	memset(&start, 0, sizeof start);
	start.cb = sizeof start;
	{
		char const * const seed = getenv("OPENYR_SEED");
		DWORD const value = seed != NULL ? (DWORD)strtoul(seed, NULL, 0) : 0;
		if (!CreateProcessA(NULL, line, NULL, NULL, TRUE, value != 0 ? CREATE_SUSPENDED : 0, NULL, NULL, &start, &game)) {
			return 4;
		}
		if (value != 0) {
			SIZE_T wrote = 0;
			if (!WriteProcessMemory(game.hProcess, (void *)0xA8ED98, &value, sizeof value, &wrote) || wrote != sizeof value) {
				TerminateProcess(game.hProcess, 5);
				return 5;
			}
			ResumeThread(game.hThread);
		}
	}
	{
		HANDLE waits[2] = {event, game.hProcess};
		if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) == WAIT_OBJECT_0) {
			PostThreadMessageA(game.dwThreadId, 0xBEEF, 0, (LPARAM)section);
		}
	}
	WaitForSingleObject(game.hProcess, INFINITE);
	GetExitCodeProcess(game.hProcess, &code);
	CloseHandle(game.hThread);
	CloseHandle(game.hProcess);
	CloseHandle(section);
	CloseHandle(event);
	CloseHandle(mutex);
	return (int)code;
}
