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

#include "isotiletype/isometrictiletypeclass.h"
#include "map/waypointpathclass.h"
#include "platform/ddraw.h"
#include "runtime/discretedistributionclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

#include <new>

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
// (The zone code's local cell lists, 0x583C60 and 0x585930; wave 22a.)
// gamemd 0x589C50 DynamicVectorClass<CellStruct>::AddItem(CellStruct const &) (as 0x477EC0)
template bool DynamicVectorClass<CellStruct>::AddItem(CellStruct const &);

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

// WaypointClass (12 bytes; wave 16b). The executable builds its blocks with
// new[] (a count word in front, each element zeroed) and frees them with
// delete[]; these four bodies only free the owned block and reset the
// fields, which the template's plain block has the same result as
// (tools/vectors.py matched them with the DistributionObject ones,
// 0x4E0950 / 0x4E0AB0 / 0x4E0D80). DynamicVectorClass::FindItemIndex
// (0x764420) was read in the disassembly: the template's loop over Count,
// comparing all three words (operator== of map/waypointpathclass.h), with
// no IsInitialized check. The two SetCapacity bodies (0x764110, 0x7642E0)
// are not the template's: they zero the new elements and, given a
// caller's block, write the count into its first word and build the items
// behind it; they need specializations declared next to WaypointClass.
// gamemd 0x764050 VectorClass<WaypointClass>::~VectorClass() (deleting)
// gamemd 0x763FF0 DynamicVectorClass<WaypointClass>::~DynamicVectorClass() (deleting)
template VectorClass<WaypointClass>::~VectorClass();
// gamemd 0x764220 VectorClass<WaypointClass>::Clear()
template void VectorClass<WaypointClass>::Clear();
// gamemd 0x763EF0 DynamicVectorClass<WaypointClass>::Clear()
template void DynamicVectorClass<WaypointClass>::Clear();
// gamemd 0x764420 DynamicVectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const
template int DynamicVectorClass<WaypointClass>::FindItemIndex(WaypointClass const &) const;

// Wave 16b (lower range): instantiations outside 0x401000-0x4FFFFF, the
// template bodies again. tools/vectors.py matched each with a converted
// instantiation (ledger/vectors.tsv "reference"); their disassembly equals
// the reference's instruction for instruction but for addresses (call
// targets and the vtable immediates), compared for all 180.

// CoopCampaignClass *
// gamemd 0x5C5940 VectorClass<CoopCampaignClass *>::~VectorClass() (deleting)
// gamemd 0x5C5990 DynamicVectorClass<CoopCampaignClass *>::~DynamicVectorClass() (deleting)
template VectorClass<CoopCampaignClass *>::~VectorClass();
// gamemd 0x5C55F0 VectorClass<CoopCampaignClass *>::operator==(VectorClass<CoopCampaignClass *> const &) const
template bool VectorClass<CoopCampaignClass *>::operator==(VectorClass<CoopCampaignClass *> const &) const;
// gamemd 0x5C5630 VectorClass<CoopCampaignClass *>::SetCapacity(int, CoopCampaignClass * *)
template bool VectorClass<CoopCampaignClass *>::SetCapacity(int, CoopCampaignClass * *);
// gamemd 0x5C5770 DynamicVectorClass<CoopCampaignClass *>::SetCapacity(int, CoopCampaignClass * *)
template bool DynamicVectorClass<CoopCampaignClass *>::SetCapacity(int, CoopCampaignClass * *);
// gamemd 0x5C56E0 VectorClass<CoopCampaignClass *>::Clear()
template void VectorClass<CoopCampaignClass *>::Clear();
// gamemd 0x5C50D0 DynamicVectorClass<CoopCampaignClass *>::Clear()
template void DynamicVectorClass<CoopCampaignClass *>::Clear();
// gamemd 0x5C5710 VectorClass<CoopCampaignClass *>::FindItemIndex(CoopCampaignClass * const &) const
template int VectorClass<CoopCampaignClass *>::FindItemIndex(CoopCampaignClass * const &) const;
// gamemd 0x5C5820 DynamicVectorClass<CoopCampaignClass *>::FindItemIndex(CoopCampaignClass * const &) const
template int DynamicVectorClass<CoopCampaignClass *>::FindItemIndex(CoopCampaignClass * const &) const;
// gamemd 0x5C5750 VectorClass<CoopCampaignClass *>::GetItemIndex(CoopCampaignClass * const *) const
// gamemd 0x5C5100 VectorClass<CoopCampaignClass *>::GetItemIndex(CoopCampaignClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CoopCampaignClass *>::GetItemIndex(CoopCampaignClass * const *) const;
// gamemd 0x5C5120 VectorClass<CoopCampaignClass *>::GetItem(int) const
template CoopCampaignClass * VectorClass<CoopCampaignClass *>::GetItem(int) const;

