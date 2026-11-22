#include <EditorPluginFps/EditorPluginFpsPCH.h>

#include <EditorPluginFps/DamageTrace/FpsDamageTracePanel.h>
#include <EditorPluginFps/FpsToolEntries.h>
#include <EditorPluginFps/WavesEditor/FpsWavesPanel.h>
#include <EditorUi/Runtime.h>
#include <EditorUi/Widgets.h>
#include <EditorPluginFps/GameModes/FpsGameModeEditor.h>
#include <EditorUi/MenuBuilder.h>
#include <FpsPlugin/GameMode/FpsGameModeComponent.h>
#include <FpsPlugin/GameMode/FpsLevelComponent.h>
#include <GuiFoundation/Action/ActionManager.h>
#include <GuiFoundation/Action/BaseActions.h>
#include <GuiFoundation/PropertyGrid/PropertyGridExtension.h>
#include <ToolsFoundation/Document/Document.h>

/// Actions "Fps.Panel.Waves" and "Fps.Panel.DamageTrace": open the panel (for shortcuts and automation).
class plFpsPanelAction : public plButtonAction
{
  PL_ADD_DYNAMIC_REFLECTION(plFpsPanelAction, plButtonAction);

public:
  enum class Panel
  {
    Waves,
    DamageTrace,
  };

  plFpsPanelAction(const plActionContext& context, const char* szName, Panel panel)
    : plButtonAction(context, szName, false, "")
    , m_Panel(panel)
  {
    m_sIconPath = plEditorUi::IconPath(panel == Panel::Waves ? plEditorUi::Icon::Sequence : plEditorUi::Icon::Debug);
  }

  virtual void Execute(const plVariant& value) override
  {
    // the dock changes after the menu that ran this has closed
    const Panel panel = m_Panel;
    plEditorUiRuntime::RunAfterFrame([panel]()
      {
        if (panel == Panel::Waves)
          plFpsWavesPanel::Open();
        else
          plFpsDamageTracePanel::Open(); });
  }

private:
  Panel m_Panel;
};

// clang-format off
PL_BEGIN_DYNAMIC_REFLECTED_TYPE(plFpsPanelAction, 1, plRTTINoAllocator)
PL_END_DYNAMIC_REFLECTED_TYPE;
// clang-format on

namespace FpsToolEntriesDetail
{
  plActionDescriptorHandle s_hWaves;
  plActionDescriptorHandle s_hDamageTrace;

  /// The game mode component on an object, or the object itself when it is one.
  const plDocumentObject* FindGameMode(const plDocumentObject* pObject)
  {
    // the waves live on a Wave Spawner, or on a deprecated game mode component
    auto IsWaveOwner = [](const plDocumentObject* p)
    {
      return p->GetType() != nullptr && (p->GetType()->IsDerivedFrom<plFpsWaveSpawnerComponent>() || p->GetType()->IsDerivedFrom<plFpsGameModeComponent>());
    };

    if (IsWaveOwner(pObject))
      return pObject;

    for (const plDocumentObject* pChild : pObject->GetChildren())
    {
      if (pChild->GetParentProperty() == "Components" && IsWaveOwner(pChild))
        return pChild;
    }

    return nullptr;
  }

  /// Above the properties of a selected game mode: its waves in one line and the Edit Waves button.
  class plFpsGameModeHeader : public plPropertyGridHeaderExtension
  {
  public:
    plStringView GetName() const override { return "Fps.GameMode"; }

