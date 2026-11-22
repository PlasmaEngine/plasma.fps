#pragma once

#include <Core/ResourceManager/ResourceManager.h>

template <typename ResourceType, typename DataType>
bool plFpsProfiles::LoadAndApply(plStringView sAsset, plReflectedClass* pTarget, void (*copyExtra)(const DataType&, plReflectedClass*))
{
  if (sAsset.IsEmpty())
    return false;

  plTypedResourceHandle<ResourceType> hProfile = plResourceManager::LoadResource<ResourceType>(sAsset);

  // never fail: a missing profile is a warning, the component keeps its own values
  plResourceLock<ResourceType> pRes(hProfile, plResourceAcquireMode::BlockTillLoaded_NeverFail);
  if (pRes.GetAcquireResult() != plResourceAcquireResult::Final || pRes->GetData() == nullptr)
  {
    plLog::Warning("FPS: the profile '{}' could not be loaded; '{}' keeps its own values.", sAsset, pTarget->GetDynamicRTTI()->GetTypeName());
    return false;
  }

  const DataType* pData = pRes->GetData();
  Apply(pData, plGetStaticRTTI<DataType>(), pTarget);

  if (copyExtra != nullptr)
    copyExtra(*pData, pTarget);

  return true;
}
