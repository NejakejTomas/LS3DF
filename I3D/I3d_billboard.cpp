#include "IGraph\IGraph_i.h"
#include "I3D\I3d_billboard.h"
#include "I3D\I3d_mesh.h"

                              //IGraph.cpp; alpha reference for ALPHA_STATE 3 (LS3D name)
extern unsigned int m_AlphaRefValue;

//----------------------------

// LS3DF 0x10005e40
void I3D_billboard::UpdateBoundProc(){
   vis_flags |= VISF_20000;
   const I3D_mesh_object *mo = mesh;
   if(mo && mo->bbox.IsValid()){
                              //smallest and largest coordinate of the box
      float min_coord = mo->bbox.min.x;
      const float *coord = &mo->bbox.min.y;
      for(int i = 2; i; i--, coord++){
         if(min_coord > *coord)
            min_coord = *coord;
      }
      float max_coord = mo->bbox.max.x;
      coord = &mo->bbox.max.y;
      for(i = 2; i; i--, coord++){
         if(max_coord < *coord)
            max_coord = *coord;
      }
      bound_volume.bbox.min = S_vector(min_coord, min_coord, min_coord);
      bound_volume.bbox.max = S_vector(max_coord, max_coord, max_coord);
      bound_volume.bsphere = mo->bsphere;
   }else
                              //the mesh's box and sphere follow each other
      bound_volume = *(const I3D_bvolume*)&mo->bbox;
}

//----------------------------
                              //set alpha blending and alpha test if the alpha state changed
// LS3DF 0x1000aa30
void setNewAlphaState(ALPHA_STATE state){

   if(m_CurrAlphaState != state){
      m_CurrAlphaState = state;
      switch(state){
      case 0:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
         break;
      case 1:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 1);
         break;
      case 3:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, m_AlphaRefValue);
         break;
      case 2:
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
         m_pD3DDevice8->SetRenderState(D3DRS_ALPHAREF, 0);
         break;
      }
   }
}

//----------------------------
                              //set the source and destination blend factors if the blend state changed
// LS3DF 0x1000ab40
void setNewBlendState(BLEND_STATE state){

   if(m_CurrBlendState != state){
      m_CurrBlendState = state;
      switch(state){
      case 0:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
         break;
      case 1:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
         break;
      case 2:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ONE);
         break;
      case 3:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_ZERO);
         break;
      case 4:
         m_pD3DDevice8->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_DESTCOLOR);
         m_pD3DDevice8->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
         break;
      }
   }
}
