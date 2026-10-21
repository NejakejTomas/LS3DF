#ifndef NO_LINE_DIRECTIVES
#line 3 "C:\\MyProjects\\engine8\\I3D\\IBManager.cpp"
#endif
// Index buffer manager (LS3DF.dll, game 1.2). See IBManager.h.

#include <windows.h>
#include <string.h>
#include <d3d8.h>
#include <dxerr8.h>
#include "LS3D.h"
#include "I3D\I3d_frame.h"
#include "I3D\I3d_driver.h"
#include "IGraph\IGraph_i.h"
#include "I3D\IBManager.h"

//not 100%: LS3DF's dynamic initializer has the constructor call and the atexit call
// in one function; ours calls two helpers (compiler-generated)
// LS3DF 0x1005aad0 `dynamic initializer for 'cIBMan''
// LS3DF 0x1005aaf0 `dynamic atexit destructor for 'cIBMan''
C_IBManager cIBMan;           //LS3DF 0x101b50f8

typedef std::multiset<IBBlock*, IBBlock_Less<IBBlock*> > C_block_set;
typedef std::multiset<C_IBuffer*, C_IBuffer_Less<C_IBuffer*> > C_ibuffer_set;

//----------------------------

//not 100%: LS3DF inlines ++it of the free block loop (only _Min is called), we call
// _Inc; so the inline decisions in the member destructors differ too (6 variants)
// LS3DF 0x1005abf0
C_IBuffer::~C_IBuffer(){
                              //the users lose their blocks
   IBBlock **blocks = m_UsedBlocks.begin();
   for(int i = m_UsedBlocks.size(); i--; blocks++){
      memset((*blocks)->owner, 0, sizeof(COMPLETE_IB_STRUCT));
      delete *blocks;
   }
   for(C_block_set::iterator it = m_FreeBlocks.begin(); it != m_FreeBlocks.end(); ++it)
      delete *it;

   if(m_pData){
      m_pIB->Unlock();
      if(!(m_LockFlags&D3DLOCK_READONLY)){
         m_pIB->Lock(0, 0, &m_pData, 0);
         m_pIB->Unlock();
      }
      m_pData = NULL;
                              //remove from the locked buffers, the last one takes our place
      C_list<C_IBuffer*> &locked = cIBMan.m_LockedIBuffers;
      locked[locked.size() - 1]->m_LockedIndex = m_LockedIndex;
      locked.fast_remove(m_LockedIndex);
      m_LockedIndex = -1;
   }
   if(m_pIB)
      m_pIB->Release();
   pI3DDriver->m_RecomputeUsedVRAM();
}

//----------------------------

// LS3DF 0x1005ae00
bool C_IBuffer::m_Init(unsigned int usage, unsigned int size){
   m_Usage = usage;
   if(size < 0x10000)
      size = 0x10000;
   m_Size = size;
   m_FreeSize = size;
   if(!(usage&D3DUSAGE_DYNAMIC) && (usage&D3DUSAGE_SOFTWAREPROCESSING))
      m_Pool = D3DPOOL_MANAGED;
   else
      m_Pool = D3DPOOL_DEFAULT;

   HRESULT hr = m_pD3DDevice8->CreateIndexBuffer(size * 2, usage, D3DFMT_INDEX16, m_Pool, &m_pIB);
   if(FAILED(hr)){
                              //free some managed memory and try again, then try in managed memory
      m_pD3DDevice8->ResourceManagerDiscardBytes(0);
      hr = m_pD3DDevice8->CreateIndexBuffer(m_Size * 2, m_Usage, D3DFMT_INDEX16, m_Pool, &m_pIB);
      if(FAILED(hr)){
         m_Pool = D3DPOOL_MANAGED;
         hr = m_pD3DDevice8->CreateIndexBuffer(m_Size * 2, m_Usage, D3DFMT_INDEX16, m_Pool, &m_pIB);
         if(FAILED(hr)){
                              //line of the original source (__LINE__ in the message; #line gives
                              // original line - 1 to the #endif after it)
#ifndef NO_LINE_DIRECTIVES
#line 128
#endif
            dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!", DXGetErrorString8(hr), __FILE__, __LINE__);
            m_pIB = NULL;
            ReportError(I3DERR_OUTOFMEM, 3);
            return false;
         }
      }
   }
   m_FreeBlocks.insert(new IBBlock(0, m_Size));
   pI3DDriver->m_RecomputeUsedVRAM();
   m_pIB->Lock(0, 0, &m_pData, (m_Usage&D3DUSAGE_DYNAMIC) ? D3DLOCK_DISCARD : 0);

   C_list<C_IBuffer*> &locked = cIBMan.m_LockedIBuffers;
   m_LockedIndex = locked.size();
   locked.push_back(this);
   return true;
}

