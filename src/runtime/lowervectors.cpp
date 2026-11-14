// The vector instantiations of 0x401000-0x4FFFFF whose element types have
// no class of their own in the tree yet (wave 15b, lower range). Each
// function is the template body of runtime/vectorclass.h again:
// tools/vectors.py matched the normalized pseudocode of the pointer ones
// with a converted instantiation (ledger/vectors.tsv names it), and their
// bytes equal the reference's but for call displacements and the vtable
// immediate. The CellStruct and ConnectionData ones (vectors.tsv:
// "differs") were read in the disassembly: the same bodies over 4- and
// 8-byte elements, comparing whole elements (CellStruct's X and Y; a
// ConnectionData's cookie, then its sink) and copying them word by word.
// The executable's SetCapacity for CellStruct counts the elements for a
// constructor loop it then drops (CellStruct's constructor does nothing),
// which the template's raw block has the same result as; its GetItem
// returns the element through a hidden pointer.
#include "runtime/lowervectors.h"

#include "platform/ddraw.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

// The element classes the executable's RTTI names (pointer elements only;
// nothing here looks at what they point at).
class ButtonFadeEffect;
class CommandClass;
class CrossDissolveEffect;
class DamageGroup;
class EgoClass;
class GraphicMenuItem;
class IsometricTileClass;
class Reestablish;
struct IConnectionPoint;

using Platform::DDSurfaceDesc;

// CommandClass const *
// gamemd 0x40C110 VectorClass<CommandClass const *>::~VectorClass() (deleting)
// gamemd 0x40C160 DynamicVectorClass<CommandClass const *>::~DynamicVectorClass() (deleting)
template VectorClass<CommandClass const *>::~VectorClass();
// gamemd 0x40BEB0 VectorClass<CommandClass const *>::operator==(VectorClass<CommandClass const *> const &) const
template bool VectorClass<CommandClass const *>::operator==(VectorClass<CommandClass const *> const &) const;
// gamemd 0x40BEF0 VectorClass<CommandClass const *>::SetCapacity(int, CommandClass const * *)
template bool VectorClass<CommandClass const *>::SetCapacity(int, CommandClass const * *);
// gamemd 0x40C030 DynamicVectorClass<CommandClass const *>::SetCapacity(int, CommandClass const * *)
template bool DynamicVectorClass<CommandClass const *>::SetCapacity(int, CommandClass const * *);
// gamemd 0x40BFA0 VectorClass<CommandClass const *>::Clear()
template void VectorClass<CommandClass const *>::Clear();
// gamemd 0x40BE50 DynamicVectorClass<CommandClass const *>::Clear()
template void DynamicVectorClass<CommandClass const *>::Clear();
// gamemd 0x40BFD0 VectorClass<CommandClass const *>::FindItemIndex(CommandClass const * const &) const
template int VectorClass<CommandClass const *>::FindItemIndex(CommandClass const * const &) const;
// gamemd 0x40C0E0 DynamicVectorClass<CommandClass const *>::FindItemIndex(CommandClass const * const &) const
template int DynamicVectorClass<CommandClass const *>::FindItemIndex(CommandClass const * const &) const;
// gamemd 0x40C010 VectorClass<CommandClass const *>::GetItemIndex(CommandClass const * const *) const
// gamemd 0x40BE80 VectorClass<CommandClass const *>::GetItemIndex(CommandClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CommandClass const *>::GetItemIndex(CommandClass const * const *) const;
// gamemd 0x40BEA0 VectorClass<CommandClass const *>::GetItem(int) const
template CommandClass const * VectorClass<CommandClass const *>::GetItem(int) const;

