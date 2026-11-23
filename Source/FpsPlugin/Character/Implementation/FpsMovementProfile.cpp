#include <FpsPlugin/FpsPCH.h>

#include <FpsPlugin/Character/FpsMovementProfile.h>

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsMovementProfile, 1, plRTTIDefaultAllocator<plFpsMovementProfile>)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("WalkSpeed", m_fWalkSpeed)->AddAttributes(new plDefaultValueAttribute(4.2f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Ground")),
    PL_MEMBER_PROPERTY("SprintSpeed", m_fSprintSpeed)->AddAttributes(new plDefaultValueAttribute(7.0f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Ground")),
    PL_MEMBER_PROPERTY("CrouchSpeed", m_fCrouchSpeed)->AddAttributes(new plDefaultValueAttribute(2.1f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Ground")),
    PL_MEMBER_PROPERTY("AirSpeed", m_fAirSpeed)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Air")),
    PL_MEMBER_PROPERTY("AirFriction", m_fAirFriction)->AddAttributes(new plDefaultValueAttribute(0.5f), new plClampValueAttribute(0.0f, 1.0f), new plGroupAttribute("Air")),
    PL_MEMBER_PROPERTY("JumpSpeed", m_fJumpSpeed)->AddAttributes(new plDefaultValueAttribute(5.2f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Air")),
    PL_MEMBER_PROPERTY("CoyoteTime", m_fCoyoteTime)->AddAttributes(new plDefaultValueAttribute(0.15f), new plClampValueAttribute(0.0f, 1.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Air")),
    PL_MEMBER_PROPERTY("JumpBuffer", m_fJumpBuffer)->AddAttributes(new plDefaultValueAttribute(0.15f), new plClampValueAttribute(0.0f, 1.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Air")),
    PL_MEMBER_PROPERTY("SlideEnabled", m_bSlideEnabled)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("SlideMinSpeed", m_fSlideMinSpeed)->AddAttributes(new plDefaultValueAttribute(5.5f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("SlideBoost", m_fSlideBoost)->AddAttributes(new plDefaultValueAttribute(1.5f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("SlideFriction", m_fSlideFriction)->AddAttributes(new plDefaultValueAttribute(6.0f), new plClampValueAttribute(0.0f, 100.0f), new plSuffixAttribute(" m/s per s"), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("SlideMaxDuration", m_fSlideMaxDuration)->AddAttributes(new plDefaultValueAttribute(1.1f), new plClampValueAttribute(0.1f, 10.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("LadderSpeed", m_fLadderSpeed)->AddAttributes(new plDefaultValueAttribute(2.6f), new plClampValueAttribute(0.0f, 20.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Ladder")),
    PL_MEMBER_PROPERTY("MantleEnabled", m_bMantleEnabled)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("MantleMinHeight", m_fMantleMinHeight)->AddAttributes(new plDefaultValueAttribute(0.5f), new plClampValueAttribute(0.0f, 5.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("MantleMaxHeight", m_fMantleMaxHeight)->AddAttributes(new plDefaultValueAttribute(1.3f), new plClampValueAttribute(0.0f, 5.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("MantleReach", m_fMantleReach)->AddAttributes(new plDefaultValueAttribute(0.6f), new plClampValueAttribute(0.0f, 3.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("MantleDuration", m_fMantleDuration)->AddAttributes(new plDefaultValueAttribute(0.4f), new plClampValueAttribute(0.05f, 3.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("MantleInAir", m_bMantleInAir)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("MantleInAirMinHeight", m_fMantleInAirMinHeight)->AddAttributes(new plDefaultValueAttribute(0.3f), new plClampValueAttribute(0.0f, 5.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Mantle")),
    PL_MEMBER_PROPERTY("SwimEnabled", m_bSwimEnabled)->AddAttributes(new plDefaultValueAttribute(true), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("SwimSpeed", m_fSwimSpeed)->AddAttributes(new plDefaultValueAttribute(3.0f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("SwimSprintSpeed", m_fSwimSprintSpeed)->AddAttributes(new plDefaultValueAttribute(4.5f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("SwimVerticalSpeed", m_fSwimVerticalSpeed)->AddAttributes(new plDefaultValueAttribute(2.5f), new plClampValueAttribute(0.0f, 50.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("SwimDepth", m_fSwimDepth)->AddAttributes(new plDefaultValueAttribute(1.25f), new plClampValueAttribute(0.1f, 5.0f), new plSuffixAttribute(" m"), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("BreathTime", m_fBreathTime)->AddAttributes(new plDefaultValueAttribute(15.0f), new plClampValueAttribute(0.0f, 600.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("DrownDamagePerSecond", m_fDrownDamagePerSecond)->AddAttributes(new plDefaultValueAttribute(15.0f), new plClampValueAttribute(0.0f, 1000.0f), new plGroupAttribute("Swim")),
    PL_MEMBER_PROPERTY("SlideCooldown", m_fSlideCooldown)->AddAttributes(new plDefaultValueAttribute(0.5f), new plClampValueAttribute(0.0f, 10.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("SlideSlopeAccel", m_fSlideSlopeAccel)->AddAttributes(new plDefaultValueAttribute(14.0f), new plClampValueAttribute(0.0f, 40.0f), new plGroupAttribute("Slide")),
    PL_MEMBER_PROPERTY("FallDamageMinSpeed", m_fFallDamageMinSpeed)->AddAttributes(new plDefaultValueAttribute(9.0f), new plClampValueAttribute(0.0f, 100.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Fall Damage")),
    PL_MEMBER_PROPERTY("FallDamageMaxSpeed", m_fFallDamageMaxSpeed)->AddAttributes(new plDefaultValueAttribute(22.0f), new plClampValueAttribute(0.0f, 200.0f), new plSuffixAttribute(" m/s"), new plGroupAttribute("Fall Damage")),
    PL_MEMBER_PROPERTY("FallDamageMax", m_fFallDamageMax)->AddAttributes(new plDefaultValueAttribute(100.0f), new plClampValueAttribute(0.0f, 1000.0f), new plGroupAttribute("Fall Damage")),
    PL_MEMBER_PROPERTY("FallDamageType", m_sFallDamageType)->AddAttributes(new plDefaultValueAttribute(plStringView("Fall")), new plGroupAttribute("Fall Damage")),
    PL_MEMBER_PROPERTY("MaxStamina", m_fMaxStamina)->AddAttributes(new plDefaultValueAttribute(0.0f), new plClampValueAttribute(0.0f, 1000.0f), new plGroupAttribute("Stamina")),
    PL_MEMBER_PROPERTY("StaminaSprintDrain", m_fStaminaSprintDrain)->AddAttributes(new plDefaultValueAttribute(20.0f), new plClampValueAttribute(0.0f, 200.0f), new plGroupAttribute("Stamina")),
    PL_MEMBER_PROPERTY("StaminaJumpCost", m_fStaminaJumpCost)->AddAttributes(new plDefaultValueAttribute(15.0f), new plClampValueAttribute(0.0f, 200.0f), new plGroupAttribute("Stamina")),
    PL_MEMBER_PROPERTY("StaminaSlideCost", m_fStaminaSlideCost)->AddAttributes(new plDefaultValueAttribute(20.0f), new plClampValueAttribute(0.0f, 200.0f), new plGroupAttribute("Stamina")),
    PL_MEMBER_PROPERTY("StaminaRegen", m_fStaminaRegen)->AddAttributes(new plDefaultValueAttribute(25.0f), new plClampValueAttribute(0.0f, 200.0f), new plGroupAttribute("Stamina")),
    PL_MEMBER_PROPERTY("StaminaRegenDelay", m_fStaminaRegenDelay)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 10.0f), new plSuffixAttribute(" s"), new plGroupAttribute("Stamina")),
    PL_MEMBER_PROPERTY("LeanMaxAngle", m_fLeanMaxAngle)->AddAttributes(new plDefaultValueAttribute(12.0f), new plClampValueAttribute(0.0f, 45.0f), new plGroupAttribute("Lean")),
    PL_MEMBER_PROPERTY("LeanOffset", m_fLeanOffset)->AddAttributes(new plDefaultValueAttribute(0.35f), new plClampValueAttribute(0.0f, 1.5f), new plSuffixAttribute(" m"), new plGroupAttribute("Lean")),
    PL_MEMBER_PROPERTY("LeanSpeed", m_fLeanSpeed)->AddAttributes(new plDefaultValueAttribute(10.0f), new plClampValueAttribute(0.5f, 40.0f), new plGroupAttribute("Lean")),
  }
  PL_END_PROPERTIES;
}
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

PL_DEFINE_CUSTOM_DATA_RESOURCE(plFpsMovementProfile);
