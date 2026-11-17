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

                              //not 100%: inline decisions in the pose part (LS3DF calls the S_vector operators of the
                              // quaternion products out of line; at one site LS3DF calls operator*(float), ours
                              // inlines it and calls its constructor: ours has a bit more budget left there),
                              // register use and stack layout
// LS3DF 0x1001d320
void I3D_interpolator::Update(){
   if(!frame)
      return;
   int i;
   unsigned short t, t0, t1;
                              //positions of all stages
   int num_pos = 0;
   S_vector pos, key_val;
   S_ipol_track *tr = tracks;
   for(i = 0; i < IPOL_NUM_STAGES; i++, tr++){
      if((tr->flags & IPTF_POS) && !(ipol_set->stages[i].blend <= 0.0f) && ipol_set->stages[i].is_on){
         int time = ipol_set->stages[i].curr_time;
         t = (unsigned short)(time / 40);
         unsigned short *times = tr->pos_keys;
         int num = tr->num_pos_keys;
         S_vector *p0 = (S_vector*)GetKeyValues(times, num);
         const S_vector *val = p0;
         t0 = times[0];
         if(t0 <= t){
            int last = num - 1;
            if(times[last] <= t)
               val = p0 + last;
            else{
               S_vector *p1;
               if(last == 1){
                  t1 = times[1];
                  p1 = p0 + 1;
               }else{
                  int k = 1;
                  unsigned short *tp = times + 1;
                  for(; k < last; k++, tp++){
                     if(t < *tp)
                        break;
                  }
                  p1 = p0 + k;
                  t1 = *tp;
                  t0 = tp[-1];
                  p0 = p1 - 1;
               }
               float f = ((float)time * .025f - (float)t0) / (float)(int)(t1 - t0);
               key_val = (*p1 - *p0) * f + *p0;
               val = &key_val;
            }
         }
         if(!num_pos || ipol_set->stages[i].blend >= 1.0f){
            pos = *val;
            ++num_pos;
         }else{
            pos = *val * ipol_set->stages[i].blend + pos * (1.0f - ipol_set->stages[i].blend);
            ++num_pos;
         }
      }
   }
                              //rotations
   int num_rot = 0;
   S_quat rot, rot_key;
   tr = tracks;
   for(i = 0; i < IPOL_NUM_STAGES; i++, tr++){
      if((tr->flags & IPTF_ROT) && !(ipol_set->stages[i].blend <= 0.0f) && ipol_set->stages[i].is_on){
         int time = ipol_set->stages[i].curr_time;
         t = (unsigned short)(time / 40);
         unsigned short *times = tr->rot_keys;
         int num = tr->num_rot_keys;
         S_quat *q0 = (S_quat*)GetKeyValues(times, num);
         const S_quat *val = q0;
         t0 = times[0];
         if(t0 <= t){
            int last = num - 1;
            if(times[last] <= t)
               val = q0 + last;
            else{
               S_quat *q1;
               if(last == 1){
                  t1 = times[1];
                  q1 = q0 + 1;
               }else{
                  int k = 1;
                  unsigned short *tp = times + 1;
                  for(; k < last; k++, tp++){
                     if(t < *tp)
                        break;
                  }
                  q1 = q0 + k;
                  t1 = *tp;
                  t0 = tp[-1];
                  q0 = q1 - 1;
               }
               float f = ((float)time * .025f - (float)t0) / (float)(int)(t1 - t0);
               rot_key = q0->Slerp(*q1, f, false);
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
   }
                              //scales
   int num_scale = 0;
   S_vector scale;
   tr = tracks;
   for(i = 0; i < IPOL_NUM_STAGES; i++, tr++){
      if((tr->flags & IPTF_SCALE) && !(ipol_set->stages[i].blend <= 0.0f) && ipol_set->stages[i].is_on){
         int time = ipol_set->stages[i].curr_time;
         t = (unsigned short)(time / 40);
         unsigned short *times = tr->scale_keys;
         int num = tr->num_scale_keys;
         S_vector *p0 = (S_vector*)GetKeyValues(times, num);
         const S_vector *val = p0;
         t0 = times[0];
         if(t0 <= t){
            int last = num - 1;
            if(times[last] <= t)
               val = p0 + last;
            else{
               S_vector *p1;
               if(last == 1){
                  t1 = times[1];
                  p1 = p0 + 1;
               }else{
                  int k = 1;
                  unsigned short *tp = times + 1;
                  for(; k < last; k++, tp++){
                     if(t < *tp)
                        break;
                  }
                  p1 = p0 + k;
                  t1 = *tp;
                  t0 = tp[-1];
                  p0 = p1 - 1;
               }
               float f = ((float)time * .025f - (float)t0) / (float)(int)(t1 - t0);
               key_val = (*p1 - *p0) * f;
               key_val += *p0;
               val = &key_val;
            }
         }
         if(!num_scale || ipol_set->stages[i].blend >= 1.0f){
            scale = *val;
            ++num_scale;
         }else{
            scale = *val * ipol_set->stages[i].blend + scale * (1.0f - ipol_set->stages[i].blend);
            ++num_scale;
         }
      }
   }
                              //pose
   if(pose && pose_blend > 0.0f){
      if(pose_blend >= 1.0f){
         unsigned int flags = pose->flags;
         if(flags & POSEF_POS)
            pos = pose->pos;
         if(flags & POSEF_SCALE)
            scale = pose->scale;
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
            num_rot = 1;
            rot = pose->rot;
         }
      }else{
         unsigned int flags = pose->flags;
         if(flags & POSEF_POS){
            if(num_pos){
               pos = pose->pos * pose_blend + pos * (1.0f - pose_blend);
               ++num_pos;
            }else{
               pos = pose->pos;
               ++num_pos;
            }
         }
         if(flags & POSEF_SCALE){
            if(!num_scale)
               scale = pose->scale;
            else
               scale = pose->scale * pose_blend + scale * (1.0f - pose_blend);
            ++num_scale;
         }
         if(flags & POSEF_ROT){
            if(!num_rot){
               rot = pose->rot;
               num_rot = 1;
            }else{
               ++num_rot;
               rot = S_quat(pose->rot.s * pose_blend, pose->rot.v) * rot;
            }
         }else
         if(flags & POSEF_ABS_ROT){
            if(!num_rot){
               rot = pose->rot;
               num_rot = 1;
            }else{
               rot = rot.Slerp(pose->rot, pose_blend, false);
               ++num_rot;
            }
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
      const S_ipol_stage &st = ipol_set->stages[i];
      unsigned short t_curr = (unsigned short)(st.curr_time / 40);
      unsigned short t_new = (unsigned short)(st.new_time / 40);
      if(t_new == t_curr)
         continue;
                              //wrapped: the time range goes over the end of the animation
      bool wrap = (st.speed < 0) ? !(t_curr < t_new) : (t_curr < t_new);
      if(tr.flags & IPTF_EVENTS){
         if(!(frame->GetFrameFlags() & IPOL_CB_EVENT))
            continue;
         unsigned short *times = tr.note_keys;
         int num = tr.num_note_keys;
         unsigned int *events = (unsigned int*)GetKeyValues(times, num);
         for(int k = 0; k < num; k++){
            unsigned short key = *times++;
            if(!wrap ? (key > t_new && key <= t_curr) : (key > t_new || key <= t_curr))
               frame->callback(frame, (LS3D_CALLBACK_MESSAGE)IPOL_CB_EVENT, events[k], key * 40);
         }
      }else{
         if(!(frame->GetFrameFlags() & IPOL_CB_NOTE))
            continue;
         unsigned short *times = tr.note_keys;
         int num = tr.num_note_keys;
         unsigned short *notes = times + num;
         for(int k = 0; k < num; k++, times++){
            unsigned short key = *times;
            if(!wrap ? (key > t_new && key <= t_curr) : (key > t_new || key <= t_curr))
               frame->callback(frame, (LS3D_CALLBACK_MESSAGE)IPOL_CB_NOTE, notes[k], key * 40);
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
