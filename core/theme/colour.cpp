#include "colour.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numbers>

namespace living::colour {

namespace {

using M = std::array<Three, 3>;

Three mul(const M& m, const Three& v) {
  return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
          m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
}

// The matrices of CSS Color 4's sample code.
constexpr M srgb_to_xyz{{{0.41239079926595934, 0.357584339383878, 0.1804807884018343},
                         {0.21263900587151027, 0.715168678767756, 0.07219231536073371},
                         {0.01933081871559182, 0.11919477979462598, 0.9505321522496607}}};
constexpr M xyz_to_srgb{{{3.2409699419045226, -1.537383177570094, -0.4986107602930034},
                         {-0.9692436362808796, 1.8759675015077202, 0.04155505740717559},
                         {0.05563007969699366, -0.20397695888897652, 1.0569715142428786}}};
constexpr M p3_to_xyz{{{0.4865709486482162, 0.26566769316909306, 0.1982172852343625},
                       {0.2289745640697488, 0.6917385218365064, 0.079286914093745},
                       {0.0, 0.04511338185890264, 1.043944368900976}}};
constexpr M xyz_to_p3{{{2.493496911941425, -0.9313836179191239, -0.40271078445071684},
                       {-0.8294889695615747, 1.7626640603183463, 0.023624685841943577},
                       {0.03584583024378447, -0.07617238926804182, 0.9568845240076872}}};
constexpr M a98_to_xyz{{{0.5766690429101305, 0.1855582379065463, 0.1882286462349947},
                        {0.29734497525053605, 0.6273635662554661, 0.07529145849399788},
                        {0.02703136138641234, 0.07068885253582723, 0.9913375368376388}}};
constexpr M xyz_to_a98{{{2.0415879038107465, -0.5650069742788596, -0.34473135077832956},
                        {-0.9692436362808795, 1.8759675015077202, 0.04155505740717557},
                        {0.013444280632031142, -0.11836239223101838, 1.0151749943912054}}};
constexpr M rec2020_to_xyz{{{0.6369580483012914, 0.14461690358620832, 0.1688809751641721},
                            {0.2627002120112671, 0.6779980715188708, 0.05930171646986196},
                            {0.0, 0.028072693049087428, 1.060985057710791}}};
constexpr M xyz_to_rec2020{{{1.7166511879712674, -0.35567078377639233, -0.25336628137365974},
                            {-0.6666843518324892, 1.6164812366349395, 0.01576854581391113},
                            {0.017639857445310783, -0.042770613257808524, 0.9421031212354738}}};
// ProPhoto is measured against D50.
constexpr M prophoto_to_xyz50{{{0.7977666449006423, 0.13518129740053308, 0.0313477341283922},
                               {0.2880748288194013, 0.711835234241873, 0.00008993693872564},
                               {0.0, 0.0, 0.8251046025104602}}};
// Bradford's adaptation between D65 and D50.
constexpr M d50_to_d65{{{0.9554734527042182, -0.023098536874261423, 0.0632593086610217},
                        {-0.028369706963208136, 1.0099954580058226, 0.021041398966943008},
                        {0.012314001688319899, -0.020507696433477912, 1.3303659366080753}}};
// OKLab's, from XYZ D65.
constexpr M xyz_to_lms{{{0.8190224379967030, 0.3619062600528904, -0.1288737815209879},
                        {0.0329836539323885, 0.9292868615863434, 0.0361446663506424},
                        {0.0481771893596242, 0.2642395317527308, 0.6335478284694309}}};
constexpr M lms_to_xyz{{{1.2268798758459243, -0.5578149944602171, 0.2813910456659647},
                        {-0.0405757452148008, 1.1122868032803170, -0.0717110580655164},
                        {-0.0763729366746601, -0.4214933324022432, 1.5869240198367816}}};
constexpr M lms_to_oklab{{{0.2104542683093140, 0.7936177747023054, -0.0040720430116193},
                          {1.9779985324311684, -2.4285922420485799, 0.4505937096173115},
                          {0.0259040424655478, 0.7827717124575296, -0.8086757660831043}}};
constexpr M oklab_to_lms{{{1.0, 0.3963377773761749, 0.2158037573099136},
                          {1.0, -0.1055613458156586, -0.0638541728258133},
                          {1.0, -0.0894841775298119, -1.2914855480194092}}};

M inverse_of(const M& m) {
  const double a = m[0][0], b = m[0][1], c = m[0][2], d = m[1][0], e = m[1][1], f = m[1][2], g = m[2][0],
               h = m[2][1], i = m[2][2];
  const double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
  return {{{(e * i - f * h) / det, (c * h - b * i) / det, (b * f - c * e) / det},
           {(f * g - d * i) / det, (a * i - c * g) / det, (c * d - a * f) / det},
           {(d * h - e * g) / det, (b * g - a * h) / det, (a * e - b * d) / det}}};
}
// The inverses of these two, worked out: the published ones agree with them to about 1e-7 only,
// which shows near black.
const M xyz50_to_prophoto = inverse_of(prophoto_to_xyz50);
const M d65_to_d50 = inverse_of(d50_to_d65);

constexpr Three d50_white{0.3457 / 0.3585, 1.0, (1.0 - 0.3457 - 0.3585) / 0.3585};

double signed_pow(double v, double p) { return v < 0 ? -std::pow(-v, p) : std::pow(v, p); }

double srgb_decode(double v) {
  const double a = std::abs(v);
  const double l = a <= 0.04045 ? a / 12.92 : std::pow((a + 0.055) / 1.055, 2.4);
  return v < 0 ? -l : l;
}
double srgb_encode(double v) {
  const double a = std::abs(v);
  const double e = a <= 0.0031308 ? a * 12.92 : 1.055 * std::pow(a, 1 / 2.4) - 0.055;
  return v < 0 ? -e : e;
}
constexpr double rec_a = 1.09929682680944, rec_b = 0.018053968510807;
double rec2020_decode(double v) {
  const double a = std::abs(v);
  const double l = a < rec_b * 4.5 ? a / 4.5 : std::pow((a + rec_a - 1) / rec_a, 1 / 0.45);
  return v < 0 ? -l : l;
}
double rec2020_encode(double v) {
  const double a = std::abs(v);
  const double e = a > rec_b ? rec_a * std::pow(a, 0.45) - (rec_a - 1) : 4.5 * a;
  return v < 0 ? -e : e;
}
double prophoto_decode(double v) {
  const double a = std::abs(v);
  const double l = a <= 16.0 / 512 ? a / 16 : std::pow(a, 1.8);
  return v < 0 ? -l : l;
}
double prophoto_encode(double v) {
  const double a = std::abs(v);
  const double e = a >= 1.0 / 512 ? std::pow(a, 1 / 1.8) : 16 * a;
  return v < 0 ? -e : e;
}

Three each(const Three& v, double (*f)(double)) { return {f(v[0]), f(v[1]), f(v[2])}; }

double degrees(double d) {
  d = std::fmod(d, 360.0);
  return d < 0 ? d + 360 : d;
}

Three lab_of_xyz50(const Three& xyz) {
  constexpr double e = 216.0 / 24389, k = 24389.0 / 27;
  Three f;
  for (int i = 0; i < 3; ++i) {
    const double x = xyz[std::size_t(i)] / d50_white[std::size_t(i)];
    f[std::size_t(i)] = x > e ? std::cbrt(x) : (k * x + 16) / 116;
  }
  return {116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2])};
}
Three xyz50_of_lab(const Three& lab) {
  constexpr double e = 216.0 / 24389, k = 24389.0 / 27;
  const double fy = (lab[0] + 16) / 116, fx = lab[1] / 500 + fy, fz = fy - lab[2] / 200;
  const double x = fx * fx * fx > e ? fx * fx * fx : (116 * fx - 16) / k;
  const double y = lab[0] > k * e ? std::pow((lab[0] + 16) / 116, 3) : lab[0] / k;
  const double z = fz * fz * fz > e ? fz * fz * fz : (116 * fz - 16) / k;
  return {x * d50_white[0], y * d50_white[1], z * d50_white[2]};
}

