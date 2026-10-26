// Index buffer manager (LS3DF.dll, game 1.2). Class, struct and method names from LS3D publics; the file name
// and the member names are guesses. LS3DF keeps the used blocks in a C_list (LS3D: std::list).

#ifndef __IBMANAGER_H
#define __IBMANAGER_H

#include <windows.h>
#include <string.h>
#include <d3d8.h>
#ifndef GHIDRA_TYPES
#include <set>
#endif
#include "C_list.h"

#ifdef GHIDRA_TYPES
struct C_IBuffer;             //the C parser knows no class (only a pointer is needed here)
#else
class C_IBuffer;
#endif

//----------------------------
                              //part of an index buffer given to a user (LS3D name)
struct COMPLETE_IB_STRUCT{
   C_IBuffer *ibuffer;        //NULL = nothing allocated
   IDirect3DIndexBuffer8 *ib;
   unsigned int base_index;   //first index of the buffer
#ifndef GHIDRA_TYPES
                              //memset: storing the members one by one gives other code
   void Clear(){ memset(this, 0, sizeof(COMPLETE_IB_STRUCT)); }
#endif
};

#ifndef GHIDRA_TYPES

//----------------------------
                              //block of indices in a C_IBuffer (LS3D name)
struct IBBlock{
   COMPLETE_IB_STRUCT *owner; //user of a used block, NULL for a free block
   unsigned int start;        //first index
   unsigned int size;         //number of indices

   IBBlock(unsigned int start1, unsigned int size1):
      owner(NULL),
      start(start1),
      size(size1)
   {}
};

//----------------------------
                              //sorts blocks by size (LS3D name)
template<class T>
struct IBBlock_Less{
   bool operator()(const T &b1, const T &b2) const{ return (b1->size < b2->size); }
};

//----------------------------
                              //one D3D index buffer, split into blocks (LS3D name)
class C_IBuffer{
public:
   BYTE *m_pData;             //locked memory, NULL = not locked
   DWORD m_LockFlags;         //D3DLOCK_... of the last Lock
   DWORD m_Usage;             //D3DUSAGE_...
   D3DPOOL m_Pool;
   IDirect3DIndexBuffer8 *m_pIB;
   std::multiset<IBBlock*, IBBlock_Less<IBBlock*> > m_FreeBlocks;
   C_list<IBBlock*> m_UsedBlocks;
   unsigned int m_Size;       //number of indices
   unsigned int m_FreeSize;   //number of free indices
   int m_LockedIndex;         //index in cIBMan.m_LockedIBuffers, -1 = not there

   C_IBuffer():
      m_UsedBlocks(32)
   {
      m_pData = NULL;
      m_LockFlags = 0;
      m_Usage = 0;
      m_pIB = NULL;
      m_Size = 0;
      m_FreeSize = 0;
      m_Pool = D3DPOOL_MANAGED;
      m_LockedIndex = -1;
                              //the reference gives LS3DF's code in C_IBManager::m_Alloc (no natural form found)
      C_list<IBBlock*> &used = m_UsedBlocks;
      used.set_grow(256);
      used.reserve(256);
   }

//----------------------------
                              //release the buffer; the users of used blocks get an empty COMPLETE_IB_STRUCT
   ~C_IBuffer();

//----------------------------
                              //create the D3D buffer (at least 0x10000 indices) and lock it
   bool m_Init(unsigned int usage, unsigned int size);

//----------------------------
                              //allocate 'size' indices for 'cs'; returns the first index or -1 if there is no
                              // free block that big
   unsigned int m_Alloc(unsigned int size, COMPLETE_IB_STRUCT &cs);

//----------------------------
                              //free the used block starting at 'start' and merge it with free neighbours;
                              // returns false if there is no such block
   bool m_Free(unsigned int start);

//----------------------------
                              //lock the buffer (D3DLOCK_... flags) if needed and add it to the locked buffers;
                              // returns index 'first'
   inline WORD *m_Lock(unsigned int first, DWORD flags);

//----------------------------
                              //unlock the buffer and remove it from the locked buffers
   inline void m_Unlock();
};

//----------------------------
                              //sorts index buffers by free size (LS3D name)
template<class T>
struct C_IBuffer_Less{
   bool operator()(const T &b1, const T &b2) const{ return (b1->m_FreeSize < b2->m_FreeSize); }
};

//----------------------------
                              //all index buffers (LS3D name)
class C_IBManager{
public:
   C_list<C_IBuffer*> m_LockedIBuffers;
   std::multiset<C_IBuffer*, C_IBuffer_Less<C_IBuffer*> > m_IBuffers;

   C_IBManager();

//----------------------------

   ~C_IBManager();

//----------------------------
                              //allocate 'size' indices in a buffer with 'usage' (D3DUSAGE_...); makes a new
                              // buffer if needed
   bool m_Alloc(unsigned int usage, unsigned int size, COMPLETE_IB_STRUCT &cs);

//----------------------------
                              //free the indices of 'cs'
   void m_Free(COMPLETE_IB_STRUCT &cs);

//----------------------------
                              //unlock all locked buffers
   void m_UnlockAllIBuffers();

//----------------------------
                              //release the buffers without used blocks
   void m_FreeAllUnusedIBuffers();

//----------------------------
                              //release all buffers
   void m_FreeAllIBuffers();

//----------------------------
                              //release the buffers in D3DPOOL_DEFAULT (before a device reset; not in LS3D,
                              // name is a guess after LS3D's C_VBManager::m_FreeAllVRAMVBuffers)
   void m_FreeAllVRAMIBuffers();
};

extern C_IBManager cIBMan;

//----------------------------

inline WORD *C_IBuffer::m_Lock(unsigned int first, DWORD flags){
   if(m_pData){
                              //a read-only lock is locked again only for writing
      if(!(m_LockFlags&D3DLOCK_READONLY) || (flags&D3DLOCK_READONLY))
         return (WORD*)m_pData + first;
      m_pIB->Unlock();
   }
   m_LockFlags = flags;
   m_pIB->Lock(0, 0, &m_pData, flags);
   if(m_LockedIndex < 0){
      m_LockedIndex = cIBMan.m_LockedIBuffers.size();
      cIBMan.m_LockedIBuffers.push_back(this);
   }
   return (WORD*)m_pData + first;
}

//----------------------------

inline void C_IBuffer::m_Unlock(){
   if(!m_pData)
      return;
   m_pIB->Unlock();
                              //LS3DF locks and unlocks a written buffer once more
   if(!(m_LockFlags&D3DLOCK_READONLY)){
      m_pIB->Lock(0, 0, &m_pData, 0);
      m_pIB->Unlock();
   }
   m_pData = NULL;
   C_list<C_IBuffer*> &locked = cIBMan.m_LockedIBuffers;
   locked[locked.size() - 1]->m_LockedIndex = m_LockedIndex;
   locked.fast_remove(m_LockedIndex);
   m_LockedIndex = -1;
}

#endif   //!GHIDRA_TYPES

#endif
