#pragma once

#include <EditorPluginFps/EditorPluginFpsDLL.h>
#include <Foundation/Containers/DynamicArray.h>
#include <Foundation/Strings/String.h>

/// \brief Tools > Create FPS Player: copies a starter player controller, the starter input map and the starter player
/// into the open project. Create FPS Enemy, Objective and Rules copy a starter enemy brain that drives the FPS AI
/// blocks, a mission objective, and the rules of a Scripted Rules game mode.
///
/// The starters live in the package's Samples/FpsStarter folder. The copies belong to the project: an existing file
/// is never overwritten, so running it again only adds what is missing.
namespace plFpsCreatePlayer
{
  enum class Language
  {
    CSharp,
    Cpp,
    AngelScript,
    VisualScript,
  };

  /// \brief What is copied: the player controller (with the input map and the player prefab), the enemy brain, the
  /// mission objective or the game mode rules.
  enum class Starter
  {
    Player,
    Enemy,
    Objective,
    Rules,
  };

  struct Result
  {
    plDynamicArray<plString> m_Copied; ///< project-relative paths of the files written
    plDynamicArray<plString> m_Kept;   ///< files that already existed and were left alone
    plDynamicArray<plString> m_Missing; ///< starter files missing from the package (a broken install)
    plString m_sNextStep;              ///< what the user does next, in one sentence
    bool m_bFailed = false;
  };

  /// \brief Copies the \a starter for \a language from \a sStarterDir (the package's Samples/FpsStarter) into
  /// \a sProjectDir. Works without the editor, for tests.
  PL_EDITORPLUGINFPS_DLL Result CopyStarter(Language language, plStringView sStarterDir, plStringView sProjectDir, Starter starter = Starter::Player);

  /// \brief The package's Samples/FpsStarter folder in the running editor, or empty when it can not be found.
  plString FindStarterDir();

  void RegisterActions();
  void MapActions(plStringView sMapping);
  void UnmapActions(plStringView sMapping);
  void UnregisterActions();
} // namespace plFpsCreatePlayer