    bool Build(Context& context) const override
    {
      using namespace plEditorUi;

      const auto selection = context.m_Model.GetSelection();
      if (selection.GetCount() != 1)
        return false;

      const plDocumentObject* pMode = FindGameMode(selection[0].m_pObject);
      if (pMode == nullptr)
        return false;

      // "Waves · 3 waves · 36 enemies"
      plUInt32 uiEnemies = 0;
      const plInt32 iWaves = pMode->GetTypeAccessor().GetCount("Waves");
      for (const plDocumentObject* pChild : pMode->GetChildren())
      {
        if (pChild->GetParentProperty() == "Waves")
          uiEnemies += pChild->GetTypeAccessor().GetValue("Count").ConvertTo<plUInt32>();
      }

      plStringBuilder sSummary;
      sSummary.SetFormat("Game mode \xC2\xB7 {} {} \xC2\xB7 {} enemies", iWaves, iWaves == 1 ? "wave" : "waves", uiEnemies);

      auto* pIcon = SvgImage(context.m_pParent, IconPath(Icon::Sequence));
      pIcon->m_vAnchorMin = pIcon->m_vAnchorMax = plVec2(0, 0);
      pIcon->m_vOffsets = plVec4(10, 8.5f, 15, 15);
      pIcon->m_Color = plColorGammaUB(0xE1, 0xAF, 0x82);

      auto* pTitle = Text(context.m_pParent, sSummary);
      pTitle->m_vAnchorMin = plVec2(0, 0);
      pTitle->m_vAnchorMax = plVec2(1, 0);
      pTitle->m_Color = Foreground();

      const float fButton = MeasureText("Edit Waves", FontSize - 1) + 20.0f;
      auto* pButton = Button(context.m_pParent, "Edit Waves", context.m_RegisterAction("EditWaves"));
      pButton->m_sName = "Fps.EditWaves";
      pButton->m_vAnchorMin = pButton->m_vAnchorMax = plVec2(1, 0);
      pButton->m_vOffsets = plVec4(-fButton - 6, 4, fButton, 24);
      pButton->m_Color = Field();
      pButton->m_HoverColor = FieldHover();
      pButton->m_vCornerRadius = plVec4(4);
      if (auto* pCaption = plDynamicCast<plUiText*>(pButton->m_Children[0]))
      {
        pCaption->m_uiFontSize = FontSize - 1;
        pCaption->m_Color = Foreground();
      }

      pTitle->m_vOffsets = plVec4(31, 4, -fButton - 12, 24);

      // a hairline under the header, as under every object header
      auto* pLine = Panel(context.m_pParent);
      pLine->m_vAnchorMin = plVec2(0, 0);
      pLine->m_vAnchorMax = plVec2(1, 0);
      pLine->m_vOffsets = plVec4(0, 33, 0, 1);
      pLine->m_Color = Line();

      context.m_pParent->m_vOffsets.w = 34;
      return true;
    }

    plStatus Execute(plStringView command, Context& context) const override
    {
      if (command != "EditWaves")
        return plStatus("Unknown command.");

      plEditorUiRuntime::RunAfterFrame([]()
        { plFpsWavesPanel::Open(); });
      return plStatus(PL_SUCCESS);
    }
  };

  plFpsGameModeHeader s_GameModeHeader;

  /// The FPS Level component on an object, or the object itself when it is one.
  const plDocumentObject* FindLevel(const plDocumentObject* pObject)
  {
    const plRTTI* pType = plGetStaticRTTI<plFpsLevelComponent>();
    if (pObject->GetType() != nullptr && pObject->GetType()->IsDerivedFrom(pType))
      return pObject;

    for (const plDocumentObject* pChild : pObject->GetChildren())
    {
      if (pChild->GetParentProperty() == "Components" && pChild->GetType() != nullptr && pChild->GetType()->IsDerivedFrom(pType))
        return pChild;
    }

    return nullptr;
  }

  /// Whether the scene has an object with a component of \a pType.
  bool SceneHasComponent(const plDocumentObject* pObject, const plRTTI* pType)
  {
    for (const plDocumentObject* pChild : pObject->GetChildren())
    {
      if (pChild->GetType() != nullptr && pChild->GetType()->IsDerivedFrom(pType))
        return true;

      if (SceneHasComponent(pChild, pType))
        return true;
    }

    return false;
  }

  /// Above the properties of a selected FPS Level: which mode Play runs and why, Play As, and what does not fit.
  class plFpsLevelHeader : public plPropertyGridHeaderExtension
  {
  public:
    plStringView GetName() const override { return "Fps.Level"; }

    struct Resolution
    {
      plString m_sAsset;
      plString m_sWhy;
      bool m_bSupported = true;
    };