// GlobalPacketType *
// gamemd 0x69D630 VectorClass<GlobalPacketType *>::~VectorClass() (deleting)
// gamemd 0x69D680 DynamicVectorClass<GlobalPacketType *>::~DynamicVectorClass() (deleting)
template VectorClass<GlobalPacketType *>::~VectorClass();
// gamemd 0x69CFA0 VectorClass<GlobalPacketType *>::operator==(VectorClass<GlobalPacketType *> const &) const
template bool VectorClass<GlobalPacketType *>::operator==(VectorClass<GlobalPacketType *> const &) const;
// gamemd 0x69CFE0 VectorClass<GlobalPacketType *>::SetCapacity(int, GlobalPacketType * *)
template bool VectorClass<GlobalPacketType *>::SetCapacity(int, GlobalPacketType * *);
// gamemd 0x69D120 DynamicVectorClass<GlobalPacketType *>::SetCapacity(int, GlobalPacketType * *)
template bool DynamicVectorClass<GlobalPacketType *>::SetCapacity(int, GlobalPacketType * *);
// gamemd 0x69D090 VectorClass<GlobalPacketType *>::Clear()
template void VectorClass<GlobalPacketType *>::Clear();
// gamemd 0x69C600 DynamicVectorClass<GlobalPacketType *>::Clear()
template void DynamicVectorClass<GlobalPacketType *>::Clear();
// gamemd 0x69D0C0 VectorClass<GlobalPacketType *>::FindItemIndex(GlobalPacketType * const &) const
template int VectorClass<GlobalPacketType *>::FindItemIndex(GlobalPacketType * const &) const;
// gamemd 0x69D1D0 DynamicVectorClass<GlobalPacketType *>::FindItemIndex(GlobalPacketType * const &) const
template int DynamicVectorClass<GlobalPacketType *>::FindItemIndex(GlobalPacketType * const &) const;
// gamemd 0x69D100 VectorClass<GlobalPacketType *>::GetItemIndex(GlobalPacketType * const *) const
// gamemd 0x69C630 VectorClass<GlobalPacketType *>::GetItemIndex(GlobalPacketType * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<GlobalPacketType *>::GetItemIndex(GlobalPacketType * const *) const;
// gamemd 0x69C650 VectorClass<GlobalPacketType *>::GetItem(int) const
template GlobalPacketType * VectorClass<GlobalPacketType *>::GetItem(int) const;

// MapSelection *
// gamemd 0x5D1800 VectorClass<MapSelection *>::~VectorClass() (deleting)
// gamemd 0x5D1850 DynamicVectorClass<MapSelection *>::~DynamicVectorClass() (deleting)
template VectorClass<MapSelection *>::~VectorClass();
// gamemd 0x5D0D40 VectorClass<MapSelection *>::operator==(VectorClass<MapSelection *> const &) const
template bool VectorClass<MapSelection *>::operator==(VectorClass<MapSelection *> const &) const;
// gamemd 0x5D0D80 VectorClass<MapSelection *>::SetCapacity(int, MapSelection * *)
template bool VectorClass<MapSelection *>::SetCapacity(int, MapSelection * *);
// gamemd 0x5D0EC0 DynamicVectorClass<MapSelection *>::SetCapacity(int, MapSelection * *)
template bool DynamicVectorClass<MapSelection *>::SetCapacity(int, MapSelection * *);
// gamemd 0x5D0E30 VectorClass<MapSelection *>::Clear()
template void VectorClass<MapSelection *>::Clear();
// gamemd 0x5D0670 DynamicVectorClass<MapSelection *>::Clear()
template void DynamicVectorClass<MapSelection *>::Clear();
// gamemd 0x5D0E60 VectorClass<MapSelection *>::FindItemIndex(MapSelection * const &) const
template int VectorClass<MapSelection *>::FindItemIndex(MapSelection * const &) const;
// gamemd 0x5D0F70 DynamicVectorClass<MapSelection *>::FindItemIndex(MapSelection * const &) const
template int DynamicVectorClass<MapSelection *>::FindItemIndex(MapSelection * const &) const;
// gamemd 0x5D0EA0 VectorClass<MapSelection *>::GetItemIndex(MapSelection * const *) const
// gamemd 0x5D06A0 VectorClass<MapSelection *>::GetItemIndex(MapSelection * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MapSelection *>::GetItemIndex(MapSelection * const *) const;
// gamemd 0x5D06C0 VectorClass<MapSelection *>::GetItem(int) const
template MapSelection * VectorClass<MapSelection *>::GetItem(int) const;

// MapStage *
// gamemd 0x5D18A0 VectorClass<MapStage *>::~VectorClass() (deleting)
// gamemd 0x5D18F0 DynamicVectorClass<MapStage *>::~DynamicVectorClass() (deleting)
template VectorClass<MapStage *>::~VectorClass();
// gamemd 0x5D0FA0 VectorClass<MapStage *>::operator==(VectorClass<MapStage *> const &) const
template bool VectorClass<MapStage *>::operator==(VectorClass<MapStage *> const &) const;
// gamemd 0x5D0FE0 VectorClass<MapStage *>::SetCapacity(int, MapStage * *)
template bool VectorClass<MapStage *>::SetCapacity(int, MapStage * *);
// gamemd 0x5D1120 DynamicVectorClass<MapStage *>::SetCapacity(int, MapStage * *)
template bool DynamicVectorClass<MapStage *>::SetCapacity(int, MapStage * *);
// gamemd 0x5D1090 VectorClass<MapStage *>::Clear()
template void VectorClass<MapStage *>::Clear();
// gamemd 0x5D06D0 DynamicVectorClass<MapStage *>::Clear()
template void DynamicVectorClass<MapStage *>::Clear();
// gamemd 0x5D10C0 VectorClass<MapStage *>::FindItemIndex(MapStage * const &) const
template int VectorClass<MapStage *>::FindItemIndex(MapStage * const &) const;
// gamemd 0x5D11D0 DynamicVectorClass<MapStage *>::FindItemIndex(MapStage * const &) const
template int DynamicVectorClass<MapStage *>::FindItemIndex(MapStage * const &) const;
// gamemd 0x5D1100 VectorClass<MapStage *>::GetItemIndex(MapStage * const *) const
// gamemd 0x5D0700 VectorClass<MapStage *>::GetItemIndex(MapStage * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MapStage *>::GetItemIndex(MapStage * const *) const;
// gamemd 0x5D0720 VectorClass<MapStage *>::GetItem(int) const
template MapStage * VectorClass<MapStage *>::GetItem(int) const;

