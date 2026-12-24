#include "cacert.h"

// KN_CACERT_FILE: absolute path of assets/cacert.pem (cmake/device.cmake)
__asm__(
    ".pushsection .rodata\n"
    ".hidden kn_cacert\n"
    ".hidden kn_cacert_end\n"
    ".global kn_cacert\n"
    ".global kn_cacert_end\n"
    "kn_cacert:\n"
    ".incbin \"" KN_CACERT_FILE "\"\n"
    "kn_cacert_end:\n"
    ".popsection\n");

extern "C" __attribute__((visibility("hidden"))) const char kn_cacert[];
extern "C" __attribute__((visibility("hidden"))) const char kn_cacert_end[];

namespace kn {

std::string caCertificates() { return std::string(kn_cacert, kn_cacert_end); }

}  // namespace kn
