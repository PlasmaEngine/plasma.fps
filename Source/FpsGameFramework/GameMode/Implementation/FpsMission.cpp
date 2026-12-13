#include <FpsGameFramework/FpsGameFrameworkPCH.h>

#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <Foundation/Serialization/ReflectionSerializer.h>
#include <FpsPlugin/Core/FpsTypes.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Damage/FpsHealthComponent.h>
#include <FpsGameFramework/AI/FpsAiBlocks.h>
#include <FpsGameFramework/Core/FpsGameMessages.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsGameFramework/GameMode/FpsGameMode.h>
#include <FpsGameFramework/GameMode/FpsGameSession.h>
#include <FpsGameFramework/GameMode/FpsLevelComponent.h>
#include <FpsGameFramework/GameMode/FpsMission.h>
#include <FpsPlugin/Items/FpsDoorComponent.h>
#include <FpsPlugin/Items/FpsInteractableComponent.h>
#include <FpsPlugin/Items/FpsInventoryComponent.h>
#include <FpsPlugin/Core/FpsActorComponent.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsObjective, 1, plRTTINoAllocator)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Title", m_sTitle),
    PL_MEMBER_PROPERTY("RadioLine", m_sRadioLine)->AddAttributes(new plGroupAttribute("Presentation")),
    PL_MEMBER_PROPERTY("RadioSpeaker", m_sRadioSpeaker)->AddAttributes(new plGroupAttribute("Presentation")),
    PL_MEMBER_PROPERTY("Marker", m_sMarker)->AddAttributes(new plGroupAttribute("Presentation")),
    PL_ARRAY_MEMBER_PROPERTY("WakeEncounters", m_WakeEncounters)->AddAttributes(new plGroupAttribute("When it starts")),
    PL_ARRAY_MEMBER_PROPERTY("OpenDoors", m_OpenDoors)->AddAttributes(new plGroupAttribute("When it is done")),
    PL_MEMBER_PROPERTY("Checkpoint", m_sCheckpoint)->AddAttributes(new plGroupAttribute("When it is done")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsReachObjective, 1, plRTTIDefaultAllocator<plFpsReachObjective>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Target", m_sTarget),
    PL_MEMBER_PROPERTY("Radius", m_fRadius)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.25f, 200.0f)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsEliminateObjective, 1, plRTTIDefaultAllocator<plFpsEliminateObjective>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Encounters", m_Encounters),
    PL_MEMBER_PROPERTY("ShowRemaining", m_bShowRemaining)->AddAttributes(new plDefaultValueAttribute(true)),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsInteractObjective, 1, plRTTIDefaultAllocator<plFpsInteractObjective>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Interactables", m_Interactables),
    PL_MEMBER_PROPERTY("Required", m_uiRequired),
    PL_MEMBER_PROPERTY("Noun", m_sNoun)->AddAttributes(new plDefaultValueAttribute(plStringView("done"))),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsCollectObjective, 1, plRTTIDefaultAllocator<plFpsCollectObjective>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Item", m_sItem),
    PL_MEMBER_PROPERTY("Count", m_uiCount)->AddAttributes(new plDefaultValueAttribute(1), new plClampValueAttribute(1, 1000)),
    PL_MEMBER_PROPERTY("ItemObject", m_sItemObject),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsDefendObjective, 1, plRTTIDefaultAllocator<plFpsDefendObjective>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Zone", m_sZone),
    PL_MEMBER_PROPERTY("Radius", m_fRadius)->AddAttributes(new plDefaultValueAttribute(12.0f), new plClampValueAttribute(0.5f, 200.0f)),
    PL_MEMBER_PROPERTY("Duration", m_Duration)->AddAttributes(new plDefaultValueAttribute(plTime::MakeFromSeconds(60.0))),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsObjectiveGroup, 1, plRTTIDefaultAllocator<plFpsObjectiveGroup>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_ARRAY_MEMBER_PROPERTY("Objectives", m_Objectives)->AddFlags(plPropertyFlags::PointerOwner),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsScriptObjective, 1, plRTTIDefaultAllocator<plFpsScriptObjective>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Object", m_sObject),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsObjectiveComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Complete),
    PL_SCRIPT_FUNCTION_PROPERTY(Fail, In, "Reason"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetProgress, In, "Progress"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetProgressText, In, "Text"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetMarker, In, "Position"),
    PL_SCRIPT_FUNCTION_PROPERTY(ClearMarker),
    PL_SCRIPT_FUNCTION_PROPERTY(IsActive),
    PL_SCRIPT_FUNCTION_PROPERTY(IsComplete),
    PL_SCRIPT_FUNCTION_PROPERTY(GetProgress),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsMissionComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("MissionName", m_sMissionName)->AddAttributes(new plDefaultValueAttribute(plStringView("Mission"))),
    PL_MEMBER_PROPERTY("CompleteText", m_sCompleteText)->AddAttributes(new plDefaultValueAttribute(plStringView("Mission complete"))),
    PL_ARRAY_MEMBER_PROPERTY("Objectives", m_Objectives)->AddFlags(plPropertyFlags::PointerOwner),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GetCurrentIndex),
    PL_SCRIPT_FUNCTION_PROPERTY(GetObjectiveCount),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCurrentObjectiveTitle),
    PL_SCRIPT_FUNCTION_PROPERTY(IsComplete),
    PL_SCRIPT_FUNCTION_PROPERTY(IsFailed),
    PL_SCRIPT_FUNCTION_PROPERTY(CompleteObjective),
    PL_SCRIPT_FUNCTION_PROPERTY(FailMission, In, "Reason"),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsEncounterComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("StartAwake", m_bStartAwake),
    PL_MEMBER_PROPERTY("WakeOnDamage", m_bWakeOnDamage)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("WakeRadius", m_fWakeRadius)->AddAttributes(new plClampValueAttribute(0.0f, 500.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plSphereVisualizerAttribute("WakeRadius", plColorScheme::LightUI(plColorScheme::Orange)),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Wake),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsCheckpointComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("Name", m_sName),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(Save),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsTriggerComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("HalfExtents", m_vHalfExtents)->AddAttributes(new plDefaultValueAttribute(plVec3(2.0f, 2.0f, 1.5f))),
    PL_MEMBER_PROPERTY("Once", m_bOnce)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_ARRAY_MEMBER_PROPERTY("WakeEncounters", m_WakeEncounters),
    PL_MEMBER_PROPERTY("RadioLine", m_sRadioLine),
    PL_MEMBER_PROPERTY("RadioSpeaker", m_sRadioSpeaker),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
    new plBoxVisualizerAttribute("HalfExtents", 2.0f, plColorScheme::LightUI(plColorScheme::Yellow)),
  }
  PL_END_ATTRIBUTES;
}
PL_END_COMPONENT_TYPE;
// clang-format on

