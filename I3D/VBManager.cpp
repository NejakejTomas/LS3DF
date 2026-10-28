#ifndef NO_LINE_DIRECTIVES
#line 3 "C:\\MyProjects\\engine8\\I3D\\VBManager.cpp"
#endif
// Vertex buffer manager (LS3DF.dll, game 1.2). See VBManager.h.

#include "I3D\VBManager.h"
#include "I3D\I3d_frame.h"
#include "I3D\I3d_driver.h"
#include <dxerr8.h>
#include <string.h>
#include <assert.h>

// LS3DF 0x10068880 `dynamic initializer for 'cVBMan''
// LS3DF 0x100688a0 `dynamic atexit destructor for 'cVBMan''
C_VBManager cVBMan;

//----------------------------

                              //the assert (ours) keeps this function over the /Ob2 inline limit: LS3DF calls
                              // it in C_VBManager::m_Alloc (docs/codegen.md, "Inlining")
// LS3DF 0x100688b0
C_VBuffer::C_VBuffer():
   m_UsedBlocks(32)
{
   m_LockedData = NULL;
   m_LockFlags = 0;
   m_FVF = 0;
   m_Usage = 0;
   m_VB = NULL;
   m_NumVertices = 0;
   m_NumFreeVertices = 0;
   m_Pool = D3DPOOL_MANAGED;
   m_VertexFormat = VF_LVERTEX;
   m_LockIndex = -1;
   m_UsedBlocks.set_grow(256);
   m_UsedBlocks.reserve(256);
   assert(!m_UsedBlocks.size());
}

//----------------------------

//not 100%: LS3DF inlines ++it here and calls iterator++ in the inlined
// multiset destructor; our build does the opposite (inline budget)
// LS3DF 0x10068af0
C_VBuffer::~C_VBuffer(){
   VBBlock **block = m_UsedBlocks.begin();
   for(int i = m_UsedBlocks.size(); i; i--, block++){
      memset((*block)->owner, 0, sizeof(COMPLETE_VB_STRUCT));
      delete *block;
   }
   std::multiset<VBBlock*, VBBlock_Less<VBBlock*> >::iterator it;
   for(it = m_FreeBlocks.begin(); it != m_FreeBlocks.end(); ){
      delete *it;
      ++it;
   }

   if(m_LockedData){
      m_VB->Unlock();
      m_LockedData = NULL;
                              //remove from the list of locked buffers, the last one takes our place
      cVBMan.m_LockedVBuffers[cVBMan.m_LockedVBuffers.size() - 1]->m_LockIndex = m_LockIndex;
      cVBMan.m_LockedVBuffers.fast_remove(m_LockIndex);
      m_LockIndex = -1;
   }
   if(m_VB)
      m_VB->Release();
   if(pI3DDriver)
      pI3DDriver->m_RecomputeUsedVRAM();
}

//----------------------------

// LS3DF 0x10068cf0
bool C_VBuffer::m_Init(unsigned int fvf, unsigned int usage, unsigned int stride, unsigned int min_vertices,
   VERTEX_FORMAT vertex_format){

   m_FVF = fvf;
                              //at least 128 KB
   unsigned int num_vertices = 0x20000 / stride;
   m_VertexFormat = vertex_format;
   m_Usage = usage;
   m_Stride = stride;
   if(num_vertices <= min_vertices)
      num_vertices = min_vertices;
   m_NumVertices = num_vertices;
   m_NumFreeVertices = num_vertices;
   if(!(usage & D3DUSAGE_DYNAMIC) && (usage & D3DUSAGE_SOFTWAREPROCESSING))
      m_Pool = D3DPOOL_MANAGED;
   else
      m_Pool = D3DPOOL_DEFAULT;

   HRESULT hr = m_pD3DDevice8->CreateVertexBuffer(num_vertices * stride, usage, fvf, m_Pool, &m_VB);
   if(FAILED(hr)){
                              //free managed resources from video memory and try again
      m_pD3DDevice8->ResourceManagerDiscardBytes(0);
      hr = m_pD3DDevice8->CreateVertexBuffer(m_NumVertices * stride, m_Usage, m_FVF, m_Pool, &m_VB);
      if(FAILED(hr)){
         m_Pool = D3DPOOL_MANAGED;
         hr = m_pD3DDevice8->CreateVertexBuffer(m_NumVertices * stride, m_Usage, m_FVF, D3DPOOL_MANAGED, &m_VB);
         if(FAILED(hr)){
                              //original line number (__LINE__ is in the message; #line gives
                              // original line - 1 to the #endif after it)
#ifndef NO_LINE_DIRECTIVES
#line 132
#endif
            dbgPrintf("!! Error detected: %s, File: %s, Line: %i !!, Bytes allocated: %i",
               DXGetErrorString8(hr), __FILE__, __LINE__, m_NumVertices * stride);
            m_VB = NULL;
            ReportError(I3DERR_OUTOFMEM, 3);
            return false;
         }
      }
   }
   pI3DDriver->m_RecomputeUsedVRAM();
   m_FreeBlocks.insert(new VBBlock(0, m_NumVertices));
                              //D3DUSAGE_DYNAMIC (0x200) becomes D3DLOCK_DISCARD (0x2000)
   m_VB->Lock(0, 0, (BYTE**)&m_LockedData, (m_Usage & D3DUSAGE_DYNAMIC) << 4);
   m_LockIndex = cVBMan.m_LockedVBuffers.size();
   cVBMan.m_LockedVBuffers.push_back(this);
   return true;
}

