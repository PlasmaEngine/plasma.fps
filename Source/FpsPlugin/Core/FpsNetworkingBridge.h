#pragma once

#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

/// \brief Zero-dependency header-only bridge helper for connecting plasma.fps to plasma.networking (or custom transport).
/// Single-player builds pay zero cost and never link plasma.networking. Multiplayer hosts/clients bind their authority
/// predicate and RPC/replication callbacks through this RAII helper.
class plFpsNetworkingBridge
{
public:
  struct Callbacks
  {
    plDelegate<bool()> m_IsAuthority;
    plDelegate<void(const plFpsFireReplicationEvent&)> m_OnWeaponFired;
    plDelegate<void(plGameObjectHandle, const plMsgFpsDamage&)> m_OnAuthoritativeDamage;
    plDelegate<void(plGameObjectHandle, const plTransform&)> m_OnAuthoritativeRespawn;
  };

  plFpsNetworkingBridge() = default;
  ~plFpsNetworkingBridge() { Unbind(); }

  plFpsNetworkingBridge(const plFpsNetworkingBridge&) = delete;
  plFpsNetworkingBridge& operator=(const plFpsNetworkingBridge&) = delete;

  void Bind(plWorld& ref_world, const Callbacks& callbacks)
  {
    Unbind();
    m_pModule = ref_world.GetOrCreateModule<plFpsWorldModule>();
    if (m_pModule == nullptr)
      return;

    m_pModule->m_AuthorityDelegate = callbacks.m_IsAuthority;
    m_pModule->m_OnWeaponFiredRequest = callbacks.m_OnWeaponFired;
    m_pModule->m_OnAuthoritativeDamage = callbacks.m_OnAuthoritativeDamage;
    m_pModule->m_OnAuthoritativeRespawn = callbacks.m_OnAuthoritativeRespawn;
  }

  void Unbind()
  {
    if (m_pModule == nullptr)
      return;

    m_pModule->m_AuthorityDelegate.Invalidate();
    m_pModule->m_OnWeaponFiredRequest.Invalidate();
    m_pModule->m_OnAuthoritativeDamage.Invalidate();
    m_pModule->m_OnAuthoritativeRespawn.Invalidate();
    m_pModule = nullptr;
  }

  bool IsBound() const { return m_pModule != nullptr; }

  /// \brief Applies an authoritative health/armor/dead snapshot on a non-authoritative client.
  static bool ApplyHealthSnapshot(plWorld& ref_world, plGameObjectHandle hTarget, float fHealth, float fArmor, bool bDead)
  {
    plGameObject* pTarget = nullptr;
    if (!ref_world.TryGetObject(hTarget, pTarget))
      return false;

    plFpsHealthComponent* pHealth = nullptr;
    if (!pTarget->TryGetComponentOfBaseType(pHealth))
      return false;

    pHealth->ApplyReplicatedState(fHealth, fArmor, bDead);
    return true;
  }

  /// \brief Applies an authoritative reserve ammo snapshot on a non-authoritative client.
  static bool ApplyAmmoSnapshot(plWorld& ref_world, plGameObjectHandle hActor, plStringView sAmmoType, plUInt32 uiAmount)
  {
    plGameObject* pActor = nullptr;
    if (!ref_world.TryGetObject(hActor, pActor))
      return false;

    plFpsInventoryComponent* pInv = nullptr;
    if (!pActor->TryGetComponentOfBaseType(pInv))
      return false;

    pInv->ApplyReplicatedAmmo(sAmmoType, uiAmount);
    return true;
  }

private:
  plFpsWorldModule* m_pModule = nullptr;
};
