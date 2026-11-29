#include "I3d_interpolator.h"
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <new>
#include "I3D\I3d_frame.h"
#include "I3D\I3d_pose.h"
#include "I3D\I3d_animation.h"
#include "I3D\I3d_model.h"
#include "I3D\I3d_scene.h"

//----------------------------
                              //defined here as in LS3D (inlined in all callers, the linker drops the copies);
                              // compiled first, they put the vtable before Update's float constants (LS3DF)
I3D_interpolator::I3D_interpolator(I3D_IPolSet *set){
   frame = NULL;
   pose = NULL;
   pose_blend = 1.0f;
   ipol_set = set;
   memset(tracks, 0, sizeof(tracks));
}

//----------------------------

I3D_interpolator::~I3D_interpolator(){
   if(pose)
      pose->Release();
}

//----------------------------

// LS3DF 0x1001d2f0
void I3D_interpolator::SetPoseBlend(float blend){
   pose_blend = blend;
}

//----------------------------

// LS3DF 0x1001d300
LS3D_RESULT I3D_interpolator::Disable(int stage){
   tracks[stage].flags = 0;
   return I3D_OK;
}

//----------------------------

                              //values of a key table: after the times, padded to 4 bytes (name ours)
static inline void *GetKeyValues(unsigned short *times, int num){
   return (num & 1) ? times + num : times + num + 1;
}

//----------------------------

