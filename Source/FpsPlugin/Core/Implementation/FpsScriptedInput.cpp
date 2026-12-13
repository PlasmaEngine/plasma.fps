#include <FpsPlugin/FpsPCH.h>

#include <Foundation/Configuration/CVar.h>
#include <Foundation/Utilities/ConversionUtils.h>
#include <Foundation/Utilities/Stats.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInteractorComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>

static plCVarBool cvar_FpsDebugReload("Fps.Debug.Reload", false, plCVarFlags::Default, "Set to reload the local player's weapon once (even when its magazine is full).");
static plCVarString cvar_FpsDebugInput("Fps.Debug.Input", "", plCVarFlags::Default, "Input held for the players, for scripted play tests. Words: forward back left right jump sprint crouch aim fire reload use autoaim (face the nearest living character) slot1..slot9 turn=<degrees per second, positive left>.");
plCVarBool cvar_FpsDebugIgnoreDevices("Fps.Debug.IgnoreDevices", false, plCVarFlags::Default, "Players ignore the keyboard, mouse and gamepad; only Fps.Debug.Input drives them, and menus do not follow the mouse pointer (so a scripted play test is not disturbed by someone using the machine).");
plCVarBool cvar_FpsDebugStats("Fps.Debug.Stats", false, plCVarFlags::Default, "Writes the player's state (position, movement state, health, weapon, ammo, score) to the stats under Fps/Player/.");

namespace
{
  struct ScriptedInput
  {
    float m_fForward = 0.0f;
    float m_fRight = 0.0f;
    float m_fTurnDegreesPerSecond = 0.0f;
    bool m_bJump = false;
    bool m_bSprint = false;
    bool m_bCrouch = false;
    bool m_bAim = false;
    bool m_bFire = false;
    bool m_bReload = false;
    bool m_bUse = false;
    bool m_bAutoAim = false;
    plUInt8 m_uiSlot = 0;
  };

  // the bits of the previous frame's input, for presses
  enum Previous : plUInt32
  {
    PrevJump = PL_BIT(0),
    PrevReload = PL_BIT(1),
    PrevSlotShift = 2, // slots 1..9 use bits 3..11
  };

  ScriptedInput ReadScriptedInput()
  {
    ScriptedInput in;

    const plStringView sInput = cvar_FpsDebugInput.GetValue().GetView();
    if (sInput.IsEmpty())
      return in;

    plHybridArray<plStringView, 16> words;
    sInput.Split(false, words, " ");

    for (plStringView w : words)
    {
      if (w == "forward")
        in.m_fForward += 1.0f;
      else if (w == "back")
        in.m_fForward -= 1.0f;
      else if (w == "right")
        in.m_fRight += 1.0f;
      else if (w == "left")
        in.m_fRight -= 1.0f;
      else if (w == "jump")
        in.m_bJump = true;
      else if (w == "sprint")
        in.m_bSprint = true;
      else if (w == "crouch")
        in.m_bCrouch = true;
      else if (w == "aim")
        in.m_bAim = true;
      else if (w == "fire")
        in.m_bFire = true;
      else if (w == "reload")
        in.m_bReload = true;
      else if (w == "use")
        in.m_bUse = true;
      else if (w == "autoaim")
        in.m_bAutoAim = true;
      else if (w.StartsWith("slot") && w.GetElementCount() == 5)
        in.m_uiSlot = static_cast<plUInt8>(w.GetStartPointer()[4] - '0');
      else if (w.StartsWith("turn="))
      {
        plStringBuilder sValue = w;
        sValue.Shrink(5, 0);
        double fValue = 0.0;
        if (plConversionUtils::StringToFloat(sValue, fValue).Succeeded())
          in.m_fTurnDegreesPerSecond = static_cast<float>(fValue);
      }
    }

    return in;
  }

