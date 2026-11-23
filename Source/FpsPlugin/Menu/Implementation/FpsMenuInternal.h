#pragma once

#include <Foundation/Types/Variant.h>
#include <GameEngine/Configuration/GameSettings.h>
#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>

namespace FpsMenuDetail
{
  inline constexpr plUInt32 s_uiMaxModes = 8;

  inline plGameSettings* GetSettings()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? &pApp->GetGameSettings() : nullptr;
  }

  inline plInputBindings* GetBindings()
  {
    plGameApplication* pApp = plGameApplication::GetGameApplicationInstance();
    return pApp != nullptr ? &pApp->GetInputBindings() : nullptr;
  }

  inline plString Text(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->CanConvertTo<plString>()) ? pValue->ConvertTo<plString>() : plString();
  }

  inline bool Flag(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return pValue != nullptr && pValue->CanConvertTo<bool>() && pValue->ConvertTo<bool>();
  }

  inline plVariantArray List(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->IsA<plVariantArray>()) ? pValue->Get<plVariantArray>() : plVariantArray();
  }

  inline plVariantDictionary Dict(const plVariantDictionary& values, plStringView sKey)
  {
    const plVariant* pValue = values.GetValue(sKey);
    return (pValue != nullptr && pValue->IsA<plVariantDictionary>()) ? pValue->Get<plVariantDictionary>() : plVariantDictionary();
  }
} // namespace FpsMenuDetail
