// The game's VQA movie (see movie/vqaclass.h), wave 15b, middle range.

#include "movie/vqaclass.h"

#include "audio/vqasound.h"
#include "convert/bytepalette.h"
#include "convert/palettefade.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "movie/moviesubtitles.h"
#include "platform/com.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "runtime/fixes.h"
#include "ui/inputmanagerclass.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>

unsigned char VQAClass::Options[3] = {0, 0, 0}; // 0xB45BA8
bool VQAClass::PausedOnce = false;              // 0xB45BA4

// gamemd 0x759260 VQAClass::VQAClass(const char *, int, LockCallback, UnlockCallback, FrameCallback, int, int) (?)
VQAClass::VQAClass(char const * name, int flags, LockCallback lock, UnlockCallback unlock, FrameCallback onFrame,
	int unknown6, int unknown7)
{
	// File: CCFileClass() (0x473A80), the member's initializer.
	VQA::DefaultConfig(&Config); // 0x7BE640
	Flags = flags; // +0x52C
	Config.UserData = this;        // +0x1E4
	// Modelling: the original points the configuration's draw buffer (+0x194)
	// at a byte of its own stack frame, gone once the constructor returns;
	// the library draws there when the draw callback gives no buffer and
	// none was set. Null here: the library makes its own buffer (draw flag
	// 1) or draws nothing.
	Config.Unknown1C = nullptr;
	Config.DrawFlags = 0;          // +0x1B8
	if (!Option(0xF)) {
		Config.DrawFlags |= 0x1;
	}
	if (!Option(1)) {
		Config.DrawFlags |= 0x4;
	}
	if (Option(0xA)) {
		Config.DrawFlags |= 0x40;
	}
	if (Option(0xC)) {
		Config.DrawFlags |= 0x80;
	}
	Config.OptionFlags |= 0x8; // +0x1BC
	if ((Flags & 2) != 0) {
		Config.OptionFlags |= 0x20;
		if ((Flags & 4) != 0) {
			Config.OptionFlags |= 0x100;
		}
	} else {
		Config.OptionFlags &= ~0x20u;
	}
	if (Option(0x11)) {
		Config.OptionFlags |= 0x4;
	} else {
		Config.OptionFlags &= ~0x4u;
	}
	if (Option(3)) {
		Config.OptionFlags &= ~0x1u;
	} else {
		Config.OptionFlags |= 0x1;
	}
	Config.Unknown20 = -1; // +0x198
	Config.Unknown24 = -1; // +0x19C
	Config.Unknown28 = 0;  // +0x1A0
	Config.Unknown2C = 0;  // +0x1A4
	Config.Unknown0C = 0;  // +0x184
	Config.Unknown30 = unknown6; // +0x1A8
	Config.Unknown34 = unknown7; // +0x1AC
	Config.Unknown48 = Option(3) ? 1 : 0xE; // +0x1C0
	Config.Unknown4C = -1; // +0x1C4
	Config.StreamHandler = (Flags & 1) != 0 ? &MixStream : &FileStream; // +0x178; 0x75A2B0, 0x75A100
	Config.MemoryHandler = &Memory; // +0x17C; 0x75A2F0
	Config.EventHandler = &Event;   // +0x180; 0x75A350
	// The clock and the sound handler are the lower range's audio code
	// (audio/vqasound.h); with option 4 the clock without sound, 0x412540
	// (a jump to TickClock::Ticks).
	if (Option(4)) {
		Config.Timer = &VQASound::NoSoundClock; // +0x188; 0x412540
	} else {
		Config.Timer = &VQASound::Clock; // 0x4116A0
	}
	Config.TimerRate = 60;  // +0x1B0
	if (!Option(4)) {
		Config.SoundLatency = static_cast<unsigned short>(GameOptionsClass::Instance.SoundLatency); // +0x1FC; 0xA8EBA8
	}
	Config.SoundHandler = &VQASound::Handler; // +0x190; 0x411820
	Config.Unknown5C = 0x2000;     // +0x1D4
	CurrentFrame = 0; // +0x504
	SavedFrame = 0;   // +0x54C
	FrameCount = 0;   // +0x508
	// The name copied unbounded (strcpy): a longer name than the field
	// runs on into the fields after it.
	if constexpr (Fixes::Enabled) {
		// FIX VQANameBound: the executable strcpy's the name into its 263
		// bytes unbounded (a longer one overruns the object); this cuts it.
		std::strncpy(Name, name, sizeof(Name) - 1); // +0x71
		Name[sizeof(Name) - 1] = '\0';
	} else {
		std::strcpy(Name, name); // +0x71
	}
	OnFrame = onFrame; // +0x548
	Width = 0;         // +0x518
	Height = 0;        // +0x51C
	DrawWidth = 0;     // +0x520
	DrawHeight = 0;    // +0x524
	PixelFormat = -1;  // +0x510
	PaletteChanged = false; // +0x528
	Lock = lock;       // +0x540
	Unlock = unlock;   // +0x544
	FileOpen = false;  // +0x70
	IsOpen = false;    // +0x514
	Paused = false;    // +0x550
	AdvanceStarted = false; // +0x551
	Subtitles = nullptr;    // +0x00
}