  void PublishDebugStats(const plFpsActorComponent& actor)
  {
    const plGameObject* pOwner = actor.GetOwner();
    const plVec3 vPos = pOwner->GetGlobalPosition();
    plStats::SetStat("Fps/Player/X", vPos.x);
    plStats::SetStat("Fps/Player/Y", vPos.y);
    plStats::SetStat("Fps/Player/Z", vPos.z);
    const plVec3 vForward = pOwner->GetGlobalDirForwards();
    plStats::SetStat("Fps/Player/Yaw", plMath::ATan2(vForward.y, vForward.x).GetDegree());
    plStats::SetStat("Fps/Player/Score", actor.GetScore());
    plStats::SetStat("Fps/Player/Kills", actor.GetKills());
    plStats::SetStat("Fps/Player/Deaths", actor.GetDeaths());

    const plFpsInteractorComponent* pInteractor = nullptr;
    plStats::SetStat("Fps/Player/Prompt", pOwner->TryGetComponentOfBaseType(pInteractor) ? pInteractor->GetPrompt() : plString());

    if (const plFpsCharacterComponent* pCharacter = actor.GetCharacter())
    {
      plStats::SetStat("Fps/Player/State", plFpsMovementState::GetName(pCharacter->GetMovementState()));
      plStats::SetStat("Fps/Player/Speed", pCharacter->GetHorizontalSpeed());
      plStats::SetStat("Fps/Player/Breath", pCharacter->GetBreath());
    }

    if (const plFpsHealthComponent* pHealth = actor.GetHealth())
    {
      plStats::SetStat("Fps/Player/Health", pHealth->GetHealth());
      plStats::SetStat("Fps/Player/Armor", pHealth->GetArmor());
      plStats::SetStat("Fps/Player/Dead", pHealth->IsDead());
    }

    if (const plFpsWeaponComponent* pWeapon = actor.GetWeapon())
    {
      const plFpsWeaponData* pData = pWeapon->AcquireData();
      plStats::SetStat("Fps/Player/Weapon", pData ? pData->m_sDisplayName : plString());
      plStats::SetStat("Fps/Player/WeaponState", static_cast<plInt32>(pWeapon->GetState()));
      plStats::SetStat("Fps/Player/Magazine", pWeapon->GetAmmoInMagazine());
      plStats::SetStat("Fps/Player/Reserve", pWeapon->GetReserveAmmo());
      plStats::SetStat("Fps/Player/Shots", pWeapon->GetShotCounter());

      // the muzzle relative to the view (x forward, y right, z up), or "none" while the weapon has no muzzle object
      plStringBuilder sMuzzle = "none";
      const plGameObject* pMuzzle = nullptr;
      if (actor.GetWorld()->TryGetObject(pWeapon->GetMuzzleObject(), pMuzzle))
      {
        const plGameObject* pEye = actor.GetViewObjectOrSelf();
        const plVec3 vLocal = pEye->GetGlobalRotation().GetInverse() * (pMuzzle->GetGlobalPosition() - pEye->GetGlobalPosition());
        sMuzzle.SetFormat("{}, {}, {}", plArgF(vLocal.x, 2), plArgF(vLocal.y, 2), plArgF(vLocal.z, 2));
      }
      plStats::SetStat("Fps/Player/Muzzle", sMuzzle.GetData());
    }
  }

  /// Turns the character towards the nearest living character that is not \a actor, at most 360 degrees a second.
  void FaceNearest(const plFpsActorComponent& actor, plFpsCharacterComponent& ref_character, float fDelta)
  {
    const plGameObject* pOwner = actor.GetOwner();
    const plVec3 vOwn = pOwner->GetGlobalPosition();
    const plGameObject* pNearest = nullptr;
    float fNearest = plMath::MaxValue<float>();

    plWorld* pWorld = const_cast<plWorld*>(actor.GetWorld());
    for (const plComponentHandle& hHealth : pWorld->GetOrCreateModule<plFpsWorldModule>()->GetHealthComponents())
    {
      const plFpsHealthComponent* pOther = nullptr;
      if (!pWorld->TryGetComponent(hHealth, pOther) || pOther->IsDead() || pOther->GetOwner() == pOwner)
        continue;

      const float fDistance = (pOther->GetOwner()->GetGlobalPosition() - vOwn).GetLengthSquared();
      if (fDistance < fNearest)
      {
        fNearest = fDistance;
        pNearest = pOther->GetOwner();
      }
    }

    if (pNearest == nullptr)
      return;

    plVec3 vTo = pNearest->GetGlobalPosition() - vOwn;
    plVec3 vForward = pOwner->GetGlobalDirForwards();
    vTo.z = 0.0f;
    vForward.z = 0.0f;

    if (!vTo.IsZero(0.01f) && !vForward.IsZero(0.01f))
    {
      const plAngle angle = plMath::ATan2(vForward.x * vTo.y - vForward.y * vTo.x, vForward.Dot(vTo));
      const plAngle maxTurn = plAngle::MakeFromDegree(360.0f * fDelta);
      ref_character.AddYaw(plMath::Clamp(angle, -maxTurn, maxTurn));
    }
  }
} // namespace