// LS3DF 0x1001d320
void I3D_interpolator::Update(){
   if(!frame)
      return;
   int i;
   unsigned short t;
                              //positions of all stages
   int num_pos = 0;
   S_vector pos;
   for(i = 0; i < IPOL_NUM_STAGES; i++){
      if((tracks[i].flags & IPTF_POS) && !(ipol_set->stages[i].blend <= 0.0f) && ipol_set->stages[i].is_on){
         S_vector key_val;
         int time = ipol_set->stages[i].curr_time;
         t = (unsigned short)(time / 40);
         unsigned short *times = tracks[i].pos_keys;
         int num = tracks[i].num_pos_keys;
         const S_vector *vals = (const S_vector*)GetKeyValues(times, num);
         const S_vector *val;
         if(times[0] > t)
            val = vals;
         else{
            --num;
            if(times[num] <= t)
               val = vals + num;
            else{
               int t0, t1;
               const S_vector *p0;
               if(num == 1){
                  p0 = vals++;
                  t1 = times[1];
                  t0 = times[0];
               }else{
                  int k = 1;
                  times++;
                  for(; k < num; times++, k++){
                     if(*times > t)
                        break;
                  }
                  vals += k;
                  p0 = vals - 1;
                  t0 = times[-1];
                  t1 = *times;
               }
               float time_f = time;
               float f = (time_f * .025f - t0) / (t1 - t0);
               key_val = (*vals - *p0) * f + *p0;
               val = &key_val;
            }
         }
         if(!num_pos || ipol_set->stages[i].blend >= 1.0f)
            pos = *val;
         else{
            float blend = ipol_set->stages[i].blend;
            pos = *val * blend + pos * (1.0f - blend);
         }
         ++num_pos;
      }
   }
                              //rotations
   int num_rot = 0;
   S_quat rot;
   for(i = 0; i < IPOL_NUM_STAGES; i++){
      if(!ipol_set->stages[i].is_on || !(tracks[i].flags & IPTF_ROT) || ipol_set->stages[i].blend <= 0.0f)
         continue;
      S_quat rot_key;
      t = (unsigned short)(ipol_set->stages[i].curr_time / 40);
      unsigned short *times = tracks[i].rot_keys;
      int num = tracks[i].num_rot_keys;
      const S_quat *vals = (const S_quat*)GetKeyValues(times, num);
      const S_quat *val;
      if(times[0] > t)
         val = vals;
      else{
         --num;
         if(times[num] <= t)
            val = vals + num;
         else{
            int t0, t1;
            const S_quat *q0;
            if(num == 1){
               q0 = vals++;
               t1 = times[1];
               t0 = times[0];
            }else{
               int k = 1;
               times++;
               for(; k < num; times++, k++){
                  if(*times > t)
                     break;
               }
               vals += k;
               q0 = vals - 1;
               t0 = times[-1];
               t1 = *times;
            }
            rot_key = q0->Slerp(*vals, ((float)ipol_set->stages[i].curr_time * .025f - t0) / (t1 - t0), false);
            val = &rot_key;
         }
      }
      if(!num_rot || ipol_set->stages[i].blend >= 1.0f){
         rot = *val;
         num_rot = 1;
      }else{
         rot = rot.Slerp(*val, ipol_set->stages[i].blend, false);
         ++num_rot;
      }
   }
                              //scales
   int num_scale = 0;
   S_vector scale;
   for(i = 0; i < IPOL_NUM_STAGES; i++){
      if((tracks[i].flags & IPTF_SCALE) && !(ipol_set->stages[i].blend <= 0.0f) && ipol_set->stages[i].is_on){
         S_vector key_val;
         int time = ipol_set->stages[i].curr_time;
         t = (unsigned short)(time / 40);
         unsigned short *times = tracks[i].scale_keys;
         int num = tracks[i].num_scale_keys;
         const S_vector *vals = (const S_vector*)GetKeyValues(times, num);
         const S_vector *val;
         if(times[0] > t)
            val = vals;
         else{
            --num;
            if(times[num] <= t)
               val = vals + num;
            else{
               int t0, t1;
               const S_vector *p0;
               if(num == 1){
                  p0 = vals++;
                  t1 = times[1];
                  t0 = times[0];
               }else{
                  int k = 1;
                  times++;
                  for(; k < num; times++, k++){
                     if(*times > t)
                        break;
                  }
                  vals += k;
                  p0 = vals - 1;
                  t0 = times[-1];
                  t1 = *times;
               }
               float time_f = time;
               float f = (time_f * .025f - t0) / (t1 - t0);
               key_val = (*vals - *p0) * f + *p0;
               val = &key_val;
            }
         }
         if(!num_scale || ipol_set->stages[i].blend >= 1.0f)
            scale = *val;
         else{
            float blend = ipol_set->stages[i].blend;
            scale = *val * blend + scale * (1.0f - blend);
         }
         ++num_scale;
      }
   }
                              //pose
   if(pose && pose_blend > 0.0f){
      if(pose_blend >= 1.0f){
         unsigned int flags = pose->GetFlags();
         if(flags & POSEF_POS)
            pos = pose->GetPos1();
         if(flags & POSEF_SCALE)
            scale = pose->GetScale1();
         if(flags & POSEF_ROT){
            if(num_rot){
               ++num_rot;
               rot = pose->rot * rot;
            }else{
               num_rot = 1;
               rot = pose->rot;
            }
         }else
         if(flags & POSEF_ABS_ROT){
            rot = pose->rot;
            num_rot = 1;
         }
      }else{
         unsigned int flags = pose->GetFlags();
         if(flags & POSEF_POS){
            if(!num_pos)
               pos = pose->GetPos1();
            else
               pos = pose->GetPos1() * pose_blend + pos * (1.0f - pose_blend);
            ++num_pos;
         }
         if(flags & POSEF_SCALE){
            if(!num_scale)
               scale = pose->GetScale1();
            else
               scale = pose->GetScale1() * pose_blend + scale * (1.0f - pose_blend);
            ++num_scale;
         }
         if(flags & POSEF_ROT){
            if(!num_rot){
               num_rot = 1;
               rot = pose->rot;
            }else{
               S_quat q;
               ++num_rot;
               q = pose->rot;
               q.s *= pose_blend;
               rot = q * rot;
            }
         }else
         if(flags & POSEF_ABS_ROT){
            if(!num_rot)
               rot = pose->rot;
            else
               rot = rot.Slerp(pose->rot, pose_blend, false);
            ++num_rot;
         }
      }
   }
   if(num_pos)
      frame->SetPos(pos);
   if(num_rot){
      if(num_rot > 1)
         rot.Normalize();
      frame->SetRot(rot);
   }
   if(num_scale)
      frame->SetScale(scale);
                              //notes and events passed since the last update
   if(!(frame->GetFrameFlags() & (IPOL_CB_NOTE | IPOL_CB_EVENT)))
      return;
   if(!frame->callback)
      return;
   for(i = 0; i < IPOL_NUM_STAGES; i++){
      S_ipol_track &tr = tracks[i];
      if(!(tr.flags & (IPTF_NOTES | IPTF_EVENTS)) || !ipol_set->stages[i].is_on)
         continue;
      t = (unsigned short)(ipol_set->stages[i].curr_time / 40);
      unsigned short t_new = (unsigned short)(ipol_set->stages[i].new_time / 40);
      if(t == t_new)
         continue;
      if(tr.flags & IPTF_EVENTS){
         if(!(frame->GetFrameFlags() & IPOL_CB_EVENT))
            continue;
         unsigned short *times = tr.note_keys;
         int num = tr.num_note_keys;
         unsigned int *events = (unsigned int*)GetKeyValues(times, num);
                              //wrapped: the time range goes over the end of the animation
         bool wrap = (ipol_set->stages[i].speed >= 0) ? (t < t_new) : (t >= t_new);
         for(int k = 0; k < num; k++, times++){
            if(wrap ? (*times > t_new || *times <= t) : (*times > t_new && *times <= t))
               frame->callback(frame, (LS3D_CALLBACK_MESSAGE)IPOL_CB_EVENT, events[k], *times * 40);
         }
      }else{
         if(!(frame->GetFrameFlags() & IPOL_CB_NOTE))
            continue;
         unsigned short *times = tr.note_keys;
         int num = tr.num_note_keys;
         unsigned short *notes = times + num;
         bool wrap = (ipol_set->stages[i].speed >= 0) ? (t < t_new) : (t >= t_new);
         for(int k = 0; k < num; k++, times++){
            if(wrap ? (*times > t_new || *times <= t) : (*times > t_new && *times <= t))
               frame->callback(frame, (LS3D_CALLBACK_MESSAGE)IPOL_CB_NOTE, notes[k], *times * 40);
         }
      }
   }
}