Three polar(const Three& v) { // L a b to L C H
  const double c = std::hypot(v[1], v[2]);
  const double h = c < 1e-9 ? 0 : degrees(std::atan2(v[2], v[1]) * 180 / std::numbers::pi);
  return {v[0], c, h};
}
Three cartesian(const Three& v) { // L C H to L a b
  const double h = v[2] * std::numbers::pi / 180;
  return {v[0], v[1] * std::cos(h), v[1] * std::sin(h)};
}

Three oklab_of_xyz(const Three& xyz) {
  Three lms = mul(xyz_to_lms, xyz);
  for (auto& x : lms) x = std::cbrt(x);
  return mul(lms_to_oklab, lms);
}
Three xyz_of_oklab(const Three& lab) {
  Three lms = mul(oklab_to_lms, lab);
  for (auto& x : lms) x = x * x * x;
  return mul(lms_to_xyz, lms);
}

Three hsl_of_srgb(const Three& c) {
  const double hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]});
  const double l = (hi + lo) / 2, d = hi - lo;
  double h = 0, s = 0;
  if (d > 1e-12) {
    s = l == 0 || l == 1 ? 0 : (hi - l) / std::min(l, 1 - l);
    if (hi == c[0]) h = (c[1] - c[2]) / d + (c[1] < c[2] ? 6 : 0);
    else if (hi == c[1]) h = (c[2] - c[0]) / d + 2;
    else h = (c[0] - c[1]) / d + 4;
    h *= 60;
  }
  return {degrees(h), s, l};
}
Three srgb_of_hsl(const Three& v) {
  const double h = degrees(v[0]), s = v[1], l = v[2];
  const auto f = [&](double n) {
    const double k = std::fmod(n + h / 30, 12.0);
    const double a = s * std::min(l, 1 - l);
    return l - a * std::max(-1.0, std::min({k - 3, 9 - k, 1.0}));
  };
  return {f(0), f(8), f(4)};
}
Three hsv_of_srgb(const Three& c) {
  const double hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]});
  const Three hsl = hsl_of_srgb(c);
  return {hsl[0], hi <= 0 ? 0 : (hi - lo) / hi, hi};
}
Three srgb_of_hsv(const Three& v) {
  const double h = degrees(v[0]), s = v[1], b = v[2];
  const auto f = [&](double n) {
    const double k = std::fmod(n + h / 60, 6.0);
    return b - b * s * std::max(0.0, std::min({k, 4 - k, 1.0}));
  };
  return {f(5), f(3), f(1)};
}
Three hwb_of_srgb(const Three& c) {
  const Three hsv = hsv_of_srgb(c);
  return {hsv[0], (1 - hsv[1]) * hsv[2], 1 - hsv[2]};
}
Three srgb_of_hwb(const Three& v) {
  double w = v[1], k = v[2];
  if (w + k >= 1) {
    const double grey = w / (w + k);
    return {grey, grey, grey};
  }
  const Three hsv{v[0], 1 - w / (1 - k), 1 - k};
  return srgb_of_hsv(hsv);
}

} // namespace

