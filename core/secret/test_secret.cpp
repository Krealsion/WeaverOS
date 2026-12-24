// Cases for core/secret: the fingerprints of FIPS 180-4's own examples, which both halves have to give, and
// that a folder is closed to others where a folder says so itself.
#include "secret.hpp"

#include <zengine/rehearsal.hpp>

#include <fstream>
#include <string>

namespace fs = std::filesystem;
namespace secret = living::secret;

ZEN_TEST("a fingerprint is SHA-256's, whatever the length") {
  ZEN_CHECK_SAME(secret::sha256(""), std::string("e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"));
  ZEN_CHECK_SAME(secret::sha256("abc"), std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
  ZEN_CHECK_SAME(secret::sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
                 std::string("248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"));
  ZEN_CHECK_SAME(secret::sha256(std::string(1'000'000, 'a')), std::string("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"));
}

ZEN_TEST("what nobody can guess is as long as was asked, and another each time") {
  const std::string a = secret::random_bytes(24), b = secret::random_bytes(24);
  ZEN_CHECK(a.size() == 24 && b.size() == 24 && a != b);
  ZEN_CHECK_SAME(secret::hex(std::string("\x00\x7f\xff", 3)), std::string("007fff"));
}

ZEN_TEST("letters are drawn from those that are given, and are not the same twice") {
  const std::string a = secret::unguessed(40, "ABC"), b = secret::unguessed(40, "ABC");
  ZEN_CHECK(a.size() == 40 && a.find_first_not_of("ABC") == std::string::npos && a != b);
}

#if !defined(_WIN32)
ZEN_TEST("what is made is closed to other accounts, and so is a folder that was open") {
  const fs::path at = fs::temp_directory_path() / ("test-living-secret-" + secret::hex(secret::random_bytes(6)));
  fs::create_directory(at);
  fs::permissions(at, fs::perms(0755));
  ZEN_CHECK_SAME(secret::close_folder(at), std::string());
  ZEN_CHECK(fs::status(at).permissions() == fs::perms(0700));
  secret::close_what_is_made();
  std::ofstream(at / "one") << "x";
  fs::create_directory(at / "two");
  ZEN_CHECK(fs::status(at / "one").permissions() == fs::perms(0600));
  ZEN_CHECK(fs::status(at / "two").permissions() == fs::perms(0700));
  fs::remove_all(at);
  ZEN_CHECK(secret::close_folder(at).find("could not be looked at") != std::string::npos); // gone: said, and not taken for closed
}
#endif
