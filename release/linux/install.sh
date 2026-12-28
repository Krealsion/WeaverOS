#!/bin/sh
# WeaverOS for Linux: puts it on this computer, or takes it away again. It says all that it would do, with the very lines,
# and does nothing before you say yes.
#
#   sh install.sh               say what would be done, ask, do it
#   sh install.sh --for-me      for you alone, without an administrator, also where there is a package for all
#   sh install.sh --dry-run     say it, and do nothing
#   sh install.sh --yes         for a script: say it, and do it without asking
#   sh install.sh --remove      take away what this put there. What you made with it stays
#   sh install.sh --from <folder or address>   where weaveros_..._amd64.deb and weaveros-...-linux-x64.tar.gz are
#
# It looks beside itself for these two, and else where WeaverOS gives them out.
# It ends with 0 when it is done, 1 when something went wrong, 2 when it did nothing, as it was told to or could not ask.
set -u

version="@VERSION@"
given_out="https://github.com/Krealsion/WeaverOS/releases/download/v$version"
glibc_wanted=@GLIBC@ libstdcxx_wanted=@GLIBCXX@ # as pack.py read them from the programs

folder="$HOME/.local/opt/weaveros"
command="$HOME/.local/bin/weaveros"
share="${XDG_DATA_HOME:-$HOME/.local/share}"
entry="$share/applications/weaveros.desktop"
icon="$share/icons/hicolor/256x256/apps/weaveros.png"
kept="${WEAVEROS_DATA:-$HOME/.weaveros}"
deb="weaveros_${version}_amd64.deb"
tgz="weaveros-$version-linux-x64.tar.gz"

for_me=no yes=no dry=no remove=no from="" as_package=no
while [ $# -gt 0 ]; do
  case "$1" in
    --for-me) for_me=yes ;;
    --yes|-y) yes=yes ;;
    --dry-run) dry=yes ;;
    --remove) remove=yes ;;
    --from) shift; from="${1:-}" ;;
    -h|--help) sed -n '2,/^set -u/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
    *) echo "install.sh does not know '$1'. \`sh install.sh --help\` says what it knows." >&2; exit 2 ;;
  esac
  shift
done

