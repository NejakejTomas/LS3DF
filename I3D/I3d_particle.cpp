#include "I3D\I3d_particle.h"
#include "I3D\I3d_driver.h"

//----------------------------

                              //not 100%: LS3DF zero-extends the counter into ecx, increments it with lea
                              // and stores the driver's counter before emitor_id; we store emitor_id first
                              // and increment the counter with inc word ptr
// LS3DF 0x1003de50
I3D_emitor::I3D_emitor():
   elements(32)
{
   type = FRAME_EMITOR;
   unknown_148 = 0;
   Reset();
   unknown_15c = 0;
   unknown_160 = 0;
   unknown_164 = 0;
   unknown_168 = 0;
   emitor_id = pI3DDriver->unknown_58++;
}

//----------------------------

                              //not 100%: param_6 must be first here to get the zero register as in
                              // LS3DF, but then its store comes before out_time instead of after
                              // scale_grow_max
// LS3DF 0x1003e930
void I3D_emitor::Reset(){
   param_6 = 0.0f;
   param_11 = .1f;
   param_12 = .1f;
   param_10 = .1f;
   params_13 = S_vector(0.0f, 2.0f, 0.0f);
   params_16 = S_vector(2.0f, 0.0f, 0.0f);
   out_time = 100;
   out_time_thresh = 60;
   life_len = 1800;
   life_len_thresh = 600;
   element_scale = 1.0f;
   scale_grow_min = -.25f;
   scale_grow_max = .6f;
   param_7 = 0.0f;
   param_8 = 0.0f;
   param_9 = 0.0f;
   param_20 = 0;
   param_21 = false;
   param_22 = false;
   rotation_speed_min = -1.2566371f;
   rotation_speed_max = 1.2566371f;
   param_23 = 0;
   param_27 = true;
   param_32 = 0;
   param_33 = 3;
   base_dir = UnitVector;
   dest_dir = UnitVector;
   param_31 = false;
   unknown_144 = 0x104;
}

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
