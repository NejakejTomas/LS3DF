// Render list help structs (LS3DF.dll, game 1.2), defined in render.cpp. Member names are not known; only the
// members used so far are named.

#ifndef __RENDER_H
#define __RENDER_H

#include <stddef.h>

class I3D_sector;

                              //list freed by hand: a C_list member would give the destructors an exception
                              // frame (layout as C_list: data, allocated size, count, grow step)
template<class T>
struct S_help_list{
   T *data;
   int reserved;
   int count;
   int grow;

   void Init(int grow_size){
      data = NULL;
      reserved = 0;
      count = 0;
      grow = grow_size;
   }
   void Free(){
      delete[] data;
      data = NULL;
      count = 0;
      reserved = 0;
   }
                              //same code as C_list::push_back
   void push_back(const T &t){
      if(count >= reserved){
         reserved += grow;
         T *new_data = new T[reserved];
         for(int i = 0; i < count; i++)
            new_data[i] = data[i];
         delete[] data;
         data = new_data;
      }
      data[count++] = t;
   }
};

//----------------------------
                              //buffer freed by the destructors (meaning not known)
struct S_help_buffer{
   void *data;
   int unknown_04;
   int unknown_08;

   void Init(){
      data = NULL;
      unknown_04 = 0;
      unknown_08 = 0;
   }
   void Free(){
      delete data;
      data = NULL;
      unknown_04 = 0;
      unknown_08 = 0;
   }
};

//----------------------------
                              //render list entry (LS3D name; size 0x20, members are guesses)
struct RENDER_FG_HELP_STRUCT{
   int unknown_00;
   unsigned int sort_key;     //+0x04
   int unknown_08[3];
   I3D_sector *sector;        //+0x14
   int unknown_18;
   int unknown_1c;
};

//----------------------------
                              //render list of the frame (LS3D name)
struct ADD_FG_HELP_STRUCT{
   int unknown_00[3];
   int unknown_0c;
   int unknown_10[3];
   S_help_list<RENDER_FG_HELP_STRUCT> fgroups;   //+0x1c
   S_help_buffer buffer;      //+0x2c
   int unknown_38;
   int num_fgroups;           //+0x3c, incremented with each entry added to fgroups (name is a guess)

   ADD_FG_HELP_STRUCT();
   ~ADD_FG_HELP_STRUCT();
};

extern ADD_FG_HELP_STRUCT AddFGHlpStruct;   //LS3DF 0x101c4c60, not defined yet

#ifndef GHIDRA_TYPES
#include "C_list.h"

class I3D_area;
extern C_list<I3D_area*> CurrentActiveAreaList;   //areas the camera is in
extern I3D_sector *pPrevLastCameraSector;
extern I3D_sector *pLastCameraSector;
#endif

#endif
