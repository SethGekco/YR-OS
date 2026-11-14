// The input recorder (wave 15a): the message queue's reader and the
// recorder's start, stop and window table, over a real stream buffer and
// real files in the temporary directory.
// VERIFIES 0x53E770
// VERIFIES 0x408EE0
// VERIFIES 0x409030
// VERIFIES 0x53E3C0
// VERIFIES 0x53E420
// VERIFIES 0x53E4F0
// VERIFIES 0x53E550
// VERIFIES 0x53E6B0
// VERIFIES 0x53E720
//
// Expected values by hand from the disassembly: the records' words (a
// cursor record is frame, pump count, 1, x, y; a message record frame,
// pump count, 0, the window's index and the MSG's other six words), the
// pieces the buffer's cursors copy, and the answers.
#include "w15a_peek.h"

#include "audio/audiobuffer.h"
#include "game/game.h"
#include "game/globals.h"
#include "platform/com.h"
#include "platform/wintimer.h"
#include "ui/inputmanagerclass.h"
#include "ui/sessionipb.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void * Handle(std::uintptr_t value)
{
	return reinterpret_cast<void *>(value);
}

struct TestMouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void SetCoords(Point2D coords) override
	{
		++Moves;
		WWMouseClass::SetCoords(coords);
	}
	int Moves = 0;
};

std::string TempPath(char const * name)
{
	return (std::filesystem::temp_directory_path() / name).string();
}

// The file's bytes as 32-bit words.
std::vector<std::int32_t> FileWords(std::string const & path)
{
	std::vector<std::int32_t> words;
	std::FILE * const file = std::fopen(path.c_str(), "rb");
	if (file == nullptr) {
		return words;
	}
	std::int32_t word = 0;
	while (std::fread(&word, 4, 1, file) == 1) {
		words.push_back(word);
	}
	std::fclose(file);
	return words;
}

void WriteWords(std::string const & path, std::vector<std::int32_t> const & words)
{
	std::FILE * const file = std::fopen(path.c_str(), "wb");
	std::fwrite(words.data(), 4, words.size(), file);
	std::fclose(file);
}

// --- 0x408EE0 and 0x409030 --------------------------------------------------
void TestCopyBytes()
{
	AudioBufferTag * const buffer = AudioBufferTag::Create();
	buffer->AddItems(1, 8, 0);
	buffer->AddItems(1, 4, 0); // the ring: 4 bytes, then 8
	AudioBufferItemTag * const b = static_cast<AudioBufferItemTag *>(buffer->Items.Next);
	AudioBufferItemTag * const a = static_cast<AudioBufferItemTag *>(b->Next);
	AudioBufferCursorTag * const in = buffer->Open(0);
	AudioBufferCursorTag * const out = buffer->Open(1);

	char const source[] = "0123456789";
	Check("CopyBytes: cursor 0 copies in, a piece at a time", in->CopyBytes(const_cast<char *>(source), 10) == 10
		&& std::memcmp(b->Data, "0123", 4) == 0 && std::memcmp(a->Data, "456789", 6) == 0);
	Check("CopyBytes: committed", in->Left() == 2 && out->Left() == 10);
	Check("CopyBytes: room for 2 only", in->CopyBytes(const_cast<char *>(source), 10) == 2
		&& std::memcmp(a->Data + 6, "01", 2) == 0);
	Check("CopyBytes: a full buffer copies nothing", in->CopyBytes(const_cast<char *>(source), 10) == 0);
	char taken[12] = {};
	Check("CopyBytes: cursor 1 copies out", out->CopyBytes(taken, 5) == 5 && std::memcmp(taken, "01234", 5) == 0
		&& out->Left() == 7 && in->Left() == 5);
	Check("CopyBytes: nothing asked for", out->CopyBytes(taken, 0) == 0 && out->Left() == 7);
	Check("CopyBytes: no more than there is", out->CopyBytes(taken, 12) == 7
		&& std::memcmp(taken, "5678901", 7) == 0 && out->Left() == 0);

	// TransferFile: cursor 0 reads with fread, cursor 1 writes with fwrite.
	// Cursor 0 has all 12 bytes of room again and stands at the start of
	// the 4-byte piece.
	std::string const path = TempPath("w15a_transferfile.bin");
	WriteWords(path, {0x64636261, 0x68676665}); // "abcdefgh"
	std::FILE * const file = std::fopen(path.c_str(), "rb");
	int moved = -1;
	Check("TransferFile: all that was asked for, 4 then 1", in->TransferFile(file, 5, &moved) == 1 && moved == 5
		&& in->Left() == 7 && out->Left() == 5);
	Check("TransferFile: nothing asked for", in->TransferFile(file, 0, &moved) == 1 && moved == 0 && in->Left() == 7);
	std::memset(taken, 0, sizeof taken);
	Check("TransferFile: the bytes are the file's", out->CopyBytes(taken, 5) == 5 && std::memcmp(taken, "abcde", 5) == 0);
	// 3 bytes are left in the file: the read of 5 gives 3, the next one 0
	// (2), with the 3 counted.
	Check("TransferFile: the end of the file", in->TransferFile(file, 5, &moved) == 2 && moved == 3
		&& out->Left() == 3);
	std::fclose(file);
	std::string const outPath = TempPath("w15a_transferfile_out.bin");
	std::FILE * const written = std::fopen(outPath.c_str(), "wb");
	Check("TransferFile: cursor 1 writes, no count asked for", out->TransferFile(written, 3, nullptr) == 1
		&& out->Left() == 0);
	std::fclose(written);
	std::FILE * const check = std::fopen(outPath.c_str(), "rb");
	char back[4] = {};
	std::size_t const got = std::fread(back, 1, 4, check);
	std::fclose(check);
	Check("TransferFile: the file got the bytes", got == 3 && std::memcmp(back, "fgh", 3) == 0);
	std::remove(path.c_str());
	std::remove(outPath.c_str());
	buffer->Destroy();
}

