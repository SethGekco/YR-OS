// The Bink library shim (see platform/bink.h): each call goes to its
// handler; without one, on Windows, to binkw32.dll when it can be loaded;
// otherwise it answers what Bink answers without a movie.
#include "platform/bink.h"

#ifdef _WIN32
#include "platform/ddraw.h"
#include "platform/directxnative.h"
#include "platform/dsound.h"
#include "platform/systemcall.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#endif

namespace Platform {

#ifdef _WIN32

namespace {

// binkw32.dll's thirteen functions, by the decorated names of the
// executable's import table (0x7E1590 .. 0x7E15C0), all __stdcall.
struct BinkLibrary
{
	int(OPENYR_SYSTEM_CALL * SetSoundSystem)(void * open, unsigned long param);   // 0x7E1590
	void *(OPENYR_SYSTEM_CALL * OpenDirectSound)(unsigned long param);           // 0x7E1594
	char *(OPENYR_SYSTEM_CALL * GetError)();                                      // 0x7E1598
	BinkMovie *(OPENYR_SYSTEM_CALL * Open)(void const * source, unsigned flags);  // 0x7E159C
	void(OPENYR_SYSTEM_CALL * SetVolume)(BinkMovie * movie, int volume);          // 0x7E15A0
	void(OPENYR_SYSTEM_CALL * Close)(BinkMovie * movie);                          // 0x7E15A4
	int(OPENYR_SYSTEM_CALL * DDSurfaceType)(void * surface);                      // 0x7E15A8
	void(OPENYR_SYSTEM_CALL * Goto)(BinkMovie * movie, unsigned frame, int flags); // 0x7E15AC
	int(OPENYR_SYSTEM_CALL * Pause)(BinkMovie * movie, int pause);                // 0x7E15B0
	void(OPENYR_SYSTEM_CALL * NextFrame)(BinkMovie * movie);                      // 0x7E15B4
	int(OPENYR_SYSTEM_CALL * CopyToBuffer)(BinkMovie * movie, void * dest, int pitch, unsigned height, unsigned x,
		unsigned y, unsigned flags);                                            // 0x7E15B8
	int(OPENYR_SYSTEM_CALL * DoFrame)(BinkMovie * movie);                         // 0x7E15BC
	int(OPENYR_SYSTEM_CALL * Wait)(BinkMovie * movie);                            // 0x7E15C0
};

template <typename Proc>
void Find(HMODULE module, char const * name, Proc & proc)
{
	proc = reinterpret_cast<Proc>(reinterpret_cast<void *>(::GetProcAddress(module, name)));
}

// binkw32.dll is a file of the game, not of the build: loaded by name (the
// game's directory first, as the executable's static import is) the first
// time a call finds it; while it cannot be loaded, null, and the calls
// answer as on the host (Modelling: the executable does not start without
// it). It stays loaded.
BinkLibrary const * Library()
{
	static BinkLibrary library;
	static bool loaded = false;
	if (!loaded) {
		HMODULE const module = ::LoadLibraryA("binkw32.dll");
		if (module == nullptr) {
			return nullptr;
		}
		Find(module, "_BinkSetSoundSystem@8", library.SetSoundSystem);
		Find(module, "_BinkOpenDirectSound@4", library.OpenDirectSound);
		Find(module, "_BinkGetError@0", library.GetError);
		Find(module, "_BinkOpen@8", library.Open);
		Find(module, "_BinkSetVolume@8", library.SetVolume);
		Find(module, "_BinkClose@4", library.Close);
		Find(module, "_BinkDDSurfaceType@4", library.DDSurfaceType);
		Find(module, "_BinkGoto@12", library.Goto);
		Find(module, "_BinkPause@8", library.Pause);
		Find(module, "_BinkNextFrame@4", library.NextFrame);
		Find(module, "_BinkCopyToBuffer@28", library.CopyToBuffer);
		Find(module, "_BinkDoFrame@4", library.DoFrame);
		Find(module, "_BinkWait@4", library.Wait);
		loaded = true;
	}
	return &library;
}

// The library's function `member` when it is loaded and has it, else null.
template <typename Proc>
Proc Real(Proc BinkLibrary::*member)
{
	BinkLibrary const * const library = Library();
	return library != nullptr ? library->*member : nullptr;
}

} // namespace

#endif

BinkMovie * (*BinkOpenHandler)(void const *, unsigned) = nullptr;
void (*BinkCloseHandler)(BinkMovie *) = nullptr;
char const * (*BinkGetErrorHandler)() = nullptr;
void * (*BinkOpenDirectSoundHandler)(unsigned long) = nullptr;
int (*BinkSetSoundSystemHandler)(void * (*)(unsigned long), unsigned long) = nullptr;
void (*BinkSetVolumeHandler)(BinkMovie *, int) = nullptr;
int (*BinkDDSurfaceTypeHandler)(void *) = nullptr;
void (*BinkGotoHandler)(BinkMovie *, unsigned, int) = nullptr;
int (*BinkPauseHandler)(BinkMovie *, int) = nullptr;
void (*BinkNextFrameHandler)(BinkMovie *) = nullptr;
int (*BinkCopyToBufferHandler)(BinkMovie *, void *, int, unsigned, unsigned, unsigned, unsigned) = nullptr;
int (*BinkDoFrameHandler)(BinkMovie *) = nullptr;
int (*BinkWaitHandler)(BinkMovie *) = nullptr;

BinkMovie * Bink_Open(void const * source, unsigned flags)
{
	if (BinkOpenHandler != nullptr) {
		return BinkOpenHandler(source, flags);
	}
#ifdef _WIN32
	if (auto const open = Real(&BinkLibrary::Open)) {
		return open(source, flags);
	}
#endif
	return nullptr;
}

void Bink_Close(BinkMovie * movie)
{
	if (BinkCloseHandler != nullptr) {
		BinkCloseHandler(movie);
		return;
	}
#ifdef _WIN32
	if (auto const close = Real(&BinkLibrary::Close)) {
		close(movie);
	}
#endif
}

char const * Bink_Get_Error()
{
	if (BinkGetErrorHandler != nullptr) {
		return BinkGetErrorHandler();
	}
#ifdef _WIN32
	if (auto const getError = Real(&BinkLibrary::GetError)) {
		return getError();
	}
#endif
	return "no movie";
}

void * Bink_Open_Direct_Sound(unsigned long param)
{
	if (BinkOpenDirectSoundHandler != nullptr) {
		return BinkOpenDirectSoundHandler(param);
	}
#ifdef _WIN32
	if (auto const openDirectSound = Real(&BinkLibrary::OpenDirectSound)) {
		return openDirectSound(param);
	}
#endif
	return nullptr;
}

int Bink_Set_Sound_System(void * (*open)(unsigned long), unsigned long param)
{
	if (BinkSetSoundSystemHandler != nullptr) {
		return BinkSetSoundSystemHandler(open, param);
	}
#ifdef _WIN32
	// The game hands over this shim's Bink_Open_Direct_Sound, standing for
	// the import's address (0x7E1594): Bink is given its own function.
	// `param` is the DirectSound object (Platform::DirectSound or null):
	// Bink is given the real one behind it.
	if (auto const setSoundSystem = Real(&BinkLibrary::SetSoundSystem)) {
		void * system = reinterpret_cast<void *>(open);
		if (open == &Bink_Open_Direct_Sound) {
			system = reinterpret_cast<void *>(Real(&BinkLibrary::OpenDirectSound));
			if (system == nullptr) {
				return 0;
			}
		}
		if (::IDirectSound * const real = Native::Of(reinterpret_cast<IDirectSound *>(param))) {
			param = reinterpret_cast<unsigned long>(real);
		}
		return setSoundSystem(system, param);
	}
#endif
	return 0;
}

void Bink_Set_Volume(BinkMovie * movie, int volume)
{
	if (BinkSetVolumeHandler != nullptr) {
		BinkSetVolumeHandler(movie, volume);
		return;
	}
#ifdef _WIN32
	if (auto const setVolume = Real(&BinkLibrary::SetVolume)) {
		setVolume(movie, volume);
	}
#endif
}

int Bink_DD_Surface_Type(void * surface)
{
	if (BinkDDSurfaceTypeHandler != nullptr) {
		return BinkDDSurfaceTypeHandler(surface);
	}
#ifdef _WIN32
	// The surface is the primary's DirectDraw surface (a Platform::
	// IDirectDrawSurface, 0x432A3A) or null: Bink is given the real one; a
	// test's double is a surface Bink cannot write.
	if (auto const surfaceType = Real(&BinkLibrary::DDSurfaceType)) {
		auto * const ours = static_cast<IDirectDrawSurface *>(surface);
		::IDirectDrawSurface * const real = Native::Of(ours);
		if (real == nullptr && surface != nullptr) {
			// Not DirectDraw's (the Performance plugin's stand-in): the type
			// Bink gives a DirectDraw surface of the same pixel format, 10
			// for 5-6-5 and 9 for 5-5-5 (BinkDDSurfaceType's own masks).
			DDSurfaceDesc desc{};
			if (ours->GetSurfaceDesc(&desc) == DD_OK && desc.PixelFormat.RGBBitCount == 16
				&& desc.PixelFormat.BBitMask == 0x1F) {
				if (desc.PixelFormat.RBitMask == 0xF800 && desc.PixelFormat.GBitMask == 0x7E0) {
					return 10;
				}
				if (desc.PixelFormat.RBitMask == 0x7C00 && desc.PixelFormat.GBitMask == 0x3E0) {
					return 9;
				}
			}
			return -1;
		}
		return surfaceType(real);
	}
#endif
	return -1;
}

void Bink_Goto(BinkMovie * movie, unsigned frame, int flags)
{
	if (BinkGotoHandler != nullptr) {
		BinkGotoHandler(movie, frame, flags);
		return;
	}
#ifdef _WIN32
	if (auto const go = Real(&BinkLibrary::Goto)) {
		go(movie, frame, flags);
	}
#endif
}

int Bink_Pause(BinkMovie * movie, int pause)
{
	if (BinkPauseHandler != nullptr) {
		return BinkPauseHandler(movie, pause);
	}
#ifdef _WIN32
	if (auto const doPause = Real(&BinkLibrary::Pause)) {
		return doPause(movie, pause);
	}
#endif
	return 0;
}

void Bink_Next_Frame(BinkMovie * movie)
{
	if (BinkNextFrameHandler != nullptr) {
		BinkNextFrameHandler(movie);
		return;
	}
#ifdef _WIN32
	if (auto const nextFrame = Real(&BinkLibrary::NextFrame)) {
		nextFrame(movie);
	}
#endif
}

int Bink_Copy_To_Buffer(BinkMovie * movie, void * dest, int pitch, unsigned height, unsigned x, unsigned y,
	unsigned flags)
{
	if (BinkCopyToBufferHandler != nullptr) {
		return BinkCopyToBufferHandler(movie, dest, pitch, height, x, y, flags);
	}
#ifdef _WIN32
	if (auto const copy = Real(&BinkLibrary::CopyToBuffer)) {
		return copy(movie, dest, pitch, height, x, y, flags);
	}
#endif
	return 0;
}

int Bink_Do_Frame(BinkMovie * movie)
{
	if (BinkDoFrameHandler != nullptr) {
		return BinkDoFrameHandler(movie);
	}
#ifdef _WIN32
	if (auto const doFrame = Real(&BinkLibrary::DoFrame)) {
		return doFrame(movie);
	}
#endif
	return 0;
}

int Bink_Wait(BinkMovie * movie)
{
	if (BinkWaitHandler != nullptr) {
		return BinkWaitHandler(movie);
	}
#ifdef _WIN32
	if (auto const wait = Real(&BinkLibrary::Wait)) {
		return wait(movie);
	}
#endif
	return 0;
}

} // namespace Platform
