#include <FpsPlugin/FpsPCH.h>

#include <FpsPlugin/Character/FpsCharacterComponent.h>
#include <FpsPlugin/Character/FpsMovementAbilities.h>

// clang-format off
PL_BEGIN_ABSTRACT_COMPONENT_TYPE(plFpsMovementAbilityComponent, 1)
{
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS/Movement"),
  }
  PL_END_ATTRIBUTES;
}
PL_END_ABSTRACT_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsSlideAbilityComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsSliding),
    PL_SCRIPT_FUNCTION_PROPERTY(GetCooldownRemaining),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsMantleAbilityComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsMantling),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsLadderAbilityComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsOnLadder),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsSwimAbilityComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(IsSwimming),
    PL_SCRIPT_FUNCTION_PROPERTY(GetBreath),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsLeanAbilityComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetLeanInput, In, "Lean"),
    PL_SCRIPT_FUNCTION_PROPERTY(GetLeanAmount),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;

PL_BEGIN_COMPONENT_TYPE(plFpsStaminaAbilityComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(GetStamina),
    PL_SCRIPT_FUNCTION_PROPERTY(GetStaminaFraction),
    PL_SCRIPT_FUNCTION_PROPERTY(Restore, In, "Amount"),
    PL_SCRIPT_FUNCTION_PROPERTY(Drain, In, "Amount"),
  }
  PL_END_FUNCTIONS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsMovementAbilityComponent::plFpsMovementAbilityComponent() = default;
plFpsMovementAbilityComponent::~plFpsMovementAbilityComponent() = default;

plFpsCharacterComponent* plFpsMovementAbilityComponent::GetCharacter() const
{
  plFpsCharacterComponent* p = nullptr;
  const_cast<plGameObject*>(GetOwner())->TryGetComponentOfBaseType(p);
  return p;
}

plFpsSlideAbilityComponent::plFpsSlideAbilityComponent() = default;
plFpsSlideAbilityComponent::~plFpsSlideAbilityComponent() = default;

bool plFpsSlideAbilityComponent::IsSliding() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p && p->GetMovementState() == plFpsMovementState::Slide;
}

float plFpsSlideAbilityComponent::GetCooldownRemaining() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p ? p->GetSlideCooldownRemaining() : 0.0f;
}

plFpsMantleAbilityComponent::plFpsMantleAbilityComponent() = default;
plFpsMantleAbilityComponent::~plFpsMantleAbilityComponent() = default;

bool plFpsMantleAbilityComponent::IsMantling() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p && p->GetMovementState() == plFpsMovementState::Mantle;
}

plFpsLadderAbilityComponent::plFpsLadderAbilityComponent() = default;
plFpsLadderAbilityComponent::~plFpsLadderAbilityComponent() = default;

bool plFpsLadderAbilityComponent::IsOnLadder() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p && p->GetMovementState() == plFpsMovementState::Ladder;
}

plFpsSwimAbilityComponent::plFpsSwimAbilityComponent() = default;
plFpsSwimAbilityComponent::~plFpsSwimAbilityComponent() = default;

bool plFpsSwimAbilityComponent::IsSwimming() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p && p->IsSwimming();
}

float plFpsSwimAbilityComponent::GetBreath() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p ? p->GetBreath() : 1.0f;
}

plFpsLeanAbilityComponent::plFpsLeanAbilityComponent() = default;
plFpsLeanAbilityComponent::~plFpsLeanAbilityComponent() = default;

void plFpsLeanAbilityComponent::SetLeanInput(float fLean)
{
  if (plFpsCharacterComponent* p = GetCharacter())
    p->SetLeanInput(fLean);
}

float plFpsLeanAbilityComponent::GetLeanAmount() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p ? p->GetLeanAmount() : 0.0f;
}

plFpsStaminaAbilityComponent::plFpsStaminaAbilityComponent() = default;
plFpsStaminaAbilityComponent::~plFpsStaminaAbilityComponent() = default;

float plFpsStaminaAbilityComponent::GetStamina() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p ? p->GetStamina() : 0.0f;
}

float plFpsStaminaAbilityComponent::GetStaminaFraction() const
{
  const plFpsCharacterComponent* p = GetCharacter();
  return p ? p->GetStaminaFraction() : 1.0f;
}

void plFpsStaminaAbilityComponent::Restore(float fAmount)
{
  if (plFpsCharacterComponent* p = GetCharacter())
    p->AddStamina(plMath::Max(0.0f, fAmount));
}

void plFpsStaminaAbilityComponent::Drain(float fAmount)
{
  if (plFpsCharacterComponent* p = GetCharacter())
    p->AddStamina(-plMath::Max(0.0f, fAmount));
}
