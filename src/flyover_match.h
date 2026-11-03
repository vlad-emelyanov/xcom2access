#pragma once

#include <string>

// The narrator's rule for "the game already said this". STL-only so tests/ can compile it standalone.
namespace Narrator {

/// The text without its trailing spaces, '.' and '!'. "Osei: Overwatch" off a flyover and
/// "Osei: Overwatch." built from the state differ only there.
std::string WithoutTrailingPunctuation(const std::string& text);

/// True when `flyover` says `key` (already stripped by WithoutTrailingPunctuation), either word for
/// word or as exactly "<caption> <key>". A caption is ONE word with no lowercase letter, which is how
/// the game draws a banner title ("KIA X was killed!"); it is read by shape, never matched against
/// an English word, so a localized title works. Any other prefix is not a caption: "Osei: Overwatch"
/// does not cover the state line "Overwatch". Lowercase is judged for ASCII and Cyrillic.
bool FlyoverCovers(const std::string& flyover, const std::string& key);

} // namespace Narrator
