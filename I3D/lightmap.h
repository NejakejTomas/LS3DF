// Lightmap builder (LS3DF.dll, game 1.2). The file name follows LS3D's lightmap.obj.
// Only the decompiled methods are declared. Signatures from the LS3D mangled names; member names are guesses.

#ifndef __LIGHTMAP_H
#define __LIGHTMAP_H

#include "C_list.h"
#include <windows.h>

#define LM_COLOR_RECT_SIZE    3     //a rectangle of this size (in pixels) has one color, it is not converted
#define LM_RECT_ROTATED_U     2.0f  //RECTANGLE_INFO::u from this value up: stored rotated, u - 2 is used

                              //rectangle of lightmap pixels (only the known fields)
struct RECTANGLE_INFO{
   short size_x, size_y;      //size of 'data'
   short lm_size_x, lm_size_y;   //+0x04, size in the lightmap texture
   int area;                  //+0x08, lm_size_x * lm_size_y
   float u;                   //+0x0c, position in the lightmap texture; u >= 2 (u - 2 used): stored rotated
   float v;                   //+0x10
   unsigned char *data;       //+0x14, RGB pixels; a 3 x 3 rectangle has its RGB color here
   void *lm_data;             //+0x18, pixels in the format of the lightmap texture (m_ConvertRGB)
};

                              //rectangle in a texture block's list, sorted by area (LS3D type names; member names
                              // are guesses)
struct RECT_STRUCT{
   int area;                  //width * height (right * bottom of rc)
   RECT rc;                   //+0x04
   RECT_STRUCT *prev;         //+0x14
   RECT_STRUCT *next;         //+0x18
};

                              //place of a rectangle in a lightmap texture (LS3D type name; member names are
                              // guesses)
struct OFFSET_STRUCT{
   int x, y;
   bool rotated;              //+0x08, width and height swapped
};

#ifndef GHIDRA_TYPES

class ITexture;

enum ADDTEX_RESULT{           //LS3D type name; value names are guesses
   ADDTEX_OK,
   ADDTEX_NO_ROOM,
   ADDTEX_ERROR = 0x80000001, //tested by m_CreateLM; m_AddTexture never returns it
};

                              //texture block: a lightmap texture and its free rectangles (LS3D type name;
                              // size 0x28 from C_list<TEXBL_STRUCT>); operator= is compiler-generated
// LS3DF 0x1005ffd0 TEXBL_STRUCT::operator=
// LS3DF 0x1005da70 TEXBL_STRUCT::~TEXBL_STRUCT
// LS3DF 0x1005ff70 TEXBL_STRUCT::`vector deleting destructor'
struct TEXBL_STRUCT{
   short size_x;              //size of the texture
   short size_y;
   int rect_area;             //+0x04, area of the rectangles in the list
   int small_area;            //+0x08, area of the rectangles too small for the list
   RECT_STRUCT *first_rect;   //+0x0c, smallest
   RECT_STRUCT *last_rect;    //+0x10, largest
   C_list<OFFSET_STRUCT> offsets;   //+0x14 (name is a guess)
   ITexture *texture;         //+0x24

   TEXBL_STRUCT(): offsets(10){}
};

class LightMap{
   friend class I3D_lit_object;  //UpdateLMFromRectInfos uses the texture
   friend class litLod;          //postProcess reads the texture size
   ITexture *texture;         //lightmap texture (name is a guess)
   C_list<OFFSET_STRUCT> offsets;   //+0x04, place of each rectangle in the texture
   RECTANGLE_INFO *rect_infos;   //+0x14
   C_list<unsigned short> rect_indices;   //+0x18, index into rect_infos for each of 'offsets'
   int total_area;            //+0x28, sum of the lightmap rectangles' area

                              //delete the rectangle list and the offsets of tb
   inline void m_EraseRectList(TEXBL_STRUCT *tb);

                              //take rs out of the list of tb and delete it
   inline void m_RemoveRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *rs);

public:
                              //convert size_x * size_y RGB pixels into a new buffer *dst in the lightmap texture
                              // format (16-bit formats dithered with RS_LMDITHER); a 3 x 3 rectangle is one
                              // color and is not converted; false = unknown format
   bool m_ConvertRGB(unsigned short size_x, unsigned short size_y, void *src, void **dst);

   LightMap();
                              //release the texture; if it is still used, give the rectangles of this lightmap
                              // back to its texture block (cleared to white)
   ~LightMap();

                              //add a copy of rc to the sorted list of tb (rectangles smaller than 3 x 3 are only
                              // counted); false = out of memory
   bool m_AddRectToRectList(TEXBL_STRUCT *tb, RECT *rc);

                              //move rs (taken out of the list of tb) to its new place in the sorted list;
                              // a rectangle smaller than 3 x 3 is only counted and deleted; returns true
   bool m_ReplaceRectFromRectList(TEXBL_STRUCT *tb, RECT_STRUCT *rs);

                              //append copies of the rectangles of src to the list of dst; false = out of memory
   bool m_DuplicateRectList(TEXBL_STRUCT *src, TEXBL_STRUCT *dst);

                              //place the lightmap rectangle of 'ri' (lm_size_x * lm_size_y, maybe rotated) into
                              // the first free rectangle of tb that is big enough; its place is added to
                              // tb->offsets
   ADDTEX_RESULT m_AddTexture(TEXBL_STRUCT *tb, RECTANGLE_INFO *ri);

                              //put the rectangles ri[indices[i]] (largest first) into a lightmap texture: a free
                              // place in an existing texture block or a new texture (lightmaps are made smaller
                              // until they fit); sets their u, v and adds the used memory to *lm_memory
   bool m_CreateLM(unsigned short *indices, RECTANGLE_INFO *ri, int num_indices, unsigned int *lm_memory);

                              //copy 'num' 16-bit pixels from *src to *dst, *src moves by 1 pixel, *dst by 'dst_pitch'
                              // pixels
   void m_FillLineWord(unsigned short **src, unsigned short **dst, int num, unsigned int dst_pitch);

                              //copy 'num' RGB pixels from *src to *dst (swapping R and B), *src moves by 3 bytes,
                              // *dst by 'dst_pitch'
   void m_FillLineRGB(unsigned char **src, unsigned char **dst, int num, unsigned int dst_pitch);

                              //copy 'num' RGB pixels from *src to the planes *dst_r, *dst_g, *dst_b, *src moves by 3
                              // bytes, the planes by 'dst_pitch'
   void m_FillLineRGB(unsigned char **src, unsigned char **dst_r, unsigned char **dst_g, unsigned char **dst_b,
      int num, unsigned int dst_pitch);

                              //resize the pixels of 'ri' to size_x * size_y into *dst
   bool m_Resize(RECTANGLE_INFO *ri, int size_x, int size_y, unsigned char **dst);
};

#endif   //!GHIDRA_TYPES

#endif