    static Resolution Resolve(const plDocumentObject* pLevel)
    {
      Resolution r;

      plDynamicArray<plString> supported;
      const plInt32 iCount = pLevel->GetTypeAccessor().GetCount("SupportedModes");
      for (plInt32 i = 0; i < iCount; ++i)
        supported.PushBack(pLevel->GetTypeAccessor().GetValue("SupportedModes", i).ConvertTo<plString>());

      const plString sOverride = pLevel->GetTypeAccessor().GetValue("GameModeOverride").ConvertTo<plString>();
      const plString sPlayAs = plFpsGameModeEditor::GetPlayAs();

      if (!sPlayAs.IsEmpty())
      {
        r.m_sAsset = sPlayAs;
        r.m_sWhy = "Play As";
      }
      else if (!sOverride.IsEmpty())
      {
        r.m_sAsset = sOverride;
        r.m_sWhy = "Game Mode Override";
      }
      else if (!supported.IsEmpty())
      {
        r.m_sAsset = supported[0];
        r.m_sWhy = "first Supported Mode";
      }
      else
      {
        r.m_sWhy = "nothing names a mode";
      }

      // the menu offers the supported modes; Play As or an override outside them is worth a word
      if (!r.m_sAsset.IsEmpty() && !supported.IsEmpty())
        r.m_bSupported = supported.Contains(r.m_sAsset);

      return r;
    }

    bool Build(Context& context) const override
    {
      using namespace plEditorUi;

      const auto selection = context.m_Model.GetSelection();
      if (selection.GetCount() != 1)
        return false;

      const plDocumentObject* pLevel = FindLevel(selection[0].m_pObject);
      if (pLevel == nullptr)
        return false;

      const Resolution r = Resolve(pLevel);

      // "Play runs Waves · Game Mode Override"
      plStringBuilder sLine;
      if (r.m_sAsset.IsEmpty())
        sLine = "Play runs no game mode \xC2\xB7 add a Supported Mode";
      else
        sLine.SetFormat("Play runs {} \xC2\xB7 {}", plFpsGameModeEditor::GetAssetName(r.m_sAsset), r.m_sWhy);

      // what the level lacks for the mode it runs
      plStringBuilder sWarning;
      if (!r.m_bSupported)
        sWarning = "Not one of this level's Supported Modes: the menu will not offer it here.";

      if (!r.m_sAsset.IsEmpty())
      {
        plUniquePtr<plFpsGameMode> pMode = plFpsGameModeEditor::CreateEffectiveMode(r.m_sAsset);
        const plDocumentObject* pRoot = pLevel->GetDocumentObjectManager()->GetRootObject();

        if (plDynamicCast<plFpsWavesMode*>(pMode.Borrow()) != nullptr && !SceneHasComponent(pRoot, plGetStaticRTTI<plFpsWaveSpawnerComponent>()))
          sWarning.AppendWithSeparator(" ", "The mode plays waves, but the level has no FPS Wave Spawner.");

        if (pMode != nullptr && pMode->m_bSpawnPlayers && !SceneHasComponent(pRoot, plGetStaticRTTI<plFpsSpawnPointComponent>()))
          sWarning.AppendWithSeparator(" ", "The mode spawns players, but the level has no FPS Spawn Point.");
      }

      auto* pIcon = SvgImage(context.m_pParent, IconPath(Icon::Sequence));
      pIcon->m_vAnchorMin = pIcon->m_vAnchorMax = plVec2(0, 0);
      pIcon->m_vOffsets = plVec4(10, 8.5f, 15, 15);
      pIcon->m_Color = plColorGammaUB(0xE1, 0xAF, 0x82);

      const plString sPlayAsLabel = plFpsGameModeEditor::GetPlayAs().IsEmpty() ? plString("Play As\xE2\x80\xA6") : plString(plFpsToolUi::Fmt("Play As: {}", plFpsGameModeEditor::GetAssetName(plFpsGameModeEditor::GetPlayAs())));
      const float fButton = MeasureText(sPlayAsLabel, FontSize - 1) + 20.0f;

      auto* pTitle = Text(context.m_pParent, sLine);
      pTitle->m_vAnchorMin = plVec2(0, 0);
      pTitle->m_vAnchorMax = plVec2(1, 0);
      pTitle->m_vOffsets = plVec4(31, 4, -fButton - 12, 24);
      pTitle->m_Color = Foreground();

      auto* pButton = Button(context.m_pParent, sPlayAsLabel, context.m_RegisterAction("PlayAs"));
      pButton->m_sName = "Fps.PlayAs";
      pButton->m_vAnchorMin = pButton->m_vAnchorMax = plVec2(1, 0);
      pButton->m_vOffsets = plVec4(-fButton - 6, 4, fButton, 24);
      pButton->m_Color = Field();
      pButton->m_HoverColor = FieldHover();
      pButton->m_vCornerRadius = plVec4(4);
      if (auto* pCaption = plDynamicCast<plUiText*>(pButton->m_Children[0]))
      {
        pCaption->m_uiFontSize = FontSize - 1;
        pCaption->m_Color = Foreground();
      }

      float fHeight = 34.0f;
      if (!sWarning.IsEmpty())
      {
        auto* pWarning = Text(context.m_pParent, sWarning);
        pWarning->m_vAnchorMin = plVec2(0, 0);
        pWarning->m_vAnchorMax = plVec2(1, 0);
        pWarning->m_vOffsets = plVec4(31, 30, -12, 18);
        pWarning->m_uiFontSize = FontSize - 2;
        pWarning->m_Color = plColorGammaUB(0xF2, 0xC1, 0x4E);
        fHeight = 52.0f;
      }

      auto* pLine = Panel(context.m_pParent);
      pLine->m_vAnchorMin = plVec2(0, 0);
      pLine->m_vAnchorMax = plVec2(1, 0);
      pLine->m_vOffsets = plVec4(0, fHeight - 1.0f, 0, 1);
      pLine->m_Color = Line();

      context.m_pParent->m_vOffsets.w = fHeight;
      return true;
    }

