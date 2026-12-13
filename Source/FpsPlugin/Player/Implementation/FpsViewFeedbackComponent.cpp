#include <FpsPlugin/FpsPCH.h>

#include <CamerasPlugin/Core/CameraDirectorComponent.h>
#include <CamerasPlugin/Core/CameraMessages.h>
#include <CamerasPlugin/Modifiers/EffectModifiers.h>
#include <Core/WorldSerializer/WorldReader.h>
#include <Core/WorldSerializer/WorldWriter.h>
#include <FpsPlugin/Core/FpsActorComponent.h>
#include <FpsPlugin/Core/FpsMessages.h>
#include <FpsPlugin/Core/FpsWorldModule.h>
#include <FpsPlugin/Player/FpsViewFeedbackComponent.h>

// clang-format off
PL_BEGIN_COMPONENT_TYPE(plFpsViewFeedbackComponent, 1, plComponentMode::Static)
{
  PL_BEGIN_PROPERTIES
  {
    PL_MEMBER_PROPERTY("ApplyZoom", m_bZoom)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("ApplyLean", m_bLean)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("ApplyShake", m_bShake)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("ApplyLanding", m_bLanding)->AddAttributes(new plDefaultValueAttribute(true)),
    PL_MEMBER_PROPERTY("ImpulseScale", m_fImpulseScale)->AddAttributes(new plDefaultValueAttribute(1.0f), new plClampValueAttribute(0.0f, 4.0f)),
  }
  PL_END_PROPERTIES;
  PL_BEGIN_FUNCTIONS
  {
    PL_SCRIPT_FUNCTION_PROPERTY(SetZoom, In, "Zoomed", In, "FovScale"),
    PL_SCRIPT_FUNCTION_PROPERTY(SetLean, In, "Lean"),
    PL_SCRIPT_FUNCTION_PROPERTY(Shake, In, "Strength"),
  }
  PL_END_FUNCTIONS;
  PL_BEGIN_ATTRIBUTES
  {
    new plCategoryAttribute("Gameplay/FPS"),
  }
  PL_END_ATTRIBUTES;
  PL_BEGIN_MESSAGEHANDLERS
  {
    PL_MESSAGE_HANDLER(plMsgFpsViewFeedback, OnMsgViewFeedback),
  }
  PL_END_MESSAGEHANDLERS;
}
PL_END_COMPONENT_TYPE;
// clang-format on

plFpsViewFeedbackComponent::plFpsViewFeedbackComponent() = default;
plFpsViewFeedbackComponent::~plFpsViewFeedbackComponent() = default;

void plFpsViewFeedbackComponent::SerializeComponent(plWorldWriter& inout_stream) const
{
  SUPER::SerializeComponent(inout_stream);
  inout_stream.GetStream() << m_bZoom << m_bLean << m_bShake << m_bLanding << m_fImpulseScale;
}

void plFpsViewFeedbackComponent::DeserializeComponent(plWorldReader& inout_stream)
{
  SUPER::DeserializeComponent(inout_stream);
  inout_stream.GetStream() >> m_bZoom >> m_bLean >> m_bShake >> m_bLanding >> m_fImpulseScale;
}

void plFpsViewFeedbackComponent::SetZoom(bool bZoomed, float fFovScale)
{
  plMsgFpsViewFeedback msg;
  msg.m_Type = plFpsViewFeedbackType::Zoom;
  msg.m_bZoomed = bZoomed;
  msg.m_fFovScale = fFovScale;
  OnMsgViewFeedback(msg);
}

void plFpsViewFeedbackComponent::SetLean(float fLean)
{
  plMsgFpsViewFeedback msg;
  msg.m_Type = plFpsViewFeedbackType::Lean;
  msg.m_fValue = fLean;
  OnMsgViewFeedback(msg);
}

void plFpsViewFeedbackComponent::Shake(float fStrength)
{
  plMsgFpsViewFeedback msg;
  msg.m_Type = plFpsViewFeedbackType::Shake;
  msg.m_fValue = fStrength;
  OnMsgViewFeedback(msg);
}

void plFpsViewFeedbackComponent::OnMsgViewFeedback(plMsgFpsViewFeedback& msg)
{
  const plFpsActorComponent* pActor = plFpsActorComponent::FindActor(GetOwner());
  plCameraDirectorComponent* pDirector = pActor ? pActor->FindCameraDirector() : nullptr;
  if (pDirector == nullptr)
    return;

  const bool bReducedMotion = plFpsWorldModule::IsReducedMotionEnabled();

  switch (msg.m_Type)
  {
    case plFpsViewFeedbackType::Zoom:
    {
      if (!m_bZoom)
        return;

      pDirector->ForEachModifier<plCameraZoomModifier>([&](plCameraZoomModifier* pZoom)
        {
          // the weapon decides when to zoom, so the modifier's own action stays unused
          if (!pZoom->m_sAction.IsEmpty())
            pZoom->m_sAction.Clear();

          if (msg.m_bZoomed)
          {
            pZoom->m_fFovScale = plMath::Clamp(msg.m_fFovScale, 0.05f, 1.0f);
            pZoom->m_fLookScale = plMath::Clamp(msg.m_fLookScale, 0.05f, 1.0f);
            if (msg.m_BlendTime.IsPositive())
              pZoom->m_BlendTime = msg.m_BlendTime;
          } });
      pDirector->SetZoomed(msg.m_bZoomed);
      break;
    }

    case plFpsViewFeedbackType::Lean:
      if (m_bLean)
        pDirector->SetLean(msg.m_fValue * (bReducedMotion ? 0.25f : 1.0f));
      break;

    case plFpsViewFeedbackType::Shake:
    {
      const float fScale = plFpsWorldModule::GetAccessibilityScreenShakeScale() * m_fImpulseScale;
      if (!m_bShake || fScale <= 0.0f)
        return;

      plMsgCameraImpulse shake;
      shake.m_Type = plCameraImpulseType::Shake;
      shake.m_fStrength = msg.m_fValue * fScale;
      pDirector->GetOwner()->SendMessage(shake);
      break;
    }

    case plFpsViewFeedbackType::Landing:
    {
      if (!m_bLanding)
        return;

      plMsgCameraImpulse landing;
      landing.m_Type = plCameraImpulseType::Landing;
      landing.m_fStrength = msg.m_fValue * m_fImpulseScale * (bReducedMotion ? 0.25f : 1.0f);
      pDirector->GetOwner()->SendMessage(landing);
      break;
    }
  }
}