namespace
{
  void WriteStrings(plStreamWriter& s, const plDynamicArray<plString>& items)
  {
    s << items.GetCount();
    for (const plString& item : items)
      s << item;
  }

  void ReadStrings(plStreamReader& s, plDynamicArray<plString>& out_items)
  {
    plUInt32 uiCount = 0;
    s >> uiCount;
    out_items.SetCount(uiCount);
    for (plString& item : out_items)
      s >> item;
  }

  void WriteObjectives(plStreamWriter& s, const plDynamicArray<plFpsObjective*>& objectives)
  {
    s << objectives.GetCount();
    for (const plFpsObjective* pObjective : objectives)
    {
      const bool bValid = pObjective != nullptr;
      s << bValid;
      if (bValid)
        plReflectionSerializer::WriteObjectToBinary(s, pObjective->GetDynamicRTTI(), pObjective);
    }
  }

  void FreeObjectives(plDynamicArray<plFpsObjective*>& inout_objectives)
  {
    for (plFpsObjective* pObjective : inout_objectives)
    {
      if (pObjective != nullptr)
        pObjective->GetDynamicRTTI()->GetAllocator()->Deallocate(pObjective);
    }
    inout_objectives.Clear();
  }

  void ReadObjectives(plStreamReader& s, plDynamicArray<plFpsObjective*>& out_objectives)
  {
    FreeObjectives(out_objectives);

    plUInt32 uiCount = 0;
    s >> uiCount;
    for (plUInt32 i = 0; i < uiCount; ++i)
    {
      bool bValid = false;
      s >> bValid;
      if (!bValid)
        continue;

      const plRTTI* pType = nullptr;
      void* pObject = plReflectionSerializer::ReadObjectFromBinary(s, pType);
      if (pObject != nullptr && pType != nullptr && pType->IsDerivedFrom<plFpsObjective>())
        out_objectives.PushBack(static_cast<plFpsObjective*>(pObject));
      else if (pObject != nullptr && pType != nullptr)
        pType->GetAllocator()->Deallocate(pObject);
    }
  }

  plFpsEncounterComponent* FindEncounter(const plFpsObjectiveContext& ctx, plStringView sKey)
  {
    plGameObject* pObject = ctx.FindObject(sKey);
    plFpsEncounterComponent* pEncounter = nullptr;
    if (pObject != nullptr)
      pObject->TryGetComponentOfBaseType(pEncounter);
    return pEncounter;
  }

  plFpsInteractableComponent* FindInteractable(const plFpsObjectiveContext& ctx, plStringView sKey)
  {
    plGameObject* pObject = ctx.FindObject(sKey);
    if (pObject == nullptr)
      return nullptr;

    plFpsInteractableComponent* pInteractable = nullptr;
    if (!pObject->TryGetComponentOfBaseType(pInteractable))
      pInteractable = plFpsUtils::FindComponentInChildren<plFpsInteractableComponent>(pObject);
    return pInteractable;
  }

  bool PlayerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPos)
  {
    if (ctx.m_pPlayer == nullptr)
      return false;
    out_vPos = ctx.m_pPlayer->GetOwner()->GetGlobalPosition();
    return true;
  }

  plString FormatSeconds(float fSeconds)
  {
    const plInt32 iTotal = (plInt32)plMath::Ceil(plMath::Max(0.0f, fSeconds));
    plStringBuilder s;
    s.SetFormat("{}:{}", iTotal / 60, plArgI(iTotal % 60, 2, true));
    return s;
  }

  template <typename T>
  void ForEachInChildren(plGameObject* pRoot, T cb)
  {
    plHybridArray<plGameObject*, 32> stack;
    stack.PushBack(pRoot);
    while (!stack.IsEmpty())
    {
      plGameObject* pObj = stack.PeekBack();
      stack.PopBack();
      cb(pObj);
      for (auto it = pObj->GetChildren(); it.IsValid(); ++it)
        stack.PushBack(it);
    }
  }
} // namespace

//////////////////////////////////////////////////////////////////////////
// context

plGameObject* plFpsObjectiveContext::FindObject(plStringView sGlobalKey) const
{
  if (sGlobalKey.IsEmpty() || m_pWorld == nullptr)
    return nullptr;

  plGameObject* pObject = nullptr;
  m_pWorld->TryGetObjectWithGlobalKey(plTempHashedString(sGlobalKey), pObject);
  return pObject;
}

//////////////////////////////////////////////////////////////////////////
// plFpsObjective

plFpsObjective::plFpsObjective() = default;
plFpsObjective::~plFpsObjective() = default;

void plFpsObjective::Begin(const plFpsObjectiveContext& ctx)
{
  for (const plString& sKey : m_WakeEncounters)
  {
    if (plFpsEncounterComponent* pEncounter = FindEncounter(ctx, sKey))
      pEncounter->Wake();
    else
      plLog::Warning("Objective '{}': no encounter with the Global Key '{}'.", m_sTitle, sKey);
  }

  if (!m_sRadioLine.IsEmpty() && ctx.m_pMission != nullptr)
    ctx.m_pMission->ShowRadioLine(m_sRadioSpeaker, m_sRadioLine);
}

