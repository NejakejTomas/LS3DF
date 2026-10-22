#include "I3d_animation.h"
#include "I3D\Load.h"
#include <stddef.h>
#include <string.h>

                              //key tables of animation data (see ANIMF_*); key_size in bytes
                              //macros, not inline functions: inline functions give other address
                              // arithmetic (operand order, folded offsets)
                              //skip the key table at p; count_type: type of the key count variable (it
                              // changes the register use: Open has unsigned int, the others unsigned short)
#define SKIP_KEYS_T(p, key_size, count_type){\
   count_type num = *(const unsigned short*)p;\
   p += 2 + num * (2 + key_size);\
   if(!(num&1))\
      p += 2;\
}
#define SKIP_KEYS(p, key_size) SKIP_KEYS_T(p, key_size, unsigned short)
                              //move p to key i of the key table at p; time in ms
#define GET_KEY(p, i, key_size, time){\
   unsigned int num = *(const unsigned short*)p;\
   p += 2;\
   time = ((const unsigned short*)p)[i] * 40;\
   p += num * 2 + i * key_size;\
   if(!(num&1))\
      p += 2;\
}

//----------------------------

// LS3DF 0x10004890
I3D_animation_set::I3D_animation_set(){
   ref = 1;
   default_options = 1;
   header = NULL;
}

//----------------------------

// LS3DF 0x100048b0
int I3D_animation_set::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount<0  I3D_animation_set::Release()  this:0x%x", this);
      return 0;
   }
   if(ref)
      return ref;
   delete this;
   return 0;
}

//----------------------------

// LS3DF 0x10004900
LS3D_RESULT I3D_animation_set::Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb_proc,
   void *cb_context){

   delete header;
   header = NULL;
   LS3D_RESULT ret = LoadAnimation(fname, flags, cb_proc, cb_context, this);
   if(I3D_FAIL(ret))
      return ret;
                              //file offsets to pointers: link and data of each animation
   unsigned int *offset = (unsigned int*)header->tab;
   for(unsigned int i = header->num_anims * 2; i--; )
      *offset++ += (unsigned int)header;
                              //string notes: offsets from the end of the note table to pointers
   ANIMSET_TAB *tab = header->tab;
   for(unsigned int anim_i = header->num_anims; anim_i--; ++tab){
      const unsigned int *data = (const unsigned int*)tab->data;
      unsigned int anim_flags = *data;
      if(!(anim_flags & ANIMF_NOTE_STR))
         continue;
      const unsigned char *p = (const unsigned char*)(data + 1);
      if(anim_flags & ANIMF_ROT)
         SKIP_KEYS_T(p, sizeof(S_quat), unsigned int);
      if(anim_flags & ANIMF_POS)
         SKIP_KEYS_T(p, sizeof(S_vector), unsigned int);
      if(anim_flags & ANIMF_SCL)
         SKIP_KEYS_T(p, sizeof(S_vector), unsigned int);
                              //skip the note times
      unsigned int num_notes = *(const unsigned short*)p;
      p += 2 + num_notes * 2;
      if(!(num_notes&1))
         p += 2;
      unsigned int *note = (unsigned int*)p;
      unsigned int strings = (unsigned int)(note + num_notes);
      while(num_notes--)
         *note++ += strings;
   }
   return I3D_OK;
}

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

//----------------------------

// LS3DF 0x10004af0
int I3D_animation_set::NumRotKeys(unsigned int anim_index) const{
   if(!header)
      return 0;
   if(anim_index < header->num_anims){
      const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
      if(*data & ANIMF_ROT)
         return *(const unsigned short*)(data + 1);
   }else
      dbgPrintf("!! index out of range  I3D_animation_set::NumRotKeys()  this:0x%x  index:%d", this, anim_index);
   return 0;
}

//----------------------------