//----------------------------

// LS3DF 0x1005aff0
unsigned int C_IBuffer::m_Alloc(unsigned int size, COMPLETE_IB_STRUCT &cs){
   for(C_block_set::iterator it = m_FreeBlocks.begin(); it != m_FreeBlocks.end(); ++it){
      IBBlock *block = *it;
      int rest = block->size - size;
      if(rest >= 0){
         block->owner = &cs;
         m_UsedBlocks.push_back(block);
         m_FreeBlocks.erase(it);
         block->size = size;
         m_FreeSize -= size;
         if(rest > 0)
            m_FreeBlocks.insert(new IBBlock(block->start + size, rest));
         return block->start;
      }
   }
   return (unsigned int)-1;
}

//----------------------------

#define MERGED_NEXT 1         //merged with the free block behind
#define MERGED_PREV 2         //merged with the free block before

//not 100%: LS3DF keeps 'merged' in bl, 'merged_start' and 'block' on the stack;
// we keep 'merged_start' in ebx and 'merged' on the stack (7 variants tried)
// LS3DF 0x1005b1b0
bool C_IBuffer::m_Free(unsigned int start){
   IBBlock **blocks = m_UsedBlocks.begin();
   for(int i = 0; i < m_UsedBlocks.size(); i++, blocks++){
      IBBlock *block = *blocks;
      if(block->start != start)
         continue;
      m_FreeSize += block->size;
      m_UsedBlocks.fast_remove(i);
                              //merge with the free neighbours
      unsigned int merged_start = block->start;
      unsigned int merged_size = block->size;
      byte merged = 0;
      do{
         C_block_set::iterator it;
         for(it = m_FreeBlocks.begin(); ; ++it){
            if(it == m_FreeBlocks.end())
               goto done;
            IBBlock *free_block = *it;
            if(free_block->start == merged_start + merged_size){
               merged_size += free_block->size;
               m_FreeBlocks.erase(it);
               delete free_block;
               merged |= MERGED_NEXT;
               break;
            }
            if(free_block->start + free_block->size == merged_start){
               merged_start = free_block->start;
               merged_size += free_block->size;
               m_FreeBlocks.erase(it);
               delete free_block;
               merged |= MERGED_PREV;
               break;
            }
         }
      }while(merged != (MERGED_NEXT | MERGED_PREV));
done:
      if(merged > 0){
         block->start = merged_start;
         block->size = merged_size;
      }
      m_FreeBlocks.insert(block);
      return true;
   }
   return false;
}

//----------------------------

// LS3DF 0x1005b390
C_IBManager::C_IBManager():
   m_LockedIBuffers(32)
{
   m_LockedIBuffers.reserve(256);
   m_LockedIBuffers.set_grow(256);
}

//----------------------------

// LS3DF 0x1005b5c0
C_IBManager::~C_IBManager(){
   for(C_ibuffer_set::iterator it = m_IBuffers.begin(); it != m_IBuffers.end(); ++it)
      delete *it;
   m_IBuffers.clear();
}