const std::vector<Space>& spaces() {
  static const std::vector<Space> all{Space::srgb,  Space::srgb_linear, Space::display_p3, Space::a98_rgb,
                                      Space::prophoto_rgb, Space::rec2020, Space::xyz_d65, Space::xyz_d50,
                                      Space::lab,   Space::lch,         Space::oklab,      Space::oklch,
                                      Space::hsl,   Space::hsv,         Space::hwb};
  return all;
}

std::string_view name_of(Space s) {
  switch (s) {
  case Space::srgb: return "srgb";
  case Space::srgb_linear: return "srgb-linear";
  case Space::display_p3: return "display-p3";
  case Space::a98_rgb: return "a98-rgb";
  case Space::prophoto_rgb: return "prophoto-rgb";
  case Space::rec2020: return "rec2020";
  case Space::xyz_d65: return "xyz-d65";
  case Space::xyz_d50: return "xyz-d50";
  case Space::lab: return "lab";
  case Space::lch: return "lch";
  case Space::oklab: return "oklab";
  case Space::oklch: return "oklch";
  case Space::hsl: return "hsl";
  case Space::hsv: return "hsv";
  case Space::hwb: return "hwb";
  }
  return "";
}

std::optional<Space> space_named(std::string_view name) {
  std::string n(name);
  for (char& c : n) c = char(std::tolower(static_cast<unsigned char>(c))), c = c == '_' ? '-' : c;
  if (n == "xyz") return Space::xyz_d65;
  if (n == "hsb") return Space::hsv;
  if (n == "p3") return Space::display_p3;
  if (n == "rec-2020" || n == "bt2020" || n == "bt.2020") return Space::rec2020;
  if (n == "adobe-rgb" || n == "a98") return Space::a98_rgb;
  if (n == "prophoto") return Space::prophoto_rgb;
  for (Space s : spaces())
    if (name_of(s) == n) return s;
  return std::nullopt;
}

