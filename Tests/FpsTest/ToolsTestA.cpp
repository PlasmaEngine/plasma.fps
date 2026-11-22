#include <FpsTest/FpsTestPCH.h>

#include <FpsPlugin/Character/FpsMovementProfile.h>
#include <Foundation/Serialization/AbstractObjectGraph.h>
#include <FpsPlugin/Damage/FpsDamageType.h>
#include <FpsPlugin/Tools/FpsAssetMigration.h>
#include <FpsPlugin/Tools/FpsMovementMath.h>
#include <FpsPlugin/Tools/FpsWeaponLabMath.h>
#include <FpsPlugin/Weapons/FpsWeaponData.h>

// Checks for the maths of the editor's Weapon Lab and Movement Profile view.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  template <typename T>
  T* MakeFireMode(plFpsWeaponData& ref_weapon)
  {
    T* pMode = plGetStaticRTTI<T>()->GetAllocator()->Allocate<T>();
    ref_weapon.m_pFireMode = pMode;
    return pMode;
  }

  /// The mockup's assault rifle.
  void MakeRifle(plFpsWeaponData& ref_weapon)
  {
    ref_weapon.m_sDisplayName = "Assault Rifle";
    ref_weapon.m_sAmmoType = "556";
    ref_weapon.m_fRoundsPerMinute = 600.0f;
    ref_weapon.m_uiMagazineSize = 30;
    ref_weapon.m_fDamage = 28.0f;
    ref_weapon.m_fFalloffStart = 20.0f;
    ref_weapon.m_fFalloffEnd = 55.0f;
    ref_weapon.m_fMinDamagePercent = 60.0f;
    ref_weapon.m_RecoilPattern.PushBack(plVec2(0.0f, 0.4f));
    ref_weapon.m_RecoilPattern.PushBack(plVec2(0.1f, 0.4f));
    ref_weapon.m_RecoilPattern.PushBack(plVec2(-0.2f, 0.3f));
    MakeFireMode<plFpsHitscanFireMode>(ref_weapon)->m_fRange = 200.0f;
  }

  void TestDummy(CheckFunc check)
  {
    plFpsHitZone::Enum zone = plFpsHitZone::Body;

    check(plFpsWeaponLab::FindDummyZone(plVec2(0.0f, 1.62f), zone) && zone == plFpsHitZone::Head, "lab dummy: the head is the head", 0.0);
    check(plFpsWeaponLab::FindDummyZone(plVec2(0.05f, 1.2f), zone) && zone == plFpsHitZone::Torso, "lab dummy: the chest is torso", 0.0);
    check(plFpsWeaponLab::FindDummyZone(plVec2(-0.26f, 1.2f), zone) && zone == plFpsHitZone::Arm, "lab dummy: beside the torso is an arm", 0.0);
    check(plFpsWeaponLab::FindDummyZone(plVec2(0.1f, 0.4f), zone) && zone == plFpsHitZone::Leg, "lab dummy: below the hips is a leg", 0.0);
    check(!plFpsWeaponLab::FindDummyZone(plVec2(0.0f, 0.4f), zone), "lab dummy: the gap between the legs misses", 0.0);
    check(!plFpsWeaponLab::FindDummyZone(plVec2(0.6f, 1.2f), zone), "lab dummy: beside the dummy misses", 0.0);
    check(plFpsWeaponLab::GetDefaultZoneMultiplier(plFpsHitZone::Head) == 2.0f && plFpsWeaponLab::GetDefaultZoneMultiplier(plFpsHitZone::Leg) == 0.7f, "lab dummy: zone multipliers are the hit zone component's defaults", 0.0);
  }

  void TestDamageInput(CheckFunc check)
  {
    plFpsWeaponData rifle;
    MakeRifle(rifle);

    const plFpsDamageInput untyped = plFpsWeaponLab::MakeDamageInput(rifle, nullptr, 40.0f, plFpsHitZone::Head, 0.0f);
    check(untyped.m_bUseFalloff && untyped.m_fZoneMultiplier == 2.0f && untyped.m_fArmorAbsorb == 0.6f, "lab damage: untyped damage uses falloff, zones and 60% absorb", untyped.m_fZoneMultiplier);

    plFpsDamageType explosive;
    explosive.m_bUsesFalloff = false;
    explosive.m_bUsesHitZones = false;
    explosive.m_fArmorAbsorb = 0.5f;
    explosive.m_fArmorPenetration = 0.2f;

    const plFpsDamageInput typed = plFpsWeaponLab::MakeDamageInput(rifle, &explosive, 40.0f, plFpsHitZone::Head, 0.0f);
    check(!typed.m_bUseFalloff && typed.m_Zone == plFpsHitZone::Body && typed.m_fArmorPenetration == 0.2f, "lab damage: a damage type without falloff and zones turns both off", typed.m_fZoneMultiplier);

    const float fFar = plFpsDamage::Compute(plFpsWeaponLab::MakeDamageInput(rifle, nullptr, 100.0f, plFpsHitZone::Torso, 0.0f)).m_fTotal;
    check(plMath::IsEqual(fFar, 28.0f * 0.6f, 0.001f), "lab damage: beyond Falloff End a hit does Min Damage Percent", fFar);
  }

  void TestTimeToKill(CheckFunc check)
  {
    plFpsWeaponData rifle;
    MakeRifle(rifle);

    const plFpsWeaponLab::TimeToKill near = plFpsWeaponLab::ComputeTimeToKill(rifle, nullptr, 5.0f, plFpsHitZone::Torso, 100.0f, 0.0f);
    check(near.m_bValid && near.m_uiHits == 4, "lab ttk: 4 body shots of 28 kill 100 hp", near.m_uiHits);
    check(plMath::IsEqual(near.m_fSeconds, 0.3f, 0.0001f), "lab ttk: 4 shots at 600 rpm take 0.3 s", near.m_fSeconds);

    const plFpsWeaponLab::TimeToKill armored = plFpsWeaponLab::ComputeTimeToKill(rifle, nullptr, 5.0f, plFpsHitZone::Torso, 100.0f, 50.0f);
    check(armored.m_bValid && armored.m_uiHits > near.m_uiHits, "lab ttk: armour adds shots", armored.m_uiHits);

    const plFpsWeaponLab::TimeToKill head = plFpsWeaponLab::ComputeTimeToKill(rifle, nullptr, 5.0f, plFpsHitZone::Head, 100.0f, 0.0f);
    check(head.m_bValid && head.m_uiHits == 2, "lab ttk: head shots count double", head.m_uiHits);

    const plFpsWeaponLab::TimeToKill far = plFpsWeaponLab::ComputeTimeToKill(rifle, nullptr, 80.0f, plFpsHitZone::Torso, 100.0f, 0.0f);
    check(far.m_bValid && far.m_uiHits == 6, "lab ttk: falloff adds shots at range", far.m_uiHits);

    check(!plFpsWeaponLab::ComputeTimeToKill(rifle, nullptr, 250.0f, plFpsHitZone::Torso, 100.0f, 0.0f).m_bValid, "lab ttk: beyond Range nothing kills", 0.0);

    // a tiny magazine reloads between shots
    plFpsWeaponData small;
    small.m_sAmmoType = "x";
    small.m_fDamage = 10.0f;
    small.m_fFalloffEnd = 0.0f;
    small.m_uiMagazineSize = 3;
    small.m_fRoundsPerMinute = 600.0f;
    small.m_ReloadTime = plTime::MakeFromSeconds(2.0);
    MakeFireMode<plFpsHitscanFireMode>(small);

    const plFpsWeaponLab::TimeToKill reload = plFpsWeaponLab::ComputeTimeToKill(small, nullptr, 5.0f, plFpsHitZone::Torso, 100.0f, 0.0f);
    check(reload.m_uiHits == 10 && plMath::IsEqual(reload.m_fSeconds, 6.6f, 0.001f), "lab ttk: three reloads between ten shots", reload.m_fSeconds);

    small.m_bReloadPerRound = true;
    check(plMath::IsEqual(plFpsWeaponLab::GetFullReloadTime(small), 6.0f, 0.001f), "lab ttk: per-round reloads load each round", plFpsWeaponLab::GetFullReloadTime(small));
  }

  void TestRange(CheckFunc check)
  {
    plFpsWeaponData rifle;
    MakeRifle(rifle);

    plFpsWeaponLab::RangeSettings settings;
    settings.m_fDistance = 10.0f;

    plFpsWeaponLab::RangeResult hip;
    plFpsWeaponLab::SimulateMagazine(rifle, nullptr, settings, hip);
    check(hip.m_uiTriggerPulls == 30 && hip.m_uiTotal == 30, "lab range: a magazine fires 30 rounds", hip.m_uiTotal);
    check(hip.m_iKillShot >= 1 && hip.m_fHealthLeft == 0.0f, "lab range: the dummy dies, and not from one shot (two head shots at least)", hip.m_iKillShot);

    // the recoil pattern climbs: the 30th aim point is the pattern summed with the last entry repeating
    const plVec2 vLastAim = hip.m_Aims.PeekBack().m_vDegrees;
    const float fClimb = 0.4f + 0.4f + 0.3f * 27.0f;
    check(plMath::IsEqual(vLastAim.y, fClimb, 0.001f), "lab range: aim climbs by the summed pattern (degrees)", vLastAim.y);

    plFpsWeaponLab::RangeResult again;
    plFpsWeaponLab::SimulateMagazine(rifle, nullptr, settings, again);
    check(again.m_Shots[7].m_vDegrees == hip.m_Shots[7].m_vDegrees, "lab range: the same seed gives the same spray", 0.0);

    settings.m_fPullDown = 1.0f;
    settings.m_bAiming = true;
    plFpsWeaponLab::RangeResult held;
    plFpsWeaponLab::SimulateMagazine(rifle, nullptr, settings, held);
    check(plMath::IsEqual(held.m_Aims.PeekBack().m_vDegrees.y, 0.0f, 0.0001f), "lab range: full pull-down keeps the aim level", held.m_Aims.PeekBack().m_vDegrees.y);
    check(held.m_uiHits > hip.m_uiHits, "lab range: aiming and pulling down lands more hits", held.m_uiHits);

    bool bInCone = true;
    for (const auto& shot : held.m_Shots)
    {
      const plFpsWeaponLab::RangeAim& aim = held.m_Aims[shot.m_uiShot];
      bInCone &= (shot.m_vDegrees - aim.m_vDegrees).GetLength() <= aim.m_fSpread + 0.01f;
    }
    check(bInCone, "lab range: every shot lands inside its spread cone", 0.0);

    settings.m_Cadence = plFpsWeaponLab::Cadence::Taps;
    plFpsWeaponLab::RangeResult taps;
    plFpsWeaponLab::SimulateMagazine(rifle, nullptr, settings, taps);
    check(taps.m_Aims[1].m_fTime >= 0.5f && taps.m_Aims[1].m_fSpread <= taps.m_Aims[0].m_fSpread + 0.0001f, "lab range: taps wait long enough for the bloom to recover", taps.m_Aims[1].m_fSpread);

    settings.m_fDistance = 300.0f;
    plFpsWeaponLab::RangeResult outOfRange;
    plFpsWeaponLab::SimulateMagazine(rifle, nullptr, settings, outOfRange);
    check(outOfRange.m_uiHits == 0 && !outOfRange.m_sNote.IsEmpty(), "lab range: beyond Range nothing hits and the note says why", 0.0);
  }

  void TestRecoilEditing(CheckFunc check)
  {
    plFpsWeaponData rifle;
    MakeRifle(rifle);
    rifle.m_fRecoilScale = 2.0f;

    plDynamicArray<plVec2> path;
    plFpsWeaponLab::ComputeRecoilPath(rifle, 5, path);
    check(path.GetCount() == 5 && plMath::IsEqual(path[4].y, (0.4f + 0.4f + 0.3f * 3.0f) * 2.0f, 0.0001f), "lab recoil: the path sums the pattern, repeats the last entry and applies Recoil Scale", path[4].y);

    plDynamicArray<plVec2> pattern = rifle.m_RecoilPattern;
    plFpsWeaponLab::MovePatternPoint(pattern, 1, plVec2(0.5f, 1.0f));
    check((pattern[0] + pattern[1]).IsEqual(plVec2(0.5f, 1.0f), 0.0001f), "lab recoil: a dragged point lands where it was dropped", pattern[1].y);
    check(plMath::IsEqual((pattern[0] + pattern[1] + pattern[2]).y, 1.1f, 0.0001f) && plMath::IsEqual((pattern[0] + pattern[1] + pattern[2]).x, -0.1f, 0.0001f), "lab recoil: the points after it stay in place", pattern[2].x);
  }

  void TestMovement(CheckFunc check)
  {
    plFpsMovementProfile profile;

    const plFpsMovementMath::JumpInfo jump = plFpsMovementMath::ComputeJump(profile, profile.m_fSprintSpeed);
    check(plMath::IsEqual(jump.m_fApexHeight, 1.378f, 0.001f), "movement: JumpSpeed 5.2 reaches 1.38 m", jump.m_fApexHeight);
    check(plMath::IsEqual(jump.m_fRange, 6.18f, 0.02f), "movement: a sprint jump clears 6.2 m", jump.m_fRange);
    check(plMath::IsEqual(jump.m_fCoyoteDistance, 1.05f, 0.001f), "movement: coyote time reaches 1.05 m past the edge", jump.m_fCoyoteDistance);
    check(plMath::IsEqual(plFpsMovementMath::GetJumpHeight(profile, jump.m_fAirTime), 0.0f, 0.0001f), "movement: the jump lands at take-off height", 0.0);

    profile.m_fAirFriction = 0.0f;
    check(plMath::IsEqual(plFpsMovementMath::GetAirDistance(profile, 7.0f, 1.0f), 7.0f, 0.0001f), "movement: without air friction speed is kept", 0.0);
    profile.m_fAirFriction = 0.5f;

    profile.m_fJumpSpeed = 6.2f;
    const float fHigher = plFpsMovementMath::ComputeJump(profile, profile.m_fSprintSpeed).m_fRange;
    check(fHigher > jump.m_fRange + 0.5f, "movement: a faster jump carries further", fHigher);
    profile.m_fJumpSpeed = 5.2f;

    const plFpsMovementMath::SlideInfo slide = plFpsMovementMath::ComputeSlide(profile);
    check(slide.m_Outcome == plFpsMovementMath::SlideOutcome::Slides && slide.m_bSlowedToCrouch, "movement: the default slide slows to crouch speed", slide.m_fDuration);
    check(plMath::IsEqual(slide.m_fDistance, 5.65f, 0.01f), "movement: the default slide carries 5.65 m", slide.m_fDistance);

    profile.m_fSlideFriction = 4.0f;
    const plFpsMovementMath::SlideInfo longer = plFpsMovementMath::ComputeSlide(profile);
    check(!longer.m_bSlowedToCrouch && plMath::IsEqual(longer.m_fDuration, 1.1f, 0.0001f), "movement: lower friction runs out Slide Max Duration", longer.m_fDistance);

    profile.m_fSprintSpeed = 5.0f;
    check(plFpsMovementMath::ComputeSlide(profile).m_Outcome == plFpsMovementMath::SlideOutcome::TooSlow, "movement: no slide below Slide Min Speed", 0.0);

    profile.m_bSlideEnabled = false;
    check(plFpsMovementMath::ComputeSlide(profile).m_Outcome == plFpsMovementMath::SlideOutcome::Disabled, "movement: no slide when disabled", 0.0);

    float fBy = 0.0f;
    check(plFpsMovementMath::CheckMantle(profile, 1.1f, 0.35f, fBy) == plFpsMovementMath::MantleOutcome::Mantles, "movement: a 1.1 m ledge mantles", 0.0);
    check(plFpsMovementMath::CheckMantle(profile, 1.5f, 0.35f, fBy) == plFpsMovementMath::MantleOutcome::TooHigh && plMath::IsEqual(fBy, 0.2f, 0.0001f), "movement: a 1.5 m ledge is too high by 0.2 m", fBy);
    check(plFpsMovementMath::CheckMantle(profile, 0.3f, 0.35f, fBy) == plFpsMovementMath::MantleOutcome::TooLow, "movement: a 0.3 m ledge is stepped over", fBy);
    check(plFpsMovementMath::CheckMantle(profile, 1.0f, 0.9f, fBy) == plFpsMovementMath::MantleOutcome::TooFar && plMath::IsEqual(fBy, 0.3f, 0.0001f), "movement: a ledge 0.9 m away is out of reach by 0.3 m", fBy);

    profile.m_bMantleEnabled = false;
    check(plFpsMovementMath::CheckMantle(profile, 1.0f, 0.3f, fBy) == plFpsMovementMath::MantleOutcome::Disabled, "movement: no mantle when disabled", 0.0);
  }

  void TestRangeFit(CheckFunc check)
  {
    plFpsWeaponData rifle;
    MakeRifle(rifle);

    plFpsWeaponLab::RangeSettings settings;
    plFpsWeaponLab::RangeResult result;
    plFpsWeaponLab::SimulateMagazine(rifle, nullptr, settings, result);

    const plVec2 vSize(760.0f, 420.0f);
    constexpr float fTop = 40.0f;
    constexpr float fBottom = 30.0f;
    const plFpsWeaponLab::RangeView view = plFpsWeaponLab::FitRangeView(&result, settings.m_fDistance, vSize, fTop, fBottom, 60.0f);

    // every impact and aim lands inside the free band
    bool bInside = true;
    for (const auto& shot : result.m_Shots)
    {
      const plVec2 p(view.m_vAimPoint.x + shot.m_vDegrees.x * view.m_fPixelsPerDegree, view.m_vAimPoint.y - shot.m_vDegrees.y * view.m_fPixelsPerDegree);
      bInside &= p.x >= 0.0f && p.x <= vSize.x && p.y >= fTop && p.y <= vSize.y - fBottom;
    }
    check(bInside, "range fit: every shot of a climbing spray is inside the view", view.m_fPixelsPerDegree);

    // the dummy's feet and head are inside too
    const float fFeet = view.m_vAimPoint.y + plMath::ATan(plFpsWeaponLab::AimHeight / settings.m_fDistance).GetDegree() * view.m_fPixelsPerDegree;
    const float fHead = view.m_vAimPoint.y - plMath::ATan((plFpsWeaponLab::DummyTop - plFpsWeaponLab::AimHeight) / settings.m_fDistance).GetDegree() * view.m_fPixelsPerDegree;
    check(fFeet <= vSize.y - fBottom + 0.01f && fHead >= fTop - 0.01f, "range fit: the whole dummy is inside the view", fFeet);

    // without shots the dummy fills the view up to the scale limit
    const plFpsWeaponLab::RangeView empty = plFpsWeaponLab::FitRangeView(nullptr, settings.m_fDistance, vSize, fTop, fBottom, 60.0f);
    check(empty.m_fPixelsPerDegree >= view.m_fPixelsPerDegree && empty.m_fPixelsPerDegree <= 60.0f, "range fit: an empty range zooms in on the dummy", empty.m_fPixelsPerDegree);
    check(plMath::IsEqual(empty.m_vAimPoint.x, vSize.x * 0.5f, 0.001f), "range fit: the aim point stays centred", empty.m_vAimPoint.x);
  }

  /// A Custom Data document as the editor writes it: the root, the properties object and the data object.
  void MakeCustomDataGraphs(plAbstractObjectGraph& ref_header, plAbstractObjectGraph& ref_objects, plStringView sDataType, const plUuid& dataGuid, const plUuid& documentGuid)
  {
    plAbstractObjectNode* pInfo = ref_header.AddNode(documentGuid, "plAssetDocumentInfo", 2, "Header");
    pInfo->AddProperty("AssetType", plString("CustomData"));
    pInfo->AddProperty("DocumentID", documentGuid);

    const plUuid propertiesGuid = plUuid::MakeUuid();
    ref_objects.AddNode(dataGuid, sDataType, 1)->AddProperty("Damage", 28.0f);
    ref_objects.AddNode(propertiesGuid, "plCustomDataAssetProperties", 1)->AddProperty("Type", dataGuid);

    plVariantArray children;
    children.PushBack(propertiesGuid);
    ref_objects.AddNode(plUuid::MakeUuid(), "plDocumentRoot", 1, "ObjectTree")->AddProperty("Children", children);
  }

  void TestAssetMigration(CheckFunc check)
  {
    const plUuid documentGuid = plUuid::MakeUuid();
    const plUuid dataGuid = plUuid::MakeUuid();

    plAbstractObjectGraph header;
    plAbstractObjectGraph objects;
    MakeCustomDataGraphs(header, objects, "plFpsWeaponData", dataGuid, documentGuid);

    plString sAssetType;
    const bool bConverted = plFpsAssetMigration::ConvertCustomDataDocument(header, objects, sAssetType).Succeeded();
    check(bConverted && sAssetType == "FpsWeapon", "migration: a weapon Custom Data document becomes an FPS Weapon", 0.0);

    const plAbstractObjectNode* pRoot = objects.GetNodeByName("ObjectTree");
    const plVariantArray children = pRoot != nullptr ? pRoot->FindProperty("Children")->m_Value.Get<plVariantArray>() : plVariantArray();
    check(children.GetCount() == 1 && children[0] == plVariant(dataGuid), "migration: the data object is the only top-level object", children.GetCount());
    check(objects.GetAllNodes().GetCount() == 2, "migration: the properties object is gone", objects.GetAllNodes().GetCount());

    const plAbstractObjectNode* pData = objects.GetNode(dataGuid);
    check(pData != nullptr && pData->FindProperty("Damage")->m_Value == plVariant(28.0f), "migration: the data values stay", 0.0);

    const plAbstractObjectNode* pInfo = header.GetNode(documentGuid);
    check(pInfo->FindProperty("AssetType")->m_Value == plVariant(plString("FpsWeapon")) && pInfo->FindProperty("DocumentID")->m_Value == plVariant(documentGuid), "migration: the header names the new type and keeps the document guid", 0.0);
    check(plFpsAssetMigration::GetFileExtensionFor(sAssetType) == "plFpsWeaponAsset", "migration: FPS Weapon files end in .plFpsWeaponAsset", 0.0);

    plAbstractObjectGraph header2;
    plAbstractObjectGraph objects2;
    MakeCustomDataGraphs(header2, objects2, "plFpsMovementProfile", plUuid::MakeUuid(), plUuid::MakeUuid());
    check(plFpsAssetMigration::ConvertCustomDataDocument(header2, objects2, sAssetType).Succeeded() && sAssetType == "FpsMovementProfile", "migration: a movement profile becomes an FPS Movement Profile", 0.0);

    // other Custom Data types stay untouched
    plAbstractObjectGraph header3;
    plAbstractObjectGraph objects3;
    MakeCustomDataGraphs(header3, objects3, "plFpsDamageType", plUuid::MakeUuid(), plUuid::MakeUuid());
    const plUInt32 uiNodes = objects3.GetAllNodes().GetCount();
    check(plFpsAssetMigration::ConvertCustomDataDocument(header3, objects3, sAssetType).Failed() && objects3.GetAllNodes().GetCount() == uiNodes, "migration: damage types stay Custom Data", uiNodes);
  }
} // namespace

void RunToolsTestsA(void (*check)(bool, const char*, double))
{
  TestDummy(check);
  TestDamageInput(check);
  TestTimeToKill(check);
  TestRange(check);
  TestRecoilEditing(check);
  TestMovement(check);
  TestRangeFit(check);
  TestAssetMigration(check);
}