//----------------------------

// LS3DF 0x1001e230
void I3D_interpolator::SetPose(I3D_pose *const new_pose){
   if(new_pose == pose)
      return;
   ipol_set->changed = true;
   if(!new_pose){
      pose->Release();
      pose = NULL;
      return;
   }
   if(pose)
      pose->Release();
   pose = new_pose;
   ++new_pose->ref;
}

//----------------------------

// LS3DF 0x1001e280
I3D_IPolSet::~I3D_IPolSet(){
   Clear();
}

//----------------------------

                              //the asserts (ours) keep this function over the /Ob2 inline limit: LS3DF calls
                              // it (docs/codegen.md, "Inlining")
// LS3DF 0x1001e2e0
void I3D_IPolSet::Clear(){
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++){
      assert(*ips);
      delete *ips;
   }
   interpolators.reset();
   for(i = 0; i < IPOL_NUM_STAGES; i++){
      assert(!stages[i].is_on || stages[i].anim_set);
      if(stages[i].anim_set){
         assert(stages[i].anim_set->ref > 0);
         stages[i].anim_set->Release();
      }
   }
   memset(stages, 0, sizeof(stages));
}

//----------------------------

                              //not a function of its own in LS3DF (inline in both Ticks)
inline void I3D_IPolSet::UpdateStages(){
   if(!changed)
      return;
   changed = false;
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++)
      (*ips)->Update();
   S_ipol_stage *st;
   int stage;
   for(stage = 0, st = stages; stage < IPOL_NUM_STAGES; stage++, st++){
      if(!st->is_on)
         continue;
      st->new_time = st->curr_time;
      if(st->curr_time >= 0 && st->curr_time < st->anim_set->GetEndTime())
         continue;
                              //end of the animation: tell the first frame that wants it
      I3D_interpolator **ip = &interpolators[0];
      for(int num = interpolators.size(); num--; ip++){
         I3D_frame *frm = (*ip)->frame;
         if(frm && (frm->frm_flags & IPOL_CB_ANIM_FINISH)){
            frm->callback(frm, (LS3D_CALLBACK_MESSAGE)IPOL_CB_ANIM_FINISH, stage, 0);
            break;
         }
      }
      switch(st->options){
      case I3DANIMOP_LOOP:
         if(st->curr_time < 0)
            st->curr_time += st->anim_set->GetEndTime();
         else
            st->curr_time -= st->anim_set->GetEndTime();
         break;
      default:
         st->is_on = false;
      }
   }
}

//----------------------------

