#pragma once
// Converts a PC AssetBundle into an Android bundle (plain C++, testable on PC).
#include <string>

namespace ca {

enum class BundleResult { AlreadyAndroid, Converted };

// Reads `input`. If it is not built for Android, writes the converted copy to `output`.
// Throws std::runtime_error if the file cannot be read.
BundleResult convertBundle(std::string const& input, std::string const& output);

}  // namespace ca