// --- the recorder's state ---------------------------------------------------
void * windows[4] = {};

// A buffer of `size` bytes and the recorder set up on it (as 0x53DE00 does;
// four window slots).
struct Recorder
{
	explicit Recorder(int size)
	{
		buffer = AudioBufferTag::Create();
		buffer->AddItems(1, size, 0);
		SessionIpb::Buffer = buffer;
		SessionIpb::WriteCursor = buffer->Open(0);
		SessionIpb::ReadCursor = buffer->Open(1);
		SessionIpb::Active = 1;
		for (void *& slot : windows) {
			slot = nullptr;
		}
		SessionIpb::Windows = windows;
		SessionIpb::WindowCount = 4;
		SessionIpb::RegisteredCount = 0;
		SessionIpb::LastWindow = nullptr;
		SessionIpb::LastWindowIndex = 0;
		SessionIpb::LastCursorX = 0;
		SessionIpb::LastCursorY = 0;
		SessionIpb::RecordPending = 0;
		SessionIpb::EndOfFile = 0;
		KeyStateMode = 0;
	}
	~Recorder()
	{
		if (SessionIpb::File != nullptr) {
			std::fclose(SessionIpb::File);
			SessionIpb::File = nullptr;
		}
		SessionIpb::Active = 0;
		SessionIpb::Buffer = nullptr;
		SessionIpb::WriteCursor = nullptr;
		SessionIpb::ReadCursor = nullptr;
		SessionIpb::Windows = nullptr;
		SessionIpb::WindowCount = 0;
		KeyStateMode = 0;
		buffer->Destroy();
	}
	AudioBufferTag * buffer = nullptr;
};

void TestWindows()
{
	Recorder recorder(64);
	SessionIpb::Active = 0;
	SessionIpb::RegisterHwnd(Handle(0xA));
	Check("register: nothing while not set up", windows[0] == nullptr && SessionIpb::RegisteredCount == 0);
	SessionIpb::Active = 1;
	SessionIpb::RegisterHwnd(nullptr);
	Check("register: nothing for null", windows[0] == nullptr && SessionIpb::RegisteredCount == 0);
	SessionIpb::RegisterHwnd(Handle(0xA));
	SessionIpb::RegisterHwnd(Handle(0xA));
	SessionIpb::RegisterHwnd(Handle(0xB));
	SessionIpb::RegisterHwnd(Handle(0xC));
	Check("register: the first free slots, once each", windows[0] == Handle(0xA) && windows[1] == Handle(0xB)
		&& windows[2] == Handle(0xC) && SessionIpb::RegisteredCount == 3);
	SessionIpb::RegisterHwnd(Handle(0xD));
	Check("register: the last slot is never looked at (quirk)", windows[3] == nullptr && SessionIpb::RegisteredCount == 3);
	SessionIpb::UnregisterHwnd(Handle(0xB));
	Check("unregister: the slot freed", windows[1] == nullptr && SessionIpb::RegisteredCount == 2);
	SessionIpb::RegisterHwnd(Handle(0xD));
	Check("register: into the freed slot", windows[1] == Handle(0xD) && SessionIpb::RegisteredCount == 3);
	SessionIpb::UnregisterHwnd(Handle(0xE));
	Check("unregister: a window not there, nothing", SessionIpb::RegisteredCount == 3);
	windows[3] = Handle(0xF);
	SessionIpb::UnregisterHwnd(Handle(0xF));
	Check("unregister: not in the last slot either (quirk)", windows[3] == Handle(0xF) && SessionIpb::RegisteredCount == 3);
	SessionIpb::Active = 0;
	SessionIpb::UnregisterHwnd(Handle(0xA));
	Check("unregister: nothing while not set up", windows[0] == Handle(0xA));
}

