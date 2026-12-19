// The lobby's message box and the map preview download (wave 22a, lobby
// pass). Named by behavior (lobby/lobby.h).

#include "platform/systemcall.h"
#include "lobby/lobby.h"

#include "file/rawfileclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/modemlobby.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/bufferstraw.h"
#include "runtime/fixes.h"
#include "runtime/lzopipe.h"
#include "scenario/previewclass.h"
#include "session/globalpackettype.h"
#include "session/sendfile.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "text/convert.h"
#include "ui/dialogshims.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "wol/lists.h"
#include "wol/waitdialog.h"

#include <cstring>
#include <memory>
#include <vector>

// The message box's procedure (read from the disassembly; the ledger has
// its entry since wave 26, w26a13): WM_PAINT the owner-draw paint (0x621E90), the pending
// fade-out (0x607FD0) and the window validated, 1; WM_ERASEBKGND 1;
// WM_DRAWITEM the owner-draw item drawn (0x6213A0), 1; WM_COMMAND from
// buttons 1, 2, 6 and 7 the dialog closed (UI::CloseDialog 0x7757E0) with
// the button's id, 1 (a byte table of ids 1 to 7: 0 0 1 1 1 0 0, 0 the
// close); everything else 0.
// gamemd 0x5E2E40 NetShare::Message_Box_Proc(HWND, unsigned, WPARAM, LPARAM) (?)
std::intptr_t OPENYR_CALLBACK NetShare::Message_Box_Proc(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0xF: // WM_PAINT
		OwnerDraw::Paint(dialog);                 // 0x621E90
		OwnerDraw::RunPendingFadeOut(dialog);     // 0x607FD0
		Platform::Validate_Rect(dialog, nullptr); // 0x7E1478
		return 1;
	case 0x14: // WM_ERASEBKGND
		return 1;
	case 0x2B: // WM_DRAWITEM
		OwnerDraw::DrawItem(reinterpret_cast<OwnerDraw::DrawItemStruct const *>(lParam)); // 0x6213A0
		return 1;
	case 0x111: { // WM_COMMAND
		int const id = static_cast<int>(wParam & 0xFFFF);
		if (id == 1 || id == 2 || id == 6 || id == 7) {
			UI::CloseDialog(dialog, id); // 0x7757E0, the id in EDX
			return 1;
		}
		return 0;
	}
	default:
		return 0;
	}
}

// gamemd 0x5E2CD0 NetShare::Message_Box(wchar_t const *, int, bool (*)(), bool) (?)
int NetShare::Message_Box(WideChar const * text, int kind, bool (*service)(), bool flag)
{
	if (text == nullptr || text[0] == 0) { // wcslen 0x7CA405
		return 0;
	}
	int id = 0xFB;
	if (flag) {
		id = 0xFB;
	} else if (kind == 0) {
		id = 0xD0;
	} else if (kind == 1) {
		id = 0xFC;
	} else if (kind == 4) {
		id = 0x126; // the branch-free form: (kind != 4 ? -0x2B : 0) + 0x126
	}
	void * const dialog = UI::OpenDialog(Game::hInstance, id, Game::hWnd, &Message_Box_Proc, false); // 0xB732F0, 0xB73550; 0x775700
	UI::RegisterWindow(dialog, id); // 0x622820
	// A button shown: WS_VISIBLE (0x10000000) or'ed into its style.
	auto const show = [dialog](int button) {
		void * const control = Platform::Get_Dialog_Item(dialog, button); // 0x7E14A8
		std::intptr_t const style = Platform::Get_Window_Long(control, -16); // 0x7E1474, GWL_STYLE
		Platform::Set_Window_Long(control, -16, style | 0x10000000); // 0x7E1470
		return control;
	};
	if (kind == 0) {
		void * const ok = show(1);
		if (flag) {
			OwnerDraw::PlaceBottomSideButton(ok); // 0x60B350
		}
	} else if (kind == 1) {
		show(1);
		show(2);
	} else if (kind == 4) {
		show(6);
		show(7);
	}
	Platform::Send_Message(Platform::Get_Dialog_Item(dialog, 0x5B0), 0x4B2, 0, reinterpret_cast<std::intptr_t>(text)); // 0x7E14A4
	Platform::Show_Window(dialog, 1); // 0x7E1498
	return WOL::Run_Modal_Dialog(dialog, service, 0, true, true); // 0x7759E0
}