// IsometricTileClass *
// gamemd 0x40CAE0 VectorClass<IsometricTileClass *>::~VectorClass() (deleting)
// gamemd 0x40CB30 DynamicVectorClass<IsometricTileClass *>::~DynamicVectorClass() (deleting)
template VectorClass<IsometricTileClass *>::~VectorClass();
// gamemd 0x40C880 VectorClass<IsometricTileClass *>::operator==(VectorClass<IsometricTileClass *> const &) const
template bool VectorClass<IsometricTileClass *>::operator==(VectorClass<IsometricTileClass *> const &) const;
// gamemd 0x40C8C0 VectorClass<IsometricTileClass *>::SetCapacity(int, IsometricTileClass * *)
template bool VectorClass<IsometricTileClass *>::SetCapacity(int, IsometricTileClass * *);
// gamemd 0x40CA00 DynamicVectorClass<IsometricTileClass *>::SetCapacity(int, IsometricTileClass * *)
template bool DynamicVectorClass<IsometricTileClass *>::SetCapacity(int, IsometricTileClass * *);
// gamemd 0x40C970 VectorClass<IsometricTileClass *>::Clear()
template void VectorClass<IsometricTileClass *>::Clear();
// gamemd 0x40C820 DynamicVectorClass<IsometricTileClass *>::Clear()
template void DynamicVectorClass<IsometricTileClass *>::Clear();
// gamemd 0x40C9A0 VectorClass<IsometricTileClass *>::FindItemIndex(IsometricTileClass * const &) const
template int VectorClass<IsometricTileClass *>::FindItemIndex(IsometricTileClass * const &) const;
// gamemd 0x40CAB0 DynamicVectorClass<IsometricTileClass *>::FindItemIndex(IsometricTileClass * const &) const
template int DynamicVectorClass<IsometricTileClass *>::FindItemIndex(IsometricTileClass * const &) const;
// gamemd 0x40C9E0 VectorClass<IsometricTileClass *>::GetItemIndex(IsometricTileClass * const *) const
// gamemd 0x40C850 VectorClass<IsometricTileClass *>::GetItemIndex(IsometricTileClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IsometricTileClass *>::GetItemIndex(IsometricTileClass * const *) const;
// gamemd 0x40C870 VectorClass<IsometricTileClass *>::GetItem(int) const
template IsometricTileClass * VectorClass<IsometricTileClass *>::GetItem(int) const;

// CellStruct
// gamemd 0x42FBA0 VectorClass<CellStruct>::~VectorClass() (deleting)
// gamemd 0x42FBF0 DynamicVectorClass<CellStruct>::~DynamicVectorClass() (deleting)
template VectorClass<CellStruct>::~VectorClass();
// gamemd 0x42F620 VectorClass<CellStruct>::operator==(VectorClass<CellStruct> const &) const
template bool VectorClass<CellStruct>::operator==(VectorClass<CellStruct> const &) const;
// gamemd 0x42F6F0 VectorClass<CellStruct>::SetCapacity(int, CellStruct *)
template bool VectorClass<CellStruct>::SetCapacity(int, CellStruct *);
// gamemd 0x42F860 DynamicVectorClass<CellStruct>::SetCapacity(int, CellStruct *)
template bool DynamicVectorClass<CellStruct>::SetCapacity(int, CellStruct *);
// gamemd 0x42F420 DynamicVectorClass<CellStruct>::Clear()
template void DynamicVectorClass<CellStruct>::Clear();
// gamemd 0x42F7F0 VectorClass<CellStruct>::FindItemIndex(CellStruct const &) const
template int VectorClass<CellStruct>::FindItemIndex(CellStruct const &) const;
// gamemd 0x42F930 DynamicVectorClass<CellStruct>::FindItemIndex(CellStruct const &) const
template int DynamicVectorClass<CellStruct>::FindItemIndex(CellStruct const &) const;
// gamemd 0x42F840 VectorClass<CellStruct>::GetItemIndex(CellStruct const *) const
// gamemd 0x42F450 VectorClass<CellStruct>::GetItemIndex(CellStruct const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CellStruct>::GetItemIndex(CellStruct const *) const;
// gamemd 0x42F470 VectorClass<CellStruct>::GetItem(int) const
template CellStruct VectorClass<CellStruct>::GetItem(int) const;