// LS3DF 0x1001e360
void I3D_IPolSet::Tick(const int *const time_deltas){
   int i;
   for(i = 0; i < IPOL_NUM_STAGES; i++){
      if(time_deltas[i]){
         changed = true;
         if(stages[i].is_on){
            stages[i].curr_time += time_deltas[i];
            stages[i].speed = time_deltas[i];
         }
      }
   }
   UpdateStages();
}

//----------------------------

// LS3DF 0x1001e470
void I3D_IPolSet::Tick(int time_delta){
   if(time_delta){
      changed = true;
      for(int i = 0; i < IPOL_NUM_STAGES; i++){
         if(stages[i].is_on){
            stages[i].curr_time += time_delta;
            stages[i].speed = time_delta;
         }
      }
   }
   UpdateStages();
}

//----------------------------

// LS3DF 0x1001e580
LS3D_RESULT I3D_IPolSet::SetAnimation(I3D_animation_set *set, unsigned int stage, float blend,
   I3D_ANIMOPTIONS options){

   S_ipol_stage &st = stages[stage];
   if(st.anim_set != set){
      if(st.anim_set){
                              //switch off the keys of the old animation
         I3D_interpolator **ips = interpolators.begin();
         for(int i = interpolators.size(); i--; ips++)
            (*ips)->tracks[stage].flags = 0;
         st.anim_set->Release();
      }
      st.anim_set = set;
      if(!set){
         st.is_on = false;
         m_releaseUnusedInterpolators();
         return I3D_OK;
      }
      ++set->ref;
   }else
   if(!set)
      return I3D_OK;
   st.is_on = true;
   st.curr_time = 0;
                              //one key frame (40 ms) before the start
   st.new_time = -40;
   if(!options)
      options = (I3D_ANIMOPTIONS)set->default_options;
   st.blend = blend;
   st.options = options;
                              //give the keys of each animation to the frame with its name
   const ANIMSET_TAB *anims = set->GetAnims();
   for(int i = set->NumAnimations(); i; anims++, i--){
      I3D_frame **frms;
      int num_frms;
      if(owner->type == FRAME_MODEL){
         frms = ((I3D_model*)owner)->frames.begin();
         num_frms = ((I3D_model*)owner)->frames.size();
      }else{
         frms = ((I3D_scene*)owner)->frames.begin();
         num_frms = ((I3D_scene*)owner)->frames.size();
      }
      for(; num_frms--; frms++){
         const I3D_frame *frm = *frms;
         if(strcmp(frm->orig_name ? frm->orig_name : "", anims->link))
            continue;
         I3D_interpolator *ip = GetFrameInterpolator(*frms);
         if(!ip)
            return I3DERR_OUTOFMEM;
                              //key tables (see ANIMF_*): word count, times, padding to 4 bytes, values
         unsigned short *keys = (unsigned short*)anims->data;
         S_ipol_track &tr = ip->tracks[stage];
         tr.flags = keys[0];
         keys += 2;
         unsigned short flags = tr.flags;
         if(flags & ANIMF_ROT){
            unsigned short num = *keys++;
            tr.rot_keys = keys;
            tr.num_rot_keys = num;
            keys += num * (1 + sizeof(S_quat) / sizeof(unsigned short));
            if(!(num & 1))
               ++keys;
         }else
            tr.num_rot_keys = 0;
         if(flags & ANIMF_POS){
            unsigned short num = *keys++;
            tr.pos_keys = keys;
            tr.num_pos_keys = num;
            keys += num * (1 + sizeof(S_vector) / sizeof(unsigned short));
            if(!(num & 1))
               ++keys;
         }else
            tr.num_pos_keys = 0;
         if(flags & ANIMF_SCL){
            unsigned short num = *keys++;
            tr.scale_keys = keys;
            tr.num_scale_keys = num;
            keys += num * (1 + sizeof(S_vector) / sizeof(unsigned short));
            if(!(num & 1))
               ++keys;
         }else
            tr.num_scale_keys = 0;
         if(flags & (ANIMF_NOTE | ANIMF_NOTE_STR)){
            tr.num_note_keys = *keys++;
            tr.note_keys = keys;
         }else
            tr.num_note_keys = 0;
         break;
      }
   }
   m_releaseUnusedInterpolators();
   changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001e7e0
LS3D_RESULT I3D_IPolSet::SetPose(I3D_frame *const frm, I3D_pose *pose){
   I3D_interpolator *ip = GetFrameInterpolator(frm);
   if(!ip)
      return I3DERR_OBJECTNOTFOUND;
   ip->SetPose(pose);
   changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001e810
LS3D_RESULT I3D_IPolSet::SetPose(const char *name, I3D_pose *pose){
   I3D_interpolator *ip = GetFrameInterpolator(name);
   if(!ip)
      return I3DERR_OBJECTNOTFOUND;
   ip->SetPose(pose);
   changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001e860
LS3D_RESULT I3D_IPolSet::SetPose(I3D_pose_set *const set){
   I3D_pose **poses = set->poses.begin();
   for(int i = set->poses.size(); i--; poses++){
      const char *link = (*poses)->name;
      I3D_interpolator *ip = GetFrameInterpolator(link ? link : "");
      if(!ip)
         return I3DERR_OBJECTNOTFOUND;
      ip->SetPose(*poses);
   }
   changed = true;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001e8c0
void I3D_IPolSet::SetPoseBlend(float blend){
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++)
      (*ips)->SetPoseBlend(blend);
   changed = true;
}

//----------------------------

// LS3DF 0x1001e900
LS3D_RESULT I3D_IPolSet::SetPoseBlend(float blend, I3D_pose_set *const set){
   changed = true;
   I3D_pose **poses = set->poses.begin();
   for(int i = set->poses.size(); i--; poses++){
      const char *link = (*poses)->name;
      I3D_interpolator *ip = GetFrameInterpolator(link ? link : "");
      if(!ip)
         return I3DERR_OBJECTNOTFOUND;
      ip->SetPoseBlend(blend);
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1001e960
float I3D_IPolSet::GetPoseBlend() const{
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++){
      if((*ips)->pose)
         return (*ips)->pose_blend;
   }
   return 0.0f;
}

//----------------------------

// LS3DF 0x1001e9a0
void I3D_IPolSet::ResetAllPoses(){
   I3D_interpolator **ips = &interpolators[0];
   for(int i = interpolators.size(); i--; ips++){
      if((*ips)->pose)
         (*ips)->SetPose(NULL);
   }
   changed = true;
}

//----------------------------

// LS3DF 0x1001e9e0
void I3D_IPolSet::m_releaseUnusedInterpolators(){
   for(int i = interpolators.size(); i--; ){
      I3D_interpolator *ip = interpolators[i];
      if(ip->pose)
         continue;
      bool used = false;
      for(int stage = IPOL_NUM_STAGES; stage--; ){
         if(stages[stage].is_on || ip->tracks[stage].flags)
            used = true;
      }
      if(!used){
         delete ip;
                              //original bug: this also drops the interpolators behind i from the list
                              // (they are not deleted; their frames are no longer animated)
         interpolators.set_count(i);
      }
   }
}

//----------------------------

// LS3DF 0x1001ea60
I3D_interpolator *I3D_IPolSet::GetFrameInterpolator(I3D_frame *const frm){
   I3D_interpolator **ips = interpolators.begin();
   for(int i = interpolators.size(); i--; ips++){
      if((*ips)->frame == frm)
         return *ips;
   }
   I3D_interpolator *ip = new I3D_interpolator(this);
   if(!ip){
      ReportError(I3DERR_OUTOFMEM, 3);
      return NULL;
   }
   interpolators.push_back(ip);
   ip->frame = frm;
   frm->frm_flags |= FRMF_INTERPOLATED;
   return ip;
}

//----------------------------

// LS3DF 0x1001eba0
I3D_interpolator *I3D_IPolSet::GetFrameInterpolator(const char *name){
   I3D_interpolator **ips = interpolators.begin();
   for(int i = interpolators.size(); i--; ips++){
      const I3D_frame *frm = (*ips)->frame;
      if(!strcmp(frm->orig_name ? frm->orig_name : "", name))
         return *ips;
   }
   I3D_frame *frm = owner->FindChildFrame(name, ENUMF_ALL | ENUMF_CASESENS);
   if(!frm)
      return NULL;
   I3D_interpolator *ip = new I3D_interpolator(this);
   if(!ip){
      ReportError(I3DERR_OUTOFMEM, 3);
      return NULL;
   }
   interpolators.push_back(ip);
   ip->frame = frm;
   frm->frm_flags |= FRMF_INTERPOLATED;
   return ip;
}
