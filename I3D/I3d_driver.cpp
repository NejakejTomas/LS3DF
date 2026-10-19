#include <stdio.h>
#include <string.h>
#include "I3D\I3d_material.h"
#include "I3D\I3d_driver.h"
#include "I3D\I3d_sector.h"
#include "I3D\I3d_mesh.h"
#include "I3D\I3d_scene.h"

                              //names from LS3D publics
int driverTickTime;           //LS3DF 0x100bffc4
I3D_frame *pFFLastUp_;        //LS3DF 0x100afba4

                              //values set by SetState (name from LS3D's Ghidra database)
static int renderState[NUM_RENDERSTATES];   //LS3DF 0x100bfca0

//----------------------------

// LS3DF 0x10015620
I3D_driver::I3D_driver():
   unknown_list_08(0x20),
   unknown_list_18(0x20),
   unknown_list_28(0x20),
   unknown_list_38(0x20),
   scenes(0x20)
{
   unknown_58 = 0;
}

//----------------------------

// LS3DF 0x10015e50
int I3D_driver::GetState(I3D_RENDERSTATE state) const{
   if(state >= NUM_RENDERSTATES){
      dbgPrintf("!! Invalid parameter state:%u  I3D_driver::GetState()", state);
      return 0;
   }
   return renderState[state];
}

//----------------------------

// LS3DF 0x10019180
I3D_triface *I3D_driver::CreateTrifaceArray(int num_faces){
   return new I3D_triface[num_faces];
}

//----------------------------