bool is_rgb(Space s) {
  return s == Space::srgb || s == Space::srgb_linear || s == Space::display_p3 || s == Space::a98_rgb ||
         s == Space::prophoto_rgb || s == Space::rec2020;
}
bool has_hue(Space s) {
  return s == Space::lch || s == Space::oklch || s == Space::hsl || s == Space::hsv || s == Space::hwb;
}

double encode(Space s, double v) {
  switch (s) {
  case Space::srgb:
  case Space::display_p3: return srgb_encode(v);
  case Space::a98_rgb: return signed_pow(v, 256.0 / 563);
  case Space::prophoto_rgb: return prophoto_encode(v);
  case Space::rec2020: return rec2020_encode(v);
  default: return v;
  }
}
double decode(Space s, double v) {
  switch (s) {
  case Space::srgb:
  case Space::display_p3: return srgb_decode(v);
  case Space::a98_rgb: return signed_pow(v, 563.0 / 256);
  case Space::prophoto_rgb: return prophoto_decode(v);
  case Space::rec2020: return rec2020_decode(v);
  default: return v;
  }
}

Three to_xyz(Space s, const Three& v) {
  switch (s) {
  case Space::srgb: return mul(srgb_to_xyz, each(v, srgb_decode));
  case Space::srgb_linear: return mul(srgb_to_xyz, v);
  case Space::display_p3: return mul(p3_to_xyz, each(v, srgb_decode));
  case Space::a98_rgb: return mul(a98_to_xyz, {decode(s, v[0]), decode(s, v[1]), decode(s, v[2])});
  case Space::prophoto_rgb: return mul(d50_to_d65, mul(prophoto_to_xyz50, each(v, prophoto_decode)));
  case Space::rec2020: return mul(rec2020_to_xyz, each(v, rec2020_decode));
  case Space::xyz_d65: return v;
  case Space::xyz_d50: return mul(d50_to_d65, v);
  case Space::lab: return mul(d50_to_d65, xyz50_of_lab(v));
  case Space::lch: return mul(d50_to_d65, xyz50_of_lab(cartesian(v)));
  case Space::oklab: return xyz_of_oklab(v);
  case Space::oklch: return xyz_of_oklab(cartesian(v));
  case Space::hsl: return to_xyz(Space::srgb, srgb_of_hsl(v));
  case Space::hsv: return to_xyz(Space::srgb, srgb_of_hsv(v));
  case Space::hwb: return to_xyz(Space::srgb, srgb_of_hwb(v));
  }
  return v;
}

Three from_xyz(Space s, const Three& xyz) {
  switch (s) {
  case Space::srgb: return each(mul(xyz_to_srgb, xyz), srgb_encode);
  case Space::srgb_linear: return mul(xyz_to_srgb, xyz);
  case Space::display_p3: return each(mul(xyz_to_p3, xyz), srgb_encode);
  case Space::a98_rgb: {
    const Three l = mul(xyz_to_a98, xyz);
    return {encode(s, l[0]), encode(s, l[1]), encode(s, l[2])};
  }
  case Space::prophoto_rgb: return each(mul(xyz50_to_prophoto, mul(d65_to_d50, xyz)), prophoto_encode);
  case Space::rec2020: return each(mul(xyz_to_rec2020, xyz), rec2020_encode);
  case Space::xyz_d65: return xyz;
  case Space::xyz_d50: return mul(d65_to_d50, xyz);
  case Space::lab: return lab_of_xyz50(mul(d65_to_d50, xyz));
  case Space::lch: return polar(lab_of_xyz50(mul(d65_to_d50, xyz)));
  case Space::oklab: return oklab_of_xyz(xyz);
  case Space::oklch: return polar(oklab_of_xyz(xyz));
  case Space::hsl: return hsl_of_srgb(from_xyz(Space::srgb, xyz));
  case Space::hsv: return hsv_of_srgb(from_xyz(Space::srgb, xyz));
  case Space::hwb: return hwb_of_srgb(from_xyz(Space::srgb, xyz));
  }
  return xyz;
}