// MPlayerScoreType *
// gamemd 0x5C5850 VectorClass<MPlayerScoreType *>::~VectorClass() (deleting)
// gamemd 0x5C4FC0 DynamicVectorClass<MPlayerScoreType *>::~DynamicVectorClass() (deleting)
template VectorClass<MPlayerScoreType *>::~VectorClass();
// gamemd 0x5C5130 VectorClass<MPlayerScoreType *>::operator==(VectorClass<MPlayerScoreType *> const &) const
template bool VectorClass<MPlayerScoreType *>::operator==(VectorClass<MPlayerScoreType *> const &) const;
// gamemd 0x5C5170 VectorClass<MPlayerScoreType *>::SetCapacity(int, MPlayerScoreType * *)
template bool VectorClass<MPlayerScoreType *>::SetCapacity(int, MPlayerScoreType * *);
// gamemd 0x5C52B0 DynamicVectorClass<MPlayerScoreType *>::SetCapacity(int, MPlayerScoreType * *)
template bool DynamicVectorClass<MPlayerScoreType *>::SetCapacity(int, MPlayerScoreType * *);
// gamemd 0x5C5220 VectorClass<MPlayerScoreType *>::Clear()
template void VectorClass<MPlayerScoreType *>::Clear();
// gamemd 0x5C5010 DynamicVectorClass<MPlayerScoreType *>::Clear()
template void DynamicVectorClass<MPlayerScoreType *>::Clear();
// gamemd 0x5C5250 VectorClass<MPlayerScoreType *>::FindItemIndex(MPlayerScoreType * const &) const
template int VectorClass<MPlayerScoreType *>::FindItemIndex(MPlayerScoreType * const &) const;
// gamemd 0x5C5360 DynamicVectorClass<MPlayerScoreType *>::FindItemIndex(MPlayerScoreType * const &) const
template int DynamicVectorClass<MPlayerScoreType *>::FindItemIndex(MPlayerScoreType * const &) const;
// gamemd 0x5C5290 VectorClass<MPlayerScoreType *>::GetItemIndex(MPlayerScoreType * const *) const
// gamemd 0x5C5040 VectorClass<MPlayerScoreType *>::GetItemIndex(MPlayerScoreType * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MPlayerScoreType *>::GetItemIndex(MPlayerScoreType * const *) const;
// gamemd 0x5C5060 VectorClass<MPlayerScoreType *>::GetItem(int) const
template MPlayerScoreType * VectorClass<MPlayerScoreType *>::GetItem(int) const;
// (Wave 22a.)
// gamemd 0x5C4F30 DynamicVectorClass<MPlayerScoreType *>::DynamicVectorClass(DynamicVectorClass<MPlayerScoreType *> const &) (as 0x4779E0)
template DynamicVectorClass<MPlayerScoreType *>::DynamicVectorClass(DynamicVectorClass<MPlayerScoreType *> const &);

// MSAnimEntry *
// gamemd 0x5D1940 VectorClass<MSAnimEntry *>::~VectorClass() (deleting)
// gamemd 0x5D1990 DynamicVectorClass<MSAnimEntry *>::~DynamicVectorClass() (deleting)
template VectorClass<MSAnimEntry *>::~VectorClass();
// gamemd 0x5D1200 VectorClass<MSAnimEntry *>::operator==(VectorClass<MSAnimEntry *> const &) const
template bool VectorClass<MSAnimEntry *>::operator==(VectorClass<MSAnimEntry *> const &) const;
// gamemd 0x5D1240 VectorClass<MSAnimEntry *>::SetCapacity(int, MSAnimEntry * *)
template bool VectorClass<MSAnimEntry *>::SetCapacity(int, MSAnimEntry * *);
// gamemd 0x5D1380 DynamicVectorClass<MSAnimEntry *>::SetCapacity(int, MSAnimEntry * *)
template bool DynamicVectorClass<MSAnimEntry *>::SetCapacity(int, MSAnimEntry * *);
// gamemd 0x5D12F0 VectorClass<MSAnimEntry *>::Clear()
template void VectorClass<MSAnimEntry *>::Clear();
// gamemd 0x5D0730 DynamicVectorClass<MSAnimEntry *>::Clear()
template void DynamicVectorClass<MSAnimEntry *>::Clear();
// gamemd 0x5D1320 VectorClass<MSAnimEntry *>::FindItemIndex(MSAnimEntry * const &) const
template int VectorClass<MSAnimEntry *>::FindItemIndex(MSAnimEntry * const &) const;
// gamemd 0x5D1430 DynamicVectorClass<MSAnimEntry *>::FindItemIndex(MSAnimEntry * const &) const
template int DynamicVectorClass<MSAnimEntry *>::FindItemIndex(MSAnimEntry * const &) const;
// gamemd 0x5D1360 VectorClass<MSAnimEntry *>::GetItemIndex(MSAnimEntry * const *) const
// gamemd 0x5D0760 VectorClass<MSAnimEntry *>::GetItemIndex(MSAnimEntry * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MSAnimEntry *>::GetItemIndex(MSAnimEntry * const *) const;
// gamemd 0x5D0780 VectorClass<MSAnimEntry *>::GetItem(int) const
template MSAnimEntry * VectorClass<MSAnimEntry *>::GetItem(int) const;