say() { printf '%s\n' "$*"; }
stop() { printf '\n%s\n' "$*" >&2; exit 1; }
# What speaks against it here. Nobody is turned away for it: it is said before the question, and whoever is asked decides.
risks=""
risk() { risks="$risks$(printf '%s' "$*" | fold -s -w 78 | sed 's/^/  /')
"; }
have() { command -v "$1" >/dev/null 2>&1; }
size_of() { du -shL "$1" 2>/dev/null | cut -f1 | sed 's/K$/ KB/; s/M$/ MB/; s/G$/ GB/'; }
short() { case "$1" in "$HOME"/*) printf '~%s' "${1#"$HOME"}" ;; *) printf '%s' "$1" ;; esac; }

# What is typed, also when this script itself comes in by a pipe. No answer is a no.
ask() {
  answer=q
  if [ -t 0 ]; then printf '%s' "$1"; read -r answer || answer=q
  elif (: </dev/tty) 2>/dev/null; then printf '%s' "$1"; read -r answer </dev/tty || answer=q
  else say "Nobody is here to ask, so nothing was done. \`--yes\` does it without asking."; exit 2
  fi
}

# The rows of what would be done: a number, a sentence, and the line. $rows has the numbers that were not left out.
count=0 rows=""
row() { # what, the line, the function that does it
  count=$((count + 1)); rows="$rows $count"
  eval "what_$count=\$1 line_$count=\$2 does_$count=\$3"
}
show_rows() {
  n=1
  while [ $n -le $count ]; do
    eval "w=\$what_$n l=\$line_$n"
    case " $rows " in
      *" $n "*) printf '%s' "$w" | fold -s -w 76 | sed "1s/^/  $n. /; 1!s/^/     /"; echo; [ -z "$l" ] || printf '%s\n' "$l" | sed 's/^/       /' ;;
      *) printf '(left out) %s' "$w" | fold -s -w 72 | sed "1s/^/  $n. /; 1s/\$/.../; 1q"; echo ;;
    esac
    n=$((n + 1))
  done
}
# Goes through the rows once the person said so. The first that goes wrong ends it, and what was done is said.
go() {
  [ $dry = no ] || { say ""; say "That was only to show it: nothing was done."; exit 2; }
  while [ $yes = no ]; do
    say ""
    if [ $count -gt 1 ]; then ask "Enter: do that    1 to $count: leave that one out, or take it back in    n: do nothing > "; else ask "Enter: do that    n: do nothing > "; fi
    case "$answer" in
      ""|y|Y|yes|Yes) break ;;
      [1-9]) if [ "$answer" -le $count ]; then
          case " $rows " in
            *" $answer "*) rows=" $(printf '%s' " $rows " | sed "s/ $answer / /g") " ;;
            *) rows="$rows $answer" ;;
          esac
          [ $as_package = no ] || eval "line_$package_row=\$(package_line)"
          say ""; show_rows
        else say "There is no $answer."; fi ;;
      n|N|no|No|q|Q) say "Nothing was done."; exit 2 ;;
      *) say "That is none of these, so nothing was done yet." ;;
    esac
  done
  say ""
  n=1
  while [ $n -le $count ]; do
    case " $rows " in
      *" $n "*) eval "f=\$does_$n"; "$f" || stop "Step $n did not go. What came before it is done; run this again when you like, it begins anew." ;;
    esac
    n=$((n + 1))
  done
}

# ---- this computer ----

called=$(. /etc/os-release 2>/dev/null && printf '%s' "${PRETTY_NAME:-Linux}") || called=Linux
[ "$(uname -s)" = Linux ] || stop "This is for Linux, and here is $(uname -s)."
mine=yes
[ "$(uname -m)" = x86_64 ] || { mine=no; risk "These programs are built for 64-bit processors of Intel and AMD, and this one is $(uname -m). They open here only where something plays such a processor, as box64 or QEMU does. To build it from its source is the better way: docs/linux.md."; }
in_wsl=no; case "$(uname -r)" in *[Mm]icrosoft*) in_wsl=yes ;; esac

me=$(id -u)
as_root=""
if [ "$me" != 0 ]; then
  if have sudo; then as_root="sudo "; fi
fi
may_be_root() { [ "$me" = 0 ] || { [ -n "$as_root" ] && id -nG | tr ' ' '\n' | grep -qxE 'sudo|wheel|admin|root'; }; }
as_administrator() { if [ "$me" = 0 ]; then "$@"; else sudo "$@"; fi; }

# ---- taking it away ----

session_runs() { [ -f "$kept/session/door.json" ] && for p in /proc/[0-9]*/exe; do case "$(readlink "$p" 2>/dev/null)" in "$kept"/session/program/living-session*) return 0 ;; esac; done; return 1; }

if [ $remove = yes ]; then
  here=no
  [ -d "$folder" ] && here=yes
  if [ $here = no ] && have dpkg && dpkg -s weaveros >/dev/null 2>&1; then
    say "WeaverOS came to this computer as a package. This line takes it away:"
    say "  ${as_root}apt-get remove weaveros"
    say "What you made with it stays in $(short "$kept")."
    exit 2
  fi
  [ $here = yes ] || { say "There is no WeaverOS in $(short "$folder"), so there is nothing to take away."; exit 2; }
  end_session() {
    name=$(sed -n 's/.*"name": *"\([^"]*\)".*/\1/p' "$kept/terminal/settings.json" 2>/dev/null | head -n 1)
    "$folder/weaveros" --chore stop --home "$kept/session" --as "$name"
  }
  take_away() {
    [ "$(readlink "$command" 2>/dev/null)" = "$folder/weaveros" ] && rm -f "$command"
    rm -f "$entry" "$icon"
    rm -rf "$folder" && say "It is gone."
  }
  say "Taking WeaverOS away from this computer, for you:"
  say ""
  if session_runs; then row "Ends the session that runs. It puts down what it keeps first." "$(short "$folder")/weaveros --chore stop" end_session; fi
  row "Deletes the program ($(size_of "$folder")), its command and its place in the menu." "rm -r $(short "$folder") $(short "$command") $(short "$entry") $(short "$icon")" take_away
  show_rows
  if [ -d "$kept" ]; then say ""; say "What you made stays: $(size_of "$kept") in $(short "$kept"). To delete that too, afterwards: rm -r $(short "$kept")"; fi
  go
  exit 0
