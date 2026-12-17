#pragma once
// Language of the display: German (as the texts are written in the code) or English.
// Every text a person may see goes through tr(); the English is in i18n.cpp.
// tests/check_i18n.py makes sure each tr("…") in the code has an entry there.
// Plain C++: used by the components, the user interface and the host tests.
#include <atomic>
#include <cstdint>
#include <string>

namespace mhi {

enum Language : uint8_t { GERMAN = 0, ENGLISH = 1 };

/// Set by the user interface; read by the network task too.
inline std::atomic<uint8_t> language{GERMAN};
inline bool english() { return language.load(std::memory_order_relaxed) == ENGLISH; }

/// `de` in the current language: German as written, else its English entry (or `de`
/// itself when there is none).
const char *tr(const char *de);
inline std::string tr(const std::string &de) { return tr(de.c_str()); }

/// "25.7" in English, "25,7" in German
inline char decimal_point() { return english() ? '.' : ','; }

}  // namespace mhi
