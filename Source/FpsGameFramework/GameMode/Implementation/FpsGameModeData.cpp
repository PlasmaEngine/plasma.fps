#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/ResourceManager/ResourceManager.h>
#include <Foundation/Reflection/ReflectionUtils.h>
#include <Foundation/Serialization/ReflectionSerializer.h>
#include <FpsGameFramework/GameMode/FpsGameModeData.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsGameModeData, 1, plRTTIDefaultAllocator<plFpsGameModeData>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("DisplayName", m_sDisplayName),
    PL_MEMBER_PROPERTY("Description", m_sDescription),
    PL_MEMBER_PROPERTY("BasedOn", m_sBasedOn)->AddAttributes(new plAssetBrowserAttribute("CompatibleAsset_FpsGameMode", plDependencyFlags::Package | plDependencyFlags::Transform)),
    PL_MEMBER_PROPERTY("Mode", m_pMode)->AddFlags(plPropertyFlags::PointerOwner),
    PL_ARRAY_MEMBER_PROPERTY("OverriddenProperties", m_OverriddenProperties)->AddAttributes(new plHiddenAttribute()),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsGameModeData);

plFpsGameModeData::plFpsGameModeData() = default;

plFpsGameModeData::~plFpsGameModeData()
{
  if (m_pMode != nullptr)
  {
    m_pMode->GetDynamicRTTI()->GetAllocator()->Deallocate(m_pMode);
    m_pMode = nullptr;
  }
}

bool plFpsGameModeData::IsOverridden(plStringView sProperty) const
{
  for (const plString& s : m_OverriddenProperties)
  {
    if (s == sProperty)
      return true;
  }

  return false;
}

namespace plFpsGameModes
{
  /// The mode of the asset \a sAsset, \a uiDepth deep in a Based On chain.
  plUniquePtr<plFpsGameMode> CreateModeFromAsset(plStringView sAsset, plString* out_pDisplayName, plUInt32 uiDepth)
  {
    if (sAsset.IsEmpty())
      return {};

    plFpsGameModeDataResourceHandle hData = plResourceManager::LoadResource<plFpsGameModeDataResource>(sAsset);

    // never fail: a missing asset is a warning, not an assert dialog
    plResourceLock<plFpsGameModeDataResource> pRes(hData, plResourceAcquireMode::BlockTillLoaded_NeverFail);
    if (pRes.GetAcquireResult() != plResourceAcquireResult::Final || pRes->GetData() == nullptr)
    {
      plLog::Warning("FPS game mode: the Game Mode asset '{}' could not be loaded.", sAsset);
      return {};
    }

    return CreateMode(*pRes->GetData(), out_pDisplayName, uiDepth);
  }

  void CopyProperties(const plFpsGameMode* pFrom, plFpsGameMode* pTo, const plRTTI* pBaseType, plArrayPtr<const plString> skip)
  {
    plHybridArray<const plAbstractProperty*, 32> properties;
    pBaseType->GetAllProperties(properties);

    for (const plAbstractProperty* pProp : properties)
    {
      if (pProp->GetCategory() != plPropertyCategory::Member || pProp->GetFlags().IsSet(plPropertyFlags::ReadOnly))
        continue;

      bool bSkip = false;
      for (const plString& s : skip)
        bSkip |= (s == pProp->GetPropertyName());

      if (bSkip)
        continue;

      const auto* pMember = static_cast<const plAbstractMemberProperty*>(pProp);
      plReflectionUtils::SetMemberPropertyValue(pMember, pTo, plReflectionUtils::GetMemberPropertyValue(pMember, pFrom));
    }

    // the difficulty table is inherited or overridden as a whole
    bool bSkipDifficulties = false;
    for (const plString& s : skip)
      bSkipDifficulties |= (s == "Difficulties");

    if (!bSkipDifficulties)
      pTo->m_Difficulties = pFrom->m_Difficulties;
  }

  plUniquePtr<plFpsGameMode> CreateMode(const plFpsGameModeData& data, plString* out_pDisplayName, plUInt32 uiDepth)
  {
    plString sBaseName;
    plUniquePtr<plFpsGameMode> pBase;

    if (!data.m_sBasedOn.IsEmpty())
    {
      if (uiDepth >= 8)
        plLog::Error("FPS game mode: the Based On chain is longer than 8 (a loop?) at '{}'.", data.m_sBasedOn);
      else
        pBase = CreateModeFromAsset(data.m_sBasedOn, &sBaseName, uiDepth + 1);
    }

    plUniquePtr<plFpsGameMode> pMode;

    if (data.m_pMode != nullptr && data.m_pMode->GetDynamicRTTI()->GetAllocator()->CanAllocate())
    {
      const plRTTI* pType = data.m_pMode->GetDynamicRTTI();
      pMode = pType->GetAllocator()->Allocate<plFpsGameMode>();
      plReflectionSerializer::Clone(data.m_pMode, pMode.Borrow(), pType);

      // the base decides every property of its class this asset does not override
      if (pBase != nullptr)
      {
        const plRTTI* pCommon = plReflectionUtils::GetCommonBaseType(pBase->GetDynamicRTTI(), pType);
        if (pCommon != nullptr && pCommon->IsDerivedFrom<plFpsGameMode>())
          CopyProperties(pBase.Borrow(), pMode.Borrow(), pCommon, data.m_OverriddenProperties);
      }
    }
    else
    {
      // no mode of its own: the base as it is
      pMode = std::move(pBase);
    }

    if (out_pDisplayName != nullptr)
    {
      if (!data.m_sDisplayName.IsEmpty())
        *out_pDisplayName = data.m_sDisplayName;
      else if (!sBaseName.IsEmpty())
        *out_pDisplayName = sBaseName;
      else if (pMode != nullptr)
        *out_pDisplayName = MakeDisplayName(pMode->GetDynamicRTTI());
    }

    return pMode;
  }

  plUniquePtr<plFpsGameMode> CreateMode(plStringView sAsset, plString* out_pDisplayName)
  {
    return CreateModeFromAsset(sAsset, out_pDisplayName, 0);
  }
} // namespace plFpsGameModes
