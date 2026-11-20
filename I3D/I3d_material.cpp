#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "I3d_material.h"
#include "IGraph\ITexture.h"
#include "IGraph\IGraph.h"
#include "I3d_renderstate.h"

                              //rw_data.dll (LS3D: _dtaRead@12); return value not used here
extern "C" int __stdcall dtaRead(int handle, void *buf, int size);
                              //LoadImage state (LS3D names; defined with the image code)
extern int LoadImageHandle;
extern const char *ImageFileName;
extern int renderState[];     //I3d_driver.cpp

//----------------------------

// LS3DF 0x1002ade0
I3D_material::I3D_material(){
   ref = 1;
   mat_flags = 1;
   texture = NULL;
   env_texture = NULL;
   ambient = diffuse = S_vector(1.0f, 1.0f, 1.0f);
   emissive = S_vector(0.0f, 0.0f, 0.0f);
   alpha = 1.0f;
   env_alpha = 1.0f;
}

//----------------------------
                              //~I3D_anim_material inlines it (/Ob2)
// LS3DF 0x1002aec0
I3D_material::~I3D_material(){
   if(texture)
      texture->Release();
   if(env_texture)
      env_texture->Release();
}

//----------------------------

// LS3DF 0x1002aef0
int I3D_material::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount<0  this:0x%x  (I3D_material)", this);
      return 0;
   }
   if(!ref){
      delete this;
      return 0;
   }
   return ref;
}

//----------------------------