// gamemd 0x759510 VQAClass::~VQAClass() (?)
VQAClass::~VQAClass()
{
	VQA::FreeColorTable(); // 0x748360
	// File's destructor follows (the CCFileClass, BufferIOFileClass
	// chain). The stream buffer is not freed (a leak of the original).
}

// gamemd 0x759540 VQAClass::ReadChunk(int) (?)
int VQAClass::ReadChunk(int count)
{
	if (!FileOpen) { // +0x70
		FileOpen = File.OpenEx(Name, FileAccessMode::Read); // slot 8
		if (!FileOpen) {
			return -4;
		}
		StreamSize = static_cast<unsigned>(File.GetFileSize()); // slot 11
		StreamRead = 0; // +0x538
		StreamPos = 0;  // +0x534
		StreamBuffer = static_cast<char *>(std::malloc(StreamSize)); // 0x7C9430; never freed
		if (StreamBuffer == nullptr) {
			File.Close(); // slot 13
			FileOpen = false;
			return -3;
		}
	}
	unsigned size = static_cast<unsigned>(count);
	if (count == 0) {
		size = StreamSize - StreamPos;
	} else if (StreamPos + size > StreamSize) {
		size = StreamSize - StreamPos;
	}
	if (File.ReadBytes(StreamBuffer + StreamPos, static_cast<int>(size)) != static_cast<int>(size)) { // slot 9
		File.Close();
		FileOpen = false;
		StreamRead = 0;
		StreamPos = 0;
		return -5;
	}
	StreamPos += size;
	if (StreamPos >= StreamSize) {
		File.Close();
		FileOpen = false;
		return -2;
	}
	return -1;
}

// gamemd 0x7597A0 VQAClass::Open() (?)
bool VQAClass::Open()
{
	if (VQA::Open(Name, &Config, &Handle) != -1) { // 0x7C2590
		IsOpen = false;
		return false;
	}
	FrameCount = Handle->Frames;   // +0x10
	ColorMode = Handle->ColorMode; // +0x0C
	Width = Handle->Width;         // +0x02
	Height = Handle->Height;       // +0x04
	IsOpen = true;
	return true;
}

// gamemd 0x759830 VQAClass::SetVolume(int) (?)
int VQAClass::SetVolume(int volume)
{
	int const old = Config.Volume; // +0x1DC
	if (volume != -1) {
		Config.Volume = volume;
	}
	return old;
}

// gamemd 0x759850 VQAClass::PlayMarker(int, int) (?)
bool VQAClass::PlayMarker(int marker, int count)
{
	if (count < 0) {
		count = -1;
	}
	return VQA::PlayMarker(Handle, marker, count, 1) == -1; // 0x7C3430
}