bool plFpsObjective::Update(const plFpsObjectiveContext& ctx)
{
  PL_IGNORE_UNUSED(ctx);
  return true;
}

void plFpsObjective::Finish(const plFpsObjectiveContext& ctx)
{
  for (const plString& sKey : m_OpenDoors)
  {
    plGameObject* pObject = ctx.FindObject(sKey);
    if (pObject == nullptr)
    {
      plLog::Warning("Objective '{}': no door with the Global Key '{}'.", m_sTitle, sKey);
      continue;
    }

    plFpsInteractableComponent* pInteractable = nullptr;
    if (pObject->TryGetComponentOfBaseType(pInteractable))
      pInteractable->SetEnabled(true);

    plFpsDoorComponent* pDoor = nullptr;
    if (pObject->TryGetComponentOfBaseType(pDoor))
      pDoor->Open();
  }

  if (!m_sCheckpoint.IsEmpty())
  {
    plGameObject* pObject = ctx.FindObject(m_sCheckpoint);
    plFpsCheckpointComponent* pCheckpoint = nullptr;
    if (pObject != nullptr && pObject->TryGetComponentOfBaseType(pCheckpoint))
    {
      pCheckpoint->Save();
      if (ctx.m_pMission != nullptr)
        ctx.m_pMission->NotifyCheckpoint();
    }
    else
    {
      plLog::Warning("Objective '{}': no checkpoint with the Global Key '{}'.", m_sTitle, m_sCheckpoint);
    }
  }
}

plString plFpsObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  PL_IGNORE_UNUSED(ctx);
  return {};
}

float plFpsObjective::GetProgress(const plFpsObjectiveContext& ctx) const
{
  PL_IGNORE_UNUSED(ctx);
  return -1.0f;
}

bool plFpsObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (const plGameObject* pMarker = ctx.FindObject(m_sMarker))
  {
    out_vPosition = pMarker->GetGlobalPosition();
    return true;
  }
  return false;
}

void plFpsObjective::GetChecklist(const plFpsObjectiveContext& ctx, plDynamicArray<plString>& out_Lines, plDynamicArray<bool>& out_Done) const
{
  PL_IGNORE_UNUSED(ctx);
  PL_IGNORE_UNUSED(out_Lines);
  PL_IGNORE_UNUSED(out_Done);
}

bool plFpsObjective::Step(const plFpsObjectiveContext& ctx)
{
  if (m_bDone)
    return true;

  if (!m_bStarted)
  {
    m_bStarted = true;
    Begin(ctx);
  }

  if (Update(ctx))
  {
    m_bDone = true;
    Finish(ctx);
  }

  return m_bDone;
}

void plFpsObjective::Reset()
{
  m_bStarted = false;
  m_bDone = false;
}

//////////////////////////////////////////////////////////////////////////
// Reach

bool plFpsReachObjective::Update(const plFpsObjectiveContext& ctx)
{
  const plGameObject* pTarget = ctx.FindObject(m_sTarget);
  plVec3 vPlayer;
  if (pTarget == nullptr || !PlayerPosition(ctx, vPlayer))
    return false;

  return (pTarget->GetGlobalPosition() - vPlayer).GetLengthSquared() <= m_fRadius * m_fRadius;
}

plString plFpsReachObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  const plGameObject* pTarget = ctx.FindObject(m_sTarget);
  plVec3 vPlayer;
  if (pTarget == nullptr || !PlayerPosition(ctx, vPlayer))
    return {};

  plStringBuilder s;
  s.SetFormat("{} m", (plInt32)plMath::Round((pTarget->GetGlobalPosition() - vPlayer).GetLength()));
  return s;
}

bool plFpsReachObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  if (const plGameObject* pTarget = ctx.FindObject(m_sTarget))
  {
    out_vPosition = pTarget->GetGlobalPosition();
    return true;
  }
  return false;
}

//////////////////////////////////////////////////////////////////////////
// Eliminate

plUInt32 plFpsEliminateObjective::CountAlive(const plFpsObjectiveContext& ctx) const
{
  plUInt32 uiAlive = 0;
  for (const plString& sKey : m_Encounters)
  {
    if (const plFpsEncounterComponent* pEncounter = FindEncounter(ctx, sKey))
      uiAlive += pEncounter->GetAliveCount();
  }
  return uiAlive;
}

void plFpsEliminateObjective::Begin(const plFpsObjectiveContext& ctx)
{
  SUPER::Begin(ctx);

  // the fights this objective is about wake with it
  for (const plString& sKey : m_Encounters)
  {
    if (plFpsEncounterComponent* pEncounter = FindEncounter(ctx, sKey))
      pEncounter->Wake();
    else
      plLog::Warning("Eliminate '{}': no encounter with the Global Key '{}'.", m_sTitle, sKey);
  }
}

bool plFpsEliminateObjective::Update(const plFpsObjectiveContext& ctx)
{
  const plUInt32 uiAlive = CountAlive(ctx);
  m_uiPeak = plMath::Max(m_uiPeak, uiAlive);

  // prefab AI appear a frame after the level: an encounter that never had anyone alive is not cleared yet
  return m_uiPeak > 0 && uiAlive == 0;
}

plString plFpsEliminateObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  if (!m_bShowRemaining)
    return {};

  const plUInt32 uiAlive = CountAlive(ctx);
  plStringBuilder s;
  s.SetFormat(uiAlive == 1 ? "{} enemy left" : "{} enemies left", uiAlive);
  return s;
}

float plFpsEliminateObjective::GetProgress(const plFpsObjectiveContext& ctx) const
{
  if (m_uiPeak == 0)
    return 0.0f;
  return 1.0f - (float)CountAlive(ctx) / (float)m_uiPeak;
}