// LS3DF 0x1002af20
LS3D_RESULT I3D_material::SetAmbient(const S_vector &color){
   ambient = color;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002af40
LS3D_RESULT I3D_material::SetDiffuse(const S_vector &color){
   diffuse = color;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002af60
LS3D_RESULT I3D_material::SetEmissive(const S_vector &color){
   emissive = color;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002af80
LS3D_RESULT I3D_material::SetAlpha(float a){
   alpha = a;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002af90
LS3D_RESULT I3D_material::SetTexture(ITexture *tex){
   if(tex != texture){
      if(texture)
         texture->Release();
      mat_flags &= ~(MATF_80000000 | MATF_TXT_ALPHA | MATF_CKEY | MATF_ANIM | MATF_TEXTURE);
      texture = tex;
      if(tex){
         tex->AddRef();
         if(texture->flags&6)
            mat_flags |= MATF_TXT_ALPHA;
         if(texture->flags&8){
            if(texture->flags&0x100)
               mat_flags |= MATF_TXT_ALPHA | MATF_CKEY;
            else
               mat_flags |= MATF_CKEY;
         }
         mat_flags |= MATF_TEXTURE;
      }
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b000
LS3D_RESULT I3D_material::SetEnvTexture(ITexture *tex){
   if(tex != env_texture){
      if(env_texture)
         env_texture->Release();
      env_texture = tex;
      if(tex){
         tex->AddRef();
         mat_flags |= MATF_ENV_TEXTURE;
         return I3D_OK;
      }
      mat_flags &= ~MATF_ENV_TEXTURE;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b040
LS3D_RESULT I3D_material::SetEnvTexture(ITexture *tex, unsigned int type, unsigned int mode, float a){
   if(tex != env_texture){
      if(env_texture)
         env_texture->Release();
      env_texture = tex;
      if(tex)
         tex->AddRef();
   }
   env_alpha = a;
   if(tex)
      mat_flags = (mat_flags & ~(MATF_ENV_TYPE_MASK | MATF_ENV_MODE_MASK)) | (type << 8) | (mode << 12) | MATF_ENV_TEXTURE;
   else
      mat_flags &= ~MATF_ENV_TEXTURE;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b0b0
LS3D_RESULT I3D_material::Duplicate(I3D_material *const src){
   if(!src)
      return I3DERR_INVALIDPARAMS;
   mat_flags = src->mat_flags & ~MATF_ANIM;
   SetAlpha(src->alpha);
   SetAmbient(src->ambient);
   SetDiffuse(src->diffuse);
   SetEmissive(src->emissive);
   env_alpha = src->env_alpha;
   SetTexture(src->texture);
   SetEnvTexture(src->env_texture);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b120
LS3D_RESULT I3D_material::Set2Sided(){
   mat_flags |= MATF_2SIDED;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b130
LS3D_RESULT I3D_material::SetEnvType(unsigned int type){
   mat_flags = (mat_flags & ~MATF_ENV_TYPE_MASK) | (type << 8);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b150
LS3D_RESULT I3D_material::SetEnvMode(unsigned int mode){
   mat_flags = (mat_flags & ~MATF_ENV_MODE_MASK) | (mode << 12);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b170
LS3D_RESULT I3D_material::SetEnvTile(unsigned int tile){
   mat_flags = (mat_flags & ~MATF_ENV_TILE_MASK) | tile;
   return I3D_OK;
}

//----------------------------
                              //folded in LS3DF with ISND_3Dlistener::SetDistanceFactor (same code)
// LS3DF 0x1007b180
LS3D_RESULT I3D_material::SetEnvAlpha(float a){
   env_alpha = a;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002b190
I3D_anim_material::I3D_anim_material(){
   textures.push_back(NULL);
   time_accum = 0;
   last_time = driverTickTime;
   curr_frame = 0;
   loop_start = 0;
   frame_time = 0;
   env_textures.push_back(NULL);
   env_time_accum = 0;
   env_last_time = driverTickTime;
   mat_flags |= MATF_ANIM;
   env_curr_frame = 0;
   env_loop_start = 0;
   env_frame_time = 0;
}

//----------------------------

// LS3DF 0x1002b450
I3D_anim_material::~I3D_anim_material(){
   int i;
   for(i = textures.size(); i--; ){
      if(textures[i])
         textures[i]->Release();
   }
   textures.clear();
   texture = NULL;
   for(i = env_textures.size(); i--; ){
      if(env_textures[i])
         env_textures[i]->Release();
   }
   env_textures.clear();
   env_texture = NULL;
}

//----------------------------

// LS3DF 0x1002b580
void I3D_anim_material::UpdateTexture(){
   if(textures.size() < 2 || !frame_time){
      texture = textures[0];
      return;
   }
   if(!last_time){
      texture = textures[curr_frame];
      last_time = driverTickTime;
      time_accum = 0;
      return;
   }
   int time = driverTickTime;
   if(last_time != time){
      int delta = time - last_time;
      if(loop_start == -1){
         if(delta < frame_time)
            return;
         curr_frame = rand() % textures.size();
      }else{
         time_accum += delta;
         while(time_accum >= frame_time){
            time_accum -= frame_time;
            if(++curr_frame >= textures.size())
               curr_frame = curr_frame % (textures.size() - loop_start) + loop_start;
         }
      }
      last_time = time;
   }
   texture = textures[curr_frame];
}

//----------------------------

// LS3DF 0x1002b6d0
void I3D_anim_material::UpdateEnvTexture(){
   if(env_textures.size() < 2 || !env_frame_time){
      env_texture = env_textures[0];
      return;
   }
   if(!env_last_time){
      env_texture = env_textures[env_curr_frame];
      env_last_time = driverTickTime;
      env_time_accum = 0;
      return;
   }
   int time = driverTickTime;
   if(env_last_time != time){
      int delta = time - env_last_time;
      if(env_loop_start == -1){
         if(delta < env_frame_time)
            return;
         env_curr_frame = rand() % env_textures.size();
      }else{
         env_time_accum += delta;
         while(env_time_accum >= env_frame_time){
            env_time_accum -= env_frame_time;
            if(++env_curr_frame >= env_textures.size())
               env_curr_frame = env_curr_frame % (env_textures.size() - env_loop_start) + env_loop_start;
         }
      }
      env_last_time = time;
   }
   env_texture = env_textures[env_curr_frame];
}

//----------------------------

                              //the asserts (ours) give this function the original's inline budget: LS3DF
                              // inlines vector::insert in the second push_back (docs/codegen.md, "Inlining")
// LS3DF 0x1002b830
LS3D_RESULT I3D_anim_material::Duplicate(I3D_material *const src){
   assert(src);
   int i;
   for(i = textures.size(); i--; ){
      if(textures[i])
         textures[i]->Release();
   }
   textures.clear();
   assert(!textures.size());
   for(i = env_textures.size(); i--; ){
      if(env_textures[i])
         env_textures[i]->Release();
   }
   env_textures.clear();
   assert(!env_textures.size());
   time_accum = 0;
   last_time = driverTickTime;
   curr_frame = 0;
   texture = NULL;
   env_time_accum = 0;
   env_last_time = driverTickTime;
   env_curr_frame = 0;
   env_texture = NULL;

                              //original bug: the NULL check of I3D_material::Duplicate is ignored,
                              // src is read below
   I3D_material::Duplicate(src);
                              //an I3D_anim_material only with MATF_ANIM; the cast is here because
                              // mat_flags is protected in I3D_material
   const I3D_anim_material *anim_src = (I3D_anim_material*)src;
   if(!(anim_src->mat_flags & MATF_ANIM)){
                              //one frame: the texture of the source (MATF_ANIM stays cleared)
      textures.push_back(texture);
      loop_start = 0;
      frame_time = 0;
      env_textures.push_back(env_texture);
      env_loop_start = 0;
      env_frame_time = 0;
      return I3D_OK;
   }
   mat_flags |= MATF_ANIM;
   frame_time = anim_src->frame_time;
   loop_start = anim_src->loop_start;
   env_frame_time = anim_src->env_frame_time;
   env_loop_start = anim_src->env_loop_start;
                              //the frame lists hold the references; drop the ones of SetTexture and
                              // SetEnvTexture
   if(texture)
      texture->Release();
   if(env_texture)
      env_texture->Release();

   if(anim_src->textures.size() > 0){
      for(unsigned int frame = 0; frame < anim_src->textures.size(); frame++){
         textures.push_back(anim_src->textures[frame]);
         if(textures[frame])
            textures[frame]->AddRef();
      }
      assert(textures.size() == anim_src->textures.size());
      texture = textures[0];
   }else{
      textures.push_back(NULL);
      texture = NULL;
   }
   if(anim_src->env_textures.size() > 0){
      for(unsigned int frame = 0; frame < anim_src->env_textures.size(); frame++){
         env_textures.push_back(anim_src->env_textures[frame]);
         if(env_textures[frame])
            env_textures[frame]->AddRef();
      }
      assert(env_textures.size() == anim_src->env_textures.size());
      env_texture = env_textures[0];
   }else{
      env_textures.push_back(NULL);
      env_texture = NULL;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1002bc50
bool I3D_anim_material::SetCurrentFrame(int frame){
   if(frame >= (int)textures.size())
      frame %= textures.size();
   if(frame >= 0){
      curr_frame = frame;
      last_time = 0;
   }else{
      last_time = driverTickTime;
      curr_frame = 0;
   }
   texture = textures[curr_frame];
   return true;
}

//----------------------------

// LS3DF 0x1002bcd0
bool I3D_anim_material::SetEnvCurrentFrame(int frame){
   if(frame > (int)env_textures.size() || env_textures.empty())
      return false;
   if(frame >= 0){
      env_curr_frame = frame;
      env_last_time = 0;
   }else{
      env_last_time = driverTickTime;
      env_curr_frame = 0;
   }
   env_texture = env_textures[env_curr_frame];
   return true;
}

//----------------------------
                              //creation flags of the base texture that the env texture doesn't take (name is ours)
static const unsigned int ENV_TEXTURE_CLEARED_FLAGS = ITC_KEEP_PIXELS | ITC_DITHER | ITC_UNKNOWN_40 | ITC_COLORKEY |
   ITC_USE_ALPHA | ITC_IMAGE_ALPHA;

//----------------------------
// ITexture creation flags from the material flags and the render states (meaning of most bits not
// known). Name ours; the flags by reference: by value, VC6 keeps mat_flags in a register for the
// callers' 'mat_flags |=' (LS3DF does 'or [mem]').
static inline unsigned int GetCreateFlags(const unsigned int &mat_flags){
   unsigned int ct_flags = (mat_flags >> 5) & 0x40;
   if(renderState[RS_TEXTUREDITHER])
      ct_flags |= ITC_DITHER;
   if(renderState[RS_TEXTURETRUECOLOR] || (mat_flags & MATF_TRUECOLOR))
      ct_flags |= ITC_TRUECOLOR;
   else
   if(renderState[RS_TEXTURECOMPRESS] && !(mat_flags & MATF_NO_DXT))
      ct_flags |= ITC_DXT;
   if((mat_flags & MATF_MIPMAP) && renderState[RS_LOADMIPMAP])
      ct_flags |= ITC_MIPMAP;
   if(renderState[RS_TEXTURELOWDETAIL] && !(mat_flags & MATF_NO_HALF_SIZE))
      ct_flags |= ITC_HALF_SIZE;
   if(mat_flags & MATF_KEEP_PIXELS)
      ct_flags |= ITC_KEEP_PIXELS;
   if(mat_flags & MATF_CKEY){
      if(mat_flags & MATF_IMAGE_ALPHA)
         ct_flags |= ITC_COLORKEY | ITC_IMAGE_ALPHA;
      else
         ct_flags |= ITC_COLORKEY;
   }else
   if(mat_flags & MATF_TXT_ALPHA){
      if(mat_flags & MATF_IMAGE_ALPHA)
         ct_flags |= ITC_IMAGE_ALPHA;
      else
         ct_flags |= ITC_USE_ALPHA;
   }
   return ct_flags;
}

//----------------------------

// LS3DF 0x1002bd50
void I3D_material::LoadImage(){
   unsigned int ct_flags = GetCreateFlags(mat_flags);
   unsigned int tex_flags = ct_flags;
   if((ct_flags & (ITC_MIPMAP | ITC_COLORKEY)) == (ITC_MIPMAP | ITC_COLORKEY))
      mat_flags |= MATF_TXT_ALPHA;

   char name[256];
   if(mat_flags & MATF_ENV_TEXTURE){
                              //colors, alpha and env_alpha
      dtaRead(LoadImageHandle, &ambient, 0x2c);
      int len = 0;
      dtaRead(LoadImageHandle, &len, 1);
      if(len){
         dtaRead(LoadImageHandle, name, len);
         name[len] = 0;
         LS3D_RESULT ret = pGlobalIGraph->CreateITexture(name, NULL,
            (renderState[RS_LOADMIPMAP] ? ITC_MIPMAP : 0) | (ct_flags & ~ENV_TEXTURE_CLEARED_FLAGS) | ITC_UNKNOWN_80000,
            &env_texture);
         if(I3D_FAIL(ret))
            dbgPrintf(" !! ERROR creating env. texture %s  result:%s   ?::Open()  %s", name,
               I3DGetResultMessage(ret), ImageFileName);
      }
   }else{
                              //colors and alpha
      dtaRead(LoadImageHandle, &ambient, 0x28);
   }
   int name_len = 0;
   dtaRead(LoadImageHandle, &name_len, 1);
   if(name_len){
      dtaRead(LoadImageHandle, name, name_len);
      name[name_len] = 0;
      char alpha_name[256];
      if((mat_flags & MATF_TXT_ALPHA) && !(mat_flags & (MATF_80000000 | MATF_CKEY | MATF_IMAGE_ALPHA))){
         int alpha_len = 0;
         dtaRead(LoadImageHandle, &alpha_len, 1);
         if(alpha_len)
            dtaRead(LoadImageHandle, alpha_name, alpha_len);
         else
            tex_flags &= ~4;
         alpha_name[alpha_len] = 0;
      }else
         alpha_name[0] = 0;
      LS3D_RESULT ret = pGlobalIGraph->CreateITexture(name, alpha_name, tex_flags, &texture);
      if(I3D_FAIL(ret)){
         mat_flags &= ~0x800;
         dbgPrintf(" !! ERROR creating texture %s,%s  result:%s   ?::Open()  %s", name, alpha_name,
            I3DGetResultMessage(ret), ImageFileName);
      }
   }else
      mat_flags &= ~0x800;
}

//----------------------------

// LS3DF 0x1002c000
void I3D_anim_material::LoadImage(){
   char env_name[256];
   char name[256];
   char alpha_name[256];

   if(mat_flags & MATF_ENV_TEXTURE){
                              //colors, alpha and env_alpha
      dtaRead(LoadImageHandle, &ambient, 0x2c);
      int len = 0;
      dtaRead(LoadImageHandle, &len, 1);
      if(len)
         dtaRead(LoadImageHandle, env_name, len);
      env_name[len] = 0;
   }else{
                              //colors and alpha
      dtaRead(LoadImageHandle, &ambient, 0x28);
   }
   int name_len = 0;
   dtaRead(LoadImageHandle, &name_len, 1);
   if(name_len){
      dtaRead(LoadImageHandle, name, name_len);
      name[name_len] = 0;
      if((mat_flags & MATF_TXT_ALPHA) && !(mat_flags & (MATF_80000000 | MATF_CKEY | MATF_IMAGE_ALPHA))){
         int alpha_len = 0;
         dtaRead(LoadImageHandle, &alpha_len, 1);
         if(alpha_len)
            dtaRead(LoadImageHandle, alpha_name, alpha_len);
         alpha_name[alpha_len] = 0;
      }else
         alpha_name[0] = 0;
   }else{
      name[0] = 0;
      alpha_name[0] = 0;
   }
   int num_frames = 0;
   dtaRead(LoadImageHandle, &num_frames, 1);
   int env_num_frames = 0;
   dtaRead(LoadImageHandle, &env_num_frames, 1);
                              //loop_start, frame_time, env_loop_start, env_frame_time
   dtaRead(LoadImageHandle, &loop_start, 0x10);

   unsigned int ct_flags = GetCreateFlags(mat_flags);
   if((ct_flags & (ITC_MIPMAP | ITC_COLORKEY)) == (ITC_MIPMAP | ITC_COLORKEY))
      mat_flags |= MATF_TXT_ALPHA;

                              //frame file names end with "NN.ext"; NN (frame number) is replaced for each frame
   if(mat_flags & MATF_ENV_TEXTURE){
      env_textures.pop_back();//the NULL frame added by the constructor
      if(env_num_frames < 2){
         LS3D_RESULT ret = pGlobalIGraph->CreateITexture(env_name, NULL,
            (renderState[RS_LOADMIPMAP] ? ITC_MIPMAP : 0) | (ct_flags & ~ENV_TEXTURE_CLEARED_FLAGS) | ITC_UNKNOWN_80000,
            &env_texture);
         if(I3D_FAIL(ret))
            dbgPrintf(" !! ERROR creating env. texture %s  result:%s   ?::Open()  %s", env_name,
               I3DGetResultMessage(ret), ImageFileName);
         env_textures.push_back(env_texture);
      }else{
         int num_pos = strlen(env_name) - 6;
         if(num_pos < 0){
            dbgPrintf("!! ERROR Anim. environmental texture - invalid name: %s  %s", env_name, ImageFileName);
            env_textures.push_back(NULL);
         }else{
            char *num = env_name + num_pos;
            for(int i = 0; i < env_num_frames; i++){
               sprintf(num, "%02i", i);
               num[2] = '.';
               ITexture *tex = NULL;
               LS3D_RESULT ret = pGlobalIGraph->CreateITexture(env_name, NULL, ct_flags, &tex);
               if(I3D_FAIL(ret))
                  dbgPrintf(" !! ERROR creating env. texture %s  result:%s   ?::Open()  %s", env_name,
                     I3DGetResultMessage(ret), ImageFileName);
               env_textures.push_back(tex);
            }
         }
      }
   }
   if(name[0] || alpha_name[0]){
      textures.pop_back();     //the NULL frame added by the constructor
      if(num_frames < 2){
         LS3D_RESULT ret = pGlobalIGraph->CreateITexture(name, alpha_name, ct_flags, &texture);
         if(I3D_FAIL(ret))
            dbgPrintf(" !! ERROR creating texture %s,%s  result:%s   ?::Open()  %s", name, alpha_name,
               I3DGetResultMessage(ret), ImageFileName);
         textures.push_back(texture);
      }else{
         int num_pos = strlen(name) - 6;
         if(num_pos < 0){
            dbgPrintf("!! ERROR Anim. texture - invalid name: %s  %s", name, ImageFileName);
            textures.push_back(NULL);
         }else{
            char *num = name + num_pos;
            char *alpha_num = NULL;
            if(mat_flags & MATF_ALPHA_FILE){
               if(!(mat_flags & (MATF_80000000 | MATF_CKEY | MATF_IMAGE_ALPHA))){
                  int alpha_num_pos = strlen(alpha_name) - 6;
                  if(alpha_num_pos < 0){
                     dbgPrintf("!! ERROR Anim. texture - invalid alpha name: %s  (name:%s) %s", alpha_name, name,
                        ImageFileName);
                  }else{
                     alpha_num = alpha_name + alpha_num_pos;
                  }
               }
            }
            for(int i = 0; i < num_frames; i++){
               sprintf(num, "%02i", i);
               num[2] = '.';
               if(alpha_num){
                  sprintf(alpha_num, "%02i", i);
                  alpha_num[2] = '.';
               }
               ITexture *tex = NULL;
               LS3D_RESULT ret = pGlobalIGraph->CreateITexture(name, alpha_name, ct_flags, &tex);
               if(I3D_FAIL(ret))
                  dbgPrintf(" !! ERROR creating anim. texture %s,%s  result:%s   ?::Open()  %s", name, alpha_name,
                     I3DGetResultMessage(ret), ImageFileName);
               textures.push_back(tex);
            }
         }
      }
   }
   SetCurrentFrame(-1);
   SetEnvCurrentFrame(-1);
}
