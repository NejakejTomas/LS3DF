// Indices of I3D_driver's render states (renderState[]).

#ifndef __I3D_RENDERSTATE_H
#define __I3D_RENDERSTATE_H

                              //only the values used so far; names from Insanity3D where the meaning is the
                              // same, others are guesses
enum I3D_RENDERSTATE{
   RS_LINEARFILTER = 0,
   RS_UNKNOWN_1 = 1,          //meaning not known; 1 by default
   RS_MIPMAP = 2,             //mip filter: 0 = none, 1 = point, 2 = linear
   RS_USEZB = 3,
   RS_USEWB = 4,              //w-buffer instead of z-buffer
   RS_CLEAR = 5,              //clear the screen before rendering
   RS_CLEAR_ZB = 6,           //clear the z-buffer (and stencil) before rendering (name is a guess)
   RS_DITHER = 7,
   RS_MIPMAP_LODBIAS = 8,
   RS_WIREFRAME = 9,
   RS_LOADMIPMAP = 13,        //build mipmap levels during texture loading
   RS_TEXTUREDITHER = 16,     //texture dither during loading
   RS_TEXTURETRUECOLOR = 17,  //true color textures (name is ours)
   RS_DRAWVISUALS = 18,       //setting it makes the renderer recompute all geometry
   RS_FOG = 19,               //can't be set with IGPROB_NO_FOG
   RS_LOD_SCALE = 20,         //float
   RS_TEXTURELOWDETAIL = 21,  //lower detail: textures at half size (GetCreateFlags), objects use one level
                              // of detail lower (GetObjectLOD)
   RS_TEXTURECOMPRESS = 25,   //use texture compression if available
   RS_UNKNOWN_26 = 26,        //meaning not known; 1 by default
   RS_UNKNOWN_32 = 32,        //meaning not known; 1 by default
   RS_LMTRUECOLOR = 34,       //true color lightmaps
   RS_LMDITHER = 35,          //dither 16-bit lightmaps
   RS_UNKNOWN_38 = 38,        //copied by Render (meaning not known)
   RS_UNKNOWN_39 = 39,        //meaning not known; 1 by default
   RS_LM_AA_RATIO = 40,       //lightmap creation: samples per pixel side (1 = no antialiasing)
   RS_USESHADOWS = 43,
   RS_UNKNOWN_45 = 45,        //meaning not known; 1 by default
   RS_UNKNOWN_48 = 48,        //meaning not known; 1 by default
   RS_FF_TREE = 49,           //put named frames into the fast-find tree (name is a guess)
   RS_ICON_SIZE = 50,         //in 1/100
   RS_UNKNOWN_51 = 51,        //projectors are rendered only when set
   RS_NONORTHO_TESSELLATION = 53,   //1 / value = RsNonOrthoTessellation
   RS_PROJECTOR_54 = 54,      //see RSProjValue
   RS_SHADOW_55 = 55,         //see RsShadowNum
   RS_UNKNOWN_59 = 59,        //meaning not known; 1 by default
   RS_PROJECTOR_OFFSET = 60,  //float; offset of the projection off the faces (name is ours)
   RS_SHADOW_OFFSET = 61,     //float; offset of the shadow off the faces (name is ours)
   RS_FREE_VRAM_VB = 62,      //value 666: free all vertex buffers in video memory
};

#endif