// gamemd 0x759880 VQAClass::PlayRange(int, int, int) (?)
bool VQAClass::PlayRange(int start, int end, int count)
{
	if (start < 0 || start >= FrameCount) { // +0x508
		start = 0;
	}
	if (end < 0 || end >= FrameCount) {
		end = FrameCount - 1;
	}
	if (count < 0) {
		count = -1;
	}
	return VQA::PlayRange(Handle, start, end, count, 0) == -1; // 0x7C34B0
}

// gamemd 0x759BC0 VQAClass::PlayTo(int) (?)
void VQAClass::PlayTo(int frame)
{
	if (frame == -1) {
		frame = FrameCount - 1; // +0x508
	}
	if (CurrentFrame != frame) { // +0x504
		// GoToFrame's body in line; quirk kept: the frame is stored after
		// the test as well, whatever the seek answered.
		if (VQA::SeekFrame(Handle, frame, 0) != -6) { // 0x7C30D0
			CurrentFrame = frame;
		}
		CurrentFrame = frame;
	}
	Play(frame, false); // 0x759940, the answer dropped
	if (static_cast<unsigned>(CurrentFrame) >= static_cast<unsigned>(FrameCount)) {
		CurrentFrame = 0;
	}
}

// gamemd 0x7598D0 VQAClass::GoToFrame(int) (?)
void VQAClass::GoToFrame(int frame)
{
	if (frame != CurrentFrame) { // +0x504
		if (VQA::SeekFrame(Handle, frame, 0) != -6) { // 0x7C30D0
			CurrentFrame = frame;
		}
	}
}

// gamemd 0x759900 VQAClass::RestoreFrame() (?)
bool VQAClass::RestoreFrame()
{
	if (IsOpen) {
		if (VQA::SeekFrame(Handle, SavedFrame, 0) == -6) { // +0x54C; 0x7C30D0
			return false;
		}
		CurrentFrame = SavedFrame;
	}
	return true;
}

namespace {

// The palette, the subtitles and the frame callback after a frame was
// drawn (the steps Play and AdvanceFrame repeat inline); `frame` is what
// VQA::Play answered.
void AfterFrame(VQAClass & movie, int frame)
{
	if (movie.PaletteChanged) { // +0x528
		BytePalette palette;
		static_assert(sizeof(palette) == sizeof(movie.Palette));
		std::memcpy(static_cast<void *>(&palette), movie.Palette, sizeof(palette)); // +0x204
		Set_Palette(palette); // 0x4A4780
		movie.PaletteChanged = false;
	}
	if (movie.Subtitles != nullptr) { // +0x000
		movie.Subtitles->Update(VQA::GetPlayTime(movie.Handle)); // 0x7C3990, 0x6C9C60
	}
	if (movie.OnFrame != nullptr) { // +0x548
		movie.OnFrame();
	}
	movie.CurrentFrame = frame + 1; // +0x504
}

} // namespace