//----------------------------

// LS3DF 0x10068f10
unsigned int C_VBuffer::m_Alloc(unsigned int num_vertices, void *owner){
   std::multiset<VBBlock*, VBBlock_Less<VBBlock*> >::iterator it;
   for(it = m_FreeBlocks.begin(); it != m_FreeBlocks.end(); it++){
      VBBlock *block = *it;
      int num_rest = block->num_vertices - num_vertices;
      if(num_rest < 0)
         continue;
      block->owner = (COMPLETE_VB_STRUCT*)owner;
      m_UsedBlocks.push_back(block);
      m_FreeBlocks.erase(it);
      block->num_vertices = num_vertices;
      m_NumFreeVertices -= num_vertices;
      if(num_rest > 0){
                              //the rest of the block stays free
         m_FreeBlocks.insert(new VBBlock(block->first_vertex + num_vertices, num_rest));
      }
      return block->first_vertex;
   }
   return (unsigned int)-1;
}

//----------------------------

//not 100%: other register use (LS3DF keeps joined in bl and this on the stack)
// LS3DF 0x100690d0
bool C_VBuffer::m_Free(unsigned int first_vertex){
   VBBlock **used = m_UsedBlocks.begin();
   for(int i = 0; i < m_UsedBlocks.size(); i++, used++){
      VBBlock *block = *used;
      if(block->first_vertex != first_vertex)
         continue;
      m_NumFreeVertices += block->num_vertices;
      m_UsedBlocks.fast_remove(i);

                              //join with the free blocks right after (bit 1) and right before (bit 2)
      unsigned char joined = 0;
      unsigned int num = block->num_vertices;
      unsigned int first = block->first_vertex;
      do{
         std::multiset<VBBlock*, VBBlock_Less<VBBlock*> >::iterator it;
         for(it = m_FreeBlocks.begin(); ; ++it){
            if(it == m_FreeBlocks.end())
               goto done;
            VBBlock *free_block = *it;
            if(free_block->first_vertex == first + num){
               num += free_block->num_vertices;
               m_FreeBlocks.erase(it);
               delete free_block;
               joined |= 1;
               break;
            }
            if(free_block->first_vertex + free_block->num_vertices == first){
               num += free_block->num_vertices;
               first = free_block->first_vertex;
               m_FreeBlocks.erase(it);
               delete free_block;
               joined |= 2;
               break;
            }
         }
      }while(joined != 3);
done:
      if(joined > 0){
         block->first_vertex = first;
         block->num_vertices = num;
      }
      m_FreeBlocks.insert(block);
      cVBMan.m_FreeAllUnusedVBuffers(this);
      return true;
   }
   return false;
}

//----------------------------

// LS3DF 0x100692b0
C_VBManager::C_VBManager():
   m_LockedVBuffers(32)
{
   m_LockedVBuffers.reserve(256);
   m_LockedVBuffers.set_grow(256);
}

//----------------------------

// LS3DF 0x100694e0
C_VBManager::~C_VBManager(){
   std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> >::iterator it;
   for(it = m_VBuffers.begin(); it != m_VBuffers.end(); ++it)
      delete *it;
   m_VBuffers.clear();
}

