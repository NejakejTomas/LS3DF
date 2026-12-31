// Animation sets (LS3DF.dll, game 1.2). The file name is a guess.
// Layout verified in LS3DF: constructor 0x10004890, Release 0x100048b0, GetAnims 0x10004a70.
// Virtual methods: LS3D vtable order without AddRef and MemoryUsed (LS3DF vtable 0x1009b3e0 has 15 entries);
// signatures from the LS3D mangled names.

#ifndef __I3D_ANIMATION_H
#define __I3D_ANIMATION_H

#include "LS3D.h"
#include <stddef.h>

                              //flags at the start of one animation's data (names are guesses); the key
                              // tables follow in this order: rot, pos, scl, notes. Each table: word count,
                              // word times[count] (in frames), padding to 4 bytes (not for short notes), keys
#ifndef GHIDRA_TYPES
enum{
   ANIMF_POS = 2,             //S_vector keys
   ANIMF_ROT = 4,             //S_quat keys
   ANIMF_SCL = 8,             //S_vector keys
   ANIMF_NOTE = 0x10,         //short keys
   ANIMF_NOTE_STR = 0x20,     //const char* keys
};
#endif

                              //one animation of a set (relocated from file offsets in Open)
struct ANIMSET_TAB{
   const char *link;
   void *data;
};

                              //loaded animation-set data; the struct name is not known
struct S_animset_header{
   unsigned short num_anims;
   unsigned short end_frame;  //GetEndTime() returns end_frame * 40 (ms, 25 fps)
   ANIMSET_TAB tab[1];
};

#ifndef GHIDRA_TYPES

class I3D_animation_set{
   int ref;
                              //+0x08, I3D_ANIMOPTIONS used by SetAnimation for options 0; 1 after
                              // construction (name is a guess)
   int default_options;
   char *name;                //not initialized by the constructor
   S_animset_header *header;

   I3D_animation_set();       //private in LS3D (??0I3D_animation_set@@AAE@XZ)
                              //LS3D has it out of line (??1I3D_animation_set@@AAE@XZ); inlined in LS3DF's Release
   ~I3D_animation_set(){
      delete header;
      header = NULL;
   }
   friend class I3D_driver;
   friend class I3D_IPolSet;  //SetAnimation: reference count, default options
                              //sets default_options of the loaded animation
   friend LS3D_RESULT LoadHierarchy(const char*, unsigned int, LS3D_CALLBACK_PROC*, void*, class I3D_frame*);
                              //loads the header
   friend LS3D_RESULT LoadAnimation(const char*, unsigned int, LS3D_CALLBACK_PROC*, void*, I3D_animation_set*);
public:
                              //LS3D: AddRef; the others: names ours
   const int &GetRef() const{ return ref; }
   void AddRef(){ ++ref; }
   void SetDefaultOptions(int options){ default_options = options; }

   virtual int I3DAPI Release();
   virtual LS3D_RESULT I3DAPI Open(const char *fname, unsigned int flags, LS3D_CALLBACK_PROC *cb_proc,
      void *cb_context);
   virtual int I3DAPI GetEndTime() const;
   virtual int I3DAPI NumAnimations() const;
   virtual const char *I3DAPI GetAnimLink(int index) const;
   virtual int I3DAPI GetAnimIndex(const char *link) const;
   virtual int I3DAPI NumPosKeys(unsigned int anim_index) const;
   virtual LS3D_RESULT I3DAPI GetPosKey(unsigned int anim_index, unsigned int key_index, int &time,
      S_vector &pos) const;
   virtual int I3DAPI NumRotKeys(unsigned int anim_index) const;
   virtual LS3D_RESULT I3DAPI GetRotKey(unsigned int anim_index, unsigned int key_index, int &time,
      S_quat &rot) const;
   virtual int I3DAPI NumSclKeys(unsigned int anim_index) const;
   virtual LS3D_RESULT I3DAPI GetSclKey(unsigned int anim_index, unsigned int key_index, int &time,
      S_vector &scale) const;
   virtual int I3DAPI NumNoteKeys(unsigned int anim_index, int *is_short) const;
   virtual LS3D_RESULT I3DAPI GetNoteKey(unsigned int anim_index, unsigned int key_index, int &time,
      short &note) const;
   virtual LS3D_RESULT I3DAPI GetNoteKeyStr(unsigned int anim_index, unsigned int key_index, int &time,
      const char *&note) const;

   const ANIMSET_TAB *GetAnims() const;
};

#endif   //!GHIDRA_TYPES

#endif