// gamemd 0x759940 VQAClass::Play(int, bool)
int VQAClass::Play(int end, bool cannotSkip)
{
	bool escaped = false;
	bool sleeping = false;
	if (end < 0 || end >= FrameCount) { // +0x508
		end = FrameCount - 1;
	}
	VQA::SetStop(Handle, end); // +0x200; 0x7C3690
	if (PixelFormat != -1) { // +0x510
		int blockWidth;
		int blockHeight;
		int colorMode;
		VQA::GetBlockInfo(Handle, &blockWidth, &blockHeight, &colorMode); // 0x7C3710
		if (colorMode == 1) {
			VQA::BuildColorTable(PixelFormat); // 0x748220
			if (Option(11)) { // 0x75A810
				VQA::SetDrawers(Handle, &VQA::DrawBlocks4x4TableInterlaced, &VQA::DrawRuns4x4TableInterlaced); // 0x7C3230
			} else {
				VQA::SetDrawers(Handle, &VQA::DrawBlocks4x4Table, &VQA::DrawRuns4x4Table);
			}
		} else if (colorMode == 4) {
			VQA::BuildColorTable(PixelFormat);
			if (Option(11)) {
				VQA::SetDrawers(Handle, &VQA::DrawWords4x4Interlaced, &VQA::DrawCodes4x4Interlaced);
			}
		}
	}
	int result = 0;
	for (;;) {
		// Frames are drawn while VQA::Play answers a frame (0 or more) or
		// one of -1, -9, -10 and -11 (nothing this time).
		if (result < 0 && result != -10 && result != -9 && result != -11 && result != -1) {
			return escaped ? 1 : 0;
		}
		if (escaped) {
			return 1;
		}
		++MessagePumpCount; // 0xAA0430
		Platform::Message message{};
		if (Peek_Message(&message, nullptr, 0, 0, 0) != 0 && Get_Message(&message, nullptr, 0, 0) != 0) { // 0x53E770, 0x53E730
			Platform_TranslateMessage(&message); // 0x7E14BC
			Platform_DispatchMessage(&message);  // 0x7E14C0
		}
		if (sleeping) {
			if (!DSurface::IsFocused) { // 0xA8ED80
				Platform::Sleep_For(33); // 0x7E11F0
				continue;
			}
			// Logged "Movie is awake" (0x4068E0, dropped).
			sleeping = false;
			Paused = false; // +0x550
		}
		if (DSurface::IsFocused && !Paused) {
			result = VQA::Play(Handle, 1, 0); // 0x7C2D00
			if (result >= 0) {
				AfterFrame(*this, result);
			}
		} else if (!sleeping) {
			sleeping = true;
			if (IsOpen && !Paused) { // +0x514
				VQA::Play(Handle, 2, 0);
			}
			Paused = true;
			// Logged "Movie is sleeping" (0x4068E0, dropped).
		}
		if (!cannotSkip) {
			InputManagerClass & input = *InputManagerClass::Instance; // 0x87F770
			if (input.Check() != 0 && input.Get() == 0x81B) { // 0x54F000, 0x54F050: Escape released
				escaped = true;
			}
		}
	}
}

// gamemd 0x759C30 VQAClass::AdvanceFrame(char *)
bool VQAClass::AdvanceFrame(char * done)
{
	*done = 0;
	if (!AdvanceStarted) { // +0x551
		VQA::SetStop(Handle, FrameCount); // 0x7C3690
		if (PixelFormat != -1) {
			int blockWidth;
			int blockHeight;
			int colorMode;
			VQA::GetBlockInfo(Handle, &blockWidth, &blockHeight, &colorMode); // 0x7C3710
			if (colorMode == 1 || colorMode == 4) {
				VQA::BuildColorTable(PixelFormat); // 0x748220
				if (colorMode == 1) {
					VQA::SetDrawers(Handle, &VQA::DrawBlocks4x4Table, &VQA::DrawRuns4x4Table); // 0x7C3230
				}
			}
		}
		// Logged "VQAClass::Advance_Frame - Read..." (0x4068E0, dropped).
		AdvanceStarted = true;
	}
	bool pause = false;
	if (Paused && (Unsorted::RecordingFlag & 2) == 0 && Game::SpecialDialog == 0) { // 0xA8D5F8, 0xA8EDA0
		if (!DSurface::IsFocused) { // 0xA8ED80
			pause = true;
		} else {
			Paused = false;
			// Logged "VQAClass::Advance_Frame - Unpaused" (dropped).
		}
	}
	if (!pause && DSurface::IsFocused && !Paused) {
		int const result = VQA::Play(Handle, 1, 0); // 0x7C2D00
		if (result >= 0) {
			AfterFrame(*this, result);
			return true;
		}
		// -1, -10 and -11 are "not this time"; any other answer (-9
		// included) ends the movie.
		*done = (result == -1 || result == -10 || result == -11) ? 0 : 1;
		return false;
	}
	// Quirk kept: PausedOnce is never cleared, so only the first loss of
	// focus pauses the library and sets Paused.
	if (!PausedOnce) { // 0xB45BA4
		if (IsOpen && !Paused) { // +0x514
			VQA::Play(Handle, 2, 0);
		}
		Paused = true;
		PausedOnce = true;
		// Logged "VQAClass::Advance_Frame - Paused" (dropped).
	}
	return false;
}

