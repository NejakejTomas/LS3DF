#include "I3d_animation.h"
#include <stddef.h>

//----------------------------

// LS3DF 0x10004a70
const ANIMSET_TAB *I3D_animation_set::GetAnims() const{
   if(!header)
      return NULL;
   return header->tab;
}
