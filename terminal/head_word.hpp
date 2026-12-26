#pragma once

// Words in the row at the top or at the foot of the terminal's window that do something when they are clicked.
//
//     head.add<HeadWord>([this] { return newer_word(); }, [this] { update_word("update", ""); }).faint().font(mono);
//
// They never take the keys. In Zengine whatever hears a click takes part in Tab, and the keys of this window belong to the line, to a
// place or to a program: a word that took part had Tab and Ctrl+Tab end at itself, and Enter press it, with nothing to be seen of that.
// Whoever adds another part there that can be clicked says the same of it; kit/checks/clicks.py goes through all of them.

#include <zengine/ui/components.hpp>

#include <functional>
#include <string>
#include <utility>

namespace terminal {

class HeadWord : public zen::Text {
public:
  HeadWord(std::function<std::string()> words, std::function<void()> act) : Text(std::move(words)) { on_click(std::move(act)); }

protected:
  bool takes_focus() const override { return false; }
};

} // namespace terminal
