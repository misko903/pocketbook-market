// Files of the market that the reader showed among the books.
#pragma once
#include <string>

namespace mk {

// Up to 0.7.0 the market had *.txt files in its folder. Gives them their new names with what they hold; the licences came
// again with the package. To be called before anything reads or writes the data.
void moveOldFiles(const std::string& own);

}  // namespace mk