Three convert(const Three& v, Space from, Space to) {
  if (from == to) return v;
  return from_xyz(to, to_xyz(from, v));
}

bool within(const Three& v, Space in, Space gamut, double slack) {
  const Three g = convert(v, in, gamut);
  return std::all_of(g.begin(), g.end(), [slack](double x) { return x >= -slack && x <= 1 + slack; });
}

double difference(const Three& a, Space in_a, const Three& b, Space in_b) {
  const Three x = convert(a, in_a, Space::oklab), y = convert(b, in_b, Space::oklab);
  return std::sqrt((x[0] - y[0]) * (x[0] - y[0]) + (x[1] - y[1]) * (x[1] - y[1]) + (x[2] - y[2]) * (x[2] - y[2]));
}

Three fit(const Three& v, Space in, Space gamut) {
  const auto clip = [gamut](const Three& oklch) {
    Three g = convert(oklch, Space::oklch, gamut);
    for (auto& x : g) x = std::clamp(x, 0.0, 1.0);
    return g;
  };
  if (within(v, in, gamut)) return convert(v, in, gamut);
  Three origin = convert(v, in, Space::oklch);
  if (origin[0] >= 1) return convert({1, 0, 0}, Space::oklab, gamut);
  if (origin[0] <= 0) return convert({0, 0, 0}, Space::oklab, gamut);
  if (within(origin, Space::oklch, gamut)) return convert(origin, Space::oklch, gamut);
  constexpr double jnd = 0.02, epsilon = 0.0001;
  double lo = 0, hi = origin[1];
  bool lo_within = true;
  Three current = origin;
  Three clipped = clip(current);
  if (difference(clipped, gamut, current, Space::oklch) < jnd) return clipped;
  while (hi - lo > epsilon) {
    const double chroma = (lo + hi) / 2;
    current[1] = chroma;
    if (lo_within && within(current, Space::oklch, gamut)) {
      lo = chroma;
      continue;
    }
    clipped = clip(current);
    const double e = difference(clipped, gamut, current, Space::oklch);
    if (e < jnd) {
      if (jnd - e < epsilon) return clipped;
      lo_within = false;
      lo = chroma;
    } else {
      hi = chroma;
    }
  }
  return clipped;
}

double luminance(const Three& v, Space in) { return to_xyz(in, v)[1]; }

double contrast(const Three& a, Space in_a, const Three& b, Space in_b) {
  const double x = std::clamp(luminance(a, in_a), 0.0, 1.0), y = std::clamp(luminance(b, in_b), 0.0, 1.0);
  return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

Three white_at(double kelvin) {
  const double t = std::clamp(kelvin, 1667.0, 25000.0);
  double x, y;
  if (t < 4000) { // Kim et al.'s Planckian locus
    x = -0.2661239e9 / (t * t * t) - 0.2343589e6 / (t * t) + 0.8776956e3 / t + 0.179910;
    y = t < 2222 ? -1.1063814 * x * x * x - 1.34811020 * x * x + 2.18555832 * x - 0.20219683
                 : -0.9549476 * x * x * x - 1.37418593 * x * x + 2.09137015 * x - 0.16748867;
  } else { // CIE daylight
    x = t <= 7000 ? -4.6070e9 / (t * t * t) + 2.9678e6 / (t * t) + 0.09911e3 / t + 0.244063
                  : -2.0064e9 / (t * t * t) + 1.9018e6 / (t * t) + 0.24748e3 / t + 0.237040;
    y = -3.000 * x * x + 2.870 * x - 0.275;
  }
  return {x / y, 1.0, (1 - x - y) / y};
}

std::array<double, 2> chromaticity(const Three& xyz) {
  const double sum = xyz[0] + xyz[1] + xyz[2];
  if (sum <= 0) return {0, 0};
  return {xyz[0] / sum, xyz[1] / sum};
}

Three srgb_of_cmyk(const std::array<double, 4>& c) {
  return {(1 - c[0]) * (1 - c[3]), (1 - c[1]) * (1 - c[3]), (1 - c[2]) * (1 - c[3])};
}

} // namespace living::colour