bool plFpsEliminateObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  // once few are left, point at one of them
  if (CountAlive(ctx) > 2)
    return false;

  for (const plString& sKey : m_Encounters)
  {
    if (const plFpsEncounterComponent* pEncounter = FindEncounter(ctx, sKey); pEncounter != nullptr && pEncounter->GetAnyAlivePosition(out_vPosition))
    {
      out_vPosition.z += 1.2f;
      return true;
    }
  }
  return false;
}

void plFpsEliminateObjective::Reset()
{
  SUPER::Reset();
  m_uiPeak = 0;
}

//////////////////////////////////////////////////////////////////////////
// Interact

plUInt32 plFpsInteractObjective::GetRequired() const
{
  return m_uiRequired == 0 ? m_Interactables.GetCount() : plMath::Min(m_uiRequired, m_Interactables.GetCount());
}

plUInt32 plFpsInteractObjective::CountUsed(const plFpsObjectiveContext& ctx) const
{
  plUInt32 uiUsed = 0;
  for (const plString& sKey : m_Interactables)
  {
    if (const plFpsInteractableComponent* pInteractable = FindInteractable(ctx, sKey); pInteractable != nullptr && pInteractable->WasUsed())
      ++uiUsed;
  }
  return uiUsed;
}

void plFpsInteractObjective::Begin(const plFpsObjectiveContext& ctx)
{
  SUPER::Begin(ctx);

  // the interactables of a later objective may be switched off in the level until now
  for (const plString& sKey : m_Interactables)
  {
    if (plFpsInteractableComponent* pInteractable = FindInteractable(ctx, sKey))
      pInteractable->SetEnabled(true);
    else
      plLog::Warning("Interact '{}': no interactable with the Global Key '{}'.", m_sTitle, sKey);
  }
}

bool plFpsInteractObjective::Update(const plFpsObjectiveContext& ctx)
{
  return CountUsed(ctx) >= GetRequired();
}

plString plFpsInteractObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  plStringBuilder s;
  s.SetFormat("{} / {} {}", CountUsed(ctx), GetRequired(), m_sNoun);
  return s;
}

float plFpsInteractObjective::GetProgress(const plFpsObjectiveContext& ctx) const
{
  const plUInt32 uiRequired = GetRequired();
  return uiRequired == 0 ? 1.0f : (float)CountUsed(ctx) / (float)uiRequired;
}

bool plFpsInteractObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  // the nearest one not used yet
  plVec3 vPlayer = plVec3::MakeZero();
  const bool bHavePlayer = PlayerPosition(ctx, vPlayer);
  float fBest = plMath::MaxValue<float>();
  bool bFound = false;

  for (const plString& sKey : m_Interactables)
  {
    const plFpsInteractableComponent* pInteractable = FindInteractable(ctx, sKey);
    if (pInteractable == nullptr || pInteractable->WasUsed())
      continue;

    const plVec3 vPos = pInteractable->GetOwner()->GetGlobalPosition();
    const float fDist = bHavePlayer ? (vPos - vPlayer).GetLengthSquared() : 0.0f;
    if (fDist < fBest)
    {
      fBest = fDist;
      out_vPosition = vPos;
      bFound = true;
    }
  }
  return bFound;
}

void plFpsInteractObjective::GetChecklist(const plFpsObjectiveContext& ctx, plDynamicArray<plString>& out_Lines, plDynamicArray<bool>& out_Done) const
{
  if (m_Interactables.GetCount() < 2)
    return;

  for (const plString& sKey : m_Interactables)
  {
    const plFpsInteractableComponent* pInteractable = FindInteractable(ctx, sKey);
    out_Lines.PushBack(pInteractable != nullptr ? plString(pInteractable->GetOwner()->GetName()) : sKey);
    out_Done.PushBack(pInteractable != nullptr && pInteractable->WasUsed());
  }
}

//////////////////////////////////////////////////////////////////////////
// Collect

bool plFpsCollectObjective::Update(const plFpsObjectiveContext& ctx)
{
  const plFpsInventoryComponent* pInventory = ctx.m_pPlayer != nullptr ? ctx.m_pPlayer->GetInventory() : nullptr;
  return pInventory != nullptr && pInventory->GetItemCount(m_sItem) >= m_uiCount;
}

plString plFpsCollectObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  if (m_uiCount <= 1)
    return {};

  const plFpsInventoryComponent* pInventory = ctx.m_pPlayer != nullptr ? ctx.m_pPlayer->GetInventory() : nullptr;
  plStringBuilder s;
  s.SetFormat("{} / {}", pInventory != nullptr ? plMath::Min(pInventory->GetItemCount(m_sItem), m_uiCount) : 0u, m_uiCount);
  return s;
}

bool plFpsCollectObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  if (const plGameObject* pItem = ctx.FindObject(m_sItemObject); pItem != nullptr && pItem->IsActive())
  {
    out_vPosition = pItem->GetGlobalPosition();
    return true;
  }
  return false;
}

//////////////////////////////////////////////////////////////////////////
// Defend

void plFpsDefendObjective::Begin(const plFpsObjectiveContext& ctx)
{
  SUPER::Begin(ctx);
  m_fHeld = 0.0f;
}

bool plFpsDefendObjective::Update(const plFpsObjectiveContext& ctx)
{
  const plGameObject* pZone = ctx.FindObject(m_sZone);
  plVec3 vPlayer;
  m_bInZone = pZone != nullptr && PlayerPosition(ctx, vPlayer) && (pZone->GetGlobalPosition() - vPlayer).GetLengthSquared() <= m_fRadius * m_fRadius;

  const bool bAlive = ctx.m_pPlayer != nullptr && (ctx.m_pPlayer->GetHealth() == nullptr || !ctx.m_pPlayer->GetHealth()->IsDead());
  if (m_bInZone && bAlive)
    m_fHeld += ctx.m_fDeltaSeconds;

  return m_fHeld >= m_Duration.AsFloatInSeconds();
}

