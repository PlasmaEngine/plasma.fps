#include <FpsPlugin/FpsPCH.h>

#include <CamerasPlugin/Core/CameraDirectorComponent.h>
#include <CamerasPlugin/Core/CameraWorldModule.h>
#include <Core/Input/DeviceTypes/MouseKeyboard.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Configuration/CVar.h>
#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsScriptedInput.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <GameEngine/Configuration/InputBindings.h>
#include <GameEngine/GameApplication/GameApplication.h>

static plCVarBool cvar_FpsDebugFreeMouse("Fps.Debug.FreeMouse", false, plCVarFlags::Default, "Players never hide or lock the mouse cursor (for scripted play tests on a machine someone is using).");

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsActorComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("LocalPlayer", m_bIsPlayer)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("PlayerIndex", m_uiPlayerIndex)->AddAttributes(new plClampValueAttribute(0, 7)),
    PL_ACCESSOR_PROPERTY("ViewObject", DummyGetter, SetViewObjectReference)->AddAttributes(new plGameObjectReferenceAttribute()),
    PL_MEMBER_PROPERTY("LockMouse", m_bLockMouse)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsPlayer),
    PL_SCRIPT_FUNCTION_PROPERTY(GetPlayerIndex),
    PL_SCRIPT_FUNCTION_PROPERTY(IsInputAllowed),
    PL_SCRIPT_FUNCTION_PROPERTY(SetInputEnabled, In, "Enabled"),
    PL_SCRIPT_FUNCTION_PROPERTY(IsInputEnabled),
    PL_SCRIPT_FUNCTION_PROPERTY(GetViewPosition),
    PL_SCRIPT_FUNCTION_PROPERTY(GetViewDirection),
    PL_SCRIPT_FUNCTION_PROPERTY(GetInputSetting, In, "Name", In, "Default"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetScore),
    PL_SCRIPT_FUNCTION_PROPERTY(GetKills),
    PL_SCRIPT_FUNCTION_PROPERTY(GetDeaths),
    PL_SCRIPT_FUNCTION_PROPERTY(GetAssists),
    PL_SCRIPT_FUNCTION_PROPERTY(IsDead),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsDied, OnMsgDied),
  }
  PL_END_MESSAGEHANDLERS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsActorComponent::plFpsActorComponent() = default;
plFpsActorComponent::~plFpsActorComponent() = default;

void plFpsActorComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_bIsPlayer;
  s << m_uiPlayerIndex;
  inout_stream.WriteGameObjectHandle(m_hViewObject);
  s << m_bLockMouse;
}

void plFpsActorComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_bIsPlayer;
  s >> m_uiPlayerIndex;
  m_hViewObject = inout_stream.ReadGameObjectHandle();
  s >> m_bLockMouse;
}

void plFpsActorComponent::OnActivated()
{
  SUPER::OnActivated();
  GetWorld()->GetOrCreateModule<plFpsWorldModule>()->RegisterActor(this);
}

