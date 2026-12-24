#include "cacert.h"

// MK_CACERT_FILE: absolute path of assets/cacert.pem (cmake/device.cmake)
__asm__(
    ".pushsection .rodata\n"
    ".hidden mk_cacert\n"
    ".hidden mk_cacert_end\n"
    ".global mk_cacert\n"
    ".global mk_cacert_end\n"
    "mk_cacert:\n"
    ".incbin \"" MK_CACERT_FILE "\"\n"
    "mk_cacert_end:\n"
    ".popsection\n");

extern "C" __attribute__((visibility("hidden"))) const char mk_cacert[];
extern "C" __attribute__((visibility("hidden"))) const char mk_cacert_end[];

namespace mk {

std::string caCertificates() { return std::string(mk_cacert, mk_cacert_end); }

}  // namespace mk