fi

# ---- can it run here ----

glibc=$(getconf GNU_LIBC_VERSION 2>/dev/null | sed 's/glibc //')
[ -n "$glibc" ] || { mine=no; risk "These programs are built for a Linux with glibc, and $called has another C library. They will most likely not open. To build WeaverOS from its source is the better way: docs/linux.md."; }
older() { [ "$(printf '%s\n%s\n' "$1" "$2" | sort -V | head -n 1)" != "$2" ]; }
if [ -n "$glibc" ] && older "$glibc" $glibc_wanted; then
  mine=no; risk "$called has glibc $glibc, and these programs ask for $glibc_wanted or newer. They will most likely not open. Ubuntu has it from 24.04 on, Debian from 13, Fedora from 39; or build WeaverOS here from its source: docs/linux.md."
fi

libraries=$( (ldconfig -p || /sbin/ldconfig -p || /usr/sbin/ldconfig -p) 2>/dev/null | grep 'x86-64' | sed 's/^[[:space:]]*\([^ ]*\) .* => \(.*\)$/\1 \2/')
is_there() { printf '%s\n' "$libraries" | grep -q "^$1 "; }
cxx=$(printf '%s\n' "$libraries" | sed -n 's/^libstdc++\.so\.6 //p' | head -n 1)
if [ -n "$cxx" ] && ! grep -q "GLIBCXX_$libstdcxx_wanted" "$cxx" 2>/dev/null; then
  mine=no; risk "The C++ library of $called is older than that of GCC 13, which these programs ask for. They will most likely not open. A newer one from your system's own packages mends it."
fi

# What it needs of the system, for its windows and to fetch by, and what they are better with: the library, and what brings it by apt, dnf, zypper and
# pacman. SDL, which opens the windows, looks for them itself as it starts, so nothing else would say that one is not there.
needed="" better="" missing=""
brings() { # apt's, dnf's, zypper's, pacman's
  if have apt-get; then printf '%s' "$1"; elif have dnf; then printf '%s' "$2"; elif have zypper; then printf '%s' "$3"; elif have pacman; then printf '%s' "$4"; fi
}
needs() { library=$1; shift; is_there "$library" || { missing="$missing $library"; needed="$needed $(brings "$@")"; }; }
better_with() { library=$1; shift; is_there "$library" || better="$better $(brings "$@")"; }
needs libstdc++.so.6 libstdc++6 libstdc++ libstdc++6 gcc-libs
needs libwayland-client.so.0 libwayland-client0 libwayland-client libwayland-client0 wayland
needs libwayland-cursor.so.0 libwayland-cursor0 libwayland-cursor libwayland-cursor0 wayland
needs libwayland-egl.so.1 libwayland-egl1 libwayland-egl libwayland-egl1 wayland
needs libxkbcommon.so.0 libxkbcommon0 libxkbcommon libxkbcommon0 libxkbcommon
needs libX11.so.6 libx11-6 libX11 libX11-6 libx11
needs libXext.so.6 libxext6 libXext libXext6 libxext
needs libXcursor.so.1 libxcursor1 libXcursor libXcursor1 libxcursor
needs libXi.so.6 libxi6 libXi libXi6 libxi
needs libXfixes.so.3 libxfixes3 libXfixes libXfixes3 libxfixes
needs libXrandr.so.2 libxrandr2 libXrandr libXrandr2 libxrandr
# What `get` fetches an application with, and whom it believes that it speaks with the right one.
is_there libcurl-gnutls.so.4 || needs libcurl.so.4 libcurl4 libcurl libcurl4 curl
if [ ! -e /etc/pki/tls/certs/ca-bundle.crt ] && [ -z "$(ls -A /etc/ssl/certs 2>/dev/null)" ]; then missing="$missing certificates" needed="$needed ca-certificates"; fi
# Letters that are all as wide, which its rows and columns want. Those that Zengine knows by name (machine_fonts.cpp).
mono=$(find /usr/share/fonts /usr/local/share/fonts "$share/fonts" "$HOME/.fonts" -name 'DejaVuSansMono*' -o -name 'LiberationMono*' -o -name 'NotoSansMono*' -o -name 'UbuntuSansMono*' \
  -o -name 'UbuntuMono*' -o -name 'AdwaitaMono*' -o -name 'SourceCodePro*' -o -name 'CascadiaMono*' 2>/dev/null | head -n 1)
