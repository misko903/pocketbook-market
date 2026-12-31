// POSIX file helpers for the device.
#pragma once
#include <string>
#include <vector>

namespace mk {

bool readFile(const std::string& path, std::string& out);
// Writes path + ".tmp" and renames it over path.
bool writeFileAtomic(const std::string& path, const std::string& data);
bool fileExistsOnDisk(const std::string& path);
bool removeFile(const std::string& path);
// mkdir -p
bool makeDirs(const std::string& dir);
bool isDir(const std::string& path);
// Names of the sub-folders of dir (unsorted, without "." and "..").
std::vector<std::string> listSubdirs(const std::string& dir);

// The reader takes every .txt on its storage, also in applications/, for a book. Versions up to 0.7.x had such files:
// gives them in programDir and its data/ the names used now, or deletes those that are not needed. Before the log is open.
void renameTextFiles(const std::string& programDir);

}  // namespace mk