// The queue the reader's PeekMessageA serves: a peek copies the first
// message, a removing read takes it; every call is kept.
struct Asked
{
	void * Window;
	unsigned First;
	unsigned Last;
	unsigned Remove;
};
std::deque<Platform::Message> queue;
std::vector<Asked> asked;

int Serve(Platform::Message * message, void * window, unsigned first, unsigned last, unsigned remove)
{
	asked.push_back(Asked{window, first, last, remove});
	if (queue.empty()) {
		return 0;
	}
	*message = queue.front();
	if ((remove & 1) != 0) {
		queue.pop_front();
	}
	return 1;
}

Platform::Message Make(void * window, unsigned id, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	Platform::Message message;
	message.Window = window;
	message.Id = id;
	message.WParam = wParam;
	message.LParam = lParam;
	message.Time = 900;
	message.X = 300;
	message.Y = 200;
	return message;
}

void TestNotRecording()
{
	W15aPeek::Queue served(Serve);
	queue = {Make(Handle(0x77), 0x200)};
	asked.clear();
	Platform::Message message;
	Check("off: PeekMessageA's answer as it stands", Peek_Message(&message, Handle(0x44), 5, 9, 0) == 1
		&& message.Id == 0x200 && asked.size() == 1 && asked[0].Window == Handle(0x44) && asked[0].First == 5
		&& asked[0].Last == 9 && asked[0].Remove == 0 && queue.size() == 1);
	Check("off: the mode", SessionIpb::Get_Mode() == 0);
}