[ -n "$mono" ] || { missing="$missing monospace-letters"; needed="$needed $(brings fonts-dejavu-mono dejavu-sans-mono-fonts dejavu-fonts ttf-dejavu)"; }
better_with libEGL.so.1 "libegl1 libgl1-mesa-dri" "libglvnd-egl mesa-libEGL mesa-dri-drivers" "libEGL1 Mesa-dri" "libglvnd mesa"
better_with libdecor-0.so.0 libdecor-0-plugin-1-gtk libdecor "libdecor-0-0 libdecor-0-plugin-gtk" libdecor

once() { # each of these words, and none a second time. A bare Fedora has no awk
  out=""
  for each in $1; do case " $out " in *" $each "*) ;; *) out="${out:+$out }$each" ;; esac; done
  printf '%s' "$out"
}
# The line that gets these, by the system's own packages, and nothing that these would only like to have beside them.
get_line() { brings "apt-get install -y --no-install-recommends $1" "dnf install -y --setopt=install_weak_deps=False $1" "zypper --non-interactive install --no-recommends $1" "pacman -S --needed --noconfirm $1"; }
needed=$(once "$needed") better=$(once "$better")
[ "$(uname -m)" = x86_64 ] || needed="" better="" missing="" # what this system has is for another processor

# ---- where the files are ----

