// The downloaded file of an application: checked and taken apart into the files to install.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "catalog.h"

namespace mk {

// The script applications/<id>.app of a build with "launcher".
std::string launcherScript(const std::string& id);

// Checks size and SHA-256 of data and every file name in it, and only then hands the files over one by one
// (path relative to the storage, content). Nothing is handed over when a single name is not allowed.
// False with err on a bad package or when sink returns false (err stays what sink has set).
bool unpack(const std::string& data, const App& app, const Build& build,
            const std::function<bool(const std::string& path, const std::string& content)>& sink, std::string& err);

}  // namespace mk
