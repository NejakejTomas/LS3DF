#include "I3D\I3d_lit_object.h"
#include "IGraph\IGraph_i.h"

//----------------------------

// LS3DF 0x10021740
void I3D_lit_object::UpdateVertices(){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      for(int j = 0; j < MESH_MAX_LODS; j++){
         if(levels[i].lods[j]){
            levels[i].lods[j]->need_update = true;
            levels[i].lods[j]->unknown_04 = -1;
            levels[i].lods[j]->unknown_0c = -1;
         }
      }
   }
}

//----------------------------

// LS3DF 0x10021790
void I3D_lit_object::UpdateVertices(int lod){

   for(int i = 0; i < LIT_NUM_LEVELS; i++){
      if(levels[i].lods[lod]){
         levels[i].lods[lod]->need_update = true;
         levels[i].lods[lod]->unknown_04 = -1;
         levels[i].lods[lod]->unknown_0c = -1;
      }
   }
}

//----------------------------

// LS3DF 0x10026930
LS3D_RESULT I3D_lit_object::Destruct(unsigned int){

   levels[active_level].constructed = false;
   S_lit_level &level = levels[active_level];
   for(int i = 0; i < MESH_MAX_LODS; i++){
      delete level.lods[i];
      level.lods[i] = NULL;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x100275a0
LS3D_RESULT I3D_lit_object::SetMode(unsigned int mode){

   Destruct(0);
   levels[active_level].mode = mode;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10027830
unsigned int I3D_lit_object::GetTotalLMMemory(){

   unsigned int size = 0;
   if(mesh){
      unsigned int num_lods = mesh->num_lods;
      for(int i = 0; i < LIT_NUM_LEVELS; i++){
         for(unsigned int j = 0; j < num_lods; j++){
            if(levels[i].lods[j])
               size += levels[i].lods[j]->lm_memory;
         }
      }
   }
   return size;
}

//----------------------------
                              //set the D3D cull mode if it changed; D3DCULL_CCW uses m_CullMode
// LS3DF 0x10029ef0
void setNewCullState(D3DCULL cull){

   if(m_CurrCullState != cull){
      m_CurrCullState = cull;
      if(cull == D3DCULL_CCW)
         m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, m_CullMode);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_CULLMODE, cull);
   }
}

//----------------------------