// Reestablish *
// gamemd 0x45ACE0 VectorClass<Reestablish *>::~VectorClass() (deleting)
// gamemd 0x45AD30 DynamicVectorClass<Reestablish *>::~DynamicVectorClass() (deleting)
template VectorClass<Reestablish *>::~VectorClass();
// gamemd 0x45A760 VectorClass<Reestablish *>::operator==(VectorClass<Reestablish *> const &) const
template bool VectorClass<Reestablish *>::operator==(VectorClass<Reestablish *> const &) const;
// gamemd 0x45A7A0 VectorClass<Reestablish *>::SetCapacity(int, Reestablish * *)
template bool VectorClass<Reestablish *>::SetCapacity(int, Reestablish * *);
// gamemd 0x45A8E0 DynamicVectorClass<Reestablish *>::SetCapacity(int, Reestablish * *)
template bool DynamicVectorClass<Reestablish *>::SetCapacity(int, Reestablish * *);
// gamemd 0x45A850 VectorClass<Reestablish *>::Clear()
template void VectorClass<Reestablish *>::Clear();
// gamemd 0x45A0D0 DynamicVectorClass<Reestablish *>::Clear()
template void DynamicVectorClass<Reestablish *>::Clear();
// gamemd 0x45A880 VectorClass<Reestablish *>::FindItemIndex(Reestablish * const &) const
template int VectorClass<Reestablish *>::FindItemIndex(Reestablish * const &) const;
// gamemd 0x45A990 DynamicVectorClass<Reestablish *>::FindItemIndex(Reestablish * const &) const
template int DynamicVectorClass<Reestablish *>::FindItemIndex(Reestablish * const &) const;
// gamemd 0x45A8C0 VectorClass<Reestablish *>::GetItemIndex(Reestablish * const *) const
// gamemd 0x45A100 VectorClass<Reestablish *>::GetItemIndex(Reestablish * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<Reestablish *>::GetItemIndex(Reestablish * const *) const;
// gamemd 0x45A120 VectorClass<Reestablish *>::GetItem(int) const
template Reestablish * VectorClass<Reestablish *>::GetItem(int) const;

// DamageGroup *
// gamemd 0x48AFD0 VectorClass<DamageGroup *>::~VectorClass() (deleting)
// gamemd 0x48B020 DynamicVectorClass<DamageGroup *>::~DynamicVectorClass() (deleting)
template VectorClass<DamageGroup *>::~VectorClass();
// gamemd 0x48AD70 VectorClass<DamageGroup *>::operator==(VectorClass<DamageGroup *> const &) const
template bool VectorClass<DamageGroup *>::operator==(VectorClass<DamageGroup *> const &) const;
// gamemd 0x48ADB0 VectorClass<DamageGroup *>::SetCapacity(int, DamageGroup * *)
template bool VectorClass<DamageGroup *>::SetCapacity(int, DamageGroup * *);
// gamemd 0x48AEF0 DynamicVectorClass<DamageGroup *>::SetCapacity(int, DamageGroup * *)
template bool DynamicVectorClass<DamageGroup *>::SetCapacity(int, DamageGroup * *);
// gamemd 0x48AE60 VectorClass<DamageGroup *>::Clear()
template void VectorClass<DamageGroup *>::Clear();
// gamemd 0x48AD10 DynamicVectorClass<DamageGroup *>::Clear()
template void DynamicVectorClass<DamageGroup *>::Clear();
// gamemd 0x48AE90 VectorClass<DamageGroup *>::FindItemIndex(DamageGroup * const &) const
template int VectorClass<DamageGroup *>::FindItemIndex(DamageGroup * const &) const;
// gamemd 0x48AFA0 DynamicVectorClass<DamageGroup *>::FindItemIndex(DamageGroup * const &) const
template int DynamicVectorClass<DamageGroup *>::FindItemIndex(DamageGroup * const &) const;
// gamemd 0x48AED0 VectorClass<DamageGroup *>::GetItemIndex(DamageGroup * const *) const
// gamemd 0x48AD40 VectorClass<DamageGroup *>::GetItemIndex(DamageGroup * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<DamageGroup *>::GetItemIndex(DamageGroup * const *) const;
// gamemd 0x48AD60 VectorClass<DamageGroup *>::GetItem(int) const
template DamageGroup * VectorClass<DamageGroup *>::GetItem(int) const;

