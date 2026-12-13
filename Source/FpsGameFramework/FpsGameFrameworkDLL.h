#pragma once

#include <FpsPlugin/FpsDLL.h>

// Configure the DLL Import/Export Define
#if PL_ENABLED(PL_COMPILE_ENGINE_AS_DLL)
#  ifdef BUILDSYSTEM_BUILDING_FPSGAMEFRAMEWORK_LIB
#    define PL_FPSGAME_DLL PL_DECL_EXPORT
#  elif defined(BUILDSYSTEM_FOLDING_PLUGIN_IMPORTS)
#    define PL_FPSGAME_DLL
#  else
#    define PL_FPSGAME_DLL PL_DECL_IMPORT
#  endif
#else
#  define PL_FPSGAME_DLL
#endif