// MSSfxEntry *
// gamemd 0x5D19E0 VectorClass<MSSfxEntry *>::~VectorClass() (deleting)
// gamemd 0x5D1A30 DynamicVectorClass<MSSfxEntry *>::~DynamicVectorClass() (deleting)
template VectorClass<MSSfxEntry *>::~VectorClass();
// gamemd 0x5D1460 VectorClass<MSSfxEntry *>::operator==(VectorClass<MSSfxEntry *> const &) const
template bool VectorClass<MSSfxEntry *>::operator==(VectorClass<MSSfxEntry *> const &) const;
// gamemd 0x5D14A0 VectorClass<MSSfxEntry *>::SetCapacity(int, MSSfxEntry * *)
template bool VectorClass<MSSfxEntry *>::SetCapacity(int, MSSfxEntry * *);
// gamemd 0x5D15E0 DynamicVectorClass<MSSfxEntry *>::SetCapacity(int, MSSfxEntry * *)
template bool DynamicVectorClass<MSSfxEntry *>::SetCapacity(int, MSSfxEntry * *);
// gamemd 0x5D1550 VectorClass<MSSfxEntry *>::Clear()
template void VectorClass<MSSfxEntry *>::Clear();
// gamemd 0x5D0790 DynamicVectorClass<MSSfxEntry *>::Clear()
template void DynamicVectorClass<MSSfxEntry *>::Clear();
// gamemd 0x5D1580 VectorClass<MSSfxEntry *>::FindItemIndex(MSSfxEntry * const &) const
template int VectorClass<MSSfxEntry *>::FindItemIndex(MSSfxEntry * const &) const;
// gamemd 0x5D1690 DynamicVectorClass<MSSfxEntry *>::FindItemIndex(MSSfxEntry * const &) const
template int DynamicVectorClass<MSSfxEntry *>::FindItemIndex(MSSfxEntry * const &) const;
// gamemd 0x5D15C0 VectorClass<MSSfxEntry *>::GetItemIndex(MSSfxEntry * const *) const
// gamemd 0x5D07C0 VectorClass<MSSfxEntry *>::GetItemIndex(MSSfxEntry * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MSSfxEntry *>::GetItemIndex(MSSfxEntry * const *) const;
// gamemd 0x5D07E0 VectorClass<MSSfxEntry *>::GetItem(int) const
template MSSfxEntry * VectorClass<MSSfxEntry *>::GetItem(int) const;

// MSSfx *
// gamemd 0x5D2D40 VectorClass<MSSfx *>::~VectorClass() (deleting)
// gamemd 0x5D2D90 DynamicVectorClass<MSSfx *>::~DynamicVectorClass() (deleting)
template VectorClass<MSSfx *>::~VectorClass();
// gamemd 0x5D2A40 VectorClass<MSSfx *>::operator==(VectorClass<MSSfx *> const &) const
template bool VectorClass<MSSfx *>::operator==(VectorClass<MSSfx *> const &) const;
// gamemd 0x5D2A80 VectorClass<MSSfx *>::SetCapacity(int, MSSfx * *)
template bool VectorClass<MSSfx *>::SetCapacity(int, MSSfx * *);
// gamemd 0x5D2BC0 DynamicVectorClass<MSSfx *>::SetCapacity(int, MSSfx * *)
template bool DynamicVectorClass<MSSfx *>::SetCapacity(int, MSSfx * *);
// gamemd 0x5D2B30 VectorClass<MSSfx *>::Clear()
template void VectorClass<MSSfx *>::Clear();
// gamemd 0x5D2780 DynamicVectorClass<MSSfx *>::Clear()
template void DynamicVectorClass<MSSfx *>::Clear();
// gamemd 0x5D2B60 VectorClass<MSSfx *>::FindItemIndex(MSSfx * const &) const
template int VectorClass<MSSfx *>::FindItemIndex(MSSfx * const &) const;
// gamemd 0x5D2C70 DynamicVectorClass<MSSfx *>::FindItemIndex(MSSfx * const &) const
template int DynamicVectorClass<MSSfx *>::FindItemIndex(MSSfx * const &) const;
// gamemd 0x5D2BA0 VectorClass<MSSfx *>::GetItemIndex(MSSfx * const *) const
// gamemd 0x5D27B0 VectorClass<MSSfx *>::GetItemIndex(MSSfx * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MSSfx *>::GetItemIndex(MSSfx * const *) const;
// gamemd 0x5D27D0 VectorClass<MSSfx *>::GetItem(int) const
template MSSfx * VectorClass<MSSfx *>::GetItem(int) const;

// MSTextEntry *
// gamemd 0x5D1760 VectorClass<MSTextEntry *>::~VectorClass() (deleting)
// gamemd 0x5D17B0 DynamicVectorClass<MSTextEntry *>::~DynamicVectorClass() (deleting)
template VectorClass<MSTextEntry *>::~VectorClass();
// gamemd 0x5D0AE0 VectorClass<MSTextEntry *>::operator==(VectorClass<MSTextEntry *> const &) const
template bool VectorClass<MSTextEntry *>::operator==(VectorClass<MSTextEntry *> const &) const;
// gamemd 0x5D0B20 VectorClass<MSTextEntry *>::SetCapacity(int, MSTextEntry * *)
template bool VectorClass<MSTextEntry *>::SetCapacity(int, MSTextEntry * *);
// gamemd 0x5D0C60 DynamicVectorClass<MSTextEntry *>::SetCapacity(int, MSTextEntry * *)
template bool DynamicVectorClass<MSTextEntry *>::SetCapacity(int, MSTextEntry * *);
// gamemd 0x5D0BD0 VectorClass<MSTextEntry *>::Clear()
template void VectorClass<MSTextEntry *>::Clear();
// gamemd 0x5D0610 DynamicVectorClass<MSTextEntry *>::Clear()
template void DynamicVectorClass<MSTextEntry *>::Clear();
// gamemd 0x5D0C00 VectorClass<MSTextEntry *>::FindItemIndex(MSTextEntry * const &) const
template int VectorClass<MSTextEntry *>::FindItemIndex(MSTextEntry * const &) const;
// gamemd 0x5D0D10 DynamicVectorClass<MSTextEntry *>::FindItemIndex(MSTextEntry * const &) const
template int DynamicVectorClass<MSTextEntry *>::FindItemIndex(MSTextEntry * const &) const;
// gamemd 0x5D0C40 VectorClass<MSTextEntry *>::GetItemIndex(MSTextEntry * const *) const
// gamemd 0x5D0640 VectorClass<MSTextEntry *>::GetItemIndex(MSTextEntry * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MSTextEntry *>::GetItemIndex(MSTextEntry * const *) const;
// gamemd 0x5D0660 VectorClass<MSTextEntry *>::GetItem(int) const
template MSTextEntry * VectorClass<MSTextEntry *>::GetItem(int) const;

