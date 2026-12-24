// Which places on the reader's storage an application from the catalogue may use.
// All paths are relative to the root of the internal storage (/mnt/ext1), with "/" between the parts.
#pragma once
#include <string>

namespace mk {

// No "..", empty or hidden parts, backslashes, control characters or characters FAT refuses.
bool cleanPath(const std::string& path);
// A file an application may install: below applications/, or below its own folder in system/.
// The folders of the firmware (system/config, system/bin ...) and of the market are refused.
bool installablePath(const std::string& path, const std::string& appId);
// Settings of an application that may be deleted with it: system/<own>, system/config/<own>, applications/<own>.
// Never a folder of the firmware, and never one that could hold books.
bool removableData(const std::string& path);
// Lower-case letters, digits and "-", 2 to 40 characters, starting with a letter.
bool validId(const std::string& id);

}  // namespace mk
