#pragma once

// The title of a place, and the few signs at its right end: settings, minimise, maximise, close, as a window has them. They are
// drawn and not written, calm until the mouse is over the title, and each is an entry of the list of actions (actions.hpp), so
// it has a key, and says it.

#include "look.hpp"

#include <zengine/ui/components.hpp>
#include <zengine/ui/layout.hpp>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace terminal {

struct TitleDeed {
  enum class Sign { Settings, Minimise, Maximise, Close };
  Sign sign = Sign::Settings;
  std::function<void()> act;
  std::function<std::string()> says; ///< with its key, once the mouse rests on it
  std::function<bool()> on = {};     ///< it is so already, and the sign leads back
  std::function<bool()> has = {};    ///< there is nothing to it here, and it is not drawn; none: there always is
};
const char* called(TitleDeed::Sign sign); ///< "Minimise"

/// How tall a title is, with the row of letters this tall.
double title_tall(double text_size, double row);
/// The ground of a title: `box` is all of what it stands over. `lit`: the keys are there.
void draw_title(zen::Graphics& g, const zen::Theme& t, const zen::Rectangle& box, double tall, bool lit, bool live, bool alone);

/// The wheel with teeth that stands for settings, wherever it stands: its middle, how large it is, and what it lies on.
void draw_wheel(zen::Graphics& g, zen::Vector2 c, double size, double thick, zen::Color ink, zen::Color ground);

/// The signs, in a row at the right end. They belong to who draws the title, and are laid out over it.
class TitleSigns : public zen::Layout {
public:
  TitleSigns();
  void are(std::vector<TitleDeed> deeds);
  /// Said in each step: the title's box; how much of it words have; whether buttons are wanted, which are plain to see always; and
  /// whether nothing is to be seen of them, as while all places are taken hold of.
  void stand(const zen::Rectangle& title, double words, bool buttons, bool away);
  /// Where they stand now, or nothing when none is to be seen: who takes hold of the title leaves that free.
  zen::Rectangle seen() const;
  double wide() const; ///< of all that have room, seen or not
  /// Each that is to be seen, by its name, with its box: for a check.
  std::vector<std::pair<std::string, zen::Rectangle>> spots() const;

private:
  friend class TitleSign;
  std::vector<class TitleSign*> _all;
  zen::Rectangle _title;
  double each() const; ///< how wide one is
  std::size_t _fit = 0; ///< so many have room, of which the last are the ones that stay
  bool _buttons = false, _away = true, _over = false, _crowded = false;
};

/// What stands in a place and is no page: it wears that place's look too.
class Dressed : public zen::Layout {
public:
  std::function<const Look*()> wears;
  bool grounded = false; ///< nobody else draws what it stands on, where that is its own
  std::function<bool()> pressable = [] { return true; }; ///< whether a click on it does something now

protected:
  bool takes_focus() const override { return false; }
  zen::Cursor cursor(zen::Vector2) const override { return clickable() && pressable() ? zen::Cursor::Hand : zen::Cursor::Arrow; }
  void draw(zen::Graphics& g) override;
  void draw_over(zen::Graphics& g) override;
  void refresh() override; ///< its words get their colours here

private:
  std::optional<Wearing> _worn;
};

/// The title of the place where one types. That place cannot be moved or closed, but it is a place as the others are.
class YouTitle : public Dressed {
public:
  YouTitle();
  void show(const std::string& at, const std::string& name);
  TitleSigns& signs() { return *_signs; }
  bool lit = false, buttons = false, away = false;
  bool tab = false; ///< a program stands under it, which has a ground of its own

protected:
  void draw(zen::Graphics& g) override;
  void update(double dt) override;

private:
  std::string _is;
  zen::Layout* _words = nullptr;
  TitleSigns* _signs = nullptr;
};

} // namespace terminal
