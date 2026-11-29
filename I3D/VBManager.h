// Vertex buffer manager (LS3DF.dll, game 1.2). Class, struct and method names from LS3D publics; the file name and
// member names are guesses.
// A C_VBuffer is one D3D vertex buffer split into blocks; C_VBManager keeps all buffers and gives out blocks.

#ifndef __VBMANAGER_H
#define __VBMANAGER_H

#include <string.h>
#include <d3d8.h>
#ifndef GHIDRA_TYPES
#pragma warning(disable: 4786)   //debug info names longer than 255 characters (STL)
#include <set>
#endif
#include "C_list.h"
#include "IGraph\IGraph_i.h"

#ifdef GHIDRA_TYPES
struct C_VBuffer;             //the C parser knows no class (only a pointer is needed here)
#else
class C_VBuffer;
#endif

                              //vertices allocated by C_VBManager::m_Alloc
struct COMPLETE_VB_STRUCT{
   C_VBuffer *vbuf;           //owner of the block
   IDirect3DVertexBuffer8 *vb;
   unsigned int base_index;   //first vertex of the block in vb
#ifndef GHIDRA_TYPES
                              //memset: storing the members one by one gives other code
   void Clear(){ memset(this, 0, sizeof(COMPLETE_VB_STRUCT)); }
#endif
};

#ifndef GHIDRA_TYPES

                              //range of vertices in a C_VBuffer
struct VBBlock{
   COMPLETE_VB_STRUCT *owner; //user of the block; NULL for a free block
   unsigned int first_vertex;
   unsigned int num_vertices;

   VBBlock(unsigned int first, unsigned int num):
      owner(NULL),
      first_vertex(first),
      num_vertices(num)
   {}
};

                              //sorts blocks by size
template<class T>
struct VBBlock_Less{
   bool operator()(const T &b1, const T &b2) const{
      return (b1->num_vertices < b2->num_vertices);
   }
};

                              //sorts buffers by free space
template<class T>
struct C_VBuffer_Less{
   bool operator()(const T &vb1, const T &vb2) const{
      return (vb1->m_NumFreeVertices < vb2->m_NumFreeVertices);
   }
};

//----------------------------

class C_VBManager{
public:
   C_list<C_VBuffer*> m_LockedVBuffers;
   std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> > m_VBuffers;

   C_VBManager();

//----------------------------
   ~C_VBManager();

//----------------------------
                              //allocate num_vertices in a buffer with the same fvf and usage (a new buffer when
                              // new_buffer is true or none has room); false = out of memory
   bool m_Alloc(unsigned int fvf, unsigned int usage, unsigned int stride, unsigned int num_vertices,
      COMPLETE_VB_STRUCT &vb_struct, VERTEX_FORMAT vertex_format, bool new_buffer);

//----------------------------
                              //free vertices allocated by m_Alloc (LS3D has m_Free(unsigned int, IDirect3DVertexBuffer8*))
   void m_Free(COMPLETE_VB_STRUCT &vb_struct);

//----------------------------
   void m_UnlockAllVBuffers();

//----------------------------
                              //free vbuf if it is unused; NULL = free all unused buffers (LS3D has no parameter)
   void m_FreeAllUnusedVBuffers(C_VBuffer *vbuf = NULL);

//----------------------------
   void m_FreeAllVBuffers();

//----------------------------
                              //free all buffers in D3DPOOL_DEFAULT
   void m_FreeAllVRAMVBuffers();
};

extern C_VBManager cVBMan;

//----------------------------

class C_VBuffer{
public:
   void *m_LockedData;        //data of vb while it is locked, else NULL
   unsigned int m_LockFlags;  //D3DLOCK_... of the last m_Lock
   unsigned int m_FVF;
   VERTEX_FORMAT m_VertexFormat;
   D3DPOOL m_Pool;
   unsigned int m_Usage;      //D3DUSAGE_...
   unsigned int m_Stride;     //size of one vertex
   IDirect3DVertexBuffer8 *m_VB;
   std::multiset<VBBlock*, VBBlock_Less<VBBlock*> > m_FreeBlocks;
   C_list<VBBlock*> m_UsedBlocks;
   unsigned int m_NumVertices;
   unsigned int m_NumFreeVertices;
   int m_LockIndex;           //index in cVBMan.m_LockedVBuffers, -1 = not there

   C_VBuffer();

//----------------------------
                              //free all blocks (clears their COMPLETE_VB_STRUCT) and the D3D buffer
   ~C_VBuffer();

//----------------------------
                              //create the D3D buffer with room for at least min_vertices (and at least 128 KB) and lock it;
                              // false = out of video memory (reported by ReportError)
   bool m_Init(unsigned int fvf, unsigned int usage, unsigned int stride, unsigned int min_vertices,
      VERTEX_FORMAT vertex_format);

//----------------------------
                              //allocate num_vertices for owner (a COMPLETE_VB_STRUCT); returns the first vertex,
                              // or -1 when no free block is big enough
   unsigned int m_Alloc(unsigned int num_vertices, void *owner);

//----------------------------
                              //free the block starting at first_vertex and join it with free neighbours;
                              // frees the whole buffer when it gets unused; false = no such block
   bool m_Free(unsigned int first_vertex);

//----------------------------
                              //lock the buffer (D3DLOCK_... flags) if needed and add it to the locked buffers;
                              // returns vertex 'first' (LS3D name)
   inline BYTE *m_Lock(unsigned int first, DWORD flags);

//----------------------------
                              //unlock the buffer and remove it from the locked buffers (LS3D name)
   inline void m_Unlock();
};


//----------------------------
// LS3DF 0x1000af80
inline BYTE *C_VBuffer::m_Lock(unsigned int first, DWORD flags){
   if(m_LockedData){
                              //a read-only lock is locked again only for writing
      if(!(m_LockFlags&D3DLOCK_READONLY) || (flags&D3DLOCK_READONLY))
         return (BYTE*)m_LockedData + m_Stride * first;
      m_VB->Unlock();
   }
   m_LockFlags = flags;
   m_VB->Lock(0, 0, (BYTE**)&m_LockedData, flags);
   if(m_LockIndex < 0){
      m_LockIndex = cVBMan.m_LockedVBuffers.size();
      cVBMan.m_LockedVBuffers.push_back(this);
   }
   return (BYTE*)m_LockedData + m_Stride * first;
}

//----------------------------
// LS3DF 0x1000b060
inline void C_VBuffer::m_Unlock(){
   if(!m_LockedData)
      return;
   m_VB->Unlock();
   m_LockedData = NULL;
   cVBMan.m_LockedVBuffers[cVBMan.m_LockedVBuffers.size() - 1]->m_LockIndex = m_LockIndex;
   cVBMan.m_LockedVBuffers.fast_remove(m_LockIndex);
   m_LockIndex = -1;
}

#endif   //!GHIDRA_TYPES

#endif
