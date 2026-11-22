#include <FpsPlugin/FpsPCH.h>

#include <FpsPlugin/Core/FpsTypes.h>

// clang-format off
PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsHitZone, 1)
  PL_ENUM_CONSTANTS(plFpsHitZone::Body, plFpsHitZone::Head, plFpsHitZone::Torso, plFpsHitZone::Stomach, plFpsHitZone::Arm, plFpsHitZone::Leg)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsMovementState, 1)
  PL_ENUM_CONSTANTS(plFpsMovementState::Idle, plFpsMovementState::Walk, plFpsMovementState::Sprint, plFpsMovementState::Crouch, plFpsMovementState::Slide)
  PL_ENUM_CONSTANTS(plFpsMovementState::Jump, plFpsMovementState::Fall, plFpsMovementState::Ladder, plFpsMovementState::Mantle)
  PL_ENUM_CONSTANTS(plFpsMovementState::Swim, plFpsMovementState::Dive)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsTriggerMode, 1)
  PL_ENUM_CONSTANTS(plFpsTriggerMode::Automatic, plFpsTriggerMode::SemiAuto, plFpsTriggerMode::Burst)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsWeaponState, 1)
  PL_ENUM_CONSTANTS(plFpsWeaponState::Holstered, plFpsWeaponState::Equipping, plFpsWeaponState::Ready, plFpsWeaponState::Reloading, plFpsWeaponState::Lowered)
PL_END_STATIC_REFLECTED_ENUM;

PL_BEGIN_STATIC_REFLECTED_ENUM(plFpsSpawnSelection, 1)
  PL_ENUM_CONSTANTS(plFpsSpawnSelection::InOrder, plFpsSpawnSelection::Random, plFpsSpawnSelection::FarthestFromEnemy)
PL_END_STATIC_REFLECTED_ENUM;
// clang-format on

const char* plFpsHitZone::GetName(Enum zone)
{
  switch (zone)
  {
    case Head:
      return "Head";
    case Torso:
      return "Torso";
    case Stomach:
      return "Stomach";
    case Arm:
      return "Arm";
    case Leg:
      return "Leg";
    default:
      return "Body";
  }
}

const char* plFpsMovementState::GetName(Enum state)
{
  switch (state)
  {
    case Walk:
      return "Walk";
    case Sprint:
      return "Sprint";
    case Crouch:
      return "Crouch";
    case Slide:
      return "Slide";
    case Jump:
      return "Jump";
    case Fall:
      return "Fall";
    case Ladder:
      return "Ladder";
    case Mantle:
      return "Mantle";
    case Swim:
      return "Swim";
    case Dive:
      return "Dive";
    default:
      return "Idle";
  }
}

const char* plFpsWeaponState::GetName(Enum state)
{
  switch (state)
  {
    case Equipping:
      return "Equipping";
    case Ready:
      return "Ready";
    case Reloading:
      return "Reloading";
    case Lowered:
      return "Lowered";
    default:
      return "Holstered";
  }
}

bool plFpsUtils::ContainsNoCase(plStringView sText, plStringView sPart)
{
  if (sPart.IsEmpty())
    return false;

  return sText.FindSubString_NoCase(sPart) != nullptr;
}

void plFpsUtils::SpawnEffect(plWorld* pWorld, const plPrefabResourceHandle& hPrefab, const plTransform& transform, const plGameObject* pTeamFrom, const plGameObject* pParent)
{
  if (pWorld == nullptr || !hPrefab.IsValid())
    return;

  plPrefabInstantiationOptions options;

  if (pParent != nullptr)
    options.m_hParent = pParent->GetHandle();

  if (pTeamFrom != nullptr)
    options.m_pOverrideTeamID = &pTeamFrom->GetTeamID();

  // Waits for a prefab that is not loaded yet. Effect prefabs are small and are preloaded, so this rarely waits, and
  // a first shot without its sound is worse than a short wait. (Without the wait the prefab is skipped: the load queue
  // can be seconds behind when a level starts.)
  plPrefabResource::InstantiatePrefab(hPrefab, true, *pWorld, transform, options);
}

plPrefabResourceHandle plFpsUtils::LoadEffectPrefab(plStringView sFile)
{
  if (sFile.IsEmpty())
    return {};

  // loads in the background from here on, so the first SpawnEffect does not have to wait for it
  plPrefabResourceHandle hPrefab = plResourceManager::LoadResource<plPrefabResource>(sFile);
  plResourceManager::PreloadResource(hPrefab);

  return hPrefab;
}

void plFpsUtils::PreloadEffectPrefab(const plPrefabResourceHandle& hPrefab)
{
  if (hPrefab.IsValid())
  {
    plResourceManager::PreloadResource(hPrefab);
  }
}
