// Lightmap builder (LS3DF.dll, game 1.2). The file name follows LS3D's lightmap.obj.
// Only the decompiled methods are declared. Signatures from the LS3D mangled names; member names are guesses.

#ifndef __LIGHTMAP_H
#define __LIGHTMAP_H

#include "C_list.h"

                              //rectangle of lightmap pixels (only the known fields)
struct RECTANGLE_INFO{
   short size_x, size_y;
   int unknown_04;
   int unknown_08;
   int unknown_0c;
   int unknown_10;
   unsigned char *data;       //+0x14, RGB pixels
};

#ifndef GHIDRA_TYPES

class LightMap{
   int unknown_00;
   C_list<void*> unknown_list_04;
   int unknown_14;
   C_list<void*> unknown_list_18;
public:
   LightMap();

                              //copy 'num' RGB pixels from *src to *dst (swapping R and B), *src moves by 3 bytes,
                              // *dst by 'dst_pitch'
   void m_FillLineRGB(unsigned char **src, unsigned char **dst, int num, unsigned int dst_pitch);

                              //resize the pixels of 'ri' to size_x * size_y into *dst
   bool m_Resize(RECTANGLE_INFO *ri, int size_x, int size_y, unsigned char **dst);
};

#endif   //!GHIDRA_TYPES

#endif