    plStatus Execute(plStringView command, Context& context) const override
    {
      if (command != "PlayAs")
        return plStatus("Unknown command.");

      plDynamicArray<plFpsGameModeEditor::ModeAsset> assets;
      plFpsGameModeEditor::FindModeAssets(assets);

      plEditorUiMenuBuilder menu;
      menu.AddHeader("Play every level as");
      menu.AddCheck("The level's own mode", plFpsGameModeEditor::GetPlayAs().IsEmpty(), []()
        { plFpsGameModeEditor::SetPlayAs({}); });
      menu.AddSeparator();

      for (const auto& asset : assets)
      {
        plStringBuilder sLabel = asset.m_sName;
        if (!asset.m_sClass.IsEmpty() && asset.m_sClass != asset.m_sName)
          sLabel.AppendFormat("  \xC2\xB7 {}", asset.m_sClass);

        const plString sGuid = asset.m_sGuid;
        menu.AddCheck(sLabel, plFpsGameModeEditor::GetPlayAs() == sGuid, [sGuid]()
          { plFpsGameModeEditor::SetPlayAs(sGuid); });
      }

      if (assets.IsEmpty())
        menu.AddDisabled("No Game Mode assets", "Create one in the asset browser (Gameplay \xE2\x86\x92 FPS Game Mode).");

      if (context.m_ShowMenu.IsValid())
        context.m_ShowMenu(menu);

      return plStatus(PL_SUCCESS);
    }
  };

  plFpsLevelHeader s_LevelHeader;
} // namespace FpsToolEntriesDetail

void plFpsToolEntries::Register()
{
  using namespace FpsToolEntriesDetail;

  plPropertyGridHeaderExtension::Register(&s_GameModeHeader);
  plPropertyGridHeaderExtension::Register(&s_LevelHeader);

  s_hWaves = PL_REGISTER_ACTION_1("Fps.Panel.Waves", plActionScope::Global, "FPS", "", plFpsPanelAction, plFpsPanelAction::Panel::Waves);
  s_hDamageTrace = PL_REGISTER_ACTION_1("Fps.Panel.DamageTrace", plActionScope::Global, "FPS", "", plFpsPanelAction, plFpsPanelAction::Panel::DamageTrace);

  // not mapped into the scene's menu bar: the scene plugin unmaps its own entries after this plugin is gone, and a
  // mapped entry whose action was unregistered breaks that walk at shutdown
}

void plFpsToolEntries::Unregister()
{
  using namespace FpsToolEntriesDetail;

  plActionManager::UnregisterAction(s_hDamageTrace);
  plActionManager::UnregisterAction(s_hWaves);

  plPropertyGridHeaderExtension::Unregister(&s_LevelHeader);
  plPropertyGridHeaderExtension::Unregister(&s_GameModeHeader);
}
