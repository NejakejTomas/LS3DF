#include "I3D\I3d_particle.h"

//----------------------------

// LS3DF 0x1003eb10
void I3D_emitor::UpdateV(){
   if(frm_flags & (FRMF_CHANGED | FRMF_CHANGED_2))
      unknown_168 = 0;
}

//----------------------------

// LS3DF 0x1003f960
void I3D_emitor::TickElements(int time){
   I3D_part_element_base **elems = &elements[0];
   for(int i = elements.size(); i; ){
      I3D_part_element_base *elem = *elems;
      --i;
      elem->Tick(time);
      if(elem != *elems){
                              //the element removed itself, the last one took its place
         if(i < 2)
            break;
         --i;
      }else
         ++elems;
   }
}

//----------------------------

// LS3DF 0x1003f9b0
void I3D_emitor::SetOnElements(bool on){
   I3D_part_element_base **elems = &elements[0];
   for(int i = elements.size(); i--; elems++)
      (*elems)->SetOn(on);
}

//----------------------------

// LS3DF 0x100417d0
void I3D_part_element_base::SetSector(I3D_sector *sct){
   sector = sct;
}

//----------------------------
