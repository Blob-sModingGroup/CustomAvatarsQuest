#pragma once
// Conversion d'un AssetBundle PC en bundle Android (C++ pur, testable sur PC).
#include <string>

namespace ca {

enum class BundleResult { AlreadyAndroid, Converted };

// Lit `input`. S'il n'est pas déjà pour Android, écrit la version convertie dans `output`.
// Lève std::runtime_error si le fichier n'est pas lisible.
BundleResult convertBundle(std::string const& input, std::string const& output);

}  // namespace ca
