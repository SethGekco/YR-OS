// The Bink shim's Windows path (wave 28e): platform/bink.h. binkw32.dll is a
// file of the game, not in the prefix: without it each call answers as on
// the host. With it, each call is the library's function of the
// executable's decorated name: a stand-in binkw32.dll (this test's own
// executable, copied into a fresh temporary directory, which exports the
// thirteen names below) records what each call hands it and answers from
// it, so the names, the __stdcall convention, the arguments and the
// answers are checked. The stand-in runs in an image Wine does not relocate
// reliably (an executable loaded as a library): its functions use nothing
// but their arguments (no C runtime, no address of their own image), and
// the movie it opens is the memory the test hands BinkOpen. Then the
// library is let go of and the directory removed. On the host the host's
// answers.
// Expected values by hand.
#include "platform/bink.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "platform/dsound.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include "platform/directxnative.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// What the stand-in's movie records after its head.
struct StandInMovie
{
	Platform::BinkMovie Head;
	void const * Source;
	unsigned OpenFlags;
	int Volume;
	unsigned GotoFrame;
	int GotoFlags;
	int Paused;
	unsigned NextFrames;
	unsigned DoFrames;
	void * CopyDest;
	int CopyPitch;
	unsigned CopyHeight;
	unsigned CopyX;
	unsigned CopyY;
	unsigned CopyFlags;
	int Closed;
};

void Host_Answers(char const * where)
{
	char what[96];
	auto check = [&](char const * name, bool ok) {
		std::snprintf(what, sizeof(what), "%s %s", where, name);
		Check(what, ok);
	};
	check("BinkOpen", Platform::Bink_Open("intro.bik", 0) == nullptr);
	check("BinkGetError", std::strcmp(Platform::Bink_Get_Error(), "no movie") == 0);
	check("BinkOpenDirectSound", Platform::Bink_Open_Direct_Sound(5) == nullptr);
	check("BinkSetSoundSystem", Platform::Bink_Set_Sound_System(&Platform::Bink_Open_Direct_Sound, 0) == 0);
	check("BinkDDSurfaceType", Platform::Bink_DD_Surface_Type(nullptr) == -1);
	StandInMovie movie{};
	Platform::Bink_Set_Volume(&movie.Head, 100);
	Platform::Bink_Goto(&movie.Head, 3, 1);
	Platform::Bink_Next_Frame(&movie.Head);
	Platform::Bink_Close(&movie.Head);
	check("nothing done", movie.Volume == 0 && movie.GotoFrame == 0 && movie.NextFrames == 0 && movie.Closed == 0);
	check("BinkPause", Platform::Bink_Pause(&movie.Head, 1) == 0);
	unsigned char pixels[4] = {};
	check("BinkCopyToBuffer", Platform::Bink_Copy_To_Buffer(&movie.Head, pixels, 4, 1, 0, 0, 0) == 0 && pixels[0] == 0);
	check("BinkDoFrame", Platform::Bink_Do_Frame(&movie.Head) == 0);
	check("BinkWait", Platform::Bink_Wait(&movie.Head) == 0);
}

Platform::BinkMovie handlerMovie{};

void Handler_First()
{
	Platform::BinkOpenHandler = [](void const *, unsigned) { return &handlerMovie; };
	Platform::BinkGetErrorHandler = [] { return "handled"; };
	Check("handler first", Platform::Bink_Open("intro.bik", 0) == &handlerMovie
		&& std::strcmp(Platform::Bink_Get_Error(), "handled") == 0);
	Platform::BinkOpenHandler = nullptr;
	Platform::BinkGetErrorHandler = nullptr;
}

} // namespace

#ifdef _WIN32

// The stand-in binkw32.dll's functions, exported by the executable's
// decorated names (the drectve below: export name = this function).
extern "C" {

void * __stdcall Stand_In_Open_Direct_Sound(unsigned long param)
{
	return reinterpret_cast<void *>(param + 1);
}

// The function and the parameter it was handed, folded together.
int __stdcall Stand_In_Set_Sound_System(void * open, unsigned long param)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(open) ^ param);
}

char * __stdcall Stand_In_Get_Error()
{
	return reinterpret_cast<char *>(static_cast<std::uintptr_t>(0xB1E4));
}