void TestRecording()
{
	Recorder recorder(256);
	W15aPeek::Queue served(Serve);
	std::string const path = TempPath("w15a_record.bin");
	SessionIpb::Active = 0;
	Check("record: not while not set up", !SessionIpb::Start_Recording(path.c_str()) && KeyStateMode == 0);
	SessionIpb::Active = 1;
	std::FILE * const busy = std::tmpfile();
	SessionIpb::File = busy;
	Check("record: not while a file is open", !SessionIpb::Start_Recording(path.c_str()) && KeyStateMode == 0);
	SessionIpb::File = nullptr;
	std::fclose(busy);
	Check("record: started", SessionIpb::Start_Recording(path.c_str()) && KeyStateMode == 1
		&& SessionIpb::File != nullptr && SessionIpb::Get_Mode() == 1);
	SessionIpb::RegisterHwnd(Handle(0xA));
	SessionIpb::RegisterHwnd(Handle(0xB));

	// The cursor moved: made relative to the confining rectangle and
	// recorded; then a message of window B (index 1) recorded and answered.
	TestMouse mouse;
	mouse.ConfiningRect = RectangleStruct{100, 50, 640, 480};
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	Platform::Cursor_ScreenPosition = Point2D{130, 70};
	Unsorted::CurrentFrame = 42;
	MessagePumpCount = 7;
	queue = {Make(Handle(0xB), 0x201, 1, 0x140028)};
	asked.clear();
	Platform::Message message;
	Check("record: the message answered", Peek_Message(&message, nullptr, 0, 0, 1) == 1 && message.Id == 0x201
		&& message.Window == Handle(0xB) && queue.empty() && asked.size() == 1 && asked[0].Remove == 1);
	Check("record: the cursor made relative, the mouse put there", SessionIpb::CursorX == 30 && SessionIpb::CursorY == 20
		&& SessionIpb::LastCursorX == 30 && SessionIpb::LastCursorY == 20 && mouse.Moves == 1 && mouse.XY1.X == 30
		&& mouse.XY1.Y == 20);
	Check("record: 20 + 40 bytes in the buffer", SessionIpb::ReadCursor->Left() == 60);
	Check("record: the window looked up kept", SessionIpb::LastWindow == Handle(0xB) && SessionIpb::LastWindowIndex == 1);

	// The cursor still: no cursor record. A message of a window not
	// registered is taken off the queue (peek, then remove) and never
	// answered; the next, of window A, is recorded and answered (peeked).
	Unsorted::CurrentFrame = 43;
	queue = {Make(Handle(0x99), 0x100), Make(Handle(0xA), 0x202, 2, 3)};
	asked.clear();
	Check("record: the other window's message dropped (quirk)", Peek_Message(&message, Handle(0x44), 1, 2, 0) == 1
		&& message.Id == 0x202 && asked.size() == 3 && asked[0].Remove == 0 && asked[1].Remove == 1
		&& asked[1].Window == Handle(0x44) && asked[1].First == 1 && asked[1].Last == 2 && asked[2].Remove == 0
		&& queue.size() == 1);
	Check("record: 40 bytes more, no cursor", SessionIpb::ReadCursor->Left() == 100 && mouse.Moves == 1);
	// Nothing waiting: 0, nothing recorded.
	queue.clear();
	Check("record: no message", Peek_Message(&message, nullptr, 0, 0, 1) == 0 && SessionIpb::ReadCursor->Left() == 100);

	// The flush writes what is recorded and flushes the file.
	Game::StreamerThreadFlush();
	std::vector<std::int32_t> const expected = {
		42, 7, 1, 30, 20,
		42, 7, 0, 1, 0x201, 1, 0x140028, 900, 300, 200,
		43, 7, 0, 0, 0x202, 2, 3, 900, 300, 200,
	};
	Check("flush: the records in the file", FileWords(path) == expected && SessionIpb::ReadCursor->Left() == 0);
	// Not while not set up.
	SessionIpb::Active = 0;
	Game::StreamerThreadFlush();
	SessionIpb::Active = 1;

	// One more record; Stop flushes it, ends the recording and closes the
	// file.
	queue = {Make(Handle(0xA), 0x203)};
	Unsorted::CurrentFrame = 44;
	MessagePumpCount = 8;
	Peek_Message(&message, nullptr, 0, 0, 1);
	SessionIpb::Stop();
	std::vector<std::int32_t> more = expected;
	for (std::int32_t const word : {44, 8, 0, 0, 0x203, 0, 0, 900, 300, 200}) {
		more.push_back(word);
	}
	Check("stop: flushed, off, closed", FileWords(path) == more && KeyStateMode == 0 && SessionIpb::File == nullptr);

	// Without a mouse the cursor is not recorded.
	Check("record: started again", SessionIpb::Start_Recording(path.c_str()));
	WWMouseClass::Instance = nullptr;
	Platform::Cursor_ScreenPosition = Point2D{500, 400};
	queue.clear();
	Peek_Message(&message, nullptr, 0, 0, 1);
	Check("record: no mouse, no cursor record", SessionIpb::ReadCursor->Left() == 0);
	SessionIpb::Stop();
	WWMouseClass::Instance = savedMouse;
	Platform::Cursor_ScreenPosition = Point2D{};
	std::remove(path.c_str());
}