// gamemd 0x759E10 VQAClass::Pause() (?)
void VQAClass::Pause()
{
	if (IsOpen && !Paused) {
		VQA::Play(Handle, 2, 0); // 0x7C2D00
	}
	Paused = true; // +0x550
}

// gamemd 0x759E50 VQAClass::Unpause() (?)
void VQAClass::Unpause()
{
	Paused = false;
}

// gamemd 0x759E60 VQAClass::Close() (?)
void VQAClass::Close()
{
	if (IsOpen) {
		VQA::Close(Handle); // 0x7C2C60
	}
}

// gamemd 0x759E80 VQAClass::Reset() (?)
void VQAClass::Reset()
{
	VQA::Reset(Handle); // 0x7C35C0
	if (Subtitles != nullptr) {
		Subtitles->Rewind(); // 0x6C9D20
	}
}

// gamemd 0x759EA0 VQAClass::GetColorMode() (?)
int VQAClass::GetColorMode() const
{
	return ColorMode; // +0x50C
}

// gamemd 0x759EB0 VQAClass::SetDrawBuffer(void *, int, int, int, int) (?)
bool VQAClass::SetDrawBuffer(void * buffer, int width, int height, int x, int y)
{
	if (width == -1) {
		width = DrawWidth; // +0x520
	} else {
		DrawWidth = width;
	}
	if (height == -1) {
		height = DrawHeight; // +0x524
	} else {
		DrawHeight = height;
	}
	if (x == -1) {
		x = 0;
	}
	if (y == -1) {
		y = 0;
	}
	return VQA::SetDrawBuffer(Handle, buffer, static_cast<unsigned>(width), static_cast<unsigned>(height), x, y) == -1; // 0x7C3270
}

// gamemd 0x759F20 VQAClass::SetPixelFormat(int) (?)
void VQAClass::SetPixelFormat(int format)
{
	PixelFormat = format; // +0x510
}

// gamemd 0x759F30 VQAClass::TranslateColors(unsigned short *, unsigned) (?)
void VQAClass::TranslateColors(unsigned short * pixels, unsigned bytes)
{
	if (PixelFormat != -1) {
		VQA::TranslateColors(pixels, static_cast<int>(bytes >> 1)); // 0x748380
	}
	SavedFrame = CurrentFrame; // +0x54C, +0x504
}

// gamemd 0x759F70 VQAClass::GetWidth() (?)
int VQAClass::GetWidth() const
{
	return Width; // +0x518
}

// gamemd 0x759F80 VQAClass::GetHeight() (?)
int VQAClass::GetHeight() const
{
	return Height; // +0x51C
}

namespace {

// Commands 4 .. 9 of both stream handlers (the archive one differs only in
// command 3); `file` is the movie's CCFileClass.
int StreamCommand(VQAClass & movie, int command, void * buffer, int size)
{
	FileClass & file = movie.File;
	switch (command) {
	case 1:
	case 2:
		return 0;
	case 4:
		file.Close(); // slot 13
		movie.FileOpen = false;
		return 0;
	case 5:
		return file.ReadBytes(buffer, size) != size ? 1 : 0; // slot 9
	case 6:
		return 1;
	case 7:
		// The seek mode comes in `buffer`, the place in `size`. Quirk: a
		// seek that lands at 0 counts as a failure.
		return file.Seek(size, static_cast<FileSeekMode>(reinterpret_cast<std::uintptr_t>(buffer))) == 0 ? 1 : 0; // slot 10
	case 8: {
		// The byte before `size` (from `buffer`'s mode) is read to see
		// that the file is that long; for a place at 0 or before, the
		// byte there is read and the seek taken back.
		auto const mode = static_cast<FileSeekMode>(reinterpret_cast<std::uintptr_t>(buffer));
		unsigned char probe = 0;
		if (size > 0) {
			if (file.Seek(size - 1, mode) == 0) {
				return 1;
			}
			return file.ReadBytes(&probe, 1) != 1 ? 1 : 0;
		}
		if (file.Seek(size, mode) == 0) {
			return 1;
		}
		if (file.ReadBytes(&probe, 1) != 1) {
			return 1;
		}
		return file.Seek(-1, FileSeekMode::Current) == 0 ? 1 : 0;
	}
	case 9:
		*static_cast<int *>(buffer) = file.GetFileSize(); // slot 11
		return 0;
	default:
		return 1;
	}
}

} // namespace