plString plFpsDefendObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  PL_IGNORE_UNUSED(ctx);
  plStringBuilder s;
  s.SetFormat("{} left{}", FormatSeconds(m_Duration.AsFloatInSeconds() - m_fHeld), m_bInZone ? "" : "  -  get back to the zone");
  return s;
}

float plFpsDefendObjective::GetProgress(const plFpsObjectiveContext& ctx) const
{
  PL_IGNORE_UNUSED(ctx);
  const float fDuration = m_Duration.AsFloatInSeconds();
  return fDuration <= 0.0f ? 1.0f : plMath::Clamp(m_fHeld / fDuration, 0.0f, 1.0f);
}

bool plFpsDefendObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  if (const plGameObject* pZone = ctx.FindObject(m_sZone))
  {
    out_vPosition = pZone->GetGlobalPosition();
    return true;
  }
  return false;
}

void plFpsDefendObjective::Reset()
{
  SUPER::Reset();
  m_fHeld = 0.0f;
  m_bInZone = false;
}

//////////////////////////////////////////////////////////////////////////
// Group

plFpsObjectiveGroup::plFpsObjectiveGroup() = default;

plFpsObjectiveGroup::~plFpsObjectiveGroup()
{
  FreeObjectives(m_Objectives);
}

void plFpsObjectiveGroup::Begin(const plFpsObjectiveContext& ctx)
{
  SUPER::Begin(ctx);
}

bool plFpsObjectiveGroup::Update(const plFpsObjectiveContext& ctx)
{
  bool bAllDone = true;
  for (plFpsObjective* pObjective : m_Objectives)
  {
    if (pObjective != nullptr && !pObjective->Step(ctx))
      bAllDone = false;
  }
  return bAllDone;
}

plString plFpsObjectiveGroup::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  PL_IGNORE_UNUSED(ctx);
  plUInt32 uiDone = 0;
  for (const plFpsObjective* pObjective : m_Objectives)
    uiDone += (pObjective != nullptr && pObjective->IsDone()) ? 1 : 0;

  plStringBuilder s;
  s.SetFormat("{} / {}", uiDone, m_Objectives.GetCount());
  return s;
}

float plFpsObjectiveGroup::GetProgress(const plFpsObjectiveContext& ctx) const
{
  PL_IGNORE_UNUSED(ctx);
  if (m_Objectives.IsEmpty())
    return 1.0f;

  plUInt32 uiDone = 0;
  for (const plFpsObjective* pObjective : m_Objectives)
    uiDone += (pObjective != nullptr && pObjective->IsDone()) ? 1 : 0;
  return (float)uiDone / (float)m_Objectives.GetCount();
}

bool plFpsObjectiveGroup::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  for (const plFpsObjective* pObjective : m_Objectives)
  {
    if (pObjective != nullptr && !pObjective->IsDone() && pObjective->GetMarkerPosition(ctx, out_vPosition))
      return true;
  }
  return false;
}

void plFpsObjectiveGroup::GetChecklist(const plFpsObjectiveContext& ctx, plDynamicArray<plString>& out_Lines, plDynamicArray<bool>& out_Done) const
{
  PL_IGNORE_UNUSED(ctx);
  for (const plFpsObjective* pObjective : m_Objectives)
  {
    if (pObjective == nullptr)
      continue;
    out_Lines.PushBack(pObjective->m_sTitle);
    out_Done.PushBack(pObjective->IsDone());
  }
}

void plFpsObjectiveGroup::Reset()
{
  SUPER::Reset();
  for (plFpsObjective* pObjective : m_Objectives)
  {
    if (pObjective != nullptr)
      pObjective->Reset();
  }
}

//////////////////////////////////////////////////////////////////////////
// plFpsMissionComponent

plFpsMissionComponent::plFpsMissionComponent() = default;

plFpsMissionComponent::~plFpsMissionComponent()
{
  ClearObjectives();
}

void plFpsMissionComponent::ClearObjectives()
{
  FreeObjectives(m_Objectives);
}

void plFpsMissionComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s << m_sMissionName;
  s << m_sCompleteText;
  WriteObjectives(s, m_Objectives);
}

void plFpsMissionComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();

  s >> m_sMissionName;
  s >> m_sCompleteText;
  ReadObjectives(s, m_Objectives);
}

void plFpsMissionComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  m_iCurrent = -1;
  m_bComplete = false;
  m_bFailed = false;
  m_bSkipCurrent = false;
  for (plFpsObjective* pObjective : m_Objectives)
  {
    if (pObjective != nullptr)
      pObjective->Reset();
  }
}

plFpsObjectiveContext plFpsMissionComponent::MakeContext() const
{
  plFpsObjectiveContext ctx;
  ctx.m_pWorld = const_cast<plWorld*>(GetWorld());
  ctx.m_pModule = ctx.m_pWorld->GetOrCreateModule<plFpsWorldModule>();
  ctx.m_pMission = const_cast<plFpsMissionComponent*>(this);
  ctx.m_pPlayer = ctx.m_pModule->FindPlayer(0);
  ctx.m_Now = GetWorld()->GetClock().GetAccumulatedTime();
  ctx.m_fDeltaSeconds = (float)GetWorld()->GetClock().GetTimeDiff().GetSeconds();
  return ctx;
}

