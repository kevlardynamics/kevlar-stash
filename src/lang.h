// KEVLAR's own words in the player's language. They are written in French in the code; here they become English or Spanish just before
// they are shown. Names of things come from the game, in the language of the game, and are left alone.
#pragma once
#include <string>

namespace kv::lang {
enum Lang { Fr, En, Es, Langs };
void use(Lang l);
Lang now();
const char* name(Lang l);                    // "English"
const char* code(Lang l);                    // "en", as in kevlar.ini
bool from(const std::string& code, Lang* l); // "auto" and what is not known: false
std::string tr(const std::string& french);   // what has no translation comes back as it is
std::string key(const std::string& french);  // the name of a key: "Haut" is an arrow there, and a piece of clothing elsewhere
bool knows(const std::string& french);       // for the tests
}  // namespace kv::lang
