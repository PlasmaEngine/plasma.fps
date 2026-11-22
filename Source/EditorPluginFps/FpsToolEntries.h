#pragma once

/// \brief The ways into the Waves editor and the Damage Trace panel besides the Panels menu: the Edit Waves button in
/// the properties of a selected game mode, and the actions "Fps.Panel.Waves" and "Fps.Panel.DamageTrace" (global, not
/// in a menu: for shortcuts and automation).
namespace plFpsToolEntries
{
  void Register();
  void Unregister();
} // namespace plFpsToolEntries