void plFpsMissionComponent::Update()
{
  if (m_bComplete || !plFpsWorldModule::IsWorldAuthority(GetWorld()))
    return;

  const plFpsObjectiveContext ctx = MakeContext();

  // the mission waits until the game mode runs and the match is on
  const plFpsGameMode* pMode = plFpsGameSession::Get().GetMode(GetWorld());
  if (pMode == nullptr || pMode->GetPhase() == plFpsMatchPhase::Warmup || pMode->IsMatchOver() || ctx.m_pPlayer == nullptr)
    return;

  if (m_iCurrent < 0)
    m_iCurrent = 0;

  while (m_iCurrent < (plInt32)m_Objectives.GetCount())
  {
    plFpsObjective* pObjective = m_Objectives[m_iCurrent];
    const bool bWasStarted = pObjective == nullptr || pObjective->IsStarted();

    bool bDone = pObjective == nullptr || pObjective->Step(ctx);

    // a script on the mission's object hears of every objective
    if (!bWasStarted)
    {
      plMsgFpsObjectiveStarted msg;
      msg.m_sTitle = pObjective->m_sTitle;
      GetOwner()->SendMessage(msg);
    }

    // a script objective may fail the mission while it steps
    if (m_bComplete)
      return;

    if (!bDone && m_bSkipCurrent && pObjective != nullptr)
    {
      pObjective->Finish(ctx);
      bDone = true;
    }

    m_bSkipCurrent = false;

    if (!bDone)
      return;

    m_PreviousDoneAt = ctx.m_Now;

    {
      plMsgFpsObjectiveFinished msg;
      msg.m_sTitle = pObjective != nullptr ? pObjective->m_sTitle : plString();
      msg.m_iIndex = m_iCurrent;
      GetOwner()->SendMessage(msg);
    }

    ++m_iCurrent;

    plFpsGameEvent e;
    e.m_Type = plFpsGameEvent::Type::ObjectiveCaptured;
    e.m_hObject = GetOwner()->GetHandle();
    e.m_fValue = (float)m_iCurrent;
    e.m_sText = pObjective != nullptr ? pObjective->m_sTitle : plString();
    ctx.m_pModule->RaiseEvent(e);
  }

  Complete();
}

void plFpsMissionComponent::Complete()
{
  m_bComplete = true;

  plMsgFpsMissionFinished msg;
  msg.m_bCompleted = true;
  msg.m_sReason = m_sCompleteText;
  GetOwner()->SendMessage(msg);

  if (plFpsMatchMode* pMode = plDynamicCast<plFpsMatchMode*>(plFpsGameSession::Get().GetMode(GetWorld())))
    pMode->EndMatch(plGameObjectHandle(), m_sCompleteText, true);
}

plString plFpsMissionComponent::GetCurrentObjectiveTitle() const
{
  const plFpsObjective* pObjective = GetCurrentObjective();
  return pObjective != nullptr ? pObjective->m_sTitle : plString();
}

void plFpsMissionComponent::CompleteObjective()
{
  // the mission finishes it on its next update, in order with the objective's own Finish
  if (!m_bComplete)
    m_bSkipCurrent = true;
}

void plFpsMissionComponent::FailMission(plStringView sReason)
{
  if (m_bComplete)
    return;

  m_bComplete = true;
  m_bFailed = true;

  plMsgFpsMissionFinished msg;
  msg.m_bCompleted = false;
  msg.m_sReason = sReason;
  GetOwner()->SendMessage(msg);

  if (plFpsMatchMode* pMode = plDynamicCast<plFpsMatchMode*>(plFpsGameSession::Get().GetMode(GetWorld())))
    pMode->EndMatch(plGameObjectHandle(), sReason, false);
}

//////////////////////////////////////////////////////////////////////////
// plFpsScriptObjective

plFpsObjectiveComponent* plFpsScriptObjective::FindComponent(const plFpsObjectiveContext& ctx) const
{
  plGameObject* pObject = ctx.FindObject(m_sObject);
  plFpsObjectiveComponent* pComponent = nullptr;
  if (pObject != nullptr)
    pObject->TryGetComponentOfBaseType(pComponent);
  return pComponent;
}

void plFpsScriptObjective::Begin(const plFpsObjectiveContext& ctx)
{
  SUPER::Begin(ctx);

  plFpsObjectiveComponent* pComponent = FindComponent(ctx);
  if (pComponent == nullptr)
  {
    plLog::Warning("Script objective '{}': no object with the Global Key '{}' and an Fps Objective component.", m_sTitle, m_sObject);
    return;
  }

  pComponent->Activate();

  plMsgFpsObjectiveStarted msg;
  msg.m_sTitle = m_sTitle;
  pComponent->GetOwner()->SendMessage(msg);
}

bool plFpsScriptObjective::Update(const plFpsObjectiveContext& ctx)
{
  plFpsObjectiveComponent* pComponent = FindComponent(ctx);
  if (pComponent == nullptr)
    return false;

  if (pComponent->IsFailed())
  {
    if (ctx.m_pMission != nullptr)
      ctx.m_pMission->FailMission(pComponent->GetFailReason());
    return false;
  }

  return pComponent->IsComplete();
}

void plFpsScriptObjective::Finish(const plFpsObjectiveContext& ctx)
{
  SUPER::Finish(ctx);

  plFpsObjectiveComponent* pComponent = FindComponent(ctx);
  if (pComponent == nullptr)
    return;

  pComponent->Deactivate();

  plMsgFpsObjectiveFinished msg;
  msg.m_sTitle = m_sTitle;
  msg.m_iIndex = ctx.m_pMission != nullptr ? ctx.m_pMission->GetCurrentIndex() : 0;
  pComponent->GetOwner()->SendMessage(msg);
}

plString plFpsScriptObjective::GetProgressText(const plFpsObjectiveContext& ctx) const
{
  const plFpsObjectiveComponent* pComponent = FindComponent(ctx);
  return pComponent != nullptr ? pComponent->GetProgressText() : plString();
}

float plFpsScriptObjective::GetProgress(const plFpsObjectiveContext& ctx) const
{
  const plFpsObjectiveComponent* pComponent = FindComponent(ctx);
  return pComponent != nullptr ? pComponent->GetProgress() : -1.0f;
}

bool plFpsScriptObjective::GetMarkerPosition(const plFpsObjectiveContext& ctx, plVec3& out_vPosition) const
{
  // the script's marker, else the objective's Marker, else the script's object
  const plFpsObjectiveComponent* pComponent = FindComponent(ctx);
  if (pComponent != nullptr && pComponent->GetMarker(out_vPosition))
    return true;

  if (SUPER::GetMarkerPosition(ctx, out_vPosition))
    return true;

  if (pComponent != nullptr)
  {
    out_vPosition = pComponent->GetOwner()->GetGlobalPosition();
    return true;
  }

  return false;
}

