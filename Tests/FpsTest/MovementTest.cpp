#include <FpsTest/FpsTestPCH.h>

#include <FpsPlugin/Character/FpsCharacterAnimationComponent.h>
#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <Core/World/World.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsGameFramework/GameMode/FpsAiShooterComponent.h>
#include <FpsPlugin/Items/FpsDoorComponent.h>
#include <FpsPlugin/Player/FpsViewmodelComponent.h>
#include <FpsPlugin/Weapons/FpsWeaponComponent.h>
#include <FpsPlugin/Tools/FpsMovementMath.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>
#include <Core/ResourceManager/ResourceManager.h>
#include <Core/ResourceManager/ResourceTypeLoader.h>
#include <Foundation/IO/MemoryStream.h>
#include <Foundation/Serialization/BinarySerializer.h>
#include <Foundation/Serialization/RttiConverter.h>
#include <Foundation/Utilities/AssetFileHeader.h>

// Swimming, breath and in-air mantling: the maths plFpsCharacterComponent moves with, run without physics against a
// flat water surface at height 0.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  /// Swims for \a fSeconds at 60 Hz with \a input (its depth is updated every step). Returns the final foot height.
  float Swim(const plFpsMovementProfile& profile, plFpsMovementMath::SwimInput input, float fFootZ, float fSeconds, plVec3& inout_vVelocity)
  {
    const float fDelta = 1.0f / 60.0f;

    for (float t = 0.0f; t < fSeconds; t += fDelta)
    {
      input.m_fFootDepth = -fFootZ;
      const plVec3 vTarget = plFpsMovementMath::ComputeSwimTarget(profile, input);
      inout_vVelocity = plFpsMovementMath::StepSwimVelocity(profile, inout_vVelocity, vTarget, input.m_fFootDepth, fDelta);
      fFootZ += inout_vVelocity.z * fDelta;
    }

    return fFootZ;
  }

  void TestSwimming(CheckFunc check)
  {
    plFpsMovementProfile profile;
    const float fFloat = profile.m_fSwimDepth;

    // fallen in at 3 m depth, sinking: without input the body comes back up and floats with its feet at Swim Depth
    {
      plFpsMovementMath::SwimInput input;
      plVec3 vVel(0, 0, -3.0f);
      const float fZ = Swim(profile, input, -3.0f, 8.0f, vVel);
      check(plMath::IsEqual(-fZ, fFloat, 0.05f), "a still swimmer floats with the feet at Swim Depth", -fZ);
    }

    // holding Jump at the surface does not lift the body out of the water
    {
      plFpsMovementMath::SwimInput input;
      input.m_bRise = true;
      plVec3 vVel = plVec3::MakeZero();
      const float fZ = Swim(profile, input, -fFloat, 3.0f, vVel);
      check(-fZ >= fFloat - 0.05f, "rising stops at the surface", -fZ);
    }

    // forward at the surface while looking slightly down stays level
    {
      plFpsMovementMath::SwimInput input;
      input.m_vMove.Set(1.0f, 0.0f);
      input.m_vLookDir = plVec3(1.0f, 0.0f, -0.3f).GetNormalized();
      plVec3 vVel = plVec3::MakeZero();
      const float fZ = Swim(profile, input, -fFloat, 2.0f, vVel);
      check(plMath::IsEqual(-fZ, fFloat, 0.05f), "forward with a slight downward look stays at the surface", -fZ);
      check(plMath::IsEqual(vVel.GetAsVec2().GetLength(), profile.m_fSwimSpeed, 0.1f), "surface swimming reaches Swim Speed", vVel.GetAsVec2().GetLength());
    }

    // looking clearly down dives
    {
      plFpsMovementMath::SwimInput input;
      input.m_vMove.Set(1.0f, 0.0f);
      input.m_vLookDir = plVec3(1.0f, 0.0f, -1.0f).GetNormalized();
      plVec3 vVel = plVec3::MakeZero();
      const float fZ = Swim(profile, input, -fFloat, 2.0f, vVel);
      check(-fZ > fFloat + 2.0f, "forward while looking down dives", -fZ);
    }

    // Crouch sinks, sprint is faster, strafing is to the right
    {
      plFpsMovementMath::SwimInput input;
      input.m_bSink = true;
      input.m_fFootDepth = 3.0f;
      check(plMath::IsEqual(plFpsMovementMath::ComputeSwimTarget(profile, input).z, -profile.m_fSwimVerticalSpeed, 0.001f), "sinking uses Swim Vertical Speed", 0.0);

      input.m_bSink = false;
      input.m_vMove.Set(1.0f, 0.0f);
      input.m_bSprint = true;
      check(plMath::IsEqual(plFpsMovementMath::ComputeSwimTarget(profile, input).GetAsVec2().GetLength(), profile.m_fSwimSprintSpeed, 0.001f), "sprinting uses Swim Sprint Speed", 0.0);
      check(plFpsMovementMath::ComputeSwimTarget(profile, input).z > 0.0f, "a swimmer without a look direction (AI) floats up while moving", plFpsMovementMath::ComputeSwimTarget(profile, input).z);

      input.m_bSprint = false;
      input.m_vMove.Set(0.0f, 1.0f);
      check(plFpsMovementMath::ComputeSwimTarget(profile, input).y > 2.9f, "strafe right swims toward +Y (right)", plFpsMovementMath::ComputeSwimTarget(profile, input).y);
    }
  }

  void TestBreath(CheckFunc check)
  {
    plFpsMovementProfile profile;
    profile.m_fBreathTime = 10.0f;
    profile.m_fDrownDamagePerSecond = 15.0f;

    const float fDelta = 1.0f / 60.0f;
    float fBreath = profile.m_fBreathTime;
    float fTimer = 0.0f;
    float fDamage = 0.0f;
    float fFirstDamageAt = -1.0f;

    for (float t = 0.0f; t < 12.5f; t += fDelta)
    {
      const float d = plFpsMovementMath::StepBreath(profile, true, fDelta, fBreath, fTimer);
      if (d > 0.0f && fFirstDamageAt < 0.0f)
        fFirstDamageAt = t;
      fDamage += d;
    }

    check(fBreath == 0.0f, "breath runs out under water", fBreath);
    check(plMath::IsEqual(fFirstDamageAt, 11.0f, 0.05f), "drowning starts a second after the breath is gone", fFirstDamageAt);
    check(plMath::IsEqual(fDamage, 30.0f, 0.001f), "drowning deals Drown Damage Per Second (2.5 s without air: 2 ticks)", fDamage);

    for (float t = 0.0f; t < 3.05f; t += fDelta)
      plFpsMovementMath::StepBreath(profile, false, fDelta, fBreath, fTimer);
    check(plMath::IsEqual(fBreath, profile.m_fBreathTime, 0.001f), "three seconds at the surface refill the breath", fBreath);

    profile.m_fDrownDamagePerSecond = 0.0f;
    fBreath = 0.0f;
    check(plFpsMovementMath::StepBreath(profile, true, 2.0f, fBreath, fTimer) == 0.0f, "no drown damage when it is 0", 0.0);
  }

  void TestAirMantle(CheckFunc check)
  {
    plFpsMovementProfile profile;
    const float fStanding = profile.m_fMantleMaxHeight;

    const float fReach = plFpsMovementMath::GetHighestReachableLedge(profile);
    const float fApex = plFpsMovementMath::ComputeJump(profile, profile.m_fWalkSpeed).m_fApexHeight;
    check(plMath::IsEqual(fReach, fApex + fStanding, 0.001f), "in-air mantle reaches the jump apex plus Mantle Max Height", fReach);
    check(fReach > 2.5f, "default profile climbs a 2.5 m ledge by jumping at it", fReach);

    profile.m_bMantleInAir = false;
    check(plFpsMovementMath::GetHighestReachableLedge(profile) == fStanding, "without in-air mantle only Mantle Max Height", fStanding);

    profile.m_bMantleEnabled = false;
    check(plFpsMovementMath::GetHighestReachableLedge(profile) == 0.0f, "no mantling, no ledges", 0.0);
  }
  void TestCharacterAnim(CheckFunc check)
  {
    using A = plFpsCharacterAnim;
    A::Inputs in;

    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::Idle, "standing still idles", 0.0);

    in.m_fSpeed = 2.0f;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::Walk, "between the thresholds walks", in.m_fSpeed);

    in.m_fSpeed = 4.0f;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::Run, "above the run threshold runs", in.m_fSpeed);

    in.m_bAiming = true;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::AimRun, "a target switches to the aiming run", 0.0);

    in.m_fSpeed = 0.0f;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::AimIdle, "standing with a target aims", 0.0);

    in.m_bOnGround = false;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::Air, "off the ground plays the air clip", 0.0);

    in.m_fTimeSinceHit = 0.2f;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::Hit, "a fresh hit plays the reaction", in.m_fTimeSinceHit);

    in.m_fTimeSinceHit = 0.5f;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) != A::Hit, "the reaction ends after Hit Reaction Time", in.m_fTimeSinceHit);

    in.m_bDead = true;
    check(A::Choose(in, 0.3f, 3.0f, 0.45f) == A::Death, "death wins over everything", 0.0);
    check(!A::Loops(A::Death) && !A::Loops(A::Hit) && A::Loops(A::Run), "death and hit play once, locomotion loops", 0.0);
  }
  void TestReloadPose(CheckFunc check)
  {
    using V = plFpsViewmodelComponent;
    const plAngle roll = plAngle::MakeFromDegree(32.0f);

    const V::ReloadPose rest = V::ComputeReloadPose(0.0f, 0.0f, false, roll);
    check(rest.m_vOffset.IsZero(0.0001f) && plMath::Abs(rest.m_Roll.GetDegree()) < 0.001f, "no reload, no reload pose", rest.m_Roll.GetDegree());

    const V::ReloadPose mid = V::ComputeReloadPose(0.4f, 1.0f, false, roll);
    check(mid.m_Roll.GetDegree() > 25.0f, "mid reload the weapon is rolled over", mid.m_Roll.GetDegree());
    check(mid.m_vOffset.z < -0.03f, "mid reload the weapon is lowered", mid.m_vOffset.z);
    check(mid.m_fMagazineDrop > 0.9f, "the magazine is out between pulling and seating", mid.m_fMagazineDrop);

    const V::ReloadPose rack = V::ComputeReloadPose(0.77f, 1.0f, false, roll);
    check(rack.m_vOffset.x < -0.02f, "the charging handle pull moves the weapon back", rack.m_vOffset.x);
    check(rack.m_fMagazineDrop < 0.01f, "the new magazine is seated before the rack", rack.m_fMagazineDrop);

    const V::ReloadPose end = V::ComputeReloadPose(1.0f, 1.0f, false, roll);
    check(end.m_vOffset.IsZero(0.0001f) && plMath::Abs(end.m_Roll.GetDegree()) < 0.001f, "the reload ends back at rest", end.m_Roll.GetDegree());

    const V::ReloadPose shell = V::ComputeReloadPose(0.0f, 1.0f, true, roll);
    check(shell.m_Roll.GetDegree() > 25.0f && shell.m_fMagazineDrop == 0.0f, "a per-round reload stays tilted between rounds and has no magazine", shell.m_Roll.GetDegree());

    const V::ReloadPose push = V::ComputeReloadPose(0.55f, 1.0f, true, roll);
    check(push.m_vOffset.x > shell.m_vOffset.x, "each round is pushed in", push.m_vOffset.x);
  }
  void TestWeaponKeepsItsData(CheckFunc check)
  {
    // an AI weapon is given its data in the prefab and equips it by itself; it must still have it afterwards
    plWorldDesc desc("FpsWeaponTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plGameObjectDesc objDesc;
    objDesc.m_sName.Assign("Weapon");
    objDesc.m_bDynamic = true;
    plGameObject* pObject = nullptr;
    world.CreateObject(objDesc, pObject);

    plFpsWeaponComponent* pWeapon = nullptr;
    plFpsWeaponComponent::CreateComponent(pObject, pWeapon);
    check(pWeapon->GetWeaponDataFile().IsEmpty(), "a weapon without data reports an empty data file", 0.0);

    // The handle only: the world is never updated, so the data (which does not exist) is never acquired. Acquiring a
    // missing resource asserts with a dialog.
    pWeapon->SetWeaponDataFile("FpsTest/WeaponHandleOnly");
    pWeapon->Equip(pWeapon->GetWeaponData());

    check(pWeapon->GetWeaponDataFile() == "FpsTest/WeaponHandleOnly", "a weapon equipping its own data keeps it", 0.0);
    check(pWeapon->GetState() == plFpsWeaponState::Equipping, "and starts equipping", static_cast<double>(pWeapon->GetState()));
  }
  void TestMuzzleOutlivesItsEffects(CheckFunc check)
  {
    // the muzzle of a gun is an empty marker, and effects are deleted together with the empty objects above them
    plWorldDesc desc("FpsMuzzleTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plGameObjectDesc objDesc;
    objDesc.m_sName.Assign("Gun");
    objDesc.m_bDynamic = true;
    plGameObject* pGun = nullptr;
    world.CreateObject(objDesc, pGun);

    objDesc.m_sName.Assign("Muzzle");
    objDesc.m_hParent = pGun->GetHandle();
    const plGameObjectHandle hMuzzle = world.CreateObject(objDesc);

    plFpsWeaponComponent* pWeapon = nullptr;
    plFpsWeaponComponent::CreateComponent(pGun, pWeapon);
    pWeapon->SetMuzzleObject(hMuzzle);
    pWeapon->SetMuzzleObject(hMuzzle);

    plGameObject* pMuzzle = nullptr;
    check(world.TryGetObject(hMuzzle, pMuzzle) && pMuzzle->GetChildCount() == 1, "an empty muzzle gets one object that stays", pMuzzle ? pMuzzle->GetChildCount() : -1.0);

    objDesc.m_sName.Assign("Effect");
    objDesc.m_hParent = hMuzzle;
    const plGameObjectHandle hEffect = world.CreateObject(objDesc);
    world.Update();

    // the way plTimedDeathComponent ends an effect
    world.DeleteObjectDelayed(hEffect);
    world.Update();
    world.Update();

    check(!world.IsValidObject(hEffect), "the effect at the muzzle has ended", 0.0);
    check(world.IsValidObject(hMuzzle), "and the muzzle is still there for the next shot", 0.0);
  }
  /// Serves every weapon data resource from memory: an automatic weapon without ammo, effects or fire mode, so only
  /// the trigger cadence runs.
  class RateWeaponLoader : public plResourceTypeLoader
  {
  public:
    float m_fRoundsPerMinute = 600.0f;

    struct Data
    {
      plDefaultMemoryStreamStorage m_Storage;
      plMemoryStreamReader m_Reader{&m_Storage};
    };

    plResourceLoadData OpenDataStream(const plResource* pResource) override
    {
      PL_IGNORE_UNUSED(pResource);

      plFpsWeaponData weapon;
      weapon.m_TriggerMode = plFpsTriggerMode::Automatic;
      weapon.m_fRoundsPerMinute = m_fRoundsPerMinute;
      weapon.m_sAmmoType.Clear();
      weapon.m_EquipTime = plTime::MakeZero();

      plAbstractObjectGraph graph;
      plRttiConverterContext context;
      plRttiConverterWriter conv(&graph, &context, false, true);
      context.RegisterObject(plUuid::MakeUuid(), plGetStaticRTTI<plFpsWeaponData>(), &weapon);
      conv.AddObjectToGraph(plGetStaticRTTI<plFpsWeaponData>(), &weapon, "root");

      Data* pData = PL_DEFAULT_NEW(Data);
      plMemoryStreamWriter writer(&pData->m_Storage);
      writer << plString("FpsTest/RateWeapon");
      plAssetFileHeader header;
      header.Write(writer).IgnoreResult();
      plAbstractGraphBinarySerializer::Write(writer, &graph);

      plResourceLoadData result;
      result.m_pDataStream = &pData->m_Reader;
      result.m_pCustomLoaderData = pData;
      return result;
    }

    void CloseDataStream(const plResource* pResource, const plResourceLoadData& loaderData) override
    {
      PL_IGNORE_UNUSED(pResource);
      Data* pData = static_cast<Data*>(loaderData.m_pCustomLoaderData);
      PL_DEFAULT_DELETE(pData);
    }
  };

  /// Holds the trigger of a \a fRoundsPerMinute weapon for \a fSeconds at \a fFrameRate. Returns the shots fired.
  plUInt32 FireFor(float fRoundsPerMinute, float fFrameRate, float fSeconds)
  {
    RateWeaponLoader loader;
    loader.m_fRoundsPerMinute = fRoundsPerMinute;
    plResourceManager::SetResourceTypeLoader<plFpsWeaponDataResource>(&loader);

    plUInt32 uiShots = 0;
    {
      plWorldDesc desc("FpsFireRateTest");
      plWorld world(desc);
      PL_LOCK(world.GetWriteMarker());

      world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / fFrameRate));
      world.SetWorldSimulationEnabled(true);

      plGameObjectDesc objDesc;
      objDesc.m_sName.Assign("Weapon");
      objDesc.m_bDynamic = true;
      plGameObject* pObject = nullptr;
      world.CreateObject(objDesc, pObject);

      plFpsWeaponComponent* pWeapon = nullptr;
      plFpsWeaponComponent::CreateComponent(pObject, pWeapon);

      plStringBuilder sId;
      sId.SetFormat("FpsTest/RateWeapon{}", (plUInt32)fRoundsPerMinute);
      pWeapon->SetWeaponDataFile(sId);

      {
        plResourceLock<plFpsWeaponDataResource> pRes(pWeapon->GetWeaponData(), plResourceAcquireMode::BlockTillLoaded);
      }

      // equip (no equip time), then hold the trigger
      for (int i = 0; i < 3; ++i)
        world.Update();

      pWeapon->SetTriggerDown(true);
      const plUInt32 uiStart = pWeapon->GetShotCounter();

      const plUInt32 uiFrames = (plUInt32)plMath::Round(fSeconds * fFrameRate);
      for (plUInt32 i = 0; i < uiFrames; ++i)
        world.Update();

      uiShots = pWeapon->GetShotCounter() - uiStart;
    }

    plResourceManager::FreeAllUnusedResources();
    plResourceManager::SetResourceTypeLoader<plFpsWeaponDataResource>(nullptr);
    return uiShots;
  }

  void TestFireRate(CheckFunc check)
  {
    // Two seconds of frames: the first shot fires on the first frame, then one per interval that ends within the
    // last frame's time.

    // 750 RPM at 60 fps: an interval of 4.8 frames. Rounding each interval up to whole frames fired 24.
    const plUInt32 ui750 = FireFor(750.0f, 60.0f, 2.0f);
    check(ui750 == 25, "750 RPM fires 25 shots in two seconds at 60 fps", ui750);

    // faster than the frame rate: 1500 RPM at 20 fps is 1.25 shots per frame. One shot per frame fired 40.
    const plUInt32 ui1500 = FireFor(1500.0f, 20.0f, 2.0f);
    check(ui1500 == 49, "1500 RPM fires 49 shots in 40 frames at 20 fps (1.95 s)", ui1500);

    // the same weapon fires the same rate at a high frame rate
    const plUInt32 ui1500Fast = FireFor(1500.0f, 144.0f, 2.0f);
    check(ui1500Fast == 50, "and 50 in 288 frames at 144 fps (1.99 s)", ui1500Fast);
  }

  void TestAimLag(CheckFunc check)
  {
    const float fDelta = 1.0f / 60.0f;

    // a target strafing at 4 m/s: the aim settles 0.3 s behind it, which is more than half a body width
    plVec3 vTarget(10.0f, 0.0f, 1.2f);
    plVec3 vAim = vTarget;
    for (int i = 0; i < 120; ++i)
    {
      vTarget.y += 4.0f * fDelta;
      vAim = plFpsAiShooterComponent::TrackAim(vAim, vTarget, 0.3f, fDelta);
    }
    check(plMath::IsEqual(vTarget.y - vAim.y, 1.2f, 0.1f), "AI aim trails a strafing target by its speed times Aim Lag", vTarget.y - vAim.y);

    // the target stops: the aim catches up
    for (int i = 0; i < 90; ++i)
      vAim = plFpsAiShooterComponent::TrackAim(vAim, vTarget, 0.3f, fDelta);
    check((vTarget - vAim).GetLength() < 0.02f, "and closes in once the target stands still", (vTarget - vAim).GetLength());

    check(plFpsAiShooterComponent::TrackAim(plVec3::MakeZero(), vTarget, 0.0f, fDelta) == vTarget, "no Aim Lag tracks perfectly", 0.0);
  }

  void TestDoor(CheckFunc check)
  {
    const plVec3 vOffset(0.0f, 0.0f, 2.0f);
    check(plFpsDoorComponent::ComputeOffset(vOffset, 0.0f).IsZero(), "a closed door is at its closed position", 0.0);
    check(plFpsDoorComponent::ComputeOffset(vOffset, 1.0f) == vOffset, "an open door is at Open Offset", 0.0);
    check(plMath::IsEqual(plFpsDoorComponent::ComputeOffset(vOffset, 0.5f).z, 1.0f, 0.0001f), "half way is half way", plFpsDoorComponent::ComputeOffset(vOffset, 0.5f).z);
    check(plFpsDoorComponent::ComputeOffset(vOffset, 0.1f).z < 0.2f, "it starts softly", plFpsDoorComponent::ComputeOffset(vOffset, 0.1f).z);

    plWorldDesc desc("FpsDoorTest");
    plWorld world(desc);
    PL_LOCK(world.GetWriteMarker());

    world.GetClock().SetFixedTimeStep(plTime::MakeFromSeconds(1.0 / 60.0));
    world.SetWorldSimulationEnabled(true);

    plGameObjectDesc objDesc;
    objDesc.m_sName.Assign("Door");
    objDesc.m_bDynamic = true;
    objDesc.m_LocalPosition.Set(5.0f, 0.0f, 0.0f);
    plGameObject* pObject = nullptr;
    world.CreateObject(objDesc, pObject);

    plFpsDoorComponent* pDoor = nullptr;
    plFpsDoorComponent::CreateComponent(pObject, pDoor);
    pDoor->m_vOpenOffset = vOffset;
    pDoor->m_OpenTime = plTime::MakeFromSeconds(0.5);
    pDoor->m_AutoClose = plTime::MakeFromSeconds(1.0);

    for (int i = 0; i < 5; ++i)
      world.Update();

    check(pObject->GetLocalPosition() == plVec3(5.0f, 0.0f, 0.0f), "an unused door stays shut", pObject->GetLocalPosition().z);

    plMsgFpsUse use;
    pObject->SendMessage(use);

    for (int i = 0; i < 40; ++i)
      world.Update();

    check(pDoor->IsOpen() && plMath::IsEqual(pObject->GetLocalPosition().z, 2.0f, 0.001f), "using it opens it within Open Time", pObject->GetLocalPosition().z);
    check(pObject->GetLocalPosition().x == 5.0f, "relative to where it stood", pObject->GetLocalPosition().x);

    for (int i = 0; i < 120; ++i)
      world.Update();

    check(!pDoor->IsOpen() && plMath::IsEqual(pObject->GetLocalPosition().z, 0.0f, 0.001f), "Auto Close shuts it again", pObject->GetLocalPosition().z);
  }
} // namespace

void RunMovementTests(CheckFunc check)
{
  TestSwimming(check);
  TestBreath(check);
  TestAirMantle(check);
  TestCharacterAnim(check);
  TestReloadPose(check);
  TestWeaponKeepsItsData(check);
  TestMuzzleOutlivesItsEffects(check);
  TestFireRate(check);
  TestDoor(check);
  TestAimLag(check);
}
