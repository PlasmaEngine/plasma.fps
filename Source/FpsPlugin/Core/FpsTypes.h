#pragma once

#include <Core/Prefabs/PrefabResource.h>
#include <Foundation/Reflection/Reflection.h>
#include <FpsPlugin/FpsDLL.h>

class plGameObject;
class plWorld;

/// \brief Which part of a character a hit landed on. Each zone has its own damage multiplier (see plFpsHitZoneComponent).
struct PL_FPS_DLL plFpsHitZone
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Body,    ///< Anything not matched by a more specific zone. Multiplier 1.
    Head,
    Torso,
    Stomach,
    Arm,
    Leg,

    Default = Body
  };

  static const char* GetName(Enum zone);
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsHitZone);

/// \brief What the FPS character is doing. Drives speeds, spread, the viewmodel pose and the HUD.
struct PL_FPS_DLL plFpsMovementState
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Idle,
    Walk,
    Sprint,
    Crouch,
    Slide,
    Jump,   ///< Rising after a jump.
    Fall,   ///< In the air and not rising (walked off a ledge, or past the top of a jump).
    Ladder,
    Mantle, ///< Climbing over a ledge.
    Swim,   ///< In water deep enough to swim, head above the surface.
    Dive,   ///< Swimming with the head under water: breath runs down.

    Default = Idle
  };

  static const char* GetName(Enum state);

  static bool IsAirborne(Enum state) { return state == Jump || state == Fall; }
  static bool IsInWater(Enum state) { return state == Swim || state == Dive; }
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsMovementState);

/// \brief How holding the trigger fires a weapon.
struct PL_FPS_DLL plFpsTriggerMode
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Automatic, ///< Fires at the weapon's rate for as long as the trigger is held.
    SemiAuto,  ///< One shot per trigger pull.
    Burst,     ///< Burst Count shots per trigger pull.

    Default = Automatic
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsTriggerMode);

/// \brief What a weapon is doing right now.
struct PL_FPS_DLL plFpsWeaponState
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    Holstered, ///< No weapon data, or put away.
    Equipping,
    Ready,
    Reloading,
    Lowered, ///< Sprinting, sliding, on a ladder or mantling: cannot fire.

    Default = Holstered
  };

  static const char* GetName(Enum state);
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsWeaponState);

/// \brief Where a game mode puts a player that (re)spawns.
struct PL_FPS_DLL plFpsSpawnSelection
{
  using StorageType = plUInt8;

  enum Enum : StorageType
  {
    InOrder,           ///< The spawn points one after the other.
    Random,
    FarthestFromEnemy, ///< The point with the largest distance to the nearest living character of another team.

    Default = InOrder
  };
};

PL_DECLARE_REFLECTABLE_TYPE(PL_FPS_DLL, plFpsSpawnSelection);

/// \brief Shared helpers for the FPS components.
namespace plFpsUtils
{
  /// \brief The resource id of \a hResource, or an empty string for an empty handle (GetResourceID() itself must not be
  /// called on one).
  template <typename HandleType>
  plStringView GetResourceId(const HandleType& hResource)
  {
    return hResource.IsValid() ? plStringView(hResource.GetResourceID()) : plStringView();
  }

  /// \brief The first component of type T on \a pObject or any of its ancestors.
  template <typename T>
  T* FindComponentInParents(plGameObject* pObject);

  /// \brief The first component of type T on \a pObject or any of its descendants.
  template <typename T>
  T* FindComponentInChildren(plGameObject* pObject);

  /// \brief Case-insensitive "does \a sText contain \a sPart".
  PL_FPS_DLL bool ContainsNoCase(plStringView sText, plStringView sPart);

  /// \brief Spawns an effect prefab (a sound, a flash, particles) at \a transform, or under \a pParent with
  /// \a transform as its local transform. Does nothing for an empty handle. \a pTeamFrom gives the prefab its team.
  ///
  /// This is how the framework makes noise: it has no audio code of its own, a sound is a prefab with a sound
  /// component that plays when it is created and deletes itself when it is done.
  PL_FPS_DLL void SpawnEffect(plWorld* pWorld, const plPrefabResourceHandle& hPrefab, const plTransform& transform, const plGameObject* pTeamFrom = nullptr, const plGameObject* pParent = nullptr);

  /// \brief Loads the prefab \a sFile names, or returns an empty handle for an empty name.
  PL_FPS_DLL plPrefabResourceHandle LoadEffectPrefab(plStringView sFile);

  /// \brief Starts loading an effect prefab in the background. Does nothing for an empty handle.
  ///
  /// SpawnEffect waits for a prefab that is not loaded yet. A component that reads its effect handles from a file
  /// calls this when the simulation starts, so the first use does not have to wait.
  PL_FPS_DLL void PreloadEffectPrefab(const plPrefabResourceHandle& hPrefab);
} // namespace plFpsUtils

#include <FpsPlugin/Core/Implementation/FpsTypes_inl.h>
