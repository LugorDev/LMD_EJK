#pragma once

// Inline brush indices are global across the base world and loaded BSPs.
// MAX_MODELS is the unrelated network configstring table for ordinary models.
#define MAX_BSP_INLINE_MODELS 512
#define MAX_INLINE_MODELS ((MAX_SUB_BSP + 1) * MAX_BSP_INLINE_MODELS)
