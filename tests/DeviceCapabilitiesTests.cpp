#include "model/DeviceCapabilities.h"
#include <cassert>
int main(){
 for(auto name:{"RG351P","RG351M","Anbernic RG351P"," rg351m \n"}){
  const auto caps=deviceCapabilitiesForModel(name);assert(caps.singleSdSlot() && !caps.secondarySdSlot());
 }
 for(auto name:{"RG351MP","Anbernic RG351MP","RG351V","RG353M","RG353P","RG353PS","RG353V","RG353VS","RG503","RG552"})
  assert(deviceCapabilitiesForModel(name).secondarySdSlot());
 for(auto name:{"","Unknown","RG351","RG351P-compatible","RK3326"}){
  const auto caps=deviceCapabilitiesForModel(name);assert(!caps.secondarySdSlot() && !caps.singleSdSlot());
 }
 setenv("DEVICE_NAME","RG351P",1);assert(currentDeviceCapabilities().singleSdSlot());
 setenv("DEVICE_NAME","RG351MP",1);assert(currentDeviceCapabilities().secondarySdSlot());
}