// ConnectionData
// gamemd 0x4A14A0 VectorClass<ConnectionData>::~VectorClass() (deleting)
// gamemd 0x4A0E10 DynamicVectorClass<ConnectionData>::~DynamicVectorClass() (deleting)
template VectorClass<ConnectionData>::~VectorClass();
// gamemd 0x4A0F80 VectorClass<ConnectionData>::operator==(VectorClass<ConnectionData> const &) const
template bool VectorClass<ConnectionData>::operator==(VectorClass<ConnectionData> const &) const;
// gamemd 0x4A0FE0 VectorClass<ConnectionData>::SetCapacity(int, ConnectionData *)
template bool VectorClass<ConnectionData>::SetCapacity(int, ConnectionData *);
// gamemd 0x4A1140 DynamicVectorClass<ConnectionData>::SetCapacity(int, ConnectionData *)
template bool DynamicVectorClass<ConnectionData>::SetCapacity(int, ConnectionData *);
// gamemd 0x4A10A0 VectorClass<ConnectionData>::Clear()
template void VectorClass<ConnectionData>::Clear();
// gamemd 0x4A0EB0 DynamicVectorClass<ConnectionData>::Clear()
template void DynamicVectorClass<ConnectionData>::Clear();
// gamemd 0x4A10D0 VectorClass<ConnectionData>::FindItemIndex(ConnectionData const &) const
template int VectorClass<ConnectionData>::FindItemIndex(ConnectionData const &) const;
// gamemd 0x4A1200 DynamicVectorClass<ConnectionData>::FindItemIndex(ConnectionData const &) const
template int DynamicVectorClass<ConnectionData>::FindItemIndex(ConnectionData const &) const;
// gamemd 0x4A1120 VectorClass<ConnectionData>::GetItemIndex(ConnectionData const *) const
// gamemd 0x4A0EE0 VectorClass<ConnectionData>::GetItemIndex(ConnectionData const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ConnectionData>::GetItemIndex(ConnectionData const *) const;
// gamemd 0x4A0F00 VectorClass<ConnectionData>::GetItem(int) const
template ConnectionData VectorClass<ConnectionData>::GetItem(int) const;

// IConnectionPoint *
// gamemd 0x4A14F0 VectorClass<IConnectionPoint *>::~VectorClass() (deleting)
// gamemd 0x4A0E60 DynamicVectorClass<IConnectionPoint *>::~DynamicVectorClass() (deleting)
template VectorClass<IConnectionPoint *>::~VectorClass();
// gamemd 0x4A1240 VectorClass<IConnectionPoint *>::operator==(VectorClass<IConnectionPoint *> const &) const
template bool VectorClass<IConnectionPoint *>::operator==(VectorClass<IConnectionPoint *> const &) const;
// gamemd 0x4A1280 VectorClass<IConnectionPoint *>::SetCapacity(int, IConnectionPoint * *)
template bool VectorClass<IConnectionPoint *>::SetCapacity(int, IConnectionPoint * *);
// gamemd 0x4A13C0 DynamicVectorClass<IConnectionPoint *>::SetCapacity(int, IConnectionPoint * *)
template bool DynamicVectorClass<IConnectionPoint *>::SetCapacity(int, IConnectionPoint * *);
// gamemd 0x4A1330 VectorClass<IConnectionPoint *>::Clear()
template void VectorClass<IConnectionPoint *>::Clear();
// gamemd 0x4A0F20 DynamicVectorClass<IConnectionPoint *>::Clear()
template void DynamicVectorClass<IConnectionPoint *>::Clear();
// gamemd 0x4A1360 VectorClass<IConnectionPoint *>::FindItemIndex(IConnectionPoint * const &) const
template int VectorClass<IConnectionPoint *>::FindItemIndex(IConnectionPoint * const &) const;
// gamemd 0x4A1470 DynamicVectorClass<IConnectionPoint *>::FindItemIndex(IConnectionPoint * const &) const
template int DynamicVectorClass<IConnectionPoint *>::FindItemIndex(IConnectionPoint * const &) const;
// gamemd 0x4A13A0 VectorClass<IConnectionPoint *>::GetItemIndex(IConnectionPoint * const *) const
// gamemd 0x4A0F50 VectorClass<IConnectionPoint *>::GetItemIndex(IConnectionPoint * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IConnectionPoint *>::GetItemIndex(IConnectionPoint * const *) const;
// gamemd 0x4A0F70 VectorClass<IConnectionPoint *>::GetItem(int) const
template IConnectionPoint * VectorClass<IConnectionPoint *>::GetItem(int) const;