// gamemd 0x5E7920 NetShare::Download_Preview() (?)
void NetShare::Download_Preview()
{
	SessionClass & session = SessionClass::Instance; // 0xA8B238
	IPXManagerClass & manager = IPXManagerClass::Instance; // 0xA8E9C0
	manager.SetTiming(0x32, -1, 5000, true); // 0x540C60
	// The debug texts ("Starting map preview download", "Sending preview
	// mode acks", ...) go to 0x4068E0, which prints nothing.
	GlobalPacketType ask; // 0x1C7 bytes, zeroed
	ask.Command = 0x1A;   // (?) the preview mode acknowledged
	for (;;) {
		int sent = 0;
		if (session.GameMode == 3) {
			sent = manager.Send_Global_Message(&ask, 0x1C7, 1, &session.RouterAddress, 0, 0); // 0x5410F0; 0xA8BB1C
		} else {
			WOL::TUser const * const user = WOL::First_Flagged_User(); // 0x7931A0
			if (user == nullptr) {
				break; // quirk kept: no flagged user counts as sent
			}
			sent = manager.Send_Named_Message(&ask, 0x1C7, 1, CharToWideRing(user->name)); // 0x735120 on +0x24; 0x541260
		}
		if (sent != 0) {
			break;
		}
		Game::CallBack(); // 0x48D080
	}
	while (manager.Global_Num_Send() != 0) { // 0x5422D0
		Game::CallBack();
	}
	session.GlobalReceiveAddress = session.RouterAddress; // 0xA8D804 from 0xA8BB1C (12 bytes)
	char name[256]; // filled by the fetch
	if constexpr (Fixes::Enabled) {
		// FIX LobbyPreviewNameUnset: the executable leaves the name as the
		// stack had it until the fetch fills it; this starts it empty.
		name[0] = 0;
	}
	if (!Get_Scenario_From_Host(name, 3, false)) { // 0x693B70; the game mode 3 whatever the session's
		manager.SetTiming(0x1E, -1, 600, true);
		return;
	}
	RawFileClass file(name); // 0x65CA80
	int const size = file.GetFileSize(); // 0x65D0D0
	// operator new(size), left as the heap gave it: the straw below is
	// told the whole size from +4 (quirk kept) and so may read 4 bytes past
	// the block, and a file shorter than its count word reads heap bytes.
	// FIX LobbyPreviewBlockBound: the executable's count word and straw may
	// read the heap bytes past the file's block (garbage C++ cannot
	// reproduce); this allocates four zeroed bytes more.
	std::size_t const dataBytes = static_cast<std::size_t>(size > 0 ? size : 0);
	std::unique_ptr<unsigned char[]> const data(Fixes::Enabled ? new unsigned char[dataBytes + 4]() : new unsigned char[dataBytes]);
	file.ReadBytes(data.get(), size); // 0x65CCE0
	int count = 0;
	std::memcpy(&count, data.get(), sizeof(count)); // the first word: the bytes the picture unpacks to
	BufferStraw packed(data.get() + 4, size); // 0x43AD00, Index 0
	LZOStraw unpack(1, 0x2000);                // 0x55C720
	unpack.Get_From(&packed);                  // 0x6C9890
	// operator new(count * 2), of which `count` bytes are unpacked (quirk
	// kept); the rest is left as the heap gave it.
	// FIX LobbyPreviewPictureBytes: the executable leaves the picture
	// block's bytes past the unpacked ones as the heap gave them (garbage
	// C++ cannot reproduce, read by a picture whose header asks for more);
	// this zeroes them.
	std::size_t const pictureBytes = static_cast<std::size_t>(count > 0 ? count : 0) * 2;
	std::unique_ptr<unsigned char[]> const picture(Fixes::Enabled ? new unsigned char[pictureBytes]() : new unsigned char[pictureBytes]);
	unpack.Get(picture.get(), count); // 0x55C7C0
	PreviewClass * const old = ModemLobby::Preview; // 0xAC1154 (tested twice in the executable)
	if (old != nullptr) {
		delete old; // 0x6406F0, 0x7C8B3D
	}
	// operator new(4) and PreviewClass() 0x6406E0 (null kept for a failed
	// new in the executable; new throws here).
	ModemLobby::Preview = new PreviewClass();
	ModemLobby::Preview->CreatePreviewSurface(picture.get()); // 0x6425F0
	Platform::Invalidate_Rect(UI::GetTopDialog(), nullptr, 0); // 0x775B10; 0x7E149C
	// The executable frees the two blocks (0x7C8B3D) before the timing;
	// here they go with the straws and the file at the end of the scope.
	manager.SetTiming(0x1E, -1, 600, true);
}
