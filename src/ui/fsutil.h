// POSIX file helpers for the device.
#pragma once
#include <string>
#include <vector>

#include "books.h"

namespace kn {

bool readFile(const std::string& path, std::string& out);
// Writes path + ".tmp" and renames it over path.
bool writeFileAtomic(const std::string& path, const std::string& data);
bool fileExistsOnDisk(const std::string& path);
bool removeFile(const std::string& path);
// mkdir -p
bool makeDirs(const std::string& dir);
// Creates the folder if needed and checks that a file can be written in it.
bool dirWritable(const std::string& dir);
Fs diskFs();
bool isDir(const std::string& path);
// Names of the sub-folders of dir (unsorted, without "." and "..").
std::vector<std::string> listSubdirs(const std::string& dir);

}  // namespace kn