// gamemd 0x759FB0 VQAClass::FileHandler(int, void *, int) (?)
int VQAClass::FileHandler(int command, void * buffer, int size)
{
	if (command == 3) {
		FileOpen = File.OpenEx(static_cast<char const *>(buffer), FileAccessMode::Read); // slot 8
		return FileOpen ? 0 : 1;
	}
	return StreamCommand(*this, command, buffer, size);
}

// gamemd 0x75A120 VQAClass::MixHandler(int, void *, int) (?)
int VQAClass::MixHandler(int command, void * buffer, int size)
{
	if (command == 3) {
		MixFileClass * mixfile = nullptr;
		int offset = 0;
		if (!MixFileClass::Offset(Name, nullptr, &mixfile, &offset, nullptr)) { // 0x5B4430
			return 1;
		}
		FileOpen = File.OpenEx(mixfile->FileName, FileAccessMode::Read); // +0x0C; slot 8
		// The seek follows even when the archive did not open.
		return File.Seek(offset, FileSeekMode::Current) == 0 ? 1 : 0; // slot 10
	}
	return StreamCommand(*this, command, buffer, size);
}

int VQAClass::FileStream(VQAHandle * handle, int command, void * buffer, int size)
{
	return static_cast<VQAClass *>(handle->Config.UserData)->FileHandler(command, buffer, size); // +0xAC
}

int VQAClass::MixStream(VQAHandle * handle, int command, void * buffer, int size)
{
	return static_cast<VQAClass *>(handle->Config.UserData)->MixHandler(command, buffer, size); // +0xAC
}

// gamemd 0x75A2F0 VQAClass::Memory(VQAHandle *, int, void *, int) (?)
void * VQAClass::Memory(VQAHandle * handle, int command, void * block, int size)
{
	(void)handle;
	switch (command) {
	case 2:
		return std::malloc(static_cast<std::size_t>(size)); // 0x7C9430
	case 3:
		std::free(block); // 0x7C93E8
		return nullptr;
	case 4:
	case 5:
		return block;
	case 6:
		*static_cast<int *>(block) = -1;
		return nullptr;
	default:
		return nullptr;
	}
}

void * VQAClass::Event(VQAHandle * handle, int command, void * data, int size)
{
	VQAClass * const movie = static_cast<VQAClass *>(handle->Config.UserData); // +0xAC
	switch (command) {
	case 2: {
		// A new palette. Quirk: only its first 256 bytes are scaled from
		// six bits to eight; all 0x300 are kept.
		auto * const palette = static_cast<unsigned char *>(data);
		for (int i = 0; i < 0x100; ++i) {
			palette[i] = static_cast<unsigned char>(palette[i] << 2);
		}
		std::memcpy(movie->Palette, palette, sizeof(movie->Palette)); // +0x204
		movie->PaletteChanged = true; // +0x528
		return nullptr;
	}
	case 3:
		if (movie->PixelFormat != -1) { // +0x510
			VQA::TranslateColors(static_cast<unsigned short *>(data), static_cast<int>(static_cast<unsigned>(size) >> 1)); // 0x748380
		}
		movie->SavedFrame = movie->CurrentFrame; // +0x54C, +0x504
		return nullptr;
	case 6:
		return movie->Lock(); // +0x540
	case 7:
		movie->Unlock(); // +0x544
		return nullptr;
	default:
		return nullptr;
	}
}

// gamemd 0x75A790 VQAClass::ClearOptions() (?)
void VQAClass::ClearOptions()
{
	for (int option = 0; option < 18; ++option) {
		Options[option >> 3] &= static_cast<unsigned char>(~(1u << (option & 7)));
	}
	Options[0] |= 0x40;
}