// DDSurfaceDesc *
// gamemd 0x4A4D90 VectorClass<DDSurfaceDesc *>::~VectorClass() (deleting)
// gamemd 0x4A4DE0 DynamicVectorClass<DDSurfaceDesc *>::~DynamicVectorClass() (deleting)
template VectorClass<DDSurfaceDesc *>::~VectorClass();
// gamemd 0x4A4B30 VectorClass<DDSurfaceDesc *>::operator==(VectorClass<DDSurfaceDesc *> const &) const
template bool VectorClass<DDSurfaceDesc *>::operator==(VectorClass<DDSurfaceDesc *> const &) const;
// gamemd 0x4A4B70 VectorClass<DDSurfaceDesc *>::SetCapacity(int, DDSurfaceDesc * *)
template bool VectorClass<DDSurfaceDesc *>::SetCapacity(int, DDSurfaceDesc * *);
// gamemd 0x4A4CB0 DynamicVectorClass<DDSurfaceDesc *>::SetCapacity(int, DDSurfaceDesc * *)
template bool DynamicVectorClass<DDSurfaceDesc *>::SetCapacity(int, DDSurfaceDesc * *);
// gamemd 0x4A4C20 VectorClass<DDSurfaceDesc *>::Clear()
template void VectorClass<DDSurfaceDesc *>::Clear();
// gamemd 0x4A4AD0 DynamicVectorClass<DDSurfaceDesc *>::Clear()
template void DynamicVectorClass<DDSurfaceDesc *>::Clear();
// gamemd 0x4A4C50 VectorClass<DDSurfaceDesc *>::FindItemIndex(DDSurfaceDesc * const &) const
template int VectorClass<DDSurfaceDesc *>::FindItemIndex(DDSurfaceDesc * const &) const;
// gamemd 0x4A4D60 DynamicVectorClass<DDSurfaceDesc *>::FindItemIndex(DDSurfaceDesc * const &) const
template int DynamicVectorClass<DDSurfaceDesc *>::FindItemIndex(DDSurfaceDesc * const &) const;
// gamemd 0x4A4C90 VectorClass<DDSurfaceDesc *>::GetItemIndex(DDSurfaceDesc * const *) const
// gamemd 0x4A4B00 VectorClass<DDSurfaceDesc *>::GetItemIndex(DDSurfaceDesc * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<DDSurfaceDesc *>::GetItemIndex(DDSurfaceDesc * const *) const;
// gamemd 0x4A4B20 VectorClass<DDSurfaceDesc *>::GetItem(int) const
template DDSurfaceDesc * VectorClass<DDSurfaceDesc *>::GetItem(int) const;

// ButtonFadeEffect *
// gamemd 0x4BA1B0 VectorClass<ButtonFadeEffect *>::~VectorClass() (deleting)
// gamemd 0x4BA200 DynamicVectorClass<ButtonFadeEffect *>::~DynamicVectorClass() (deleting)
template VectorClass<ButtonFadeEffect *>::~VectorClass();
// gamemd 0x4B9CA0 VectorClass<ButtonFadeEffect *>::operator==(VectorClass<ButtonFadeEffect *> const &) const
template bool VectorClass<ButtonFadeEffect *>::operator==(VectorClass<ButtonFadeEffect *> const &) const;
// gamemd 0x4B9CE0 VectorClass<ButtonFadeEffect *>::SetCapacity(int, ButtonFadeEffect * *)
template bool VectorClass<ButtonFadeEffect *>::SetCapacity(int, ButtonFadeEffect * *);
// gamemd 0x4B9E20 DynamicVectorClass<ButtonFadeEffect *>::SetCapacity(int, ButtonFadeEffect * *)
template bool DynamicVectorClass<ButtonFadeEffect *>::SetCapacity(int, ButtonFadeEffect * *);
// gamemd 0x4B9D90 VectorClass<ButtonFadeEffect *>::Clear()
template void VectorClass<ButtonFadeEffect *>::Clear();
// gamemd 0x4B9BE0 DynamicVectorClass<ButtonFadeEffect *>::Clear()
template void DynamicVectorClass<ButtonFadeEffect *>::Clear();
// gamemd 0x4B9DC0 VectorClass<ButtonFadeEffect *>::FindItemIndex(ButtonFadeEffect * const &) const
template int VectorClass<ButtonFadeEffect *>::FindItemIndex(ButtonFadeEffect * const &) const;
// gamemd 0x4B9ED0 DynamicVectorClass<ButtonFadeEffect *>::FindItemIndex(ButtonFadeEffect * const &) const
template int DynamicVectorClass<ButtonFadeEffect *>::FindItemIndex(ButtonFadeEffect * const &) const;
// gamemd 0x4B9E00 VectorClass<ButtonFadeEffect *>::GetItemIndex(ButtonFadeEffect * const *) const
// gamemd 0x4B9C10 VectorClass<ButtonFadeEffect *>::GetItemIndex(ButtonFadeEffect * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ButtonFadeEffect *>::GetItemIndex(ButtonFadeEffect * const *) const;
// gamemd 0x4B9C30 VectorClass<ButtonFadeEffect *>::GetItem(int) const
template ButtonFadeEffect * VectorClass<ButtonFadeEffect *>::GetItem(int) const;

