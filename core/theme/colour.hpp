#pragma once

// Colour standards and the ways between them, as CSS Color 4 says them: every colour is light
// that can be said in many spaces, and each space here reaches every other through CIE XYZ (D65),
// with Bradford's adaptation to D50 for the spaces measured against it. On the standard library
// alone.
//
//     const living::colour::Three oklch = convert({1, 0, 0}, Space::srgb, Space::oklch);
//     // {0.628, 0.258, 29.2}: sRGB's red, as OKLCH says it
//
// A space's numbers, as written:
//   srgb, srgb-linear, display-p3, a98-rgb, prophoto-rgb, rec2020   red, green, blue, 0 to 1
//   xyz-d65 (xyz), xyz-d50                                           X, Y, Z; Y 1 for white
//   lab (D50)      L 0 to 100, a and b about -125 to 125
//   lch (D50)      L 0 to 100, C 0 to about 150, H in degrees
//   oklab          L 0 to 1, a and b about -0.4 to 0.4
//   oklch          L 0 to 1, C 0 to about 0.4, H in degrees
//   hsl, hsv, hwb  H in degrees, the others 0 to 1, of sRGB
//
// `fit` brings a colour into a space's range the way CSS
// does, keeping its lightness and hue and giving up chroma, so a colour wider than a screen looks
// as near to itself as that screen can show.

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace living::colour {

using Three = std::array<double, 3>;

enum class Space {
  srgb,
  srgb_linear,
  display_p3,
  a98_rgb,
  prophoto_rgb,
  rec2020,
  xyz_d65,
  xyz_d50,
  lab,
  lch,
  oklab,
  oklch,
  hsl,
  hsv,
  hwb,
};

/// Every space, in the order above.
const std::vector<Space>& spaces();
/// Its name as written (`display-p3`), and a space from a name (either case; `xyz` is `xyz-d65`,
/// `hsb` is `hsv`, `p3` is `display-p3`, `rec-2020` and `bt2020` are `rec2020`).
std::string_view name_of(Space s);
std::optional<Space> space_named(std::string_view name);

/// Whether a space is red, green and blue with a range of 0 to 1 (and so has a gamut).
bool is_rgb(Space s);
/// Whether a space's third number is a hue (lch, oklch) or its first (hsl, hsv, hwb).
bool has_hue(Space s);

/// To and from CIE XYZ, D65.
Three to_xyz(Space s, const Three& v);
Three from_xyz(Space s, const Three& xyz);
/// From one space to another.
Three convert(const Three& v, Space from, Space to);

/// An RGB space's own curve: its numbers as written, from light (`encode`) and back (`decode`),
/// sign kept for numbers below 0. For the others, nothing changes.
double encode(Space s, double light);
double decode(Space s, double written);

/// Whether the colour (said in `in`) is within the RGB space `gamut`, give or take `slack`.
bool within(const Three& v, Space in, Space gamut, double slack = 1e-6);
/// The colour brought within the RGB space `gamut` as CSS Color 4 does: lightness and hue kept,
/// chroma given up until what is left is within a just noticeable difference of the gamut's edge.
/// Said in `gamut`'s own numbers.
Three fit(const Three& v, Space in, Space gamut);

/// How far apart two colours look: OKLab's distance (0.02 is about the least one sees).
double difference(const Three& a, Space in_a, const Three& b, Space in_b);
/// How bright it is to the eye, its Y: 0 black, 1 white.
double luminance(const Three& v, Space in);
/// WCAG 2's contrast between two colours, 1 to 21; 4.5 is enough for ordinary words.
double contrast(const Three& a, Space in_a, const Three& b, Space in_b);

/// The white of light at a temperature in kelvin (1000 to 40000), as XYZ with Y 1: the Planckian
/// locus below 4000 K, daylight's above (6504 K is about D65).
Three white_at(double kelvin);
/// The chromaticity x, y of XYZ.
std::array<double, 2> chromaticity(const Three& xyz);

/// sRGB from naive CMYK, by no printer's profile.
Three srgb_of_cmyk(const std::array<double, 4>& cmyk);

} // namespace living::colour
