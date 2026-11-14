#include "winsock/winsockinterfaceclass.h"

#include "game/globals.h"
#include "platform/winsock.h"

WinsockInterfaceClass * WinsockInterfaceClass::Instance = nullptr; // 0x887628

namespace {

// The front buffer of `queue` taken out until it is empty: one of the
// class's own is no longer in use (`inUse` one less), one from the heap is
// freed (operator delete). The executable carries RemoveItem(0) inline.
void Discard(DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *> & queue, int & inUse)
{
	while (queue.Count != 0) { // +0x10 of the queue
		WinsockInterfaceClass::WinsockBufferType * const buffer = queue.Items[0];
		if (buffer->Allocated) { // +0x16
			delete buffer; // 0x7C8B3D
		} else {
			buffer->InUse = false; // +0x15
			--inUse;
		}
		queue.RemoveItem(0);
	}
}

} // namespace

// gamemd 0x7B2780 WinsockInterfaceClass::~WinsockInterfaceClass()
WinsockInterfaceClass::~WinsockInterfaceClass()
{
	if (WinsockInitialised) { // +0x3F068
		WinsockInterfaceClass::StopListening(); // slot 8 through the class's vtable (0x7F79DC)
		Close_Sockets();                        // slot 1
		Platform::Winsock_Cleanup();            // WSACleanup, 0x7C89B6
		WinsockInitialised = false;
	}
	// The three queues' VectorClass destructors (vtable 0x7F7A3C) follow,
	// AltOutBuffers first.
}

// gamemd 0x7B1B80 WinsockInterfaceClass::Close_Sockets() (?)
void WinsockInterfaceClass::Close_Sockets()
{
	if (Socket != -1) { // +0x3F06C
		Platform::Winsock_CloseSocket(Socket); // closesocket, 0x7C8992
		Socket = -1;
	}
	if (AlternateSocket != -1) { // +0x3F070
		Platform::Winsock_CloseSocket(AlternateSocket);
		AlternateSocket = -1;
	}
}

// gamemd 0x7B1CA0 WinsockInterfaceClass::DiscardInBuffers()
void WinsockInterfaceClass::DiscardInBuffers()
{
	Discard(InBuffers, StaticInBuffersInUse); // +0x08, +0x3F05C
	StaticInBuffersInUse = 0;
	StaticInBufferPos = 0; // +0x3F050
}

// gamemd 0x7B1D10 WinsockInterfaceClass::DiscardOutBuffers()
void WinsockInterfaceClass::DiscardOutBuffers()
{
	Discard(OutBuffers, StaticOutBuffersInUse); // +0x20, +0x3F060
	StaticOutBuffersInUse = 0;
	StaticOutBufferPos = 0; // +0x3F054
	Discard(AltOutBuffers, StaticAltOutBuffersInUse); // +0x38, +0x3F064
	StaticAltOutBuffersInUse = 0;
	StaticAltOutBufferPos = 0; // +0x3F058
}

// gamemd 0x7B1C50 WinsockInterfaceClass::StopListening()
void WinsockInterfaceClass::StopListening()
{
	// The window is read once before the first socket and again after the
	// first call.
	if (Socket != -1 && Game::hWnd != nullptr) { // 0xB73550
		Platform::Winsock_AsyncSelect(Socket, Game::hWnd, 0, 0); // WSAAsyncSelect, 0x7C89BC
	}
	if (AlternateSocket != -1 && Game::hWnd != nullptr) {
		Platform::Winsock_AsyncSelect(AlternateSocket, Game::hWnd, 0, 0);
	}
}

// The vector functions the executable holds for the buffer queues: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x7B2B00 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::~VectorClass() (deleting)
// gamemd 0x7B2B50 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::~DynamicVectorClass() (deleting)
template VectorClass<WinsockInterfaceClass::WinsockBufferType *>::~VectorClass();
// gamemd 0x7B28A0 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::operator==(VectorClass<WinsockInterfaceClass::WinsockBufferType *> const &) const
template bool VectorClass<WinsockInterfaceClass::WinsockBufferType *>::operator==(
	VectorClass<WinsockInterfaceClass::WinsockBufferType *> const &) const;
// gamemd 0x7B28E0 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int, WinsockInterfaceClass::WinsockBufferType * *)
template bool VectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int,
	WinsockInterfaceClass::WinsockBufferType * *);
// gamemd 0x7B2A20 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int, WinsockInterfaceClass::WinsockBufferType * *)
template bool DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::SetCapacity(int,
	WinsockInterfaceClass::WinsockBufferType * *);
// gamemd 0x7B2990 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear()
template void VectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear();
// gamemd 0x7B2840 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear()
template void DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::Clear();
// gamemd 0x7B29C0 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(WinsockInterfaceClass::WinsockBufferType * const &) const
template int VectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(
	WinsockInterfaceClass::WinsockBufferType * const &) const;
// gamemd 0x7B2AD0 DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(WinsockInterfaceClass::WinsockBufferType * const &) const
template int DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *>::FindItemIndex(
	WinsockInterfaceClass::WinsockBufferType * const &) const;
// gamemd 0x7B2A00 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItemIndex(WinsockInterfaceClass::WinsockBufferType * const *) const
// gamemd 0x7B2870 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItemIndex(WinsockInterfaceClass::WinsockBufferType * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItemIndex(
	WinsockInterfaceClass::WinsockBufferType * const *) const;
// gamemd 0x7B2890 VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItem(int) const
template WinsockInterfaceClass::WinsockBufferType * VectorClass<WinsockInterfaceClass::WinsockBufferType *>::GetItem(
	int) const;