// CrossDissolveEffect *
// gamemd 0x4BA250 VectorClass<CrossDissolveEffect *>::~VectorClass() (deleting)
// gamemd 0x4BA2A0 DynamicVectorClass<CrossDissolveEffect *>::~DynamicVectorClass() (deleting)
template VectorClass<CrossDissolveEffect *>::~VectorClass();
// gamemd 0x4B9F00 VectorClass<CrossDissolveEffect *>::operator==(VectorClass<CrossDissolveEffect *> const &) const
template bool VectorClass<CrossDissolveEffect *>::operator==(VectorClass<CrossDissolveEffect *> const &) const;
// gamemd 0x4B9F40 VectorClass<CrossDissolveEffect *>::SetCapacity(int, CrossDissolveEffect * *)
template bool VectorClass<CrossDissolveEffect *>::SetCapacity(int, CrossDissolveEffect * *);
// gamemd 0x4BA080 DynamicVectorClass<CrossDissolveEffect *>::SetCapacity(int, CrossDissolveEffect * *)
template bool DynamicVectorClass<CrossDissolveEffect *>::SetCapacity(int, CrossDissolveEffect * *);
// gamemd 0x4B9FF0 VectorClass<CrossDissolveEffect *>::Clear()
template void VectorClass<CrossDissolveEffect *>::Clear();
// gamemd 0x4B9C40 DynamicVectorClass<CrossDissolveEffect *>::Clear()
template void DynamicVectorClass<CrossDissolveEffect *>::Clear();
// gamemd 0x4BA020 VectorClass<CrossDissolveEffect *>::FindItemIndex(CrossDissolveEffect * const &) const
template int VectorClass<CrossDissolveEffect *>::FindItemIndex(CrossDissolveEffect * const &) const;
// gamemd 0x4BA130 DynamicVectorClass<CrossDissolveEffect *>::FindItemIndex(CrossDissolveEffect * const &) const
template int DynamicVectorClass<CrossDissolveEffect *>::FindItemIndex(CrossDissolveEffect * const &) const;
// gamemd 0x4BA060 VectorClass<CrossDissolveEffect *>::GetItemIndex(CrossDissolveEffect * const *) const
// gamemd 0x4B9C70 VectorClass<CrossDissolveEffect *>::GetItemIndex(CrossDissolveEffect * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CrossDissolveEffect *>::GetItemIndex(CrossDissolveEffect * const *) const;
// gamemd 0x4B9C90 VectorClass<CrossDissolveEffect *>::GetItem(int) const
template CrossDissolveEffect * VectorClass<CrossDissolveEffect *>::GetItem(int) const;