bool plFpsScriptedInput::IsActive()
{
  return cvar_FpsDebugIgnoreDevices || !cvar_FpsDebugInput.GetValue().IsEmpty();
}

bool plFpsScriptedInput::IgnoresDevices()
{
  return cvar_FpsDebugIgnoreDevices;
}

bool plFpsScriptedInput::PublishesStats()
{
  return cvar_FpsDebugStats;
}

void plFpsScriptedInput::Update(plFpsActorComponent& ref_actor, plUInt32& inout_uiPrevious)
{
  if (!ref_actor.IsPlayer())
    return;

  plFpsWeaponComponent* pWeapon = ref_actor.GetWeapon();

  // reload once on request, even with a full magazine
  if (cvar_FpsDebugReload && pWeapon != nullptr)
  {
    cvar_FpsDebugReload = false;
    pWeapon->ForceReload();
  }

  if (cvar_FpsDebugStats)
    PublishDebugStats(ref_actor);

  if (!IsActive())
  {
    inout_uiPrevious = 0;
    return;
  }

  plFpsCharacterComponent* pCharacter = ref_actor.GetCharacter();
  plFpsInventoryComponent* pInventory = ref_actor.GetInventory();
  plFpsInteractorComponent* pInteractor = nullptr;
  ref_actor.GetOwner()->TryGetComponentOfBaseType(pInteractor);

  const plFpsWorldModule* pModule = ref_actor.GetWorld()->GetModule<plFpsWorldModule>();
  const bool bBlocked = !ref_actor.IsInputEnabled() || ref_actor.IsDead() || (pModule != nullptr && pModule->IsInputBlocked());

  if (bBlocked)
  {
    if (pCharacter)
      pCharacter->SetMoveInput(0, 0);
    if (pWeapon)
      pWeapon->SetTriggerDown(false);

    inout_uiPrevious = 0;
    return;
  }

  const ScriptedInput in = ReadScriptedInput();
  const float fDelta = (float)ref_actor.GetWorld()->GetClock().GetTimeDiff().GetSeconds();
  plUInt32 uiNow = 0;

  if (pCharacter != nullptr)
  {
    const float fAimScale = pWeapon != nullptr ? pWeapon->GetAimMoveScale() : 1.0f;
    pCharacter->SetMoveInput(plMath::Clamp(in.m_fForward, -1.0f, 1.0f) * fAimScale, plMath::Clamp(in.m_fRight, -1.0f, 1.0f) * fAimScale);
    pCharacter->SetSprint(in.m_bSprint && !in.m_bFire && !in.m_bAim);
    pCharacter->SetCrouch(in.m_bCrouch);
    pCharacter->SetSwimInput(ref_actor.GetViewDirection(), in.m_bJump, in.m_bCrouch);

    if (in.m_bJump)
    {
      uiNow |= PrevJump;
      if ((inout_uiPrevious & PrevJump) == 0)
        pCharacter->RequestJump();
    }

    if (in.m_fTurnDegreesPerSecond != 0.0f)
      pCharacter->AddYaw(plAngle::MakeFromDegree(in.m_fTurnDegreesPerSecond * fDelta));

    if (in.m_bAutoAim)
      FaceNearest(ref_actor, *pCharacter, fDelta);
  }

  if (pWeapon != nullptr)
  {
    const plFpsMovementState::Enum state = pCharacter ? pCharacter->GetMovementState() : plFpsMovementState::Idle;
    const bool bLowered = state == plFpsMovementState::Sprint || state == plFpsMovementState::Slide || state == plFpsMovementState::Ladder || state == plFpsMovementState::Mantle || plFpsMovementState::IsInWater(state);

    pWeapon->SetLowered(bLowered);
    pWeapon->SetAiming(in.m_bAim);
    pWeapon->SetTriggerDown(in.m_bFire);

    if (in.m_bReload)
    {
      uiNow |= PrevReload;
      if ((inout_uiPrevious & PrevReload) == 0)
        pWeapon->Reload();
    }
  }

  if (pInventory != nullptr && in.m_uiSlot >= 1 && in.m_uiSlot <= 9)
  {
    const plUInt32 uiSlotBit = 1u << (PrevSlotShift + in.m_uiSlot);
    uiNow |= uiSlotBit;
    if ((inout_uiPrevious & uiSlotBit) == 0)
      pInventory->SelectSlot(in.m_uiSlot);
  }

  if (pInteractor != nullptr)
    pInteractor->SetUseHeld(in.m_bUse);

  inout_uiPrevious = uiNow;
}
