// @NAME@: a list of names, each with a number that goes up and down. A beginning, and whole as it is: change what you like,
// build it again, and the window changes while it is open.

#include <zengine.hpp>
using namespace zen;

struct Row { // one line of the list
  std::string name;
  int count = 0;
  ZEN_KEEP(name, count);
};

class @CLASS@ : public GameState {
public:
  std::vector<Row> rows;
  std::string typed;     // what stands in the text box
  ZEN_KEEP(rows, typed); // what goes on through new code and a restart. What is not named here begins anew

  static Window window() { return {.title = "@NAME@", .width = 460, .height = 540}; }

  @CLASS@() {
    root.padding(24).spacing(16);
    root.add<Text>("{} in all", [this] { return total(); }).text_size(30); // a function is asked again for every picture

    // A row for each in the list. `i` is a place in it, and what is there is looked up each time: it may have moved up.
    auto& list = root.add<ScrollView>().width(fill()).height(fill());
    list.add<Repeat>([this] { return int(rows.size()); }, [this](Layout& row, int i) {
      row.horizontal().spacing(10).align(Align::Center).width(fill());
      row.add<Text>([this, i] { return rows[i].name; }).width(fill());
      row.add<Button>("-").on_click([this, i] { --rows[i].count; });
      row.add<Text>([this, i] { return std::to_string(rows[i].count); }).text_size(24).text_align(Align::Center).width(48);
      row.add<Button>("+").on_click([this, i] { ++rows[i].count; });
      row.add<Button>("x").quiet().tooltip("Take out").on_click([this, i] { rows.erase(rows.begin() + i); });
    }).spacing(8).width(fill());

    auto& below = root.add<Layout>().horizontal().spacing(10).width(fill());
    below.add<TextBox>(&typed).hint("A name").at_most(24).width(fill()).on_enter([this] { add(); });
    below.add<Button>("Add").primary().enabled_when([this] { return !typed.empty(); }).on_click([this] { add(); });
    root.add<Button>("All to 0").quiet().enabled_when([this] { return !rows.empty(); }).on_click([this] {
      for (Row& each : rows) each.count = 0;
    });
  }

private:
  int total() const {
    int sum = 0;
    for (const Row& each : rows) sum += each.count;
    return sum;
  }
  void add() {
    if (typed.empty()) return;
    rows.push_back({typed}), typed.clear();
    play(Tone{.from = 660, .seconds = 0.08, .volume = 0.2});
  }
};

ZEN_GAME(@CLASS@)