// gamemd 0x75A7D0 VQAClass::SetOption(int) (?)
void VQAClass::SetOption(int option)
{
	Options[option >> 3] |= static_cast<unsigned char>(1u << (option & 7));
}

// gamemd 0x75A7F0 VQAClass::ClearOption(int) (?)
void VQAClass::ClearOption(int option)
{
	Options[option >> 3] &= static_cast<unsigned char>(~(1u << (option & 7)));
}

// gamemd 0x75A810 VQAClass::Option(int) (?)
bool VQAClass::Option(int option)
{
	return (Options[option >> 3] & (1u << (option & 7))) != 0;
}

// gamemd 0x759200 VQAClass::PumpMessage() (?)
bool VQAClass::PumpMessage()
{
	++MessagePumpCount; // 0xAA0430
	Platform::Message message{}; // 0x1C bytes on the stack
	if (Peek_Message(&message, nullptr, 0, 0, 0) == 0) { // 0x53E770; PM_NOREMOVE
		return true;
	}
	if (Get_Message(&message, nullptr, 0, 0) == 0) { // 0x53E730
		return false;
	}
	Platform_TranslateMessage(&message); // 0x7E14BC
	Platform_DispatchMessage(&message);  // 0x7E14C0
	return true;
}

// gamemd 0x759670 VQAClass::BufferHandler(int, void *, int) (?)
int VQAClass::BufferHandler(int command, void * buffer, int size)
{
	switch (command) { // the table at 0x75973C
	case 1:
	case 2:
	case 3:
	case 4:
		return 0;
	case 5: {
		unsigned const count = static_cast<unsigned>(size);
		if (StreamRead + count > StreamSize) { // +0x538, +0x530; unsigned (ja)
			return 1;
		}
		std::memcpy(buffer, StreamBuffer + StreamRead, count); // +0x53C; rep movsd, rep movsb
		StreamRead += count;
		return 0;
	}
	case 7:
		switch (static_cast<int>(reinterpret_cast<std::intptr_t>(buffer))) {
		case 0:
			StreamRead = static_cast<unsigned>(size);
			return 0;
		case 1:
			StreamRead += static_cast<unsigned>(size);
			return 0;
		case 2:
			StreamRead = StreamSize - static_cast<unsigned>(size) - 1;
			return 0;
		default:
			return 1;
		}
	default: // 6 and anything outside 1 .. 7
		return 1;
	}
}

// gamemd 0x759790 VQAClass::ApplyPalette() (?)
void VQAClass::ApplyPalette()
{
	Set_Palette(*reinterpret_cast<BytePalette const *>(Palette)); // +0x204; 0x4A4780
}

// gamemd 0x759810 VQAClass::GetVersion() const (?)
int VQAClass::GetVersion() const
{
	if (Handle == nullptr) { // +0x200
		return -1;
	}
	return Handle->Version; // +0x00, zero-extended
}

// gamemd 0x759F90 VQAClass::LockBuffer() (?)
void * VQAClass::LockBuffer()
{
	return Lock(); // +0x540
}

// gamemd 0x759FA0 VQAClass::UnlockBuffer() (?)
void VQAClass::UnlockBuffer()
{
	Unlock(); // +0x544
}

// gamemd 0x75A2D0 VQAClass::BufferStream(VQAHandle *, int, void *, int) (?)
int VQAClass::BufferStream(VQAHandle * handle, int command, void * buffer, int size)
{
	return static_cast<VQAClass *>(handle->Config.UserData)->BufferHandler(command, buffer, size); // +0xAC; 0x759670
}

// gamemd 0x75A830 VQAClass::ToggleOption(int) (?)
bool VQAClass::ToggleOption(int option)
{
	unsigned char const bit = static_cast<unsigned char>(1u << (option & 7));
	if ((Options[option >> 3] & bit) != 0) { // 0xB45BA8
		Options[option >> 3] = static_cast<unsigned char>(Options[option >> 3] & ~bit);
		return false;
	}
	Options[option >> 3] = static_cast<unsigned char>(Options[option >> 3] | bit);
	return true;
}
