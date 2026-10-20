// S3TC block quantizer (s3tc.lib, S3 Inc.): the interface of S3_quant.c for s3_intrf.c. The names are guesses;
// only CodeRGBBlock and CodeAlphaBlock are known (LS3D publics).

#ifndef __S3_QUANT_H
#define __S3_QUANT_H

#define MAX_BLOCK_POINTS      16    //pixels in a 4x4 block

                              //color part of one block
struct S_rgb_block{
   int num_points;            //0 = nothing to do
   double points[MAX_BLOCK_POINTS][3];
   double weights[3];         //weight of each channel (from S3TCencode)
   int num_colors;            //colors allowed (3 or 4)
   int out_colors;            //colors used
   int ends[2][3];            //565 end colors
   int indices[MAX_BLOCK_POINTS];   //color index of each point
};

                              //alpha part of one block
struct S_alpha_block{
   int num_points;
   float values[MAX_BLOCK_POINTS];  //0..1
   int zero_special;          //1 = 0.0 may be coded as index 6 (6 level mode)
   int one_special;           //1 = 1.0 may be coded as index 7
   int mode;                  //levels used: 8 or 6
   int ends[2];               //8-bit end values
   int indices[MAX_BLOCK_POINTS];
};

//----------------------------
                              //encode the color part of a block
void CodeRGBBlock(struct S_rgb_block *block);

//----------------------------
                              //encode the alpha part of a block
void CodeAlphaBlock(struct S_alpha_block *block);

#endif
