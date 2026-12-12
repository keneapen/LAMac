// Scaffolding check for XenonUtils/ppc_context.h on macOS arm64.
// Placeholder macros below are scaffolding placeholders only (PLACEHOLDER_ONLY_NOT_REAL);
// do not treat them as real Xbox 360 or L.A. Noire addresses/sizes (TODO(M2/M3)).
#include <cstdint>

#define PPC_CONFIG_H_INCLUDED
#ifndef PPC_IMAGE_BASE
#define PPC_IMAGE_BASE UINT64_C(0) // PLACEHOLDER_ONLY_NOT_REAL
#endif
#ifndef PPC_IMAGE_SIZE
#define PPC_IMAGE_SIZE UINT64_C(0) // PLACEHOLDER_ONLY_NOT_REAL
#endif
#ifndef PPC_CODE_BASE
#define PPC_CODE_BASE UINT64_C(0) // PLACEHOLDER_ONLY_NOT_REAL
#endif
#ifndef PPC_CODE_SIZE
#define PPC_CODE_SIZE UINT64_C(0) // PLACEHOLDER_ONLY_NOT_REAL
#endif

#include "ppc_context.h"

namespace lanoire::kernel {

const char* ppc_context_header_check_label() {
    return "ppc_context.h compile check";
}

} // namespace lanoire::kernel
