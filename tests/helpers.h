// Zip files, builds and signatures made by the tests themselves.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "catalog.h"

std::string makeZip(const std::vector<std::pair<std::string, std::string>>& files);
std::string makeTarGz(const std::vector<std::pair<std::string, std::string>>& files, char type = '0');
// An application "notes" whose only build is the given package.
mk::App makeApp(const std::string& version, const std::string& package, const std::string& to = "applications/");
struct Signer {
    Signer();
    std::string key;  // the public key as in a .pub file
    std::string sign(const std::string& data, const std::string& comment) const;
    unsigned char secret[64], pub[32];
};
// A new empty folder with the folders of a reader.
std::string tempReader();
void put(const std::string& path, const std::string& content);
std::string get(const std::string& path);  // "<none>" when there is no such file