//----------------------------

// LS3DF 0x100695e0
bool C_VBManager::m_Alloc(unsigned int fvf, unsigned int usage, unsigned int stride, unsigned int num_vertices,
   COMPLETE_VB_STRUCT &vb_struct, VERTEX_FORMAT vertex_format, bool new_buffer){

   if(!new_buffer){
                              //look for room in an existing buffer
      std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> >::iterator it;
      for(it = m_VBuffers.begin(); it != m_VBuffers.end(); ++it){
         C_VBuffer *vbuf = *it;
         if(vbuf->m_FVF != fvf || vbuf->m_Usage != usage || vbuf->m_NumFreeVertices < num_vertices)
            continue;
         unsigned int base_index = vbuf->m_Alloc(num_vertices, &vb_struct);
         if(base_index != (unsigned int)-1){
            vb_struct.vbuf = vbuf;
            vb_struct.base_index = base_index;
            vb_struct.vb = vbuf->m_VB;
            return true;
         }
      }
   }
   C_VBuffer *vbuf = new C_VBuffer;
   if(!vbuf->m_Init(fvf, usage, stride, num_vertices, vertex_format)){
      delete vbuf;
      return false;
   }
   m_VBuffers.insert(vbuf);
   vb_struct.vbuf = vbuf;
   vb_struct.base_index = vbuf->m_Alloc(num_vertices, &vb_struct);
   vb_struct.vb = vbuf->m_VB;
   return true;
}

//----------------------------

// LS3DF 0x100697c0
void C_VBManager::m_Free(COMPLETE_VB_STRUCT &vb_struct){
   if(vb_struct.vbuf)
      vb_struct.vbuf->m_Free(vb_struct.base_index);
}

//----------------------------

// LS3DF 0x100697e0
void C_VBManager::m_UnlockAllVBuffers(){
   C_VBuffer **vbuf = m_LockedVBuffers.begin();
   for(int i = m_LockedVBuffers.size(); i; i--, vbuf++){
      (*vbuf)->m_VB->Unlock();
      (*vbuf)->m_LockedData = NULL;
      (*vbuf)->m_LockIndex = -1;
   }
   m_LockedVBuffers.reset();
}

//----------------------------

// LS3DF 0x10069820
void C_VBManager::m_FreeAllUnusedVBuffers(C_VBuffer *vbuf){
   if(vbuf){
      std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> >::iterator it;
      if(vbuf->m_NumFreeVertices == vbuf->m_NumVertices){
         for(it = m_VBuffers.begin(); it != m_VBuffers.end(); ++it){
            if(*it == vbuf){
               m_VBuffers.erase(it);
               break;
            }
         }
         delete vbuf;
      }
      return;
   }
   std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> >::iterator it;
   for(;;){
      for(it = m_VBuffers.begin(); ; ++it){
         if(it == m_VBuffers.end())
            return;
         if((*it)->m_NumFreeVertices == (*it)->m_NumVertices)
            break;
      }
      delete *it;
      m_VBuffers.erase(it);
   }
}

//----------------------------

//not 100%: LS3DF keeps the iterator on the stack, we keep it in a register
// LS3DF 0x100698e0
void C_VBManager::m_FreeAllVBuffers(){
   for(;;){
      std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> >::iterator it = m_VBuffers.begin();
      if(it == m_VBuffers.end())
         break;
      if((*it)->m_UsedBlocks.size() || (*it)->m_FreeBlocks.size() != 1)
         dbgPrintf("C_VBManager::m_FreeAllVBManager() - WARNING! Releasing unreleased VertexBuffer !!! "
            "Some of meshes are still unreleased ?!");
      delete *it;
      m_VBuffers.erase(it);
   }
}

//----------------------------

// LS3DF 0x10069950
void C_VBManager::m_FreeAllVRAMVBuffers(){
   std::multiset<C_VBuffer*, C_VBuffer_Less<C_VBuffer*> >::iterator it;
   for(;;){
      for(it = m_VBuffers.begin(); ; ++it){
         if(it == m_VBuffers.end())
            return;
         if((*it)->m_Pool == D3DPOOL_DEFAULT)
            break;
      }
      delete *it;
      m_VBuffers.erase(it);
   }
}

//----------------------------
