// Files built into the program (cmake/device.cmake).
#pragma once
#include <string>

namespace mk {

std::string caCertificates();    // assets/cacert.pem
std::string builtInCatalog();    // catalog/catalog.json: as trustworthy as the program itself, needs no signature
std::string iconFile();          // assets/icon.bmp
std::string focusedIconFile();   // assets/icon_f.bmp

}  // namespace mk
