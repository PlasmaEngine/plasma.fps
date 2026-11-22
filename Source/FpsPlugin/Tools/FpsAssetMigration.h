#pragma once

#include <Foundation/Strings/String.h>
#include <Foundation/Types/Status.h>
#include <FpsPlugin/FpsDLL.h>

class plAbstractObjectGraph;

/// \brief Turns Custom Data documents of the FPS data types into the package's own asset documents.
///
/// A Custom Data document keeps its data object under a properties object (plCustomDataAssetProperties, whose Type
/// property points to it). An FPS Weapon or FPS Movement Profile document has the data object directly under the
/// document root. The conversion works on the graphs of the document file, so the document GUID, the data values and
/// the fire mode object stay as they are; only the properties object goes and the header names the new asset type.
namespace plFpsAssetMigration
{
  /// The asset type a Custom Data object type converts to: "FpsWeapon" for plFpsWeaponData, "FpsMovementProfile"
  /// for plFpsMovementProfile, empty for every other type.
  PL_FPS_DLL plStringView GetAssetTypeFor(plStringView sCustomDataType);

  /// The file extension of an asset type's documents, without the dot ("plFpsWeaponAsset"); empty for other types.
  PL_FPS_DLL plStringView GetFileExtensionFor(plStringView sAssetType);

  /// \brief Converts the header and object graphs of a Custom Data document in place.
  ///
  /// Fails (and changes nothing) when the graphs are not a Custom Data document or its data type has no FPS asset
  /// type. \a out_sAssetType is the new asset type.
  PL_FPS_DLL plStatus ConvertCustomDataDocument(plAbstractObjectGraph& inout_header, plAbstractObjectGraph& inout_objects, plString& out_sAssetType);
} // namespace plFpsAssetMigration
