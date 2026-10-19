// Lightmap builder (LS3DF.dll, game 1.2). The file name follows LS3D's lightmap.obj.
// Only the decompiled methods are declared. Signatures from the LS3D mangled names; member names are guesses.

#ifndef __LIGHTMAP_H
#define __LIGHTMAP_H

#include "C_list.h"
#include <windows.h>

                              //rectangle of lightmap pixels (only the known fields)
struct RECTANGLE_INFO{
   short size_x, size_y;
   int unknown_04;
   int unknown_08;
   int unknown_0c;
   int unknown_10;
   unsigned char *data;       //+0x14, RGB pixels
};

                              //rectangle in a texture block's list, sorted by area (LS3D type names; member names
                              // are guesses)
struct RECT_STRUCT{
   int area;                  //width * height (right * bottom of rc)
   RECT rc;                   //+0x04
   RECT_STRUCT *prev;         //+0x14
   RECT_STRUCT *next;         //+0x18
};

struct TEXBL_STRUCT{
   int unknown_00;
   int rect_area;             //+0x04, area of the rectangles in the list
   int small_area;            //+0x08, area of the rectangles too small for the list
   RECT_STRUCT *first_rect;   //+0x0c, smallest
   RECT_STRUCT *last_rect;    //+0x10, largest
};

#ifndef GHIDRA_TYPES

class LightMap{
   int unknown_00;
   C_list<void*> unknown_list_04;
   int unknown_14;
   C_list<void*> unknown_list_18;
public:
   LightMap();

                              //add a copy of rc to the sorted list of tb (rectangles smaller than 3 x 3 are only
                              // counted); false = out of memory
   bool m_AddRectToRectList(TEXBL_STRUCT *tb, RECT *rc);

                              //append copies of the rectangles of src to the list of dst; false = out of memory
   bool m_DuplicateRectList(TEXBL_STRUCT *src, TEXBL_STRUCT *dst);

                              //copy 'num' RGB pixels from *src to *dst (swapping R and B), *src moves by 3 bytes,
                              // *dst by 'dst_pitch'
   void m_FillLineRGB(unsigned char **src, unsigned char **dst, int num, unsigned int dst_pitch);

                              //resize the pixels of 'ri' to size_x * size_y into *dst
   bool m_Resize(RECTANGLE_INFO *ri, int size_x, int size_y, unsigned char **dst);
};

#endif   //!GHIDRA_TYPES

#endif
