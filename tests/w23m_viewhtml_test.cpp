// Wave 23b (middle range): View_Html_External (ui/viewhtml.cpp), a page
// opened in the system's browser: a temporary file renamed to .html with a
// title in it, the browser found for it (FindExecutableA), the file
// deleted, the browser started with "[open] <url>". The Windows directory
// is the test's own (w23m_viewhtml.d), the temporary name the shim's
// default (GetTempFileNameA makes the .tmp file, which stays, as in the
// executable); the finder and the process start are handlers. Expected
// values by hand from the disassembly.
// VERIFIES 0x551630
#include "ui/viewhtml.h"

#include "platform/process.h"
#include "platform/tempfile.h"
#include "wol/shell.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

std::string Read(char const * name)
{
	std::string out;
	if (std::FILE * const file = std::fopen(name, "rb")) {
		char buffer[256];
		std::size_t const got = std::fread(buffer, 1, sizeof(buffer), file);
		out.assign(buffer, got);
		std::fclose(file);
	}
	return out;
}

int Finds = 0;
std::string FoundFile;
std::string FoundContents;
int FindAnswer = 42;

int Find(char const * file, char const * directory, char * program)
{
	++Finds;
	FoundFile = file;
	FoundContents = Read(file);
	if (directory == nullptr) {
		std::strcpy(program, "browser.exe");
	}
	return FindAnswer;
}

int Starts = 0;
std::string Application;
std::string Command;
void * StartAnswer = &Starts;

unsigned StartFlags = 99;
bool StartOwnInfo = true;
bool StartThreadAsked = true;

void * Start(char const * application, char const * commandLine, unsigned flags, bool ownStartupInfo, void ** thread)
{
	++Starts;
	StartFlags = flags;
	StartOwnInfo = ownStartupInfo;
	StartThreadAsked = thread != nullptr;
	Application = application;
	Command = commandLine;
	return StartAnswer;
}

unsigned Directory(char * buffer, unsigned size)
{
	std::snprintf(buffer, size, ".");
	return 1;
}

bool Exists(char const * name)
{
	struct stat status;
	return stat(name, &status) == 0;
}

} // namespace

int main()
{
	mkdir("w23m_viewhtml.d", 0755);
	if (chdir("w23m_viewhtml.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	WOL::ShellFindExecutableHandler = &Find;
	Platform::CreateProcessHandler = &Start;
	Platform::WindowsDirectoryHandler = &Directory;

	Check("no url: false, nothing asked", !View_Html_External(nullptr) && !View_Html_External("") && Finds == 0
		&& Starts == 0);

	Check("opened", View_Html_External("http://example.test/page"));
	std::string const tmp = FoundFile.size() > 5 ? FoundFile.substr(0, FoundFile.size() - 5) + ".tmp" : "";
#ifdef _WIN32
	// GetTempFileNameA joins the directory with a backslash.
	char const * const tempStart = ".\\WWS";
#else
	char const * const tempStart = "./WWS";
#endif
	Check("the file: <dir>/WWS<n>.html with the title", Finds == 1 && FoundFile.rfind(tempStart, 0) == 0
		&& FoundFile.size() > 5 && FoundFile.compare(FoundFile.size() - 5, 5, ".html") == 0
		&& FoundContents == "<title>ViewHTML</title>");
	Check("the browser started with [open] and the url", Starts == 1 && Application == "browser.exe"
		&& Command == "[open] http://example.test/page");
	Check("no flags, a zeroed start-up information, no thread handle asked", StartFlags == 0 && !StartOwnInfo
		&& !StartThreadAsked);
	Check("the .html deleted, the .tmp left", !Exists(FoundFile.c_str()) && Exists(tmp.c_str()));
	std::remove(tmp.c_str());

	// No browser (an answer of 0x20 or less): false, not started, deleted.
	FindAnswer = 0x20;
	Check("no browser: false", !View_Html_External("x") && Finds == 2 && Starts == 1
		&& !Exists(FoundFile.c_str()));
	std::remove((FoundFile.substr(0, FoundFile.size() - 5) + ".tmp").c_str());

	// Not started: false.
	FindAnswer = 0x21;
	StartAnswer = nullptr;
	Check("not started: false", !View_Html_External("x") && Starts == 2);
	std::remove((FoundFile.substr(0, FoundFile.size() - 5) + ".tmp").c_str());

	WOL::ShellFindExecutableHandler = nullptr;
	Platform::CreateProcessHandler = nullptr;
	Platform::WindowsDirectoryHandler = nullptr;
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures == 0) {
		std::printf("w23m_viewhtml: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
