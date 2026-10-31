// S3TC interface (s3tc.lib, S3 Inc.): encodes a DirectDraw surface into DXTn blocks.
// Names and parameter names from S3's s3_intrf.h (1997-98, Dan Hung and Martin Hoffesommer; public as nvtc.h in
// Valve's Source SDK, see docs/references.md, "s3tc"); comments ours.

#ifndef __S3_INTRF_H
#define __S3_INTRF_H

#include <ddraw.h>

                              //RGB encoding types
#define S3TC_ENCODE_RGB_FULL           0x0      //all pixels are opaque
#define S3TC_ENCODE_RGB_COLOR_KEY      0x1      //pixels in the source color key (ddckCKSrcBlt) are transparent
#define S3TC_ENCODE_RGB_ALPHA_COMPARE  0x2      //pixels with alpha <= alpha reference are transparent
#define _S3TC_ENCODE_RGB_MASK          0xff
                              //alpha encoding types
#define S3TC_ENCODE_ALPHA_NONE         0x000    //no alpha block (DXT1)
#define S3TC_ENCODE_ALPHA_EXPLICIT     0x100    //4-bit alpha (DXT3)
#define S3TC_ENCODE_ALPHA_INTERPOLATED 0x200    //interpolated alpha (DXT5)
#define _S3TC_ENCODE_ALPHA_MASK        0xff00

                              //error code of S3TCencodeEx
#define ERROR_ABORTED -1

#ifdef __cplusplus
extern "C"{
#endif

                              //progress callback of S3TCencodeEx (fProgress: 0..100); non-zero stops the encoding
typedef BOOL (*LP_S3TC_PROGRESS_CALLBACK)(float fProgress, LPVOID lpUser1, LPVOID lpUser2);

//----------------------------
                              //encode lpSrc (paletted if lpPal is set) into lpDestBuf; lpDest gets the description
                              // of the result; weight = weight of the R, G and B channel
void __cdecl S3TCencode(DDSURFACEDESC *lpSrc, PALETTEENTRY *lpPal, DDSURFACEDESC *lpDest, void *lpDestBuf,
   unsigned int dwEncodeType, float *weight);

//----------------------------
                              //S3TCencode with a progress callback (called after each block); returns 0, or
                              // ERROR_ABORTED if the callback stopped the encoding
int __cdecl S3TCencodeEx(DDSURFACEDESC *lpSrc, PALETTEENTRY *lpPal, DDSURFACEDESC *lpDest, void *lpDestBuf,
   unsigned int dwEncodeType, float *weight, LP_S3TC_PROGRESS_CALLBACK lpS3TCProgressProc, LPVOID lpArg1, LPVOID lpArg2);

#ifdef __cplusplus
}
#endif

#endif