// MultiMission const *
// gamemd 0x5EEEC0 VectorClass<MultiMission const *>::~VectorClass() (deleting)
// gamemd 0x5EEF10 DynamicVectorClass<MultiMission const *>::~DynamicVectorClass() (deleting)
template VectorClass<MultiMission const *>::~VectorClass();
// gamemd 0x5EEC10 VectorClass<MultiMission const *>::operator==(VectorClass<MultiMission const *> const &) const
template bool VectorClass<MultiMission const *>::operator==(VectorClass<MultiMission const *> const &) const;
// gamemd 0x5EEC50 VectorClass<MultiMission const *>::SetCapacity(int, MultiMission const * *)
template bool VectorClass<MultiMission const *>::SetCapacity(int, MultiMission const * *);
// gamemd 0x5EED90 DynamicVectorClass<MultiMission const *>::SetCapacity(int, MultiMission const * *)
template bool DynamicVectorClass<MultiMission const *>::SetCapacity(int, MultiMission const * *);
// gamemd 0x5EED00 VectorClass<MultiMission const *>::Clear()
template void VectorClass<MultiMission const *>::Clear();
// gamemd 0x5EEBB0 DynamicVectorClass<MultiMission const *>::Clear()
template void DynamicVectorClass<MultiMission const *>::Clear();
// gamemd 0x5EED30 VectorClass<MultiMission const *>::FindItemIndex(MultiMission const * const &) const
template int VectorClass<MultiMission const *>::FindItemIndex(MultiMission const * const &) const;
// gamemd 0x5EEE90 DynamicVectorClass<MultiMission const *>::FindItemIndex(MultiMission const * const &) const
template int DynamicVectorClass<MultiMission const *>::FindItemIndex(MultiMission const * const &) const;
// gamemd 0x5EED70 VectorClass<MultiMission const *>::GetItemIndex(MultiMission const * const *) const
// gamemd 0x5EEBE0 VectorClass<MultiMission const *>::GetItemIndex(MultiMission const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MultiMission const *>::GetItemIndex(MultiMission const * const *) const;
// gamemd 0x5EEC00 VectorClass<MultiMission const *>::GetItem(int) const
template MultiMission const * VectorClass<MultiMission const *>::GetItem(int) const;
// (The lobby's mission list, 0x5E6920 and after; wave 22a.)
// gamemd 0x5EEE40 DynamicVectorClass<MultiMission const *>::AddItem(MultiMission const * const &) (as 0x477EC0)
template bool DynamicVectorClass<MultiMission const *>::AddItem(MultiMission const * const &);

// MultiMission *
// gamemd 0x69D590 VectorClass<MultiMission *>::~VectorClass() (deleting)
// gamemd 0x69D5E0 DynamicVectorClass<MultiMission *>::~DynamicVectorClass() (deleting)
template VectorClass<MultiMission *>::~VectorClass();
// gamemd 0x69CD40 VectorClass<MultiMission *>::operator==(VectorClass<MultiMission *> const &) const
template bool VectorClass<MultiMission *>::operator==(VectorClass<MultiMission *> const &) const;
// gamemd 0x69CD80 VectorClass<MultiMission *>::SetCapacity(int, MultiMission * *)
template bool VectorClass<MultiMission *>::SetCapacity(int, MultiMission * *);
// gamemd 0x69CEC0 DynamicVectorClass<MultiMission *>::SetCapacity(int, MultiMission * *)
template bool DynamicVectorClass<MultiMission *>::SetCapacity(int, MultiMission * *);
// gamemd 0x69CE30 VectorClass<MultiMission *>::Clear()
template void VectorClass<MultiMission *>::Clear();
// gamemd 0x69C5A0 DynamicVectorClass<MultiMission *>::Clear()
template void DynamicVectorClass<MultiMission *>::Clear();
// gamemd 0x69CE60 VectorClass<MultiMission *>::FindItemIndex(MultiMission * const &) const
template int VectorClass<MultiMission *>::FindItemIndex(MultiMission * const &) const;
// gamemd 0x69CF70 DynamicVectorClass<MultiMission *>::FindItemIndex(MultiMission * const &) const
template int DynamicVectorClass<MultiMission *>::FindItemIndex(MultiMission * const &) const;
// gamemd 0x69CEA0 VectorClass<MultiMission *>::GetItemIndex(MultiMission * const *) const
// gamemd 0x69C5D0 VectorClass<MultiMission *>::GetItemIndex(MultiMission * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MultiMission *>::GetItemIndex(MultiMission * const *) const;
// gamemd 0x69C5F0 VectorClass<MultiMission *>::GetItem(int) const
template MultiMission * VectorClass<MultiMission *>::GetItem(int) const;

