#pragma once

class FileClass;

// (?) The executable's second copy of FileClass::ReadWholeFile (0x4A3890),
// at 0x4A3BB0 (wave 22b, lower range). Nothing calls it and no vtable holds
// it; it reads a FileClass through the same slots. Named by behavior.
namespace WholeFile {

// (?) The whole of `file` in a block from operator new, null when the file
// does not exist (slot 5, Exists(false)): its size asked (slot 11), a block
// of that many bytes allocated (0x7C8E17, null when it cannot be had) and
// the file read into it (slot 9). Unlike 0x4A3890 the executable reads
// without checking the block, into a null one too (FIX WholeFileNullBlock
// in the body reads nothing then; the block, null, is the answer either
// way). The caller frees the block. A __thiscall on the file.
void * Read(FileClass & file);

} // namespace WholeFile