//----------------------------

//not 100%: in the inlined C_IBuffer constructor LS3DF stores the zeros before the
// exception state and the 'push 100h' of reserve, we after them (4 variants tried)
// LS3DF 0x1005b6c0
bool C_IBManager::m_Alloc(unsigned int usage, unsigned int size, COMPLETE_IB_STRUCT &cs){
   for(C_ibuffer_set::iterator it = m_IBuffers.begin(); it != m_IBuffers.end(); it++){
      C_IBuffer *ibuf = *it;
      if(ibuf->m_Usage == usage && ibuf->m_FreeSize >= size){
         unsigned int start = ibuf->m_Alloc(size, cs);
         if(start != (unsigned int)-1){
            cs.ibuffer = ibuf;
            cs.base_index = start;
            cs.ib = ibuf->m_pIB;
            return true;
         }
      }
   }
   C_IBuffer *ibuf = new C_IBuffer;
   if(!ibuf->m_Init(usage, size)){
      delete ibuf;
      return false;
   }
   m_IBuffers.insert(ibuf);
   cs.ibuffer = ibuf;
   cs.base_index = ibuf->m_Alloc(size, cs);
   cs.ib = ibuf->m_pIB;
   return true;
}

//----------------------------

// LS3DF 0x1005b940
void C_IBManager::m_Free(COMPLETE_IB_STRUCT &cs){
   if(cs.ibuffer)
      cs.ibuffer->m_Free(cs.base_index);
}

//----------------------------

// LS3DF 0x1005b960
void C_IBManager::m_UnlockAllIBuffers(){
   C_IBuffer **ibufs = m_LockedIBuffers.begin();
   for(int i = m_LockedIBuffers.size(); i--; ibufs++){
      (*ibufs)->m_pIB->Unlock();
      if(!((*ibufs)->m_LockFlags&D3DLOCK_READONLY)){
         (*ibufs)->m_pIB->Lock(0, 0, &(*ibufs)->m_pData, 0);
         (*ibufs)->m_pIB->Unlock();
      }
      (*ibufs)->m_pData = NULL;
      (*ibufs)->m_LockedIndex = -1;
   }
   m_LockedIBuffers.reset();
}

//----------------------------

// LS3DF 0x1005b9d0
void C_IBManager::m_FreeAllUnusedIBuffers(){
   for(;;){
      C_ibuffer_set::iterator it;
      for(it = m_IBuffers.begin(); ; ++it){
         if(it == m_IBuffers.end())
            return;
         if((*it)->m_FreeSize == (*it)->m_Size)
            break;
      }
      delete *it;
      m_IBuffers.erase(it);
   }
}

//----------------------------

//not 100%: LS3DF keeps 'it' on the stack and reloads it after the calls, we keep
// it in esi (6 variants tried)
// LS3DF 0x1005ba30
void C_IBManager::m_FreeAllIBuffers(){
   for(;;){
      C_ibuffer_set::iterator it = m_IBuffers.begin();
      if(it == m_IBuffers.end())
         break;
      if((*it)->m_UsedBlocks.size() || (*it)->m_FreeBlocks.size() != 1)
         dbgPrintf("C_IBManager::m_FreeAllIBManager() - WARNING! Releasing unreleased IndexBuffer !!! Some of meshes are still unreleased ?!");
      delete *it;
      m_IBuffers.erase(it);
   }
}

//----------------------------

// LS3DF 0x1005baa0
void C_IBManager::m_FreeAllVRAMIBuffers(){
   for(;;){
      C_ibuffer_set::iterator it;
      for(it = m_IBuffers.begin(); ; ++it){
         if(it == m_IBuffers.end())
            return;
         if((*it)->m_Pool == D3DPOOL_DEFAULT)
            break;
      }
      delete *it;
      m_IBuffers.erase(it);
   }
}

//----------------------------