// PhoneEntryClass *
// gamemd 0x69D6D0 VectorClass<PhoneEntryClass *>::~VectorClass() (deleting)
// gamemd 0x69D720 DynamicVectorClass<PhoneEntryClass *>::~DynamicVectorClass() (deleting)
template VectorClass<PhoneEntryClass *>::~VectorClass();
// gamemd 0x69D200 VectorClass<PhoneEntryClass *>::operator==(VectorClass<PhoneEntryClass *> const &) const
template bool VectorClass<PhoneEntryClass *>::operator==(VectorClass<PhoneEntryClass *> const &) const;
// gamemd 0x69D240 VectorClass<PhoneEntryClass *>::SetCapacity(int, PhoneEntryClass * *)
template bool VectorClass<PhoneEntryClass *>::SetCapacity(int, PhoneEntryClass * *);
// gamemd 0x69D380 DynamicVectorClass<PhoneEntryClass *>::SetCapacity(int, PhoneEntryClass * *)
template bool DynamicVectorClass<PhoneEntryClass *>::SetCapacity(int, PhoneEntryClass * *);
// gamemd 0x69D2F0 VectorClass<PhoneEntryClass *>::Clear()
template void VectorClass<PhoneEntryClass *>::Clear();
// gamemd 0x69C660 DynamicVectorClass<PhoneEntryClass *>::Clear()
template void DynamicVectorClass<PhoneEntryClass *>::Clear();
// gamemd 0x69D320 VectorClass<PhoneEntryClass *>::FindItemIndex(PhoneEntryClass * const &) const
template int VectorClass<PhoneEntryClass *>::FindItemIndex(PhoneEntryClass * const &) const;
// gamemd 0x69D430 DynamicVectorClass<PhoneEntryClass *>::FindItemIndex(PhoneEntryClass * const &) const
template int DynamicVectorClass<PhoneEntryClass *>::FindItemIndex(PhoneEntryClass * const &) const;
// gamemd 0x69D360 VectorClass<PhoneEntryClass *>::GetItemIndex(PhoneEntryClass * const *) const
// gamemd 0x69C690 VectorClass<PhoneEntryClass *>::GetItemIndex(PhoneEntryClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<PhoneEntryClass *>::GetItemIndex(PhoneEntryClass * const *) const;
// gamemd 0x69C6B0 VectorClass<PhoneEntryClass *>::GetItem(int) const
template PhoneEntryClass * VectorClass<PhoneEntryClass *>::GetItem(int) const;

// ShadowControlClass *
// gamemd 0x6DCCD0 VectorClass<ShadowControlClass *>::~VectorClass() (deleting)
// gamemd 0x6DCD20 DynamicVectorClass<ShadowControlClass *>::~DynamicVectorClass() (deleting)
template VectorClass<ShadowControlClass *>::~VectorClass();
// gamemd 0x6DC9D0 VectorClass<ShadowControlClass *>::operator==(VectorClass<ShadowControlClass *> const &) const
template bool VectorClass<ShadowControlClass *>::operator==(VectorClass<ShadowControlClass *> const &) const;
// gamemd 0x6DCA10 VectorClass<ShadowControlClass *>::SetCapacity(int, ShadowControlClass * *)
template bool VectorClass<ShadowControlClass *>::SetCapacity(int, ShadowControlClass * *);
// gamemd 0x6DCB50 DynamicVectorClass<ShadowControlClass *>::SetCapacity(int, ShadowControlClass * *)
template bool DynamicVectorClass<ShadowControlClass *>::SetCapacity(int, ShadowControlClass * *);
// gamemd 0x6DCAC0 VectorClass<ShadowControlClass *>::Clear()
template void VectorClass<ShadowControlClass *>::Clear();
// gamemd 0x6DC580 DynamicVectorClass<ShadowControlClass *>::Clear()
template void DynamicVectorClass<ShadowControlClass *>::Clear();
// gamemd 0x6DCAF0 VectorClass<ShadowControlClass *>::FindItemIndex(ShadowControlClass * const &) const
template int VectorClass<ShadowControlClass *>::FindItemIndex(ShadowControlClass * const &) const;
// gamemd 0x6DCC00 DynamicVectorClass<ShadowControlClass *>::FindItemIndex(ShadowControlClass * const &) const
template int DynamicVectorClass<ShadowControlClass *>::FindItemIndex(ShadowControlClass * const &) const;
// gamemd 0x6DCB30 VectorClass<ShadowControlClass *>::GetItemIndex(ShadowControlClass * const *) const
// gamemd 0x6DC5B0 VectorClass<ShadowControlClass *>::GetItemIndex(ShadowControlClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<ShadowControlClass *>::GetItemIndex(ShadowControlClass * const *) const;
// gamemd 0x6DC5D0 VectorClass<ShadowControlClass *>::GetItem(int) const
template ShadowControlClass * VectorClass<ShadowControlClass *>::GetItem(int) const;