// EgoClass *
// gamemd 0x4C4C60 VectorClass<EgoClass *>::~VectorClass() (deleting)
// gamemd 0x4C4CB0 DynamicVectorClass<EgoClass *>::~DynamicVectorClass() (deleting)
template VectorClass<EgoClass *>::~VectorClass();
// gamemd 0x4C4A00 VectorClass<EgoClass *>::operator==(VectorClass<EgoClass *> const &) const
template bool VectorClass<EgoClass *>::operator==(VectorClass<EgoClass *> const &) const;
// gamemd 0x4C4A40 VectorClass<EgoClass *>::SetCapacity(int, EgoClass * *)
template bool VectorClass<EgoClass *>::SetCapacity(int, EgoClass * *);
// gamemd 0x4C4B80 DynamicVectorClass<EgoClass *>::SetCapacity(int, EgoClass * *)
template bool DynamicVectorClass<EgoClass *>::SetCapacity(int, EgoClass * *);
// gamemd 0x4C4AF0 VectorClass<EgoClass *>::Clear()
template void VectorClass<EgoClass *>::Clear();
// gamemd 0x4C49A0 DynamicVectorClass<EgoClass *>::Clear()
template void DynamicVectorClass<EgoClass *>::Clear();
// gamemd 0x4C4B20 VectorClass<EgoClass *>::FindItemIndex(EgoClass * const &) const
template int VectorClass<EgoClass *>::FindItemIndex(EgoClass * const &) const;
// gamemd 0x4C4C30 DynamicVectorClass<EgoClass *>::FindItemIndex(EgoClass * const &) const
template int DynamicVectorClass<EgoClass *>::FindItemIndex(EgoClass * const &) const;
// gamemd 0x4C4B60 VectorClass<EgoClass *>::GetItemIndex(EgoClass * const *) const
// gamemd 0x4C49D0 VectorClass<EgoClass *>::GetItemIndex(EgoClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<EgoClass *>::GetItemIndex(EgoClass * const *) const;
// gamemd 0x4C49F0 VectorClass<EgoClass *>::GetItem(int) const
template EgoClass * VectorClass<EgoClass *>::GetItem(int) const;

// GraphicMenuItem *
// gamemd 0x4F2B60 VectorClass<GraphicMenuItem *>::~VectorClass() (deleting)
// gamemd 0x4F2BB0 DynamicVectorClass<GraphicMenuItem *>::~DynamicVectorClass() (deleting)
template VectorClass<GraphicMenuItem *>::~VectorClass();
// gamemd 0x4F28E0 VectorClass<GraphicMenuItem *>::operator==(VectorClass<GraphicMenuItem *> const &) const
template bool VectorClass<GraphicMenuItem *>::operator==(VectorClass<GraphicMenuItem *> const &) const;
// gamemd 0x4F2920 VectorClass<GraphicMenuItem *>::SetCapacity(int, GraphicMenuItem * *)
template bool VectorClass<GraphicMenuItem *>::SetCapacity(int, GraphicMenuItem * *);
// gamemd 0x4F2A60 DynamicVectorClass<GraphicMenuItem *>::SetCapacity(int, GraphicMenuItem * *)
template bool DynamicVectorClass<GraphicMenuItem *>::SetCapacity(int, GraphicMenuItem * *);
// gamemd 0x4F29D0 VectorClass<GraphicMenuItem *>::Clear()
template void VectorClass<GraphicMenuItem *>::Clear();
// gamemd 0x4F2850 DynamicVectorClass<GraphicMenuItem *>::Clear()
template void DynamicVectorClass<GraphicMenuItem *>::Clear();
// gamemd 0x4F2A00 VectorClass<GraphicMenuItem *>::FindItemIndex(GraphicMenuItem * const &) const
template int VectorClass<GraphicMenuItem *>::FindItemIndex(GraphicMenuItem * const &) const;
// gamemd 0x4F2B10 DynamicVectorClass<GraphicMenuItem *>::FindItemIndex(GraphicMenuItem * const &) const
template int DynamicVectorClass<GraphicMenuItem *>::FindItemIndex(GraphicMenuItem * const &) const;
// gamemd 0x4F2A40 VectorClass<GraphicMenuItem *>::GetItemIndex(GraphicMenuItem * const *) const
// gamemd 0x4F2880 VectorClass<GraphicMenuItem *>::GetItemIndex(GraphicMenuItem * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<GraphicMenuItem *>::GetItemIndex(GraphicMenuItem * const *) const;
// gamemd 0x4F28A0 VectorClass<GraphicMenuItem *>::GetItem(int) const
template GraphicMenuItem * VectorClass<GraphicMenuItem *>::GetItem(int) const;