// LS3DF 0x10004b30
LS3D_RESULT I3D_animation_set::GetRotKey(unsigned int anim_index, unsigned int key_index, int &time,
   S_quat &rot) const{
   if(!header)
      return I3DERR_NOTLOADED;
   if(anim_index >= header->num_anims){
      dbgPrintf("!! LinkIndex out of range  I3D_animation_set::GetRotKey()  this:0x%x  index:%d", this, anim_index);
      return I3DERR_INVALIDPARAMS;
   }
   const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
   if(!(*data & ANIMF_ROT))
      return I3DERR_INVALIDPARAMS;
   const unsigned char *p = (const unsigned char*)(data + 1);
   if(key_index >= *(const unsigned short*)p){
      dbgPrintf("!! KeyIndex out of range  I3D_animation_set::GetRotKey()  this:0x%x  index:%d", this, key_index);
      return I3DERR_INVALIDPARAMS;
   }
   GET_KEY(p, key_index, sizeof(S_quat), time);
   rot = *(const S_quat*)p;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10004bf0
int I3D_animation_set::NumPosKeys(unsigned int anim_index) const{
   if(!header)
      return 0;
   if(anim_index < header->num_anims){
      const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
      unsigned int flags = *data;
      if(flags & ANIMF_POS){
         const unsigned char *p = (const unsigned char*)(data + 1);
         if(flags & ANIMF_ROT)
            SKIP_KEYS(p, sizeof(S_quat));
         return *(const unsigned short*)p;
      }
   }else
      dbgPrintf("!! index out of range  I3D_animation_set::NumPosKeys()  this:0x%x  index:%d", this, anim_index);
   return 0;
}

//----------------------------

// LS3DF 0x10004c50
LS3D_RESULT I3D_animation_set::GetPosKey(unsigned int anim_index, unsigned int key_index, int &time,
   S_vector &pos) const{
   if(!header)
      return I3DERR_NOTLOADED;
   if(anim_index >= header->num_anims){
      dbgPrintf("!! LinkIndex out of range  I3D_animation_set::GetPosKey()  this:0x%x  index:%d", this, anim_index);
      return I3DERR_INVALIDPARAMS;
   }
   const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
   unsigned int flags = *data;
   if(!(flags & ANIMF_POS))
      return I3DERR_INVALIDPARAMS;
   const unsigned char *p = (const unsigned char*)(data + 1);
   if(flags & ANIMF_ROT)
      SKIP_KEYS(p, sizeof(S_quat));
   if(key_index >= *(const unsigned short*)p){
      dbgPrintf("!! KeyIndex out of range  I3D_animation_set::GetPosKey()  this:0x%x  index:%d", this, key_index);
      return I3DERR_INVALIDPARAMS;
   }
   GET_KEY(p, key_index, sizeof(S_vector), time);
   pos = *(const S_vector*)p;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10004d30
int I3D_animation_set::NumSclKeys(unsigned int anim_index) const{
   if(!header)
      return 0;
   if(anim_index < header->num_anims){
      const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
      unsigned int flags = *data;
      if(flags & ANIMF_SCL){
         const unsigned char *p = (const unsigned char*)(data + 1);
         if(flags & ANIMF_ROT)
            SKIP_KEYS(p, sizeof(S_quat));
         if(flags & ANIMF_POS)
            SKIP_KEYS(p, sizeof(S_vector));
         return *(const unsigned short*)p;
      }
   }else
      dbgPrintf("!! index out of range  I3D_animation_set::NumSclKeys()  this:0x%x  index:%d", this, anim_index);
   return 0;
}

//----------------------------

// LS3DF 0x10004db0
LS3D_RESULT I3D_animation_set::GetSclKey(unsigned int anim_index, unsigned int key_index, int &time,
   S_vector &scale) const{
   if(!header)
      return I3DERR_NOTLOADED;
   if(anim_index >= header->num_anims){
      dbgPrintf("!! LinkIndex out of range  I3D_animation_set::GetSclKey()  this:0x%x  index:%d", this, anim_index);
      return I3DERR_INVALIDPARAMS;
   }
   const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
   unsigned int flags = *data;
   if(!(flags & ANIMF_SCL))
      return I3DERR_INVALIDPARAMS;
   const unsigned char *p = (const unsigned char*)(data + 1);
   if(flags & ANIMF_ROT)
      SKIP_KEYS(p, sizeof(S_quat));
   if(flags & ANIMF_POS)
      SKIP_KEYS(p, sizeof(S_vector));
   if(key_index >= *(const unsigned short*)p){
      dbgPrintf("!! KeyIndex out of range  I3D_animation_set::GetSclKey()  this:0x%x  index:%d", this, key_index);
      return I3DERR_INVALIDPARAMS;
   }
   GET_KEY(p, key_index, sizeof(S_vector), time);
   scale = *(const S_vector*)p;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10004ea0
int I3D_animation_set::NumNoteKeys(unsigned int anim_index, int *is_short) const{
   if(!header)
      return 0;
   if(anim_index < header->num_anims){
      const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
      unsigned int flags = *data;
      if(flags & (ANIMF_NOTE | ANIMF_NOTE_STR)){
         if(is_short)
            *is_short = (flags >> 4) & 1;
         const unsigned char *p = (const unsigned char*)(data + 1);
         if(flags & ANIMF_ROT)
            SKIP_KEYS(p, sizeof(S_quat));
         if(flags & ANIMF_POS)
            SKIP_KEYS(p, sizeof(S_vector));
         if(flags & ANIMF_SCL)
            SKIP_KEYS(p, sizeof(S_vector));
         return *(const unsigned short*)p;
      }
   }else
      dbgPrintf("!! index out of range  I3D_animation_set::NumNoteKeys()  this:0x%x  index:%d", this, anim_index);
   return 0;
}

//----------------------------

                              //the KeyIndex message names GetSclKey (copied in the original)
// LS3DF 0x10004f50
LS3D_RESULT I3D_animation_set::GetNoteKey(unsigned int anim_index, unsigned int key_index, int &time,
   short &note) const{
   if(!header)
      return I3DERR_NOTLOADED;
   if(anim_index >= header->num_anims){
      dbgPrintf("!! LinkIndex out of range  I3D_animation_set::GetNoteKey()  this:0x%x  index:%d", this, anim_index);
      return I3DERR_INVALIDPARAMS;
   }
   const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
   unsigned int flags = *data;
   if(!(flags & ANIMF_NOTE))
      return I3DERR_INVALIDPARAMS;
   const unsigned char *p = (const unsigned char*)(data + 1);
   if(flags & ANIMF_ROT)
      SKIP_KEYS(p, sizeof(S_quat));
   if(flags & ANIMF_POS)
      SKIP_KEYS(p, sizeof(S_vector));
   if(flags & ANIMF_SCL)
      SKIP_KEYS(p, sizeof(S_vector));
   unsigned int num = *(const unsigned short*)p;
   if(key_index >= num){
      dbgPrintf("!! KeyIndex out of range  I3D_animation_set::GetSclKey()  this:0x%x  index:%d", this, key_index);
      return I3DERR_INVALIDPARAMS;
   }
   p += 2;
   time = ((const unsigned short*)p)[key_index] * 40;
   note = ((const unsigned short*)p)[num + key_index];
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10005050
LS3D_RESULT I3D_animation_set::GetNoteKeyStr(unsigned int anim_index, unsigned int key_index, int &time,
   const char *&note) const{
   if(!header)
      return I3DERR_NOTLOADED;
   if(anim_index >= header->num_anims){
      dbgPrintf("!! LinkIndex out of range  I3D_animation_set::GetNoteKeyStr()  this:0x%x  index:%d", this, anim_index);
      return I3DERR_INVALIDPARAMS;
   }
   const unsigned int *data = (const unsigned int*)header->tab[anim_index].data;
   unsigned int flags = *data;
   if(!(flags & ANIMF_NOTE_STR))
      return I3DERR_INVALIDPARAMS;
   const unsigned char *p = (const unsigned char*)(data + 1);
   if(flags & ANIMF_ROT)
      SKIP_KEYS(p, sizeof(S_quat));
   if(flags & ANIMF_POS)
      SKIP_KEYS(p, sizeof(S_vector));
   if(flags & ANIMF_SCL)
      SKIP_KEYS(p, sizeof(S_vector));
   if(key_index >= *(const unsigned short*)p){
      dbgPrintf("!! KeyIndex out of range  I3D_animation_set::GetSclKey()  this:0x%x  index:%d", this, key_index);
      return I3DERR_INVALIDPARAMS;
   }
   GET_KEY(p, key_index, sizeof(const char*), time);
   note = *(const char**)p;
   return I3D_OK;
}