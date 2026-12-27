#pragma once

// What `open garden` has laid out: the text that an application is made of, as a file that somebody writes in, at the maker's table or
// in any editor. The files are looked at by a thread of their own, so that nobody waits for a disk, and what was written is there for
// the terminal, whole and once. Who may change the text of an application, and what becomes of that, is the session's to say.
//
//     <folder>/garden/garden.txt         the text, to be written in
//                     garden.before      as it was when it was opened, for `open garden back`
//                     garden.from        what it was made out of, and garden.handed, its name and version: both for the maker's table

#include <condition_variable>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace terminal {

class Opened {
public:
  /// `news`: from the thread, when there is something in `written`. What was laid out before this one began is looked at from now on.
  Opened(std::filesystem::path folder, std::function<void()> news);
  ~Opened();
  Opened(const Opened&) = delete;
  Opened& operator=(const Opened&) = delete;

  struct Text {
    std::string name, version, text, made_out_of;
    bool own = false;     ///< the version is one of whoever sits here
    bool changed = false; ///< it runs by another text than its files have
  };
  /// The file, or nothing and why. Of one that is changed already, the text to go back to stays the one from before the first change.
  std::filesystem::path lay(const Text& what, std::string* why);
  /// This text stands in its file, and was written by nobody: it goes to nobody from here.
  bool put(const std::string& name, const std::string& text);
  /// What somebody wrote since this was last asked, by the application's name: each file as it stands now.
  std::vector<std::pair<std::string, std::string>> written();
  std::optional<std::string> before(const std::string& name) const;
  void settled(const std::string& name); ///< it is kept, or as it was: what stands there now is the text to go back to
  std::filesystem::path folder_of(const std::string& name) const { return _folder / name; }

private:
  struct File {
    std::string text;  ///< as it was last read or written here
    std::string signs; ///< its time and its size
    std::string seen;  ///< the same, when they were last another: read once they stand still
  };
  static std::string signs_of(const std::filesystem::path& file);
  std::filesystem::path file_of(const std::string& name) const { return _folder / name / (name + ".txt"); }
  void look();
  std::filesystem::path _folder;
  std::function<void()> _news;
  mutable std::mutex _m;
  std::condition_variable_any _over;
  std::map<std::string, File> _files;
  std::map<std::string, std::string> _written;
  std::jthread _thread; ///< last: it ends before what it looks at goes
};

} // namespace terminal
