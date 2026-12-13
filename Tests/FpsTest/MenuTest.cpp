#include <FpsTest/FpsTestPCH.h>

#include <FpsGameFramework/Menu/FpsMenuComponent.h>
#include <FpsGameFramework/Menu/FpsMenuFlow.h>
#include <FpsGameFramework/Menu/FpsSettingsModel.h>

// The menus: which screen is up, and what a step, a drag or a toggle does to a row of the settings screen. All of it
// runs on plain state and dictionaries, without a UI or the engine's settings.

namespace
{
  using CheckFunc = void (*)(bool, const char*, double);

  void TestFlow(CheckFunc check)
  {
    plFpsMenuFlow flow;
    check(!flow.IsOpen() && flow.GetScreen().IsEmpty(), "a new menu has no screen", 0);

    flow.Reset("Main");
    check(flow.GetScreen() == "Main" && flow.GetDepth() == 1, "the start screen opens", flow.GetDepth());

    flow.Open("Play");
    flow.Open("Play");
    check(flow.GetScreen() == "Play" && flow.GetDepth() == 2, "opening the top screen again does not stack it", flow.GetDepth());

    check(flow.Back() && flow.GetScreen() == "Main", "Back returns to the screen before", flow.GetDepth());
    check(!flow.Back() && flow.GetScreen() == "Main", "Back keeps the first screen", flow.GetDepth());

    flow.Ask("Quit");
    check(flow.GetDialog() == "Quit" && flow.GetScreen() == "Main", "a dialog sits over its screen", 0);
    check(flow.Back() && flow.GetDialog().IsEmpty() && flow.GetScreen() == "Main", "Back closes the dialog first", 0);

    flow.Ask("Quit");
    flow.Open("Settings");
    check(flow.GetDialog().IsEmpty() && flow.GetScreen() == "Settings", "opening a screen closes the dialog", 0);

    const plUInt32 uiRevision = flow.GetRevision();
    flow.Open("Settings");
    check(flow.GetRevision() == uiRevision, "nothing changes, nothing to publish", 0);

    flow.CloseAll();
    flow.Ask("Quit");
    check(!flow.IsOpen() && flow.GetDialog().IsEmpty(), "no dialog without a screen", 0);

    const plStringView tabs[] = {"Controls"_plsv, "Display"_plsv, "Graphics"_plsv};
    check(plFpsMenuTabs::Step(plMakeArrayPtr(tabs), "Controls", 1) == 1, "the next tab", 1);
    check(plFpsMenuTabs::Step(plMakeArrayPtr(tabs), "Controls", -1) == 2, "before the first tab is the last", 2);
    check(plFpsMenuTabs::Step(plMakeArrayPtr(tabs), "Graphics", 1) == 0, "after the last tab is the first", 0);
    check(plFpsMenuTabs::Step(plMakeArrayPtr(tabs), "Nowhere", 1) == 0, "an unknown tab gives the first", 0);

    check(plFpsMenuComponent::MakeDisplayName("MoveForward") == "Move forward", "action names read as words", 0);
    check(plFpsMenuComponent::MakeDisplayName("Weapon1") == "Weapon 1", "a number is its own word", 0);
    check(plFpsMenuComponent::MakeDisplayName("Use") == "Use", "one word stays", 0);
  }

  plFpsSettingsContext MakeContext()
  {
    plFpsSettingsContext context;

    const char* ids[] = {"low", "medium", "high", "max"};
    const char* labels[] = {"Low", "Medium", "High", "Max"};

    for (plInt32 i = 0; i < 4; ++i)
    {
      plFpsSettingsPreset& preset = context.m_Presets.ExpandAndGetRef();
      preset.m_sId = ids[i];
      preset.m_sLabel = labels[i];
      preset.m_Values.Insert("Rendering.Shadows.Quality", i);
      preset.m_Values.Insert("Rendering.Shadows.MaxCascades", 2 + i);
      preset.m_Values.Insert("Rendering.VolumetricFog.PixelsPerFroxel", 16 - i * 4);
      preset.m_Values.Insert("Rendering.MotionBlur.Quality", i);
    }

    context.m_DisplayModes.PushBack(plVec3I32(1920, 1080, 60));
    context.m_DisplayModes.PushBack(plVec3I32(1920, 1080, 144));
    context.m_DisplayModes.PushBack(plVec3I32(1280, 720, 60));
    context.m_DisplayModes.PushBack(plVec3I32(2560, 1440, 60));
    context.m_DisplayModes.PushBack(plVec3I32(2560, 1440, 120));

    context.m_Unsupported.Insert("Audio.Music", "Configure an audio group mapping in GameSettings.ddl.");
    return context;
  }