//////////////////////////////////////////////////////////////////////////
// plFpsObjectiveComponent

plFpsObjectiveComponent::plFpsObjectiveComponent() = default;
plFpsObjectiveComponent::~plFpsObjectiveComponent() = default;

void plFpsObjectiveComponent::Activate()
{
  m_bActive = true;
}

void plFpsObjectiveComponent::Complete()
{
  m_bComplete = true;
}

void plFpsObjectiveComponent::Fail(plStringView sReason)
{
  m_bFailed = true;
  m_sFailReason = sReason;

  // the current objective fails the mission at once; one that is not current yet does when it starts
  if (m_bActive)
  {
    if (plFpsMissionComponent* pMission = plFpsMissionComponent::FindMission(GetWorld()))
      pMission->FailMission(sReason);
  }
}

void plFpsObjectiveComponent::SetProgress(float fProgress)
{
  m_fProgress = fProgress < 0.0f ? -1.0f : plMath::Min(fProgress, 1.0f);
}

void plFpsObjectiveComponent::SetProgressText(plStringView sText)
{
  m_sProgressText = sText;
}

void plFpsObjectiveComponent::SetMarker(const plVec3& vPosition)
{
  m_vMarker = vPosition;
  m_bHasMarker = true;
}

void plFpsObjectiveComponent::ClearMarker()
{
  m_bHasMarker = false;
}

bool plFpsObjectiveComponent::GetMarker(plVec3& out_vPosition) const
{
  if (!m_bHasMarker)
    return false;

  out_vPosition = m_vMarker;
  return true;
}

const plFpsObjective* plFpsMissionComponent::GetCurrentObjective() const
{
  if (m_iCurrent < 0 || m_iCurrent >= (plInt32)m_Objectives.GetCount())
    return nullptr;
  return m_Objectives[m_iCurrent];
}

const plFpsObjective* plFpsMissionComponent::GetPreviousObjective() const
{
  if (m_iCurrent <= 0 || m_iCurrent - 1 >= (plInt32)m_Objectives.GetCount())
    return nullptr;
  return m_Objectives[m_iCurrent - 1];
}

void plFpsMissionComponent::ShowRadioLine(plStringView sSpeaker, plStringView sLine)
{
  m_sSubtitleSpeaker = sSpeaker;
  m_sSubtitleLine = sLine;

  // long enough to read: 3 s plus a second per 15 characters
  const double fSeconds = 3.0 + sLine.GetElementCount() / 15.0;
  m_SubtitleUntil = GetWorld()->GetClock().GetAccumulatedTime() + plTime::MakeFromSeconds(fSeconds);
}

bool plFpsMissionComponent::GetSubtitle(plString& out_sSpeaker, plString& out_sLine) const
{
  if (m_sSubtitleLine.IsEmpty() || GetWorld()->GetClock().GetAccumulatedTime() > m_SubtitleUntil)
    return false;

  out_sSpeaker = m_sSubtitleSpeaker;
  out_sLine = m_sSubtitleLine;
  return true;
}

void plFpsMissionComponent::NotifyCheckpoint()
{
  m_CheckpointToastUntil = GetWorld()->GetClock().GetAccumulatedTime() + plTime::MakeFromSeconds(2.5);
}

bool plFpsMissionComponent::IsCheckpointToastShown() const
{
  return GetWorld()->GetClock().GetAccumulatedTime() < m_CheckpointToastUntil;
}

plFpsMissionComponent* plFpsMissionComponent::FindMission(const plWorld* pWorld)
{
  if (pWorld == nullptr)
    return nullptr;

  const auto* pManager = pWorld->GetComponentManager<plFpsMissionComponentManager>();
  if (pManager == nullptr)
    return nullptr;

  for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
  {
    const plFpsMissionComponent* pMission = it;
    if (pMission->IsActiveAndSimulating())
      return const_cast<plFpsMissionComponent*>(pMission);
  }
  return nullptr;
}

//////////////////////////////////////////////////////////////////////////
// plFpsEncounterComponent

plFpsEncounterComponent::plFpsEncounterComponent() = default;
plFpsEncounterComponent::~plFpsEncounterComponent() = default;

void plFpsEncounterComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s << m_bStartAwake;
  s << m_bWakeOnDamage;
  s << m_fWakeRadius;
}

void plFpsEncounterComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s >> m_bStartAwake;
  s >> m_bWakeOnDamage;
  s >> m_fWakeRadius;
}

void plFpsEncounterComponent::ApplySleep(bool bAsleep)
{
  // the ready-made brain and every AI block sleep: an enemy with its own script brain stops sensing, moving and firing
  ForEachInChildren(GetOwner(), [&](plGameObject* pObj)
    {
      bool bChanged = false;

      auto Toggle = [&](auto* pComponent)
      {
        if (pObj->TryGetComponentOfBaseType(pComponent) && pComponent->GetActiveFlag() == bAsleep)
        {
          pComponent->SetActiveFlag(!bAsleep);
          bChanged = true;
        }
      };

      Toggle(static_cast<plFpsAiShooterComponent*>(nullptr));
      Toggle(static_cast<plFpsAiSensesComponent*>(nullptr));
      Toggle(static_cast<plFpsAiMoverComponent*>(nullptr));
      Toggle(static_cast<plFpsAiGunnerComponent*>(nullptr));
      Toggle(static_cast<plFpsAiCoverComponent*>(nullptr));

      if (bChanged)
      {
        plMsgFpsAiSleepChanged msg;
        msg.m_bAsleep = bAsleep;
        pObj->SendMessage(msg);
      } });
}

void plFpsEncounterComponent::Wake()
{
  if (m_bAwake)
    return;

  m_bAwake = true;
  m_bInitialized = true;
  ApplySleep(false);
}

