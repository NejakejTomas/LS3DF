#include "I3d_animation.h"
#include <stddef.h>
#include <string.h>

//----------------------------

// LS3DF 0x10004a00
int I3D_animation_set::NumAnimations() const{
   if(!header)
      return 0;
   return header->num_anims;
}

//----------------------------

// LS3DF 0x10004a20
int I3D_animation_set::GetEndTime() const{
   if(!header)
      return 0;
   return header->end_frame * 40;
}

//----------------------------

// LS3DF 0x10004a40
const char *I3D_animation_set::GetAnimLink(int index) const{
   if(!header)
      return NULL;
   if(index >= header->num_anims)
      return NULL;
   return header->tab[index].link;
}

//----------------------------

// LS3DF 0x10004a70
const ANIMSET_TAB *I3D_animation_set::GetAnims() const{
   if(!header)
      return NULL;
   return header->tab;
}

//----------------------------

// LS3DF 0x10004a80
int I3D_animation_set::GetAnimIndex(const char *link) const{
   if(!header)
      return -1;
   const ANIMSET_TAB *tab = header->tab;
   for(int i = 0; i < header->num_anims; tab++, i++){
      if(!strcmp(tab->link, link))
         return i;
   }
   return -1;
}
