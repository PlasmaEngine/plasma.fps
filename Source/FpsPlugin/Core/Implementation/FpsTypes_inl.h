#pragma once

#include <Core/World/GameObject.h>

template <typename T>
T* plFpsUtils::FindComponentInParents(plGameObject* pObject)
{
  while (pObject != nullptr)
  {
    T* pComponent = nullptr;
    if (pObject->TryGetComponentOfBaseType(pComponent))
      return pComponent;

    pObject = pObject->GetParent();
  }

  return nullptr;
}

template <typename T>
T* plFpsUtils::FindComponentInChildren(plGameObject* pObject)
{
  if (pObject == nullptr)
    return nullptr;

  T* pComponent = nullptr;
  if (pObject->TryGetComponentOfBaseType(pComponent))
    return pComponent;

  for (auto it = pObject->GetChildren(); it.IsValid(); ++it)
  {
    if (T* pChildComponent = FindComponentInChildren<T>(&(*it)))
      return pChildComponent;
  }

  return nullptr;
}
