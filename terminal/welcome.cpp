#include "welcome.hpp"
#include "line_words.hpp"
#include "terminal.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace terminal {

using namespace zen;

namespace {
/// From 0 to 1, a little past it and back, as a thing that is put down does.
double landing(double t) {
  if (t >= 1) return 1;
  const double u = t - 1;
  return 1 + 2.2 * u * u * u + 1.2 * u * u;
}
} // namespace

Welcome::Welcome() {
  see_through = runs_below = true;
  window_ways.frameless = window_ways.on_top = Panel::lies_over(); // as the terminal's under it
  // Its letters are as large as the terminal's already; and no larger than what fits, however large the person has them.
  const double k = std::min(drawn_larger(), std::max(0.8, std::min(width() / 880, height() / 270)));
  theme.text_size = 16 * k;
  auto& card = root.add<Layout>().panel().padding({30 * k, 22 * k}).spacing(10 * k).width(820 * k).pin(Spot::Middle).nudge([this] {
    return Vector2{0, -(height() * 0.5 + 200) * (1 - landing(_shown_for / 0.5))};
  });
  _card = &card;
  card.name("card");
  card.add<Text>([this] { return _step == Step::Sure ? "Is this right?" : _step == Step::Newer ? "One more, and that is all" : _step == Step::ProseTo ? "And then" : "Welcome to WeaverOS"; }).color(theme.accent).text_size(15 * k);
  card.add<Text>([this] { return question(); }).text_size(27 * k).color(theme.text).name("question");
  card.add<Text>([this] { return about(); }).faint().width(fill()).name("about");
  auto& box = card.add<Layout>().width(fill()).padding({12 * k, 9 * k}).background(theme.ground).shown_when([this] { return _step != Step::Sure; });
  box.border([this] { return ready() ? theme.accent : theme.line; }, 2);
  _line = &box.add<LineEditor>(&_text);
  _line->on_enter = [this] { enter(); };
  _called = called_here();
  if (is_reserved(small(_called)) || !good_name(_called)) _called.clear();
  card.add<Text>([this] { return !ready() ? std::string("one moment") : !wrong().empty() ? wrong() : what_enter_does(); })
      .color([this] { return !ready() ? theme.faint : wrong().empty() ? theme.text : theme.danger; })
      .width(fill())
      .name("answer");
}

void Welcome::ask(Step step) {
  _step = step, _shown_for = 0;
  if (const Terminal* t = below<Terminal>()) _up = t->session_is_up();
  _line->set("");
  root.find("card")->focus(); // the line has the keyboard once the card is ready
}

std::string Welcome::question() const {
  if (_step == Step::Name) return "What is your name?";
  if (_step == Step::ProseTo) return "Which agent do you want to talk to?";
  if (_step == Step::Newer) return "Shall I tell you when there is a newer WeaverOS?";
  return "You are " + _name + (_prose_to.empty() ? ", and talk to nobody yet." : ", and you talk to " + _prose_to + ".");
}
std::string Welcome::about() const {
  const Terminal* t = below<Terminal>();
  if (_step == Step::Name) return "You are called by it here. Letters, digits, - and _, and you can change it later.";
  if (_step == Step::ProseTo) {
    std::string in;
    for (const std::string& a : t ? t->agents() : std::vector<std::string>{})
      if (a != _name) in += (in.empty() ? "" : ", ") + a;
    return "When you type a sentence and not a command, this agent gets it. " +
           (in.empty() ? std::string("None is let in yet: the one you name will be. Or just press Enter, and choose later.") : "Let in already: " + in + ". Or just press Enter, and choose later.");
  }
  if (_step == Step::Newer) return "I ask GitHub then, at most four times a day, and say so beside your name. It hears the address of your network, and nothing else of you. Nothing is put in until you say so: `update` shows what is new.";
  return std::string(_up ? "" : "No session is running yet, so one is started now. ") + "`call-me <name>` and `prose-to <name>` change them later.";
}
std::string Welcome::wrong() const {
  const std::string said = trimmed(_text);
  if (_step == Step::Sure || (said.empty() && _step != Step::Name)) return {};
  if (_step == Step::Newer) return small(said) == "yes" || small(said) == "y" || small(said) == "no" || small(said) == "n" ? "" : "Yes or no? Enter alone is yes.";
  if (said.empty()) return _called.empty() ? " " : "";
  if (is_reserved(small(said))) return "'" + said + "' is a command. Commands work after these questions; here it would be " + (_step == Step::Name ? "your name." : "an agent's name.");
  if (!good_name(said)) return "A name is letters, digits, - and _, with no spaces.";
  if (_step == Step::ProseTo && small(said) == small(_name)) return "That is you. You would be writing to yourself.";
  return {};
}
std::string Welcome::what_enter_does() const {
  const std::string said = trimmed(_text);
  if (_step == Step::Name) return said.empty() ? "Enter: you are " + _called + ", as this PC calls you. Or type another." : "Enter: you are " + said;
  if (_step == Step::ProseTo) return said.empty() ? "Enter: nobody yet" : "Enter: your sentences go to " + said;
  if (_step == Step::Newer) return small(said).starts_with('n') ? "Enter: no. `update` looks whenever you type it" : "Enter: yes        or type `no`";
  return "Enter: yes        Backspace: ask me again";
}