// LS3DF 0x10019880
LS3D_RESULT I3D_driver::EnumVisualTypes(I3D_ENUMVISUALPROC *const proc, bool all) const{
   if(!proc)
      return I3DERR_INVALIDPARAMS;
   (*proc)(I3D_VISUAL_BILLBOARD, "Billboard");
   (*proc)(I3D_VISUAL_LIT_OBJECT, "Lit-object");
   (*proc)(I3D_VISUAL_MORPH, "Morph");
   (*proc)(I3D_VISUAL_OBJECT, "Object");
   (*proc)(I3D_VISUAL_SINGLEMESH, "Single-mesh");
   (*proc)(I3D_VISUAL_SINGLEMORPH, "Single-morph");
   (*proc)(I3D_VISUAL_LENSF, "Lensflare/Glow");
   (*proc)(I3D_VISUAL_PROJECTOR, "Projector");
   (*proc)(I3D_VISUAL_MIRROR, "Mirror");
   if(all){
      (*proc)(I3D_VISUAL_PART_ELEMENT, "Particle element");
      (*proc)(I3D_VISUAL_SHADOW, "Shadow");
      (*proc)(I3D_VISUAL_PART_BASE, "Part. element base");
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x10019930
const char *FrameType2StringFunc(I3D_FRAME_TYPE type){
   switch(type){
   case FRAME_VISUAL: return "FRAME_VISUAL";
   case FRAME_LIGHT: return "FRAME_LIGHT";
   case FRAME_CAMERA: return "FRAME_CAMERA";
   case FRAME_SOUND: return "FRAME_SOUND";
   case FRAME_SECTOR: return "FRAME_SECTOR";
   case FRAME_DUMMY: return "FRAME_DUMMY";
   case FRAME_TARGET: return "FRAME_TARGET";
   case FRAME_USER: return "FRAME_USER";
   case FRAME_MODEL: return "FRAME_MODEL";
   case FRAME_JOINT: return "FRAME_JOINT";
   case FRAME_VOLUME: return "FRAME_VOLUME";
   case FRAME_OCCLUDER: return "FRAME_OCCLUDER";
   case FRAME_SCENE: return "FRAME_SCENE";
   case FRAME_AREA: return "FRAME_AREA";
   case FRAME_SHADOW: return "FRAME_SHADOW";
   case FRAME_EMITOR: return "FRAME_EMITOR";
   case FRAME_LANDSCAPE: return "FRAME_LANDSCAPE";
   }
   static char buf[32];
   sprintf(buf, "Unknown type:0x%x", type);
   return buf;
}

//----------------------------

// LS3DF 0x10019a10
const char *I3D_driver::FrameType2String(I3D_FRAME_TYPE type) const{
   return FrameType2StringFunc(type);
}

//----------------------------

// LS3DF 0x10019a20
const char *I3D_driver::VisualType2String(I3D_VISUAL_TYPE type) const{
   switch(type){
   case I3D_VISUAL_BILLBOARD: return "I3D_VISUAL_BILLBOARD";
   case I3D_VISUAL_PART_BASE: return "I3D_VISUAL_PART_BASE";
   case I3D_VISUAL_SHADOW: return "I3D_VISUAL_SHADOW";
   case I3D_VISUAL_PART_ELEMENT: return "I3D_VISUAL_PART_ELEMENT";
   case I3D_VISUAL_PROJECTOR: return "I3D_VISUAL_PROJECTOR";
   case I3D_VISUAL_MORPH: return "I3D_VISUAL_MORPH";
   case I3D_VISUAL_SINGLEMESH: return "I3D_VISUAL_SINGLEMESH";
   case I3D_VISUAL_SINGLEMORPH: return "I3D_VISUAL_SINGLEMORPH";
   case I3D_VISUAL_LIT_OBJECT: return "I3D_VISUAL_LIT_OBJECT";
   case I3D_VISUAL_MIRROR: return "I3D_VISUAL_MIRROR";
   case I3D_VISUAL_OBJECT: return "I3D_VISUAL_OBJECT";
   case I3D_VISUAL_LENSF: return "I3D_VISUAL_LENSF";
   }
                              //the type as text (four characters)
   static char four_cc[5];
   static char buf[64];
   *(I3D_VISUAL_TYPE*)four_cc = type;
   four_cc[4] = 0;
   sprintf(buf, "Unknown type:0x%x  %s", type, four_cc);
   return buf;
}

//----------------------------

// LS3DF 0x10019b10
I3D_frame *I3D_driver::FindFrameFast(I3D_scene *const scene, const char *name) const{
   if(!pFFRoot)
      return NULL;
   I3D_frame *frm = pFFRoot;
   for(;;){
      int cmp = strcmp(name, frm->GetName());
      if(cmp < 0){
         if(!frm->ff_left)
            return NULL;
         frm = frm->ff_left;
         continue;
      }
      if(cmp > 0){
         if(!frm->ff_right)
            return NULL;
         frm = frm->ff_right;
         continue;
      }
      if(!cmp)
         break;
   }
                              //frames with the same name follow in ff_right
   do{
      for(I3D_frame *prnt = frm; prnt; prnt = prnt->parent){
         if(prnt->type == FRAME_SECTOR && ((I3D_sector*)prnt)->scene == scene)
            return frm;
      }
      if(!frm->ff_right)
         return NULL;
      frm = frm->ff_right;
   }while(!strcmp(name, frm->GetName()));
   return NULL;
}

//----------------------------

// LS3DF 0x10019c10
I3D_frame *I3D_driver::FindFrameFast_(const char *name, I3D_frame *frm){
   pFFLastUp_ = NULL;
   if(pFFRoot){
      I3D_frame *curr = pFFRoot;
      for(;;){
         int cmp = strcmp(name, curr->GetName());
         if(cmp < 0){
            if(!curr->ff_left)
               return NULL;
            pFFLastUp_ = curr;
            curr = curr->ff_left;
            continue;
         }
         if(cmp > 0){
            if(!curr->ff_right)
               return NULL;
            pFFLastUp_ = curr;
            curr = curr->ff_right;
            continue;
         }
         if(!cmp)
            break;
      }
                              //frames with the same name follow in ff_right
      do{
         if(curr == frm)
            return curr;
         if(!curr->ff_right){
            pFFLastUp_ = NULL;
            return NULL;
         }
         pFFLastUp_ = curr;
         curr = curr->ff_right;
      }while(!strcmp(name, curr->GetName()));
   }
   return NULL;
}

//----------------------------

//not 100%: LS3DF keeps 'first' in ebx and reloads OFFD_pFrameList; other register use
// LS3DF 0x10019dc0
void I3D_driver::OFFD_RebuildBranchOfFFTree_(I3D_frame **branch, int first, int count){
   if(!count)
      return;
                              //the middle frame, moved to the first one of the same name
   int mid = count / 2;
   for(; mid > 0; mid--){
      if(strcmp(OFFD_pFrameList[first + mid - 1]->GetName(), OFFD_pFrameList[first + mid]->GetName()))
         break;
   }
   *branch = OFFD_pFrameList[first + mid];
                              //chain the frames with the same name
   I3D_frame **link = branch;
   int num_same = 1;
   for(int i = mid + 1; i < count; i++){
      if(strcmp(OFFD_pFrameList[first + mid]->GetName(), OFFD_pFrameList[first + i]->GetName()))
         break;
      (*link)->ff_left = NULL;
      link = &(*link)->ff_right;
      *link = OFFD_pFrameList[first + i];
      num_same++;
   }
   if(mid > 0)
      OFFD_RebuildBranchOfFFTree_(&(*branch)->ff_left, first, mid);
   else
      (*branch)->ff_left = NULL;
   if(mid + num_same < count)
      OFFD_RebuildBranchOfFFTree_(&(*link)->ff_right, first + mid + num_same, count - (mid + num_same));
   else
      (*link)->ff_right = NULL;
}

//----------------------------

//not 100%: LS3DF inlines one level of enumSubtree here (pragma inline_recursion did not help)
// LS3DF 0x10019fd0
LS3D_RESULT I3D_driver::EnumFFTree(I3D_ENUMPROC *proc, unsigned int user) const{
   struct _hlp{
// LS3DF 0x1001a050
      I3DENUMRET enumSubtree(I3D_ENUMPROC *proc, unsigned int user, I3D_frame *frm){
         I3DENUMRET ret;
         if(frm->GetFFLeft()){
            ret = enumSubtree(proc, user, frm->GetFFLeft());
            if(ret)
               return ret;
         }
         ret = (*proc)(frm, user);
         if(ret)
            return ret;
         if(frm->GetFFRight())
            return enumSubtree(proc, user, frm->GetFFRight());
         return I3DENUMRET_OK;
      }
   } hlp;
   if(!pFFRoot)
      return I3D_OK;
   return hlp.enumSubtree(proc, user, pFFRoot) ? I3DERR_CANCELED : I3D_OK;
}


//----------------------------

// LS3DF 0x1001a0a0
void I3D_driver::DeleteFromSceneTickList(I3D_frame *frm){
                              //a frame is in the tick list of one scene at most
   for(int i = scenes.size(); i--; ){
      if(scenes[i]->DeleteTickFrame(frm) == I3D_OK)
         break;
   }
}