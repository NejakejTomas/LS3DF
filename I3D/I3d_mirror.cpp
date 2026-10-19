#include "IGraph\IGraph_i.h"

//----------------------------
                              //set D3DRS_CLIPPING if the clip state changed; clipping is on for state 1
// LS3DF 0x100333d0
void setNewClipState(CLIP_STATE state){

   if(m_CurrClipState != state){
      m_CurrClipState = state;
      if(state == (CLIP_STATE)1)
         m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, TRUE);
      else
         m_pD3DDevice8->SetRenderState(D3DRS_CLIPPING, FALSE);
   }
}

//----------------------------