void TestPlayback()
{
	Recorder recorder(256);
	W15aPeek::Queue served(Serve);
	SessionIpb::RegisterHwnd(Handle(0xA));
	SessionIpb::RegisterHwnd(Handle(0xB));
	std::string const path = TempPath("w15a_playback.bin");
	WriteWords(path, {
		5, 3, 1, 11, 12,                                  // the cursor at pump 3
		6, 3, 0, 1, 0x201, 1, 0x140028, 77, 40, 20,       // window B's message at pump 3
		7, 5, 0, 3, 0x100, 0x41, 0, 78, 0, 0,             // slot 3, no window: dropped
		8, 5, 0, 0, 0x101, 0x42, 9, 79, 1, 2,             // window A's message at pump 5
	});
	TestMouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	Check("playback: started, the buffer filled, the file at its end", SessionIpb::Start_Playback(path.c_str())
		&& KeyStateMode == 2 && SessionIpb::Get_Mode() == 2 && SessionIpb::EndOfFile == 1
		&& SessionIpb::ReadCursor->Left() == 140);

	// Pump 2: the waiting messages taken off the queue (the paint
	// dispatched, the move dropped); the first record is for pump 3: 0.
	MessagePumpCount = 2;
	Platform_DispatchedMessages().clear();
	queue = {Make(Handle(0xA), 0xF), Make(Handle(0xA), 0x200)};
	asked.clear();
	Platform::Message message;
	Check("playback: not yet", Peek_Message(&message, Handle(0x44), 1, 2, 1) == 0 && queue.empty()
		&& asked.size() == 3 && asked[0].Window == nullptr && asked[0].First == 0 && asked[0].Last == 0
		&& asked[0].Remove == 1);
	Check("playback: the paint dispatched", Platform_DispatchedMessages().size() == 1
		&& Platform_DispatchedMessages()[0].Id == 0xF);
	Check("playback: the header read and kept", SessionIpb::RecordPending == 1 && SessionIpb::NextRecord.Frame == 5
		&& SessionIpb::NextRecord.PumpCount == 3 && SessionIpb::NextRecord.Kind == 1
		&& SessionIpb::ReadCursor->Left() == 128);

	// Pump 3: the cursor moved, then window B's message answered.
	MessagePumpCount = 3;
	message = Platform::Message{};
	Check("playback: window B's message", Peek_Message(&message, nullptr, 0, 0, 1) == 1 && message.Window == Handle(0xB)
		&& message.Id == 0x201 && message.WParam == 1 && message.LParam == 0x140028 && message.Time == 77
		&& message.X == 40 && message.Y == 20);
	Check("playback: the cursor put", SessionIpb::CursorX == 11 && SessionIpb::CursorY == 12 && mouse.Moves == 1
		&& mouse.XY1.X == 11 && mouse.XY1.Y == 12);
	Check("playback: the next one is for pump 5", Peek_Message(&message, nullptr, 0, 0, 1) == 0
		&& SessionIpb::RecordPending == 1 && SessionIpb::NextRecord.PumpCount == 5);

	// Pump 5: the record of slot 3 (no window) dropped, window A's answered.
	MessagePumpCount = 5;
	Check("playback: window A's message", Peek_Message(&message, nullptr, 0, 0, 1) == 1 && message.Window == Handle(0xA)
		&& message.Id == 0x101 && message.WParam == 0x42 && message.LParam == 9 && message.X == 1 && message.Y == 2);
	// Nothing left and the file at its end: the playback stops and the
	// queue is read as usual (the message waiting was taken off it before,
	// as during the playback).
	queue = {Make(Handle(0x77), 0x300)};
	asked.clear();
	Check("playback: over, then the queue", Peek_Message(&message, Handle(0x44), 6, 7, 0) == 0 && queue.empty()
		&& KeyStateMode == 0 && SessionIpb::File == nullptr && asked.size() == 3 && asked[2].Window == Handle(0x44)
		&& asked[2].First == 6 && asked[2].Last == 7 && asked[2].Remove == 0);

	// Escape pressed stops a playback at once.
	Check("playback: again", SessionIpb::Start_Playback(path.c_str()) && KeyStateMode == 2);
	queue = {Make(Handle(0xA), 0x100, 0x1B), Make(Handle(0xA), 0x400)};
	Check("playback: Escape stops it", Peek_Message(&message, nullptr, 0, 0, 1) == 1 && message.Id == 0x400
		&& KeyStateMode == 0 && SessionIpb::File == nullptr);
	// Another key does not.
	Check("playback: once more", SessionIpb::Start_Playback(path.c_str()));
	MessagePumpCount = 0;
	queue = {Make(Handle(0xA), 0x100, 0x1C)};
	Check("playback: another key dropped", Peek_Message(&message, nullptr, 0, 0, 1) == 0 && KeyStateMode == 2
		&& queue.empty());
	SessionIpb::Stop();
	Check("playback: stopped", SessionIpb::File == nullptr && KeyStateMode == 0);

	WWMouseClass::Instance = savedMouse;
	std::remove(path.c_str());
}

void TestPlaybackShortFile()
{
	// A file bigger than the buffer's room: the buffer filled, not at the
	// end of the file.
	Recorder recorder(16);
	std::string const path = TempPath("w15a_playback_long.bin");
	WriteWords(path, {1, 2, 3, 4, 5, 6, 7, 8});
	Check("playback: the room filled, more to come", SessionIpb::Start_Playback(path.c_str())
		&& SessionIpb::EndOfFile == 0 && SessionIpb::ReadCursor->Left() == 16);
	Check("playback: not over a file already open", !SessionIpb::Start_Playback(path.c_str()));
	SessionIpb::Stop();
	Check("playback: a file that is not there", !SessionIpb::Start_Playback(TempPath("w15a_not_there.bin").c_str())
		&& KeyStateMode == 0 && SessionIpb::EndOfFile == 0);
	std::remove(path.c_str());
}

} // namespace

int main()
{
	TestCopyBytes();
	TestWindows();
	TestNotRecording();
	TestRecording();
	TestPlayback();
	TestPlaybackShortFile();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