  plVariantDictionary MakeSettings()
  {
    plVariantDictionary values;
    values.Insert("Quality.Preset", plString("high"));
    values.Insert("Quality.Overrides", plVariantDictionary());
    values.Insert("Display.Mode", plInt32(1));
    values.Insert("Display.Monitor", plInt32(-1));
    values.Insert("Display.Width", plInt32(1920));
    values.Insert("Display.Height", plInt32(1080));
    values.Insert("Display.RefreshRate", plInt32(0));
    values.Insert("Display.VSync", true);
    values.Insert("Display.FpsCap", plInt32(0));
    values.Insert("Display.HDR", plInt32(1));
    values.Insert("Audio.Master", 1.0f);
    values.Insert("Audio.Music", 1.0f);
    values.Insert("Audio.Mute", false);
    values.Insert("Accessibility.ReducedMotion", false);
    values.Insert("Accessibility.MotionBlur", 1.0f);
    values.Insert("Accessibility.TextScale", 1.0f);
    return values;
  }

  const plFpsSettingRow& Row(const char* szId)
  {
    return *plFpsSettingsModel::FindRow(szId);
  }

  void TestSettings(CheckFunc check)
  {
    using Model = plFpsSettingsModel;

    const plFpsSettingsContext context = MakeContext();
    plVariantDictionary values = MakeSettings();
    plVariantDictionary controls;

    check(Model::FindRow("Display_Mode") != nullptr && Model::FindRow("Nope") == nullptr, "rows are found by their id", 0);

    // a choice with its own values
    check(Model::Format(Row("Display_Mode"), context, values) == "Windowed", "window mode 1 reads Windowed", 0);
    check(Model::Step(Row("Display_Mode"), context, values, 1) && values["Display.Mode"] == plVariant(plInt32(2)), "one step on is Borderless", values["Display.Mode"].ConvertTo<double>());
    check(values["Display.Mode"].IsA<plInt32>(), "a step keeps the setting's type", 0);
    Model::Step(Row("Display_Mode"), context, values, 1);
    Model::Step(Row("Display_Mode"), context, values, 1);
    check(values["Display.Mode"] == plVariant(plInt32(1)), "the options wrap around", values["Display.Mode"].ConvertTo<double>());

    check(Model::Format(Row("Display_FpsCap"), context, values) == "Off", "no frame rate limit reads Off", 0);
    Model::Step(Row("Display_FpsCap"), context, values, -1);
    check(values["Display.FpsCap"] == plVariant(plInt32(240)), "a step back from Off is the highest limit", values["Display.FpsCap"].ConvertTo<double>());

    check(Model::Format(Row("Display_HDR"), context, values) == "Auto", "HDR 1 reads Auto", 0);

    // resolution and refresh rate come from the display
    check(Model::Format(Row("Display_Resolution"), context, values) == "1920 x 1080", "the resolution reads as width x height", 0);
    Model::Step(Row("Display_Resolution"), context, values, 1);
    check(values["Display.Width"] == plVariant(plInt32(2560)) && values["Display.Height"] == plVariant(plInt32(1440)), "the next resolution is the next bigger mode", values["Display.Width"].ConvertTo<double>());
    Model::Step(Row("Display_Resolution"), context, values, 1);
    check(values["Display.Width"] == plVariant(plInt32(1280)), "after the biggest comes the smallest", values["Display.Width"].ConvertTo<double>());

    check(!Model::GetUnavailableReason(Row("Display_Refresh"), context, values).IsEmpty(), "a window cannot set the refresh rate", 0);
    check(!Model::Step(Row("Display_Refresh"), context, values, 1), "an unavailable row does not step", 0);

    values.Insert("Display.Mode", plInt32(3));
    values.Insert("Display.Width", plInt32(1920));
    values.Insert("Display.Height", plInt32(1080));
    check(Model::Format(Row("Display_Refresh"), context, values) == "Auto", "refresh rate 0 reads Auto", 0);
    Model::Step(Row("Display_Refresh"), context, values, 1);
    Model::Step(Row("Display_Refresh"), context, values, 1);
    check(values["Display.RefreshRate"] == plVariant(plInt32(144)) && Model::Format(Row("Display_Refresh"), context, values) == "144 Hz", "fullscreen steps through the rates of its resolution", values["Display.RefreshRate"].ConvertTo<double>());

    Model::Step(Row("Display_Resolution"), context, values, 1);
    check(values["Display.RefreshRate"] == plVariant(plInt32(0)), "a rate the new resolution lacks goes back to Auto", values["Display.RefreshRate"].ConvertTo<double>());

    values.Insert("Display.Mode", plInt32(2));
    check(Model::GetUnavailableReason(Row("Display_Resolution"), context, values) == "Borderless uses the desktop resolution.", "borderless has no resolution of its own", 0);
    check(!Model::GetUnavailableReason(Row("Display_Monitor"), context, values).IsEmpty(), "one display leaves nothing to pick", 0);

    // toggles and sliders
    check(Model::Step(Row("Display_VSync"), context, values, 1) && values["Display.VSync"] == plVariant(false), "a toggle flips", 0);
    check(Model::Format(Row("Audio_Master"), context, values) == "100%", "volume reads in percent", 0);
    Model::Step(Row("Audio_Master"), context, values, -1);
    check(plMath::IsEqual(values["Audio.Master"].ConvertTo<float>(), 0.95f, 0.001f), "a slider step is the row's step", values["Audio.Master"].ConvertTo<double>());
    check(!Model::Step(Row("Audio_Master"), context, values, 1) || plMath::IsEqual(values["Audio.Master"].ConvertTo<float>(), 1.0f, 0.001f), "and back up", values["Audio.Master"].ConvertTo<double>());
    check(!Model::Step(Row("Audio_Master"), context, values, 1), "a slider stops at its end", values["Audio.Master"].ConvertTo<double>());

    check(Model::SetFraction(Row("Audio_Master"), values, 0.52) && plMath::IsEqual(values["Audio.Master"].ConvertTo<float>(), 0.5f, 0.001f), "a drag snaps to the step", values["Audio.Master"].ConvertTo<double>());
    check(plMath::IsEqual(Model::GetFraction(Row("Access_TextScale"), values), (1.0 - 0.8) / 0.7, 0.001), "a slider's position is its share of the range", Model::GetFraction(Row("Access_TextScale"), values));

    check(Model::GetUnavailableReason(Row("Audio_Music"), context, values) == "This project has no music.", "a missing sound group reads as a plain reason", 0);
    check(Model::GetUnavailableReason(Row("Audio_Master"), context, values).IsEmpty(), "a supported setting has no reason", 0);

    values.Insert("Accessibility.ReducedMotion", true);
    check(!Model::GetUnavailableReason(Row("Access_MotionBlur"), context, values).IsEmpty(), "reduced motion locks the motion blur strength", 0);

    // control values start at the row's default and are stored as numbers
    check(Model::Format(Row("Look_Sensitivity"), context, controls) == "1.00 x", "sensitivity starts at 1", 0);
    Model::Step(Row("Look_Sensitivity"), context, controls, 1);
    check(plMath::IsEqual(controls["Camera.LookSensitivity"].ConvertTo<float>(), 1.05f, 0.001f), "and steps by 0.05", controls["Camera.LookSensitivity"].ConvertTo<double>());
    Model::Step(Row("Look_Fov"), context, controls, 1);
    check(Model::Format(Row("Look_Fov"), context, controls) == "+1\xC2\xB0", "field of view reads as an offset in degrees", controls["Camera.FieldOfViewOffset"].ConvertTo<double>());
    check(Model::Format(Row("Move_Crouch"), context, controls) == "Hold", "crouch starts as hold", 0);
    Model::Step(Row("Move_Crouch"), context, controls, 1);
    check(Model::Format(Row("Move_Crouch"), context, controls) == "Toggle" && controls["Fps.ToggleCrouch"].ConvertTo<float>() > 0.5f, "one step makes it toggle", 0);
    Model::ResetControlValues("Controls", controls);
    check(Model::Format(Row("Move_Crouch"), context, controls) == "Hold" && Model::Format(Row("Look_Sensitivity"), context, controls) == "1.00 x", "reset puts the controls back", 0);

    // quality: a preset, and groups that can leave it
    check(Model::Format(Row("Quality_Preset"), context, values) == "High", "the preset reads by its label", 0);
    check(Model::GetQualityTier(Row("Quality_Shadows"), context, values) == 2 && Model::Format(Row("Quality_Shadows"), context, values) == "High", "a group follows the preset", Model::GetQualityTier(Row("Quality_Shadows"), context, values));

    Model::Step(Row("Quality_Shadows"), context, values, -1);
    const plVariantDictionary overrides = values["Quality.Overrides"].Get<plVariantDictionary>();
    check(Model::Format(Row("Quality_Shadows"), context, values) == "Medium" && overrides.GetCount() == 2, "a step changes every setting of the group", overrides.GetCount());
    check(overrides.Contains("Rendering.Shadows.MaxCascades") && !overrides.Contains("Rendering.VolumetricFog.PixelsPerFroxel"), "and no setting of another group", 0);
    check(Model::Format(Row("Quality_Preset"), context, values) == "Custom", "the preset reads Custom once a group differs", 0);
    check(Model::Format(Row("Quality_Fog"), context, values) == "High", "the other groups stay on the preset", 0);

    Model::Step(Row("Quality_Shadows"), context, values, 1);
    check(values["Quality.Overrides"].Get<plVariantDictionary>().IsEmpty() && Model::Format(Row("Quality_Preset"), context, values) == "High", "stepping back to the preset's value removes the difference", 0);

    Model::Step(Row("Quality_Fog"), context, values, 1);
    Model::Step(Row("Quality_Preset"), context, values, 1);
    check(values["Quality.Preset"] == plVariant(plString("max")) && values["Quality.Overrides"].Get<plVariantDictionary>().IsEmpty(), "a new preset sets every group", 0);
    check(Model::Format(Row("Quality_Fog"), context, values) == "Max" && Model::Format(Row("Quality_Preset"), context, values) == "Max", "and reads by its label again", 0);

    Model::Step(Row("Quality_Preset"), context, values, 1);
    check(values["Quality.Preset"] == plVariant(plString("low")), "the presets wrap around", 0);

    plFpsSettingsContext empty;
    check(!Model::GetUnavailableReason(Row("Quality_Shadows"), empty, values).IsEmpty() && Model::GetQualityTier(Row("Quality_Shadows"), empty, values) == -1, "without presets the quality rows are unavailable", 0);

    // HDR calibration is only offered while HDR is on
    check(Model::GetUnavailableReason(Row("Display_Calibrate"), context, values) == "HDR is not active on this display.", "calibration needs an active HDR display", 0);
    values.Insert("Display.HDR", plInt32(0));
    check(Model::GetUnavailableReason(Row("Display_Calibrate"), context, values) == "HDR output is off.", "and HDR output switched on", 0);
  }
} // namespace

void RunMenuTests(void (*check)(bool, const char*, double))
{
  TestFlow(check);
  TestSettings(check);
}