// tConnInfoStruct *
// gamemd 0x7AD370 VectorClass<tConnInfoStruct *>::~VectorClass() (deleting)
// gamemd 0x7AD3C0 DynamicVectorClass<tConnInfoStruct *>::~DynamicVectorClass() (deleting)
template VectorClass<tConnInfoStruct *>::~VectorClass();
// gamemd 0x7AD090 VectorClass<tConnInfoStruct *>::operator==(VectorClass<tConnInfoStruct *> const &) const
template bool VectorClass<tConnInfoStruct *>::operator==(VectorClass<tConnInfoStruct *> const &) const;
// gamemd 0x7AD0D0 VectorClass<tConnInfoStruct *>::SetCapacity(int, tConnInfoStruct * *)
template bool VectorClass<tConnInfoStruct *>::SetCapacity(int, tConnInfoStruct * *);
// gamemd 0x7AD210 DynamicVectorClass<tConnInfoStruct *>::SetCapacity(int, tConnInfoStruct * *)
template bool DynamicVectorClass<tConnInfoStruct *>::SetCapacity(int, tConnInfoStruct * *);
// gamemd 0x7AD180 VectorClass<tConnInfoStruct *>::Clear()
template void VectorClass<tConnInfoStruct *>::Clear();
// gamemd 0x7AC970 DynamicVectorClass<tConnInfoStruct *>::Clear()
template void DynamicVectorClass<tConnInfoStruct *>::Clear();
// gamemd 0x7AD1B0 VectorClass<tConnInfoStruct *>::FindItemIndex(tConnInfoStruct * const &) const
template int VectorClass<tConnInfoStruct *>::FindItemIndex(tConnInfoStruct * const &) const;
// gamemd 0x7AD2C0 DynamicVectorClass<tConnInfoStruct *>::FindItemIndex(tConnInfoStruct * const &) const
template int DynamicVectorClass<tConnInfoStruct *>::FindItemIndex(tConnInfoStruct * const &) const;
// gamemd 0x7AD1F0 VectorClass<tConnInfoStruct *>::GetItemIndex(tConnInfoStruct * const *) const
// gamemd 0x7AC9A0 VectorClass<tConnInfoStruct *>::GetItemIndex(tConnInfoStruct * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<tConnInfoStruct *>::GetItemIndex(tConnInfoStruct * const *) const;
// gamemd 0x7AC9C0 VectorClass<tConnInfoStruct *>::GetItem(int) const
template tConnInfoStruct * VectorClass<tConnInfoStruct *>::GetItem(int) const;

// IsometricTileTypeClass::TileInsertType *
// gamemd 0x54A7B0 VectorClass<IsometricTileTypeClass::TileInsertType *>::~VectorClass() (deleting)
// gamemd 0x54A800 DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::~DynamicVectorClass() (deleting)
template VectorClass<IsometricTileTypeClass::TileInsertType *>::~VectorClass();
// gamemd 0x54A4B0 VectorClass<IsometricTileTypeClass::TileInsertType *>::operator==(VectorClass<IsometricTileTypeClass::TileInsertType *> const &) const
template bool VectorClass<IsometricTileTypeClass::TileInsertType *>::operator==(VectorClass<IsometricTileTypeClass::TileInsertType *> const &) const;
// gamemd 0x54A4F0 VectorClass<IsometricTileTypeClass::TileInsertType *>::SetCapacity(int, IsometricTileTypeClass::TileInsertType * *)
template bool VectorClass<IsometricTileTypeClass::TileInsertType *>::SetCapacity(int, IsometricTileTypeClass::TileInsertType * *);
// gamemd 0x54A630 DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::SetCapacity(int, IsometricTileTypeClass::TileInsertType * *)
template bool DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::SetCapacity(int, IsometricTileTypeClass::TileInsertType * *);
// gamemd 0x54A5A0 VectorClass<IsometricTileTypeClass::TileInsertType *>::Clear()
template void VectorClass<IsometricTileTypeClass::TileInsertType *>::Clear();
// gamemd 0x54A1F0 DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::Clear()
template void DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::Clear();
// gamemd 0x54A5D0 VectorClass<IsometricTileTypeClass::TileInsertType *>::FindItemIndex(IsometricTileTypeClass::TileInsertType * const &) const
template int VectorClass<IsometricTileTypeClass::TileInsertType *>::FindItemIndex(IsometricTileTypeClass::TileInsertType * const &) const;
// gamemd 0x54A6E0 DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::FindItemIndex(IsometricTileTypeClass::TileInsertType * const &) const
template int DynamicVectorClass<IsometricTileTypeClass::TileInsertType *>::FindItemIndex(IsometricTileTypeClass::TileInsertType * const &) const;
// gamemd 0x54A610 VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItemIndex(IsometricTileTypeClass::TileInsertType * const *) const
// gamemd 0x54A220 VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItemIndex(IsometricTileTypeClass::TileInsertType * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItemIndex(IsometricTileTypeClass::TileInsertType * const *) const;
// gamemd 0x54A240 VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItem(int) const
template IsometricTileTypeClass::TileInsertType * VectorClass<IsometricTileTypeClass::TileInsertType *>::GetItem(int) const;

