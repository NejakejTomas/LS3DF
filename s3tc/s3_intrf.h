// S3TC interface (s3tc.lib, S3 Inc.): encodes a DirectDraw surface into DXTn blocks.
// The function names are known (LS3D publics); the constant names are guesses.

#ifndef __S3_INTRF_H
#define __S3_INTRF_H

#include <ddraw.h>

                              //color part of the encoding type
#define S3TC_ENCODE_RGB_FULL           0x0      //all pixels are opaque
#define S3TC_ENCODE_RGB_COLOR_KEY      0x1      //pixels in the source color key (ddckCKSrcBlt) are transparent
#define S3TC_ENCODE_RGB_ALPHA_COMPARE  0x2      //pixels with alpha <= alpha reference are transparent
#define S3TC_ENCODE_RGB_MASK           0xff
                              //alpha part of the encoding type
#define S3TC_ENCODE_ALPHA_NONE         0x000    //no alpha block (DXT1)
#define S3TC_ENCODE_ALPHA_EXPLICIT     0x100    //4-bit alpha (DXT3)
#define S3TC_ENCODE_ALPHA_INTERPOLATED 0x200    //interpolated alpha (DXT5)
#define S3TC_ENCODE_ALPHA_MASK         0xff00

#ifdef __cplusplus
extern "C"{
#endif

//----------------------------
                              //encode 'src' (paletted if 'pal' is set) into 'bits'; 'dst' gets the description
                              //of the result; 'weights' = weight of the R, G and B channel
                              //returns 0
int __cdecl S3TCencode(DDSURFACEDESC *src, PALETTEENTRY *pal, DDSURFACEDESC *dst, void *bits, unsigned long type,
   float *weights);

//----------------------------
                              //S3TCencode with a progress callback (called after each block with 0..100);
                              //if the callback returns non-zero, encoding stops and -1 is returned
int __cdecl S3TCencodeEx(DDSURFACEDESC *src, PALETTEENTRY *pal, DDSURFACEDESC *dst, void *bits, unsigned long type,
   float *weights, int (__cdecl *callback)(float percent, void *user1, void *user2), void *user1, void *user2);

#ifdef __cplusplus
}
#endif

#endif