void Welcome::enter() {
  Terminal* t = below<Terminal>();
  if (!t || !ready() || !t->enter_counts() || !wrong().empty()) return;
  const std::string said = trimmed(_text);
  if (_step == Step::Name) {
    _name = said.empty() ? _called : said;
    if (_agents) return ask(Step::ProseTo);
  }
  if (_step == Step::ProseTo) _prose_to = said;
  if (_step == Step::Newer) _tell = !small(said).starts_with('n');
  else if (_step != Step::Sure && t->may_ask_about_newer()) return ask(Step::Newer);
  if (_step != Step::Sure && _agents) return ask(Step::Sure);
  t->welcomed(_name, _prose_to, _tell);
  pop();
}

void Welcome::update(double dt) {
  Terminal* t = below<Terminal>();
  // Brought up again, it asks for the same moment again.
  if (t && t->times_up() != _came_up) _came_up = t->times_up(), _shown_for = std::min(_shown_for, 0.5);
  const bool was = ready();
  if (t && _step == Step::Name && _shown_for == 0) {
    const auto in = t->agents();
    _agents = !in.empty();
    if (std::ranges::any_of(in, [this](const std::string& each) { return small(each) == small(_called); })) _called.clear();
  }
  _shown_for += dt;
  if (ready() && (!was || !_line->focused()) && _step != Step::Sure) _line->focus();
  if (input.pressed(Key::Escape) || (t && t->to_hide())) window_ways.hide = true;
  if (_step == Step::Sure && ready()) {
    if (input.pressed(Key::Enter) || input.pressed(Key::PadEnter)) return enter();
    if (input.pressed(Key::Backspace)) ask(Step::Name);
  }
  if (t) t->card = question() + " | " + about() + " | " + root.find("answer")->words() + (ready() ? "" : " (waits)");
}

void Welcome::draw(Graphics& g) {
  const double in = std::clamp(_shown_for / 0.35, 0.0, 1.0);
  g.fill_rectangle({0, 0, width(), height()}, colors::black.faded((_step == Step::Name ? in : 1) * 0.6));
  // Two slow beats of light around it, and then a quiet edge.
  const Rectangle box = _card->box();
  const double beat = _shown_for < 0.4 ? 0 : std::max(0.0, std::sin((_shown_for - 0.4) * 5.2)) * std::exp(-(_shown_for - 0.4) * 0.9);
  const double glow = std::clamp(0.18 + beat, 0.0, 1.0);
  g.fill_shadow(box.grown(10 + 16 * beat), theme.accent.faded(glow * 0.8), 34, 14);
  g.draw_rectangle(box.grown(2), theme.accent.faded(0.35 + 0.65 * glow), 2, theme.rounded + 2);
  // The moment it takes no keys, as a line that fills.
  if (!ready()) g.fill_rectangle({box.x, box.bottom() + 6, box.width * std::clamp(_shown_for / 1.1, 0.0, 1.0), 3}, theme.accent, 1.5);
}

} // namespace terminal