// The movie is the memory `source` points at (a StandInMovie); a file
// handle answers itself plus one, not a movie to read.
Platform::BinkMovie * __stdcall Stand_In_Open(void const * source, unsigned flags)
{
	if (source == nullptr) {
		return nullptr;
	}
	if ((flags & 0x800000) != 0) {
		return reinterpret_cast<Platform::BinkMovie *>(reinterpret_cast<std::uintptr_t>(source) + 1);
	}
	auto & standIn = *static_cast<StandInMovie *>(const_cast<void *>(source));
	standIn.Head.Width = 640;
	standIn.Head.Height = 400;
	standIn.Head.Frames = 12;
	standIn.Head.FrameNum = 1;
	standIn.Head.FrameRate = 15;
	standIn.Head.FrameRateDiv = 1;
	standIn.Source = source;
	standIn.OpenFlags = flags;
	return &standIn.Head;
}

void __stdcall Stand_In_Set_Volume(Platform::BinkMovie * movie, int volume)
{
	reinterpret_cast<StandInMovie *>(movie)->Volume = volume;
}

void __stdcall Stand_In_Close(Platform::BinkMovie * movie)
{
	reinterpret_cast<StandInMovie *>(movie)->Closed = 1;
}

int __stdcall Stand_In_DD_Surface_Type(void * surface)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(surface));
}

void __stdcall Stand_In_Goto(Platform::BinkMovie * movie, unsigned frame, int flags)
{
	auto * const record = reinterpret_cast<StandInMovie *>(movie);
	record->GotoFrame = frame;
	record->GotoFlags = flags;
	movie->FrameNum = frame;
}

int __stdcall Stand_In_Pause(Platform::BinkMovie * movie, int pause)
{
	reinterpret_cast<StandInMovie *>(movie)->Paused = pause;
	return pause + 10;
}

void __stdcall Stand_In_Next_Frame(Platform::BinkMovie * movie)
{
	++reinterpret_cast<StandInMovie *>(movie)->NextFrames;
	++movie->FrameNum;
}

int __stdcall Stand_In_Copy_To_Buffer(Platform::BinkMovie * movie, void * dest, int pitch, unsigned height, unsigned x,
	unsigned y, unsigned flags)
{
	auto * const record = reinterpret_cast<StandInMovie *>(movie);
	record->CopyDest = dest;
	record->CopyPitch = pitch;
	record->CopyHeight = height;
	record->CopyX = x;
	record->CopyY = y;
	record->CopyFlags = flags;
	static_cast<unsigned char *>(dest)[0] = 0x5A;
	return 0x77;
}

int __stdcall Stand_In_Do_Frame(Platform::BinkMovie * movie)
{
	++reinterpret_cast<StandInMovie *>(movie)->DoFrames;
	return 0;
}

int __stdcall Stand_In_Wait(Platform::BinkMovie * movie)
{
	return movie->FrameNum >= 3 ? 1 : 0;
}

} // extern "C"

__asm__(".section .drectve\n\t.ascii \""
	" -export:_BinkSetSoundSystem@8=Stand_In_Set_Sound_System@8"
	" -export:_BinkOpenDirectSound@4=Stand_In_Open_Direct_Sound@4"
	" -export:_BinkGetError@0=Stand_In_Get_Error@0"
	" -export:_BinkOpen@8=Stand_In_Open@8"
	" -export:_BinkSetVolume@8=Stand_In_Set_Volume@8"
	" -export:_BinkClose@4=Stand_In_Close@4"
	" -export:_BinkDDSurfaceType@4=Stand_In_DD_Surface_Type@4"
	" -export:_BinkGoto@12=Stand_In_Goto@12"
	" -export:_BinkPause@8=Stand_In_Pause@8"
	" -export:_BinkNextFrame@4=Stand_In_Next_Frame@4"
	" -export:_BinkCopyToBuffer@28=Stand_In_Copy_To_Buffer@28"
	" -export:_BinkDoFrame@4=Stand_In_Do_Frame@4"
	" -export:_BinkWait@4=Stand_In_Wait@4"
	"\"\n\t.text");