void plFpsActorComponent::OnDeactivated()
{
  if (plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    pModule->UnregisterActor(this);

  if (m_bMouseLocked)
    SetMouseLocked(false);

  SUPER::OnDeactivated();
}

void plFpsActorComponent::SetViewObjectReference(const char* szReference)
{
  auto resolver = GetWorld()->GetGameObjectReferenceResolver();

  if (!resolver.IsValid())
    return;

  m_hViewObject = resolver(szReference, GetHandle(), "ViewObject");
}

const plGameObject* plFpsActorComponent::GetViewObjectOrSelf() const
{
  const plGameObject* pView = nullptr;
  if (GetWorld()->TryGetObject(m_hViewObject, pView))
    return pView;

  return GetOwner();
}

plVec3 plFpsActorComponent::GetViewPosition() const
{
  return GetViewObjectOrSelf()->GetGlobalPosition();
}

plVec3 plFpsActorComponent::GetViewDirection() const
{
  return GetViewObjectOrSelf()->GetGlobalDirForwards().GetNormalized();
}

bool plFpsActorComponent::IsInputAllowed() const
{
  if (!m_bIsPlayer || !m_bInputEnabled || IsDead() || plFpsScriptedInput::IsActive())
    return false;

  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  return pModule == nullptr || !pModule->IsInputBlocked();
}

float plFpsActorComponent::GetInputSetting(plStringView sName, float fDefault) const
{
  if (plGameApplication* pApp = plGameApplication::GetGameApplicationInstance())
    return pApp->GetInputBindings().GetValue(sName, fDefault);

  return fDefault;
}

plFpsCharacterComponent* plFpsActorComponent::GetCharacter() const
{
  plFpsCharacterComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsHealthComponent* plFpsActorComponent::GetHealth() const
{
  plFpsHealthComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsInventoryComponent* plFpsActorComponent::GetInventory() const
{
  plFpsInventoryComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsWeaponComponent* plFpsActorComponent::GetWeapon() const
{
  // asked several times a frame: the weapon found last time, while it still exists
  plFpsWeaponComponent* pWeapon = nullptr;
  if (!m_hCachedWeapon.IsInvalidated() && const_cast<plWorld*>(GetWorld())->TryGetComponent(m_hCachedWeapon, pWeapon) && pWeapon->IsActive())
    return pWeapon;

  pWeapon = plFpsUtils::FindComponentInChildren<plFpsWeaponComponent>(const_cast<plGameObject*>(GetOwner()));
  m_hCachedWeapon = pWeapon ? pWeapon->GetHandle() : plComponentHandle();
  return pWeapon;
}

bool plFpsActorComponent::IsDead() const
{
  const plFpsHealthComponent* pHealth = GetHealth();
  return pHealth != nullptr && pHealth->IsDead();
}

plCameraDirectorComponent* plFpsActorComponent::FindCameraDirector() const
{
  if (!m_bIsPlayer)
    return nullptr;

  plCameraWorldModule* pCamMod = const_cast<plWorld*>(GetWorld())->GetModule<plCameraWorldModule>();
  return pCamMod ? pCamMod->FindDirector(m_uiPlayerIndex) : nullptr;
}

plFpsActorComponent* plFpsActorComponent::FindActor(const plGameObject* pObject)
{
  if (pObject == nullptr)
    return nullptr;

  return plFpsUtils::FindComponentInParents<plFpsActorComponent>(const_cast<plGameObject*>(pObject));
}

plFpsActorComponent* plFpsActorComponent::FindPlayerActor(const plGameObject* pObject)
{
  plFpsActorComponent* pActor = FindActor(pObject);
  return pActor != nullptr && pActor->IsPlayer() ? pActor : nullptr;
}

void plFpsActorComponent::SendViewFeedback(const plGameObject* pFrom, plMsgFpsViewFeedback& msg)
{
  if (plFpsActorComponent* pActor = FindActor(pFrom))
    pActor->GetOwner()->SendMessage(msg);
}

void plFpsActorComponent::SendToActor(plGameObject* pFrom, plMessage& ref_msg)
{
  if (pFrom == nullptr)
    return;

  plFpsActorComponent* pActor = FindActor(pFrom);
  plGameObject* pTarget = pActor != nullptr ? pActor->GetOwner() : pFrom;
  pTarget->SendMessage(ref_msg);

  // the object that raised it hears it too, when it is not the actor's
  if (pTarget != pFrom)
    pFrom->SendMessage(ref_msg);
}

void plFpsActorComponent::OnMsgDied(plMsgFpsDied& msg)
{
  PL_IGNORE_UNUSED(msg);
  ++m_iDeaths;
}

void plFpsActorComponent::SetMouseLocked(bool bLocked)
{
  m_bMouseLocked = bLocked;

  for (plInputDevice* pDevice = plInputDevice::GetFirstInstance(); pDevice != nullptr; pDevice = pDevice->GetNextInstance())
  {
    if (plInputDeviceMouseKeyboard* pMouse = plDynamicCast<plInputDeviceMouseKeyboard*>(pDevice))
    {
      pMouse->SetShowMouseCursor(!bLocked);
      pMouse->SetClipMouseCursor(bLocked ? plMouseCursorClipMode::ClipToPosition : plMouseCursorClipMode::NoClip);
    }
  }
}

void plFpsActorComponent::Update()
{
  if (!m_bIsPlayer)
    return;

  // only on changes, so a host that gives the mouse back (the editor's Shift+F1) is not fought every frame
  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  const bool bBlocked = pModule != nullptr && pModule->IsInputBlocked();
  const bool bWantLocked = m_bLockMouse && m_bInputEnabled && !bBlocked && !cvar_FpsDebugFreeMouse;
  if (bWantLocked != m_bMouseLocked)
    SetMouseLocked(bWantLocked);

  plFpsScriptedInput::Update(*this, m_uiScriptedInputPrevious);
}
