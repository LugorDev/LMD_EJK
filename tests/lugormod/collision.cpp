// Compile this check against the engine declarations.
#undef _CGAME
#include "qcommon/cm_local.h"

static_assert(BOX_MODEL_HANDLE >= MAX_INLINE_MODELS && CAPSULE_MODEL_HANDLE >= MAX_INLINE_MODELS,
              "temporary collision handles must not alias loaded brushes");