// The constructors of 0x401000-0x4FFFFF (wave 17b, lower range), each the
// template body of runtime/vectorclass.h again (read in the pseudocode: the
// fields zeroed, Capacity and IsInitialized set, the instantiation's
// vtable stored, then the given storage or a new block of capacity * 4
// bytes recorded as owned; some test the given storage first, some the
// other way round, with the same result). The DynamicVectorClass one then
// stores its own vtable, Count 0 and CapacityIncrement 10.
struct ControlNode;
class FoggedObjectClass;
class TechnoTypeClass;
// gamemd 0x42DC50 VectorClass<unsigned int>::VectorClass(int, unsigned int *)
template VectorClass<unsigned int>::VectorClass(int, unsigned int *);
// gamemd 0x473140 VectorClass<ControlNode *>::VectorClass(int, ControlNode * *)
template VectorClass<ControlNode *>::VectorClass(int, ControlNode * *);
// gamemd 0x488080 VectorClass<FoggedObjectClass *>::VectorClass(int, FoggedObjectClass * *)
template VectorClass<FoggedObjectClass *>::VectorClass(int, FoggedObjectClass * *);
// gamemd 0x49F090 VectorClass<DynamicVectorClass<char *> *>::VectorClass(int, DynamicVectorClass<char *> * *)
template VectorClass<DynamicVectorClass<char *> *>::VectorClass(int, DynamicVectorClass<char *> * *);
// gamemd 0x49ECD0 DynamicVectorClass<DynamicVectorClass<char *> *>::DynamicVectorClass(int, DynamicVectorClass<char *> * *)
template DynamicVectorClass<DynamicVectorClass<char *> *>::DynamicVectorClass(int, DynamicVectorClass<char *> * *);
// gamemd 0x4A4E30 VectorClass<DDSurfaceDesc *>::VectorClass(int, DDSurfaceDesc * *)
template VectorClass<DDSurfaceDesc *>::VectorClass(int, DDSurfaceDesc * *);
// gamemd 0x4BA2F0 VectorClass<ButtonFadeEffect *>::VectorClass(int, ButtonFadeEffect * *)
template VectorClass<ButtonFadeEffect *>::VectorClass(int, ButtonFadeEffect * *);
// gamemd 0x4BA340 VectorClass<CrossDissolveEffect *>::VectorClass(int, CrossDissolveEffect * *)
template VectorClass<CrossDissolveEffect *>::VectorClass(int, CrossDissolveEffect * *);
// gamemd 0x4CABF0 VectorClass<TechnoTypeClass const *>::VectorClass(int, TechnoTypeClass const * *)
template VectorClass<TechnoTypeClass const *>::VectorClass(int, TechnoTypeClass const * *);
// gamemd 0x4F2C00 VectorClass<GraphicMenuItem *>::VectorClass(int, GraphicMenuItem * *)
template VectorClass<GraphicMenuItem *>::VectorClass(int, GraphicMenuItem * *);

// AddItem, the template body again (read in the disassembly: grow by
// CapacityIncrement through the vtable's SetCapacity when full, the storage
// being the vector's own or none, then store and count). 0x4A7FE0 sits among
// DiskLaserClass *'s members; FootClass::Mission_AreaGuard calls the same
// address for its own four-byte list (the linker kept one copy of the
// identical bodies). 0x4E0C40 copies the eight-byte element word by word.
class DiskLaserClass;
// gamemd 0x42D830 DynamicVectorClass<unsigned int>::AddItem(unsigned int const &)
template bool DynamicVectorClass<unsigned int>::AddItem(unsigned int const &);
// gamemd 0x4A7FE0 DynamicVectorClass<DiskLaserClass *>::AddItem(DiskLaserClass * const &)
template bool DynamicVectorClass<DiskLaserClass *>::AddItem(DiskLaserClass * const &);
// gamemd 0x4E0C40 DynamicVectorClass<DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *>>::AddItem(DiscreteDistributionClass<CellClass>::DistributionObject<CellClass *> const &)
template bool DynamicVectorClass<CellDistributionObject>::AddItem(CellDistributionObject const &);

// gamemd 0x41C490 WaypointClass::~WaypointClass() (vector deleting) (?)
void * Delete_Waypoints(WaypointClass * items, unsigned flags)
{
	if ((flags & 2) == 0) {
		// The one waypoint's destructor (0x763720) does nothing.
		if ((flags & 1) != 0) {
			::operator delete(items); // 0x7C8B3D
		}
		return items;
	}
	int * const block = reinterpret_cast<int *>(items) - 1;
	// The count (*block) waypoints' destructors, last to first: 0x763720
	// each, which does nothing.
	if ((flags & 1) != 0) {
		::operator delete(block);
	}
	return block;
}

// gamemd 0x6AC890 Delete_Plain_Items(void *, unsigned) (?)
// (?) no caller in the executable.
void * Delete_Plain_Items(void * items, unsigned flags)
{
	if ((flags & 2) == 0) {
		if ((flags & 1) != 0) {
			::operator delete(items); // 0x7C8B3D
		}
		return items;
	}
	int * const block = static_cast<int *>(items) - 1;
	// The executable reads the count (*block) and keeps it less one, for a
	// loop of destructors that do nothing.
	if ((flags & 1) != 0) {
		::operator delete(block);
	}
	return block;
}

// gamemd 0x40B010 Delete_Wstrings(Wstring *, unsigned) (?)
void * Delete_Wstrings(Wstring * items, unsigned flags)
{
	if ((flags & 2) == 0) {
		items->~Wstring(); // 0x7B46F0
		if ((flags & 1) != 0) {
			::operator delete(static_cast<void *>(items)); // 0x7C8B3D
		}
		return items;
	}
	int * const block = reinterpret_cast<int *>(items) - 1;
	// `dec; js` skips a count of 0 or less; then count destructors, the
	// last string first.
	int const count = *block;
	for (int i = count - 1; i >= 0; --i) {
		items[i].~Wstring();
	}
	if ((flags & 1) != 0) {
		::operator delete(static_cast<void *>(block));
	}
	return block;
}

#include "wol/wdt.h"

// gamemd 0x538A20 Delete_Territory_Ptrs(rc_ptr<WDTTerritory> *, unsigned) (?)
void * Delete_Territory_Ptrs(rc_ptr<WDTTerritory> * items, unsigned flags)
{
	if ((flags & 2) == 0) {
		items->~rc_ptr(); // 0x7EBFA4 stored; 0x65D460
		if ((flags & 1) != 0) {
			::operator delete(static_cast<void *>(items)); // 0x7C8B3D
		}
		return items;
	}
	int * const block = reinterpret_cast<int *>(items) - 1;
	// `dec; js` skips a count of 0 or less; then count destructors, the
	// last pointer first.
	int const count = *block;
	for (int i = count - 1; i >= 0; --i) {
		items[i].~rc_ptr();
	}
	if ((flags & 1) != 0) {
		::operator delete(static_cast<void *>(block));
	}
	return block;
}
