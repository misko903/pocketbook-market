#include "embedded.h"

#define EMBED(name, file)                                                                        \
    __asm__(".pushsection .rodata\n.hidden " #name "\n.hidden " #name "_end\n.global " #name     \
            "\n.global " #name "_end\n" #name ":\n.incbin \"" MK_ROOT "/" file "\"\n" #name      \
            "_end:\n.popsection\n");                                                             \
    extern "C" __attribute__((visibility("hidden"))) const char name[];                          \
    extern "C" __attribute__((visibility("hidden"))) const char name##_end[];

EMBED(mk_cacert, "assets/cacert.pem")
EMBED(mk_catalog, "catalog/catalog.json")
EMBED(mk_icon, "assets/icon.bmp")
EMBED(mk_icon_f, "assets/icon_f.bmp")

namespace mk {

std::string caCertificates() { return std::string(mk_cacert, mk_cacert_end); }
std::string builtInCatalog() { return std::string(mk_catalog, mk_catalog_end); }
std::string iconFile() { return std::string(mk_icon, mk_icon_end); }
std::string focusedIconFile() { return std::string(mk_icon_f, mk_icon_f_end); }

}  // namespace mk
