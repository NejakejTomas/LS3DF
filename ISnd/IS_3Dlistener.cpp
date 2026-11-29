#include "ISnd\IS_3Dlistener.h"
#include "ISnd\IS_driver.h"
#include "eax\eax.h"
#include <string.h>

//----------------------------

// LS3DF 0x1007b060
ISND_3Dlistener::ISND_3Dlistener(){
   ref = 1;
   memset(&ds_data, 0, sizeof(ds_data));
   ds_data.flDistanceFactor = DS3D_DEFAULTDISTANCEFACTOR;
   ds_data.flDopplerFactor = DS3D_DEFAULTDOPPLERFACTOR;
   ds_data.flRolloffFactor = DS3D_DEFAULTROLLOFFFACTOR;
   ds_data.dwSize = sizeof(ds_data);
}

//----------------------------

// LS3DF 0x1007b0a0
ISND_3Dlistener::~ISND_3Dlistener(){
}

//----------------------------

// LS3DF 0x1007b0b0
int ISND_3Dlistener::AddRef(){
   return ++ref;
}

//----------------------------

// LS3DF 0x1007b0c0
int ISND_3Dlistener::Release(){
   if(--ref < 0){
      dbgPrintf("!! RefCount<0  this:0x%x  ISND_3Dlistener", this);
      return 0;
   }
   if(!ref){
      delete this;
      return 0;
   }
   return ref;
}

//----------------------------

// LS3DF 0x1007b100
LS3D_RESULT ISND_3Dlistener::SetPos(const S_vector &pos){
   ds_data.vPosition.x = pos.x;
   ds_data.vPosition.y = pos.y;
   ds_data.vPosition.z = pos.z;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b120
LS3D_RESULT ISND_3Dlistener::SetDir(const S_vector &dir, const S_vector &up){
   ds_data.vOrientFront.x = dir.x;
   ds_data.vOrientFront.y = dir.y;
   ds_data.vOrientFront.z = dir.z;
   ds_data.vOrientTop.x = up.x;
   ds_data.vOrientTop.y = up.y;
   ds_data.vOrientTop.z = up.z;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b160
LS3D_RESULT ISND_3Dlistener::SetVelocity(const S_vector &velocity){
   ds_data.vVelocity.x = velocity.x;
   ds_data.vVelocity.y = velocity.y;
   ds_data.vVelocity.z = velocity.z;
   return I3D_OK;
}

//----------------------------

                              //LS3DF's linker shares this code with I3D_material::SetEnvAlpha
// LS3DF 0x1007b180
LS3D_RESULT ISND_3Dlistener::SetDistanceFactor(float factor){
   ds_data.flDistanceFactor = factor;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b190
LS3D_RESULT ISND_3Dlistener::SetDopplerFactor(float factor){
   ds_data.flDopplerFactor = factor;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b1a0
LS3D_RESULT ISND_3Dlistener::SetRolloffFactor(float factor){
   ds_data.flRolloffFactor = factor;
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b1b0
LS3D_RESULT ISND_3Dlistener::Update(){
   HRESULT hr = pISndDriver->ds_listener8->SetAllParameters(&ds_data, DS3D_IMMEDIATE);
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}

//----------------------------
                              //value given to the property set by SetEAXProperty (name is a guess)
static unsigned int eax_data;    //LS3DF 0x101c62c0 (hash-fitted name)

                              //set one EAX 3 listener property; value is the value itself, or a pointer to the
                              // vector for the pan properties; other indices do nothing
                              //not 100%: eax and ecx swapped (driver and property set)
// LS3DF 0x1007b1e0
LS3D_RESULT ISND_3Dlistener::SetEAXProperty(int index, unsigned int value){

   if(!pISndDriver->eax_property_set || !(pISndDriver->flags & ISNDF_EAX3))
      return I3DERR_UNSUPPORTED;
   eax_data = value;
   switch(index){
   case DSPROPERTY_EAXLISTENER_ENVIRONMENT:
   case DSPROPERTY_EAXLISTENER_ENVIRONMENTSIZE:
   case DSPROPERTY_EAXLISTENER_ENVIRONMENTDIFFUSION:
   case DSPROPERTY_EAXLISTENER_ROOM:
   case DSPROPERTY_EAXLISTENER_ROOMHF:
   case DSPROPERTY_EAXLISTENER_ROOMLF:
   case DSPROPERTY_EAXLISTENER_DECAYTIME:
   case DSPROPERTY_EAXLISTENER_DECAYHFRATIO:
   case DSPROPERTY_EAXLISTENER_DECAYLFRATIO:
   case DSPROPERTY_EAXLISTENER_REFLECTIONS:
   case DSPROPERTY_EAXLISTENER_REFLECTIONSDELAY:
   case DSPROPERTY_EAXLISTENER_REVERB:
   case DSPROPERTY_EAXLISTENER_REVERBDELAY:
   case DSPROPERTY_EAXLISTENER_ECHOTIME:
   case DSPROPERTY_EAXLISTENER_ECHODEPTH:
   case DSPROPERTY_EAXLISTENER_MODULATIONTIME:
   case DSPROPERTY_EAXLISTENER_MODULATIONDEPTH:
   case DSPROPERTY_EAXLISTENER_AIRABSORPTIONHF:
   case DSPROPERTY_EAXLISTENER_HFREFERENCE:
   case DSPROPERTY_EAXLISTENER_LFREFERENCE:
   case DSPROPERTY_EAXLISTENER_ROOMROLLOFFFACTOR:
   case DSPROPERTY_EAXLISTENER_FLAGS:
      pISndDriver->eax_property_set->Set(DSPROPSETID_EAX30_ListenerProperties, index, NULL, 0, &eax_data,
         sizeof(eax_data));
      break;
   case DSPROPERTY_EAXLISTENER_REFLECTIONSPAN:
      pISndDriver->eax_property_set->Set(DSPROPSETID_EAX30_ListenerProperties, index, NULL, 0, (void*)value,
         sizeof(S_vector));
      break;
   case DSPROPERTY_EAXLISTENER_REVERBPAN:
      pISndDriver->eax_property_set->Set(DSPROPSETID_EAX30_ListenerProperties, index, NULL, 0, (void*)value,
         sizeof(S_vector));
      break;
   }
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b280
LS3D_RESULT ISND_3Dlistener::SetEAX3Property(unsigned long prop, void *data, unsigned long size){

   IKsPropertySet *ps = pISndDriver->eax_property_set;
   if(!ps || !(pISndDriver->flags & ISNDF_EAX3))
      return I3DERR_UNSUPPORTED;
   ps->Set(DSPROPSETID_EAX30_ListenerProperties, prop, NULL, 0, data, size);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b2d0
LS3D_RESULT ISND_3Dlistener::GetEAX3Property(unsigned long prop, void *data, unsigned long size,
   unsigned long *ret_size){

   IKsPropertySet *ps = pISndDriver->eax_property_set;
   if(!ps || !(pISndDriver->flags & ISNDF_EAX3))
      return I3DERR_UNSUPPORTED;
   ps->Get(DSPROPSETID_EAX30_ListenerProperties, prop, NULL, 0, data, size, ret_size);
   return I3D_OK;
}

//----------------------------

// LS3DF 0x1007b320
LS3D_RESULT ISND_3Dlistener::CommitDeferredSettings(){
   HRESULT hr = pISndDriver->ds_listener8->CommitDeferredSettings();
   return SUCCEEDED(hr) ? I3D_OK : I3DERR_GENERIC;
}