here=""
case "$0" in */*|install.sh) here=$(cd "$(dirname "$0")" 2>/dev/null && pwd) ;; esac
where="" far=no
if [ -n "$from" ]; then
  case "$from" in http://*|https://*) where="${from%/}" far=yes ;; *) where=$(cd "$from" 2>/dev/null && pwd) || stop "There is no folder $from." ;; esac
elif [ -n "$here" ] && { [ -f "$here/$deb" ] || [ -f "$here/$tgz" ]; }; then where=$here
else where=$given_out far=yes
fi

# A package that does not fit is refused by apt, whatever one would like. For oneself alone it can be tried.
if [ $for_me = no ] && [ $mine = yes ] && have apt-get && have dpkg && may_be_root; then as_package=yes; fi
if [ $far = no ]; then
  if [ $as_package = yes ] && [ ! -f "$where/$deb" ]; then as_package=no; fi
  if [ $as_package = no ] && [ ! -f "$where/$tgz" ]; then
    [ -f "$where/$deb" ] && stop "In $where there is $deb alone, and for that an administrator is needed. $tgz is for you alone, and belongs beside it."
    stop "There is neither $deb nor $tgz in $where."
  fi
fi
if [ $as_package = yes ]; then file=$deb; else file=$tgz; fi

work=""
clean() { [ -z "$work" ] || rm -rf "$work"; }
trap clean EXIT
trap 'exit 1' HUP INT TERM

if have curl; then fetch="curl -fL --progress-bar -o"; quiet="curl -fsSL -o"
elif have wget; then fetch="wget -q --show-progress -O"; quiet="wget -q -O"
else fetch="" quiet=""; fi
if [ $far = yes ] && [ -z "$fetch" ]; then
  stop "Neither curl nor wget is here to fetch $file with. Get it from $where by your browser, put it beside this script, and run this again."
fi

get_file() {
  work=$(mktemp -d) || return 1
  $fetch "$work/$file" "$where/$file" || { say "$where does not give out $file. Is there a network?"; return 1; }
  $quiet "$work/SHA256SUMS" "$where/SHA256SUMS" || { say "$where does not say what its files' checksums are, so this one is not taken."; return 1; }
  (cd "$work" && grep " [ *]\{0,1\}$file\$" SHA256SUMS | sha256sum -c - >/dev/null 2>&1) || { say "$file is not the one that $where/SHA256SUMS names: it came broken, or it is another one. It is not taken."; return 1; }
  got=$work
}
got=$where
# Beside it, SHA256SUMS counts too, when it is there: a file that was copied in half is found here and not later.
whole() { [ $far = yes ] || [ ! -f "$got/SHA256SUMS" ] || (cd "$got" && grep " [ *]\{0,1\}$file\$" SHA256SUMS | sha256sum -c - >/dev/null 2>&1) || { say "$file is not the one that SHA256SUMS beside it names. Copy both once more."; return 1; }; }

# ---- what each step does ----

by_apt() {
  whole || return 1
  refresh
  as_administrator apt-get install -y $(only_needed) "$got/$file"
}
what_is_needed() { ! have apt-get || refresh; as_administrator $(get_line "$needed"); }
what_is_better() {
  case " $rows " in *" $needed_row "*) ;; *) ! have apt-get || refresh ;; esac
  as_administrator $(get_line "$better") || say "(That did not go. WeaverOS runs without it.)"
}
# What apt knows of may be months old, and then what it wants to fetch is there no more. Without a network it goes on with what it has.
refresh() { as_administrator apt-get update -q || say "(apt could not look for what is new, and goes on with what it knows)"; }
unpack() {
  whole || return 1
  new="$folder.new-$$"
  rm -rf "$new"; mkdir -p "$new" || return 1
  tar -xzf "$got/$file" -C "$new" --strip-components=1 || { rm -rf "$new"; say "It could not be unpacked. Is there room in $(short "$folder")?"; return 1; }
  [ -x "$new/weaveros" ] || { rm -rf "$new"; say "$file has no WeaverOS in it."; return 1; }
  cp "$0" "$new/install.sh" 2>/dev/null || true
  # The older one goes only when the newer is there whole. What runs of it goes on, as Linux keeps its files until it ends.
  if [ -d "$folder" ]; then mv "$folder" "$folder.old-$$" || return 1; fi
  mv "$new" "$folder" || { [ ! -d "$folder.old-$$" ] || mv "$folder.old-$$" "$folder"; return 1; }
  rm -rf "$folder.old-$$"
}
name_it() { mkdir -p "$(dirname "$command")" && ln -sfn "$folder/weaveros" "$command"; }
into_menu() {
  mkdir -p "$(dirname "$entry")" "$(dirname "$icon")" && cp "$folder/share/weaveros.png" "$icon" &&
    sed "s|^Exec=.*|Exec=\"$folder/weaveros\"|; s|^Icon=.*|Icon=$icon|" "$folder/share/weaveros.desktop" > "$entry"
}

# ---- what would be done ----

older_one=no other=""
is_package() { have dpkg && dpkg -s weaveros 2>/dev/null | grep -q '^Status: .* installed'; }
if [ $as_package = yes ]; then
  if is_package; then older_one=yes; fi
  if [ -x "$folder/weaveros" ]; then other="One for you alone is in $(short "$folder") already. It stays, and your shells may open that one: sh $(short "$folder")/install.sh --remove takes it away."; fi
else
  if [ -x "$folder/weaveros" ]; then older_one=yes; fi
  if is_package; then other="One for everybody is here already, as a package. It stays as it is: ${as_root}apt-get remove weaveros takes it away."; fi
fi
say "WeaverOS $version, on $called"
say ""
if [ $older_one = yes ]; then say "It is here already, and this one takes its place. What you made with it stays as it is."; say ""; fi
if [ -n "$other" ]; then say "$other"; say ""; fi
if [ -n "$risks" ]; then say "What speaks against it here:"; say ""; printf '%s' "$risks"; say ""; say "You can try it all the same. It goes into your own folder, and one line takes it out again."; say ""; fi
say "This would be done:"
say ""
[ $far = no ] || row "Fetches $file (about @MEGABYTES@ MB), and holds it against its checksum." "from $where" get_file
needed_row=0 better_row=0
only_needed() { case " $rows " in *" $better_row "*) ;; *) [ $better_row = 0 ] || printf '%s' --no-install-recommends ;; esac; }
update_line="" ; ! have apt-get || update_line="${as_root}apt-get update
"
if [ $as_package = yes ]; then
  size=""; [ $far = yes ] || size=", $(size_of "$where/$file")"
  package_line() { o=$(only_needed); printf '%s' "$update_line${as_root}apt-get install -y ${o:+$o }$([ $far = yes ] || short "$where/")$file"; }
  row "Installs WeaverOS as a package, for everybody on this computer$size. That is an administrator's to do, so it may ask for your password. apt gets what it needs with it, from your system's own packages." \
    "$(package_line)" by_apt
  package_row=$count
  if [ -n "$better" ] || ! have python3; then
    row "With it comes what it also runs without: drawing by the graphics card, a bar on its windows on GNOME, Python for the tools of agents, a word beside the clock. That is about 100 MB on a Linux without a desktop, and little on others." "" true
    better_row=$count
  fi
else
  if [ -n "$needed" ]; then
    if may_be_root; then
      row "Gets what it needs and is not here, from your system's own packages: a few MB. An administrator does that, so it may ask for your password." "$update_line$as_root$(get_line "$needed")" what_is_needed
      needed_row=$count
    else
      say "  First: what it needs is not all here, and to get that takes an administrator. Without it no window of WeaverOS may open."
      say "  Missing:$missing"
      say "  This line gets it, said by an administrator:  $(get_line "$needed")"
      say ""
    fi
  elif [ -n "$missing" ]; then
    say "  First: what it needs is not all here, and this does not know how your system gets it. Missing:$missing"
    say ""
  fi
  if [ -n "$better" ] && may_be_root; then
    row "Gets what they are better with: drawing by the graphics card, and a bar on them on GNOME. That is about 100 MB on a Linux without a desktop, and little on others. It runs without." "$as_root$(get_line "$better")" what_is_better
    better_row=$count
  fi
  row "Puts WeaverOS into $(short "$folder"), for you alone: @UNPACKED@ MB." "tar -xzf $file -C $(short "$folder")" unpack
  row "Makes \`weaveros\` a command: $(short "$command")." "ln -s $(short "$folder")/weaveros $(short "$command")" name_it
  row "Puts it into the menu of your desktop." "$(short "$entry")" into_menu
fi
show_rows
say ""
if [ $as_package = yes ]; then
  say "To undo it: ${as_root}apt-get remove weaveros. What you make with it is in $(short "$kept"), and stays."
else
  say "To undo it: sh $(short "$folder")/install.sh --remove. What you make with it is in $(short "$kept"), and stays."
fi
[ $as_package = no ] || say "For you alone, without an administrator: sh install.sh --for-me"
go

# ---- and what now ----

say ""
if [ -n "$risks" ] && ! wrong=$("$folder/weaveros" --help 2>&1 >/dev/null); then
  say "WeaverOS $version is here, and does not open on this system, as was to be expected:"
  printf '%s\n' "$wrong" | head -n 3 | sed 's/^/  /'
  say "To take it away: sh $(short "$folder")/install.sh --remove. To build it from its source: docs/linux.md."
  exit 1
fi
say "WeaverOS $version is here."
open=weaveros
if [ $as_package = no ]; then
  case ":$PATH:" in
    *":$(dirname "$command"):"*) ;;
    *) case " $rows " in *" "*) open="$(short "$command")" ;; esac
       say "The command \`weaveros\` is known in every shell that you open from now on; in this one, type $(short "$command")." ;;
  esac
fi
if session_runs; then
  say "Your session runs, and goes on as it was, in the older one. Open WeaverOS anew and type: update a newer build"
else
  if [ $in_wsl = yes ] && [ $as_package = no ]; then say "Type: $open"; else say "Open it from $([ $in_wsl = yes ] && printf "Windows' Start menu" || printf "your desktop's menu"), or type: $open"; fi
fi
[ $in_wsl = no ] || say "Its window comes up on Windows' desktop."
exit 0
