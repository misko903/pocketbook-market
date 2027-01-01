// The downloaded file of an application: checked and taken apart into the files to install.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "catalog.h"

namespace mk {

// The script applications/<id>.app of a build with "launcher".
std::string launcherScript(const std::string& id);

// The reader shows every document in applications/ among the books, so licences, manuals and the like get a name without
// an extension ("LICENSE.txt" is "LICENSE-txt"). Other documents may be data the application looks for: they stay.
std::string besideBooks(const std::string& path);

// Checks size and SHA-256 of data and every file name in it, and only then hands the files over one by one
// (path relative to the storage, content). Nothing is handed over when a single name is not allowed.
// False with err on a bad package or when sink returns false (err stays what sink has set).
bool unpack(const std::string& data, const App& app, const Build& build,
            const std::function<bool(const std::string& path, const std::string& content)>& sink, std::string& err);

}  // namespace mk
