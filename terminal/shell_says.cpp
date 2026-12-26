#include "shell_says.hpp"

#include <zengine/words.hpp>

#include <charconv>
#include <random>
#include <string_view>
#include <utility>
#include <vector>

namespace terminal {

namespace {
std::string of_base64(std::string_view s) {
  std::string out;
  std::uint32_t held = 0;
  int bits = 0;
  for (const char c : s) {
    const int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (v < 0) break;
    held = held << 6 | std::uint32_t(v), bits += 6;
    if (bits >= 8) out += char(held >> (bits -= 8) & 0xff);
  }
  return zen::detail::whole_text(out);
}
} // namespace

void ShellSays::hears(const std::string& mark, const std::string& word, const std::string& before) {
  std::vector<std::string> part;
  for (std::size_t at = 0; at <= mark.size();) {
    const std::size_t end = std::min(mark.find(';', at), mark.size());
    part.push_back(mark.substr(at, end - at)), at = end + 1;
  }
  if (word.empty() || part.size() < 2 || part[0] != word) return;
  if (part[1] == "D" && part.size() >= 5) {
    says = _told = true, ran = part[2] == "1", good = part[3] == "1", code = 0;
    std::from_chars(part[4].data(), part[4].data() + part[4].size(), code);
  } else if (part[1] == "B") {
    says = at_prompt = true, prompts += std::exchange(_told, false);
    prompt = part.size() > 2 ? of_base64(part[2]) : before, in = part.size() > 3 ? of_base64(part[3]) : "";
  } else if (part[1] == "M") more = before;
  else if (part[1] == "S") {
    code = 0;
    const std::string of = part.size() > 2 ? part[2] : "";
    const auto [end, wrong] = std::from_chars(of.data(), of.data() + of.size(), code);
    good = !of.empty() && wrong == std::errc{} && end == of.data() + of.size() && code == 0; // one that cannot be read is none that went well
  }
}

std::string new_word() {
  std::random_device any;
  std::string out;
  for (int i = 0; i < 24; ++i) out += "abcdefghijklmnopqrstuvwxyz0123456789"[any() % 36];
  return out;
}

std::string powershell_says(const std::string& word) {
  // `$?` alone says of a line that could not be read that all is well with it, though nothing of it ran: the history knows better.
  // The person's own prompt finds `$?` and the last code as they were.
  return "$global:__weaveros = @{ was = $function:prompt; id = -1 }; "
         "function global:prompt { $ok = $global:?; $code = $global:LASTEXITCODE; $h = Get-History -Count 1; $id = 0; if ($h) { $id = $h.Id }; "
         "$ran = $id -ne $global:__weaveros.id; $global:__weaveros.id = $id; $e = [char]27; $b = [char]7; "
         "if ($h -and $ran -and \"$($h.ExecutionStatus)\" -eq 'Failed') { $ok = $false }; "
         "$global:LASTEXITCODE = $code; if (-not $ok) { Write-Error 'x' -ErrorAction Ignore }; $t = \"$(& $global:__weaveros.was)\"; $global:LASTEXITCODE = $code; "
         "$to = { param($s) [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes(\"$s\")) }; "
         "$last = ($t -split \"`n\")[-1] -replace \"$e\\[[0-9;?]*[A-Za-z]\", ''; "
         "\"$e]9977;" + word + ";D;$([int]$ran);$([int][bool]$ok);$code$b$t$e]9977;" + word + ";B;$(& $to $last);$(& $to $PWD.ProviderPath)$b\" }";
}

std::string bash_says(const std::string& word) {
  // The marks stand at the end of both of its prompts, so what is before them in the row is the prompt. A tool that writes its prompt
  // anew each time has them put there again.
  // How the line before went is asked at the beginning of the prompt: there bash has put `$?` back, whatever ran since for the prompt's
  // sake. In here it is that of the last thing that did. Until it is said, the line went wrong.
  const auto mark = [&](const char* is) { return "\\[\\e]9977;" + word + ";" + is + "\\a\\]"; };
  return "__weaveros() { export -n PROMPT_COMMAND; "
         "case \"$PS1\" in *" + word + "*) ;; *) PS1='" + mark("S;$?") + "'\"$PS1\"'" + mark("B") + "' ;; esac; "
         "case \"$PS2\" in *" + word + "*) ;; *) PS2=\"$PS2\"'" + mark("M") + "' ;; esac; "
         "printf '\\033]9977;" + word + ";D;1;0;0\\007'; }; __weaveros";
}

} // namespace terminal