namespace {

void Surfaces()
{
	// The primary's DirectDraw surface given to BinkDDSurfaceType: Bink
	// gets the real one; a test's double is a surface Bink cannot write.
	Platform::IDirectDraw * dd = nullptr;
	if (Platform::DirectDrawCreate(&dd) != DD_OK || dd == nullptr) {
		Check("DirectDrawCreate", false);
		return;
	}
	Platform::SetCooperativeLevel(dd, nullptr, DDSCL_NORMAL);
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	desc.Flags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
	desc.Width = 16;
	desc.Height = 16;
	desc.Caps = DDSCAPS_SYSTEMMEMORY;
	Platform::IDirectDrawSurface * surface = nullptr;
	dd->CreateSurface(&desc, &surface, nullptr);
	Check("surface", surface != nullptr);
	if (surface != nullptr) {
		Check("BinkDDSurfaceType real surface", Platform::Bink_DD_Surface_Type(surface)
			== static_cast<int>(reinterpret_cast<std::uintptr_t>(Platform::Native::Of(surface))));
		surface->Release();
	}
	Check("BinkDDSurfaceType null", Platform::Bink_DD_Surface_Type(nullptr) == 0);
	class DoubleSurface final : public Platform::IDirectDrawSurface
	{
	public:
		unsigned Release() override { return 0; }
		int Blt(Platform::DDRect *, IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override { return 0; }
		int GetBltStatus(unsigned) override { return 0; }
		int GetSurfaceDesc(Platform::DDSurfaceDesc *) override { return 0; }
		int IsLost() override { return 0; }
		int Lock(Platform::DDRect *, Platform::DDSurfaceDesc *, unsigned, void *) override { return 0; }
		int Restore() override { return 0; }
		int SetClipper(Platform::IDirectDrawClipper *) override { return 0; }
		int Unlock(void *) override { return 0; }
	} doubled;
	Check("BinkDDSurfaceType double", Platform::Bink_DD_Surface_Type(&doubled) == -1);
	// A surface that is not DirectDraw's but says its pixel format (the
	// Performance plugin's stand-in): the type Bink gives that format.
	class FormatSurface final : public Platform::IDirectDrawSurface
	{
	public:
		unsigned Release() override { return 0; }
		int Blt(Platform::DDRect *, IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override { return 0; }
		int GetBltStatus(unsigned) override { return 0; }
		int GetSurfaceDesc(Platform::DDSurfaceDesc * desc) override
		{
			desc->PixelFormat.RGBBitCount = 16;
			desc->PixelFormat.RBitMask = Red;
			desc->PixelFormat.GBitMask = Green;
			desc->PixelFormat.BBitMask = 0x1F;
			return 0;
		}
		int IsLost() override { return 0; }
		int Lock(Platform::DDRect *, Platform::DDSurfaceDesc *, unsigned, void *) override { return 0; }
		int Restore() override { return 0; }
		int SetClipper(Platform::IDirectDrawClipper *) override { return 0; }
		int Unlock(void *) override { return 0; }
		unsigned Red = 0xF800;
		unsigned Green = 0x7E0;
	} formatted;
	Check("BinkDDSurfaceType 5-6-5 stand-in", Platform::Bink_DD_Surface_Type(&formatted) == 10);
	formatted.Red = 0x7C00;
	formatted.Green = 0x3E0;
	Check("BinkDDSurfaceType 5-5-5 stand-in", Platform::Bink_DD_Surface_Type(&formatted) == 9);
	formatted.Red = 0xFF0000;
	Check("BinkDDSurfaceType other stand-in", Platform::Bink_DD_Surface_Type(&formatted) == -1);
	Platform::ReleaseDirectDraw(dd);
}

// The stand-in and its directory removed (an unmapped file may stay busy
// a moment under Wine: tried again for a second).
void Remove(char const * directory, char const * library)
{
	::SetDllDirectoryA(nullptr);
	bool removed = false;
	for (int attempt = 0; attempt < 50 && !removed; ++attempt) {
		removed = ::DeleteFileA(library) != 0;
		if (!removed) {
			::Sleep(20);
		}
	}
	if (!removed) {
		std::printf("DeleteFileA: error %lu\n", ::GetLastError());
	}
	Check("stand-in removed", removed);
	Check("temporary directory removed", ::RemoveDirectoryA(directory) != 0);
}

void Stand_In()
{
	char path[MAX_PATH];
	char directory[MAX_PATH];
	char library[MAX_PATH];
	::GetModuleFileNameA(nullptr, path, sizeof(path));
	char temporary[MAX_PATH];
	::GetTempPathA(sizeof(temporary), temporary);
	// A fresh directory: the process id, the tick count and an attempt
	// (Wine hands process ids out again).
	bool made = false;
	for (unsigned attempt = 0; attempt < 100 && !made; ++attempt) {
		std::snprintf(directory, sizeof(directory), "%sw28e_bink_%lu_%lu_%u", temporary, ::GetCurrentProcessId(),
			::GetTickCount(), attempt);
		made = ::CreateDirectoryA(directory, nullptr) != 0;
	}
	Check("temporary directory", made);
	if (!made) {
		return;
	}
	std::snprintf(library, sizeof(library), "%s\\binkw32.dll", directory);
	bool const copied = ::CopyFileA(path, library, TRUE) != 0;
	Check("stand-in copied", copied);
	if (!copied) {
		::RemoveDirectoryA(directory);
		return;
	}
	::SetDllDirectoryA(directory);

	// BinkOpen by name (the stand-in's movie is the memory named) and by
	// file handle (Platform::File_Open's, cast).
	StandInMovie standIn{};
	Platform::BinkMovie * movie = Platform::Bink_Open(&standIn, 0);
	auto * const record = reinterpret_cast<StandInMovie *>(movie);
	Check("BinkOpen", movie == &standIn.Head && movie->Width == 640 && movie->Height == 400 && movie->Frames == 12);
	if (movie == nullptr) {
		Remove(directory, library);
		return;
	}
	Check("BinkOpen arguments", record->Source == &standIn && record->OpenFlags == 0);
	void const * const handle = reinterpret_cast<void const *>(static_cast<std::uintptr_t>(0x1234));
	Check("BinkOpen file handle", Platform::Bink_Open(handle, Platform::BinkFileHandle)
		== reinterpret_cast<Platform::BinkMovie *>(static_cast<std::uintptr_t>(0x1235)));
	Check("BinkOpen null", Platform::Bink_Open(nullptr, 0) == nullptr);
	Check("BinkGetError", Platform::Bink_Get_Error() == reinterpret_cast<char const *>(static_cast<std::uintptr_t>(0xB1E4)));
	Check("BinkOpenDirectSound", Platform::Bink_Open_Direct_Sound(41) == reinterpret_cast<void *>(42));

	// The sound system: Bink's own BinkOpenDirectSound (the library's
	// export) and the real DirectSound object.
	auto const own = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(
		reinterpret_cast<void *>(::GetProcAddress(::GetModuleHandleA("binkw32.dll"), "_BinkOpenDirectSound@4"))));
	Check("BinkOpenDirectSound exported", own != 0);
	Platform::IDirectSound * ds = nullptr;
	Check("DirectSound_Create", Platform::DirectSound_Create(nullptr, &ds, nullptr) == 0 && ds != nullptr);
	if (ds != nullptr) {
		auto const real = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(Platform::Native::Of(ds)));
		Check("BinkSetSoundSystem", static_cast<unsigned>(Platform::Bink_Set_Sound_System(&Platform::Bink_Open_Direct_Sound,
			reinterpret_cast<unsigned long>(ds))) == (own ^ real));
		ds->Release();
	}
	Check("BinkSetSoundSystem no sound",
		static_cast<unsigned>(Platform::Bink_Set_Sound_System(&Platform::Bink_Open_Direct_Sound, 0)) == own);
	Surfaces();

	Platform::Bink_Set_Volume(movie, 16384);
	Check("BinkSetVolume", record->Volume == 16384);
	Platform::Bink_Goto(movie, 5, 1);
	Check("BinkGoto", record->GotoFrame == 5 && record->GotoFlags == 1 && movie->FrameNum == 5);
	Check("BinkPause", Platform::Bink_Pause(movie, 1) == 11 && record->Paused == 1);
	Check("BinkPause off", Platform::Bink_Pause(movie, 0) == 10 && record->Paused == 0);
	Platform::Bink_Next_Frame(movie);
	Check("BinkNextFrame", record->NextFrames == 1 && movie->FrameNum == 6);
	unsigned char pixels[16] = {};
	Check("BinkCopyToBuffer", Platform::Bink_Copy_To_Buffer(movie, pixels, 320, 200, 4, 6, 0x80000003) == 0x77
		&& pixels[0] == 0x5A);
	Check("BinkCopyToBuffer arguments", record->CopyDest == pixels && record->CopyPitch == 320 && record->CopyHeight == 200
		&& record->CopyX == 4 && record->CopyY == 6 && record->CopyFlags == 0x80000003);
	Check("BinkDoFrame", Platform::Bink_Do_Frame(movie) == 0 && record->DoFrames == 1);
	Check("BinkWait", Platform::Bink_Wait(movie) == 1);
	Platform::Bink_Close(movie);
	Check("BinkClose", record->Closed == 1);

	Handler_First();

	// The shim keeps the library; the test lets go of it to remove it.
	HMODULE const loaded = ::GetModuleHandleA("binkw32.dll");
	Check("stand-in loaded", loaded != nullptr);
	if (loaded != nullptr) {
		::FreeLibrary(loaded);
	}
	Remove(directory, library);
}

} // namespace

#endif

int main()
{
#ifdef _WIN32
	HMODULE const present = ::LoadLibraryA("binkw32.dll");
	if (present != nullptr) {
		// Not in this prefix; a game directory would have it.
		std::printf("binkw32.dll is present: the missing case is not run\n");
		::FreeLibrary(present);
	} else {
		Host_Answers("missing");
	}
	Stand_In();
#else
	Host_Answers("host");
	Handler_First();
#endif

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28e_bink: ok\n");
	return 0;
}
