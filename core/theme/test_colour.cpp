// Cases for core/theme's colour standards: each RGB space's primaries and white where its standard
// puts them, every space there and back again, known colours as CSS Color 4 says them, fitting a
// wide colour into sRGB, contrast, the white of a temperature, and CMYK.
#include "colour.hpp"

#include <cmath>
#include <cstdio>
#include <random>

using namespace living::colour;

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) std::printf("FAILED line %d: %s\n", __LINE__, #x), ++failures;                                           \
  } while (0)

static bool near(double a, double b, double by) { return std::abs(a - b) <= by; }
static bool near3(const Three& a, const Three& b, double by) {
  return near(a[0], b[0], by) && near(a[1], b[1], by) && near(a[2], b[2], by);
}
static void show(const char* what, const Three& v) { std::printf("  %s: %.6f %.6f %.6f\n", what, v[0], v[1], v[2]); }

int main() {
  // Primaries and white, by each standard's chromaticities.
  struct Primaries {
    Space space;
    double r[2], g[2], b[2];
  };
  const Primaries all[] = {
      {Space::srgb, {0.64, 0.33}, {0.30, 0.60}, {0.15, 0.06}},
      {Space::display_p3, {0.680, 0.320}, {0.265, 0.690}, {0.150, 0.060}},
      {Space::a98_rgb, {0.64, 0.33}, {0.21, 0.71}, {0.15, 0.06}},
      {Space::rec2020, {0.708, 0.292}, {0.170, 0.797}, {0.131, 0.046}},
  };
  for (const auto& p : all) {
    const auto at = [&](Three v, const double want[2]) {
      const auto xy = chromaticity(to_xyz(p.space, v));
      const bool ok = near(xy[0], want[0], 0.0005) && near(xy[1], want[1], 0.0005);
      if (!ok) std::printf("  %s: %.4f %.4f, wanted %.4f %.4f\n", name_of(p.space).data(), xy[0], xy[1], want[0], want[1]);
      return ok;
    };
    CHECK(at({1, 0, 0}, p.r));
    CHECK(at({0, 1, 0}, p.g));
    CHECK(at({0, 0, 1}, p.b));
    const double d65[2] = {0.3127, 0.3290};
    CHECK(at({1, 1, 1}, d65));
    CHECK(near(to_xyz(p.space, {1, 1, 1})[1], 1, 1e-6)); // white's Y is 1
  }
  // ProPhoto's primaries are measured against D50: back there through Bradford.
  {
    const auto xy = [](Three v) { return chromaticity(convert(v, Space::prophoto_rgb, Space::xyz_d50)); };
    CHECK(near(xy({1, 0, 0})[0], 0.7347, 0.0005) && near(xy({1, 0, 0})[1], 0.2653, 0.0005));
    CHECK(near(xy({0, 1, 0})[0], 0.1596, 0.0005) && near(xy({0, 1, 0})[1], 0.8404, 0.0005));
    CHECK(near(xy({0, 0, 1})[0], 0.0366, 0.0005) && near(xy({0, 0, 1})[1], 0.0001, 0.0005));
    CHECK(near(xy({1, 1, 1})[0], 0.3457, 0.0005) && near(xy({1, 1, 1})[1], 0.3585, 0.0005));
    // and its white is D65's white once adapted
    const auto w = chromaticity(to_xyz(Space::prophoto_rgb, {1, 1, 1}));
    CHECK(near(w[0], 0.3127, 0.0005) && near(w[1], 0.3290, 0.0005));
  }

  // Every space there and back again.
  {
    std::mt19937 random(7);
    std::uniform_real_distribution<double> part(0.02, 0.98);
    for (int n = 0; n < 200; ++n) {
      const Three srgb{part(random), part(random), part(random)};
      for (Space s : spaces()) {
        const Three there = convert(srgb, Space::srgb, s);
        const Three back = convert(there, s, Space::srgb);
        if (!near3(back, srgb, 1e-6)) { // ProPhoto's D50 matrices are published to about 1e-7
          std::printf("  %s does not come back\n", name_of(s).data());
          show("from", srgb), show("there", there), show("back", back);
          ++failures;
          n = 200;
          break;
        }
      }
    }
  }

  // Known colours, as CSS Color 4 says them.
  {
    const Three red = convert({1, 0, 0}, Space::srgb, Space::oklch);
    CHECK(near3(red, {0.627955, 0.257683, 29.2339}, 0.0005));
    const Three lab = convert({1, 0, 0}, Space::srgb, Space::lab);
    CHECK(near3(lab, {54.2905, 80.8049, 69.8910}, 0.05));
    const Three white_lab = convert({1, 1, 1}, Space::srgb, Space::lab);
    CHECK(near3(white_lab, {100, 0, 0}, 0.001));
    const Three white_ok = convert({1, 1, 1}, Space::srgb, Space::oklab);
    CHECK(near3(white_ok, {1, 0, 0}, 0.0001));
    const Three p3_red = convert({1, 0, 0}, Space::display_p3, Space::srgb);
    CHECK(near3(p3_red, {1.0930, -0.2267, -0.1501}, 0.002));
    CHECK(near3(convert({120, 1, 0.25}, Space::hsl, Space::srgb), {0, 0.5, 0}, 1e-9));
    CHECK(near3(convert({0, 0, 0}, Space::hwb, Space::srgb), {1, 0, 0}, 1e-9));
    CHECK(near3(convert({0, 0.6, 0.6}, Space::hwb, Space::srgb), {0.5, 0.5, 0.5}, 1e-9)); // white and black over 1: a grey
    CHECK(near3(convert({240, 1, 1}, Space::hsv, Space::srgb), {0, 0, 1}, 1e-9));
    CHECK(near3(convert({0.2, 0.4, 0.6}, Space::srgb, Space::srgb_linear),
                {decode(Space::srgb, 0.2), decode(Space::srgb, 0.4), decode(Space::srgb, 0.6)}, 1e-12));
  }

  // Names.
  {
    for (Space s : spaces()) CHECK(space_named(name_of(s)) == s);
    CHECK(space_named("XYZ") == Space::xyz_d65);
    CHECK(space_named("hsb") == Space::hsv);
    CHECK(space_named("P3") == Space::display_p3);
    CHECK(space_named("bt2020") == Space::rec2020);
    CHECK(!space_named("cielab-ish"));
    CHECK(is_rgb(Space::rec2020) && !is_rgb(Space::oklch));
    CHECK(has_hue(Space::oklch) && !has_hue(Space::oklab));
  }

  // A wide colour fitted into sRGB: within it, its lightness and hue nearly kept.
  {
    const Three p3_green{0, 1, 0};
    CHECK(!within(p3_green, Space::display_p3, Space::srgb));
    CHECK(within(p3_green, Space::display_p3, Space::display_p3));
    CHECK(within(p3_green, Space::display_p3, Space::rec2020));
    const Three fitted = fit(p3_green, Space::display_p3, Space::srgb);
    CHECK(within(fitted, Space::srgb, Space::srgb));
    const Three a = convert(p3_green, Space::display_p3, Space::oklch);
    const Three b = convert(fitted, Space::srgb, Space::oklch);
    CHECK(near(a[0], b[0], 0.03));
    CHECK(near(a[2], b[2], 4));
    CHECK(b[1] < a[1]);
    // Within already: as it was.
    CHECK(near3(fit({0.2, 0.5, 0.7}, Space::srgb, Space::srgb), {0.2, 0.5, 0.7}, 1e-9));
    // Past white and black.
    CHECK(near3(fit({1.2, 0, 0}, Space::oklab, Space::srgb), {1, 1, 1}, 1e-6));
    CHECK(near3(fit({-0.1, 0, 0}, Space::oklab, Space::srgb), {0, 0, 0}, 1e-6));
  }

  // Difference, luminance, contrast.
  {
    CHECK(near(difference({1, 1, 1}, Space::srgb, {0, 0, 0}, Space::srgb), 1, 1e-4));
    CHECK(near(luminance({1, 1, 1}, Space::srgb), 1, 1e-9));
    CHECK(near(contrast({1, 1, 1}, Space::srgb, {0, 0, 0}, Space::srgb), 21, 1e-6));
    CHECK(near(contrast({0.5, 0.5, 0.5}, Space::srgb, {0.5, 0.5, 0.5}, Space::srgb), 1, 1e-9));
    // #767676 on white is WCAG's least grey for ordinary words: 4.54
    const double grey = 0x76 / 255.0;
    CHECK(near(contrast({grey, grey, grey}, Space::srgb, {1, 1, 1}, Space::srgb), 4.54, 0.01));
  }

  // The white of a temperature.
  {
    const auto d65 = chromaticity(white_at(6504));
    CHECK(near(d65[0], 0.3127, 0.001) && near(d65[1], 0.3290, 0.001));
    const auto a = chromaticity(white_at(2856)); // CIE illuminant A, a tungsten lamp
    CHECK(near(a[0], 0.4476, 0.003) && near(a[1], 0.4074, 0.003));
    const auto d50 = chromaticity(white_at(5003));
    CHECK(near(d50[0], 0.3457, 0.001) && near(d50[1], 0.3585, 0.001));
    CHECK(near(white_at(3000)[1], 1, 1e-12));
  }

  // CMYK, naive.
  {
    CHECK(near3(srgb_of_cmyk({0, 1, 1, 0}), {1, 0, 0}, 1e-9));
    CHECK(near3(srgb_of_cmyk({0.5, 0, 0, 0.5}), {0.25, 0.5, 0.5}, 1e-9));
    CHECK(near3(srgb_of_cmyk({0, 0, 0, 1}), {0, 0, 0}, 1e-9));
  }

  if (failures) std::printf("%d colour cases failed\n", failures);
  else std::printf("all colour cases pass\n");
  return failures ? 1 : 0;
}