void plFpsEncounterComponent::Update()
{
  if (!m_bInitialized)
  {
    m_bInitialized = true;
    m_bAwake = m_bStartAwake;
  }

  if (m_bAwake)
    return;

  // prefab AI spawn after the level: keep putting new ones to sleep while the encounter waits
  ApplySleep(true);

  bool bWake = false;

  if (m_bWakeOnDamage)
  {
    ForEachInChildren(GetOwner(), [&](plGameObject* pObj)
      {
        const plFpsHealthComponent* pHealth = nullptr;
        if (pObj->TryGetComponentOfBaseType(pHealth) && (pHealth->IsDead() || pHealth->GetHealth() < pHealth->m_fMaxHealth))
          bWake = true; });
  }

  if (!bWake && m_fWakeRadius > 0.0f)
  {
    if (const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>())
    {
      if (const plFpsActorComponent* pPlayer = pModule->FindPlayer(0))
        bWake = (pPlayer->GetOwner()->GetGlobalPosition() - GetOwner()->GetGlobalPosition()).GetLengthSquared() <= m_fWakeRadius * m_fWakeRadius;
    }
  }

  if (bWake)
    Wake();
}

plUInt32 plFpsEncounterComponent::GetAliveCount() const
{
  plUInt32 uiAlive = 0;
  ForEachInChildren(const_cast<plGameObject*>(GetOwner()), [&](plGameObject* pObj)
    {
      const plFpsHealthComponent* pHealth = nullptr;
      if (pObj->TryGetComponentOfBaseType(pHealth) && !pHealth->IsDead())
        ++uiAlive; });
  return uiAlive;
}

bool plFpsEncounterComponent::GetAnyAlivePosition(plVec3& out_vPosition) const
{
  bool bFound = false;
  ForEachInChildren(const_cast<plGameObject*>(GetOwner()), [&](plGameObject* pObj)
    {
      const plFpsHealthComponent* pHealth = nullptr;
      if (!bFound && pObj->TryGetComponentOfBaseType(pHealth) && !pHealth->IsDead())
      {
        out_vPosition = pObj->GetGlobalPosition();
        bFound = true;
      } });
  return bFound;
}

//////////////////////////////////////////////////////////////////////////
// plFpsCheckpointComponent

plFpsCheckpointComponent::plFpsCheckpointComponent() = default;
plFpsCheckpointComponent::~plFpsCheckpointComponent() = default;

void plFpsCheckpointComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_sName;
}

void plFpsCheckpointComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_sName;
}

void plFpsCheckpointComponent::OnSimulationStarted()
{
  SUPER::OnSimulationStarted();

  // a checkpoint is not a spawn point until it saves
  m_bSaved = false;
  plFpsSpawnPointComponent* pSpawn = nullptr;
  if (GetOwner()->TryGetComponentOfBaseType(pSpawn))
    pSpawn->SetActiveFlag(false);
  else
    plLog::Warning("Checkpoint '{}' has no FPS spawn point on its object; it cannot respawn the player.", GetOwner()->GetName());
}

void plFpsCheckpointComponent::Save()
{
  m_bSaved = true;

  plFpsSpawnPointComponent* pOwn = nullptr;
  GetOwner()->TryGetComponentOfBaseType(pOwn);

  // the other player spawn points stop, so the player comes back here
  if (auto* pManager = GetWorld()->GetComponentManager<plFpsSpawnPointComponentManager>())
  {
    for (auto it = pManager->GetComponents(); it.IsValid(); ++it)
    {
      plFpsSpawnPointComponent* pPoint = it;
      if (pPoint != pOwn && pPoint->m_Use != plFpsSpawnUse::Enemies)
        pPoint->SetActiveFlag(false);
    }
  }

  if (pOwn != nullptr)
    pOwn->SetActiveFlag(true);
}

//////////////////////////////////////////////////////////////////////////
// plFpsTriggerComponent

plFpsTriggerComponent::plFpsTriggerComponent() = default;
plFpsTriggerComponent::~plFpsTriggerComponent() = default;

void plFpsTriggerComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s << m_vHalfExtents;
  s << m_bOnce;
  WriteStrings(s, m_WakeEncounters);
  s << m_sRadioLine;
  s << m_sRadioSpeaker;
}

void plFpsTriggerComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  auto& s = inout_stream.GetStream();
  s >> m_vHalfExtents;
  s >> m_bOnce;
  ReadStrings(s, m_WakeEncounters);
  s >> m_sRadioLine;
  s >> m_sRadioSpeaker;
}

void plFpsTriggerComponent::Update()
{
  if (m_bOnce && m_bFired)
    return;

  const plFpsWorldModule* pModule = GetWorld()->GetModule<plFpsWorldModule>();
  const plFpsActorComponent* pPlayer = pModule != nullptr ? pModule->FindPlayer(0) : nullptr;
  if (pPlayer == nullptr)
    return;

  const plVec3 vLocal = GetOwner()->GetGlobalTransform().GetInverse().TransformPosition(pPlayer->GetOwner()->GetGlobalPosition());
  const bool bInside = plMath::Abs(vLocal.x) <= m_vHalfExtents.x && plMath::Abs(vLocal.y) <= m_vHalfExtents.y && plMath::Abs(vLocal.z) <= m_vHalfExtents.z;

  if (bInside && !m_bInside)
  {
    m_bFired = true;

    plFpsObjectiveContext ctx;
    ctx.m_pWorld = GetWorld();
    for (const plString& sKey : m_WakeEncounters)
    {
      if (plFpsEncounterComponent* pEncounter = FindEncounter(ctx, sKey))
        pEncounter->Wake();
    }

    if (!m_sRadioLine.IsEmpty())
    {
      if (plFpsMissionComponent* pMission = plFpsMissionComponent::FindMission(GetWorld()))
        pMission->ShowRadioLine(m_sRadioSpeaker, m_sRadioLine);
    }
  }

  m_bInside = bInside;
}
