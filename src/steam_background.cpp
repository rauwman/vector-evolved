// Draws one picture the way gpu/shaders do it, but on the processor: it is needed once, in the launcher, where no renderer
// of the game runs. Lines glow through copies of the picture that get smaller and softer and are added to it.
#include "steam_background.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numbers>
#include <stdexcept>
#include <thread>
#include <vector>

#include <rex/logging/log_category.h>

#include "miniz/miniz.h"

namespace gw2::steam {
namespace {
constexpr int kWidth = 3840, kHeight = 2160;  // the whole view
constexpr int kTop = 460, kRows = 1240;       // the part of it that Steam gets

struct Color {
  float r = 0, g = 0, b = 0;
  Color operator+(const Color& o) const { return {r + o.r, g + o.g, b + o.b}; }
  Color operator*(float f) const { return {r * f, g * f, b * f}; }
  Color& operator+=(const Color& o) { return *this = *this + o; }
};
struct Point {
  float x = 0, y = 0, z = 0;
};
struct Line {
  Point from, to;
  float half_width = 0;
  Color color_from, color_to;
  float alpha_from = 1, alpha_to = 1;
};

[[noreturn]] void Fail(const char* what) { throw std::runtime_error(what); }

// ---- Pictures of colors without an upper limit

struct Image {
  int width, height;
  std::vector<Color> pixels;
  Image(int w, int h) : width(w), height(h), pixels(size_t(w) * h) {}
  Color& At(int x, int y) { return pixels[size_t(y) * width + x]; }
  // Mixed from the four pixels around the place, which goes from 0 to 1. Outside is black, or what is at the edge.
  Color Sample(float u, float v, bool edge = false) const {
    const float x = u * float(width) - 0.5f, y = v * float(height) - 0.5f;
    const int left = int(std::floor(x)), top = int(std::floor(y));
    const float right = x - float(left), down = y - float(top);
    const auto at = [&](int px, int py) {
      if (edge) px = std::clamp(px, 0, width - 1), py = std::clamp(py, 0, height - 1);
      return px < 0 || py < 0 || px >= width || py >= height ? Color{} : pixels[size_t(py) * width + px];
    };
    return (at(left, top) * (1 - right) + at(left + 1, top) * right) * (1 - down) + (at(left, top + 1) * (1 - right) + at(left + 1, top + 1) * right) * down;
  }
};

// Runs work(0) to work(count - 1) on several threads.
template <typename Work>
void Parallel(int count, const Work& work) {
  std::atomic<int> next{0};
  const auto run = [&] { for (int i; (i = next++) < count;) work(i); };
  std::vector<std::thread> threads(std::clamp(std::thread::hardware_concurrency(), 1u, 16u) - 1);
  for (auto& t : threads) t = std::thread(run);
  run();
  for (auto& t : threads) t.join();
}

// ---- Drawing into them

// A corner on the screen with N numbers that change evenly from corner to corner.
template <size_t N>
struct Corner {
  float x, y;
  std::array<float, N> v;
};
template <size_t N>
using Quad = std::array<Corner<N>, 4>;

// Adds shade(numbers) to every pixel inside the quads.
template <size_t N, typename Shade>
void Fill(Image& image, const std::vector<Quad<N>>& quads, const Shade& shade) {
  constexpr int kBand = 24;  // rows that one thread takes at a time
  Parallel((image.height + kBand - 1) / kBand, [&](int band) {
    const int first = band * kBand, last = std::min(first + kBand, image.height) - 1;
    for (const Quad<N>& q : quads) {
      const auto [low, high] = std::minmax({q[0].y, q[1].y, q[2].y, q[3].y});
      if (high < float(first) || low > float(last + 1)) continue;
      for (int half = 0; half < 2; ++half) {
        const Corner<N>&a = q[0], &b = q[half + 1], &c = q[half + 2];
        const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::abs(area) < 1e-6f) continue;
        const int top = std::max(first, int(std::ceil(std::min({a.y, b.y, c.y}) - 0.5f))), bottom = std::min(last, int(std::floor(std::max({a.y, b.y, c.y}) - 0.5f)));
        const int left = std::max(0, int(std::ceil(std::min({a.x, b.x, c.x}) - 0.5f))), right = std::min(image.width - 1, int(std::floor(std::max({a.x, b.x, c.x}) - 0.5f)));
        for (int y = top; y <= bottom; ++y) {
          for (int x = left; x <= right; ++x) {
            const float px = float(x) + 0.5f - a.x, py = float(y) + 0.5f - a.y;
            const float at_b = (px * (c.y - a.y) - py * (c.x - a.x)) / area, at_c = ((b.x - a.x) * py - (b.y - a.y) * px) / area, at_a = 1 - at_b - at_c;
            // A pixel on the border between both halves belongs to the first one.
            if (at_a < 0 || at_b < 0 || at_c < 0 || (half && at_c == 0)) continue;
            std::array<float, N> v;
            for (size_t i = 0; i < N; ++i) v[i] = a.v[i] * at_a + b.v[i] * at_b + c.v[i] * at_c;
            image.At(x, y) += shade(v);
          }
        }
      }
    }
  });
}

// The camera looks straight down at the arena.
Point Project(const Point& p) {
  constexpr Point kCamera{13.943802f, -19.207064f, 512};
  constexpr float kZoom = 1.7312f * kWidth / 2;
  const float scale = kZoom / (kCamera.z - p.z);
  return {kWidth / 2 + (p.x - kCamera.x) * scale, kHeight / 2 + (p.y - kCamera.y) * scale, 0};
}

float Cube(float v) { return v * v * v; }
float Limit(float v) { return std::clamp(v, 0.0f, 1.0f); }

// Red, green, blue, alpha and the place across the line from -1 to 1, which is bright in the middle.
using LineQuads = std::vector<Quad<5>>;
Color LineLight(const std::array<float, 5>& v) {
  const float f = 1 - std::abs(v[4]);
  return Color{v[0], v[1], v[2]} * (f * f * f * f);
}

// The part of a line between two places along it, in half widths from its ends.
Quad<5> Piece(const Line& l, const Point& from, float from_by, const Point& to, float to_by, const Color& first, float first_alpha, const Color& second, float second_alpha) {
  const Point d{l.to.x - l.from.x, l.to.y - l.from.y, l.to.z - l.from.z};
  const float flat = std::max(std::hypot(d.x, d.y), 1e-6f), length = std::max(std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), 1e-6f);
  const auto corner = [&](const Point& p, float by, float side, const Color& c, float alpha) {
    const float along = by * l.half_width / length, across = side * l.half_width / flat;
    const Point s = Project({p.x + d.x * along - d.y * across, p.y + d.y * along + d.x * across, p.z + d.z * along});
    return Corner<5>{s.x, s.y, {c.r, c.g, c.b, alpha, side}};
  };
  return {corner(from, from_by, -1, first, first_alpha), corner(from, from_by, 1, first, first_alpha), corner(to, to_by, 1, second, second_alpha), corner(to, to_by, -1, second, second_alpha)};
}

LineQuads Bodies(const std::vector<Line>& lines) {
  LineQuads quads;
  for (const Line& l : lines) quads.push_back(Piece(l, l.from, 0, l.to, 0, l.color_from, l.alpha_from, l.color_to, l.alpha_to));
  return quads;
}

void DrawLines(Image& image, const std::vector<Line>& lines) {
  Fill(image, Bodies(lines), LineLight);
  LineQuads ends;  // fade out over half the width
  for (const Line& l : lines) {
    ends.push_back(Piece(l, l.from, 0, l.from, -1, l.color_from, 1, l.color_from, 0));
    ends.push_back(Piece(l, l.to, 0, l.to, 1, l.color_to, 1, l.color_to, 0));
  }
  Fill(image, ends, [](const std::array<float, 5>& v) { return LineLight(v) * (Cube(v[3]) * Cube(v[3])); });
}

// ---- The glow

Image Shrink(const Image& from, int width, int height) {
  Image to(width, height);
  const float dx = 1.0f / float(from.width), dy = 1.0f / float(from.height);
  Parallel(height, [&](int y) {
    for (int x = 0; x < width; ++x) {
      const float u = (float(x) + 0.5f) / float(width), v = (float(y) + 0.5f) / float(height);
      to.At(x, y) = (from.Sample(u, v) + from.Sample(u + dx, v + dy) + from.Sample(u - dx, v - dy) + from.Sample(u + dx, v - dy) + from.Sample(u - dx, v + dy)) * 0.2f;
    }
  });
  return to;
}

Image Blur(const Image& from, int dx, int dy) {
  constexpr float kWeights[] = {0.3989f, 0.242f, 0.05399f, 0.004432f, 0.0001338f};  // from the middle outwards
  Image to(from.width, from.height);
  Parallel(from.height, [&](int y) {
    for (int x = 0; x < from.width; ++x) {
      Color sum;
      for (int i = -4; i <= 4; ++i) {
        const int px = x + i * dx, py = y + i * dy;
        if (px >= 0 && py >= 0 && px < from.width && py < from.height) sum += from.pixels[size_t(py) * from.width + px] * kWeights[std::abs(i)];
      }
      to.At(x, y) = sum;
    }
  });
  return to;
}

Image Glow(const Image& picture) {
  constexpr int kSizes[][2] = {{960, 540}, {480, 270}, {240, 135}, {120, 66}, {60, 33}};
  std::vector<Image> levels;
  Image last = Shrink(picture, 1920, 1080);
  for (const auto& [width, height] : kSizes) {
    last = Blur(Blur(Shrink(last, width, height), 1, 0), 0, 1);
    levels.push_back(last);
  }
  Image sum(levels[0].width, levels[0].height);
  Parallel(sum.height, [&](int y) {
    for (int x = 0; x < sum.width; ++x) {
      float weight = 1;
      for (const Image& level : levels) sum.At(x, y) += level.Sample((float(x) + 0.5f) / float(sum.width), (float(y) + 0.5f) / float(sum.height)) * (weight *= 0.8f);
    }
  });
  return sum;
}

// ---- The shapes in the player's Data.bin

using Matrix = std::array<std::array<float, 3>, 4>;  // the last row moves

Point Apply(const Matrix& m, const Point& p) {
  const auto axis = [&](int i) { return p.x * m[0][i] + p.y * m[1][i] + p.z * m[2][i] + m[3][i]; };
  return {axis(0), axis(1), axis(2)};
}
Matrix Combine(const Matrix& first, const Matrix& second) {
  Matrix r{};
  for (int i = 0; i < 4; ++i) {
    for (int j = 0; j < 3; ++j) r[i][j] = first[i][0] * second[0][j] + first[i][1] * second[1][j] + first[i][2] * second[2][j] + (i == 3 ? second[3][j] : 0);
  }
  return r;
}
Matrix Turn(Point axis, float degrees) {
  const float length = std::max(std::sqrt(axis.x * axis.x + axis.y * axis.y + axis.z * axis.z), 1e-6f), angle = degrees * std::numbers::pi_v<float> / 180;
  const float x = axis.x / length, y = axis.y / length, z = axis.z / length, c = std::cos(angle), s = std::sin(angle), t = 1 - c;
  return {{{t * x * x + c, t * x * y + s * z, t * x * z - s * y}, {t * x * y - s * z, t * y * y + c, t * y * z + s * x}, {t * x * z + s * y, t * y * z - s * x, t * z * z + c}, {0, 0, 0}}};
}
constexpr Matrix kNoChange{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 0, 0}}};

// The file is a list of entries, and an entry a list of runs of equal structures. A structure points to another one with
// the number of its run and its place in there. All numbers are big endian.
class ShapeFile {
 public:
  explicit ShapeFile(const std::string& bytes) : bytes_(bytes) {
    if (!bytes.starts_with("FLSK") || Word(4) != 2) Fail("Data.bin is of another kind");
    const uint32_t kinds = Word(8), entries = Word(48), runs = Word(56), data = Word(64);
    size_t run = runs, at = data;
    for (uint32_t i = 0, count = std::min(Word(52), 1000u); i < count; ++i) {
      const size_t entry = entries + i * 16;
      std::vector<Run>& list = entries_.emplace_back();
      size_t start = at;
      for (uint32_t k = 0, all = std::min(Word(entry + 4), 1000u); k < all; ++k, run += 6) {
        const uint32_t kind = Half(run), size = Half(run + 4) ? 4 : Half(kinds + kind * 12 + 10);
        list.push_back({kind, size, Half(run + 2), start});
        start += size_t(size) * Half(run + 2);
      }
      at += size_t(Word(entry + 8)) + Word(entry + 12);
    }
  }

  // The lines of one picture of a shape, with their colors but without a width.
  std::vector<Line> Lines(uint32_t entry, uint32_t picture) {
    if (entry >= entries_.size() || entries_[entry].empty() || entries_[entry][0].kind != kShape) Fail("Data.bin has no such shape");
    runs_ = &entries_[entry], lines_.clear();
    const size_t shape = (*runs_)[0].at;
    corners_ = Follow(shape + 28).at;
    if (picture >= Word(shape + 16)) Fail("Data.bin has no such picture");
    const size_t group = Follow(shape + 12).at + picture * 12;
    AddAll(Follow(group + 4).at, Word(group + 8), Place(shape + 4, Word(shape + 8), kNoChange), 0);
    return std::move(lines_);
  }

 private:
  enum Kind : uint32_t { kShape = 0, kScale = 5, kEdges = 8, kPlaced = 12, kTurnAll = 13, kList = 14, kArc = 15, kMove = 16, kTurnAround = 19 };
  struct Run {
    uint32_t kind, size, count;
    size_t at;
  };
  struct Target {
    uint32_t kind = 0;
    size_t at = 0;  // 0: points to nothing
  };

  uint32_t Half(size_t at) const {
    if (at + 2 > bytes_.size()) Fail("Data.bin is too short");
    return uint32_t(uint8_t(bytes_[at])) << 8 | uint8_t(bytes_[at + 1]);
  }
  uint32_t Word(size_t at) const { return Half(at) << 16 | Half(at + 2); }
  float Number(size_t at) const { return std::bit_cast<float>(Word(at)); }
  Point Three(size_t at) const { return {Number(at), Number(at + 4), Number(at + 8)}; }
  Target Follow(size_t at) const {
    const uint32_t to = Word(at);
    if (to == 0xFFFFFFFF) return {};
    if (to >> 16 >= runs_->size()) Fail("Data.bin points to nowhere");
    const Run& run = (*runs_)[to >> 16];
    return {run.kind, run.at + size_t(to & 0xFFFF) * run.size};
  }

  Matrix Place(size_t list, uint32_t count, const Matrix& outer) const {
    Matrix m = kNoChange;
    if (count > 100) Fail("Data.bin is damaged");
    for (uint32_t i = 0; i < count; ++i) {
      const Target step = Follow(Follow(list).at + i * 4);
      const Point p = Three(step.at);
      switch (step.kind) {
        case kScale: m = Combine(m, {{{p.x, 0, 0}, {0, p.y, 0}, {0, 0, p.z}, {0, 0, 0}}}); break;
        case kMove: m = Combine(m, {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {p.x, p.y, p.z}}}); break;
        case kTurnAll: m = Combine(m, Combine(Combine(Turn({0, 0, 1}, p.z), Turn({1, 0, 0}, p.x)), Turn({0, 1, 0}, p.y))); break;
        case kTurnAround: m = Combine(m, Turn(p, Number(step.at + 12))); break;
        default: Fail("Data.bin places a shape in an unknown way");
      }
    }
    return Combine(m, outer);
  }

  void AddAll(size_t list, uint32_t count, const Matrix& m, int depth) {
    if (count > 1000) Fail("Data.bin is damaged");
    for (uint32_t i = 0; i < count; ++i) Add(Follow(list + i * 4), m, depth);
  }

  void Add(const Target& part, const Matrix& m, int depth) {
    if (depth > 8) Fail("Data.bin nests too deep");  // the same limit as in the game
    const size_t at = part.at;
    switch (part.kind) {
      case kEdges:
      case kArc: {
        const size_t paint = Follow(at).at;
        if (!paint) return;
        const Color color = Color{Number(paint + 4), Number(paint + 8), Number(paint + 12)} * Number(paint + 16);
        const auto add = [&](const Point& from, const Point& to) {
          if (lines_.size() >= 5000) Fail("Data.bin is damaged");
          lines_.push_back({Apply(m, from), Apply(m, to), 0, color, color});
        };
        if (part.kind == kEdges) {
          const size_t edges = Follow(at + 4).at;
          for (uint32_t i = 0, count = Word(at + 8); i < count; ++i) {
            add(Three(corners_ + size_t(Word(edges + i * 8)) * 12), Three(corners_ + size_t(Word(edges + i * 8 + 4)) * 12));
          }
        } else {
          const Point middle = Three(at + 4);
          const float radius = Number(at + 16), start = Number(at + 24) * std::numbers::pi_v<float> / 180;
          const uint32_t count = Word(at + 20);
          const auto place = [&](uint32_t i) {
            const float angle = start + 2 * std::numbers::pi_v<float> * float(i) / float(count);
            return Point{middle.x + radius * std::cos(angle), middle.y + radius * std::sin(angle), middle.z};
          };
          for (uint32_t i = Word(at + 28); i < count; ++i) add(place(i), place(i + 1));
        }
        break;
      }
      case kPlaced: Add(Follow(at), Place(at + 4, Word(at + 8), m), depth + 1); break;
      case kList: AddAll(Follow(at).at, Word(at + 4), m, depth + 1); break;
      default: Fail("Data.bin has an unknown part of a shape");
    }
  }

  const std::string& bytes_;
  std::vector<std::vector<Run>> entries_;
  const std::vector<Run>* runs_ = nullptr;
  size_t corners_ = 0;
  std::vector<Line> lines_;
};

// ---- Our own file with the scene

// Tables are stored column by column. The two byte columns hold differences, first all low and then all high bytes.
class SceneFile {
 public:
  explicit SceneFile(const std::string& packed) {
    size_t size = 0;
    void* data = tinfl_decompress_mem_to_heap(packed.data(), packed.size(), &size, TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (!data) Fail("the scene is damaged");
    bytes_.assign(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    mz_free(data);
  }
  template <typename T>
  T Read() {
    T v;
    std::memcpy(&v, Take(sizeof v), sizeof v);
    return v;
  }
  void Rows(size_t count) { count_ = count; }
  std::vector<float> Places(float steps) {
    const uint8_t *low = Take(count_), *high = Take(count_);
    std::vector<float> v(count_);
    uint16_t last = 0;
    for (size_t i = 0; i < count_; ++i) last = uint16_t(last + low[i] + high[i] * 256), v[i] = float(int16_t(last)) / steps;
    return v;
  }
  std::vector<float> Bytes(float steps) {
    const uint8_t* from = Take(count_);
    std::vector<float> v(count_);
    for (size_t i = 0; i < count_; ++i) v[i] = float(from[i]) / steps;
    return v;
  }
  // From very dark to far brighter than white, in even steps for the eye.
  std::vector<float> Lights() {
    std::vector<float> v = Bytes(1);
    for (float& light : v) light = light == 0 ? 0 : std::exp2(light / 11 - 14);
    return v;
  }

 private:
  const uint8_t* Take(size_t size) {
    if (size > bytes_.size() - at_) Fail("the scene is too short");
    at_ += size;
    return bytes_.data() + at_ - size;
  }
  std::vector<uint8_t> bytes_;
  size_t at_ = 0, count_ = 0;
};

std::vector<Line> ReadLines(SceneFile& scene) {
  std::vector<Line> lines(scene.Read<uint32_t>());
  scene.Rows(lines.size());
  std::vector<float> place[7], light[6], alpha[2];
  for (int i = 0; i < 7; ++i) place[i] = scene.Places(i < 6 ? 60 : 200);
  for (auto& column : light) column = scene.Lights();
  for (auto& column : alpha) column = scene.Bytes(255);
  for (size_t i = 0; i < lines.size(); ++i) {
    lines[i] = {{place[0][i], place[1][i], place[2][i]}, {place[3][i], place[4][i], place[5][i]}, place[6][i],
                {light[0][i], light[1][i], light[2][i]}, {light[3][i], light[4][i], light[5][i]}, alpha[0][i], alpha[1][i]};
  }
  return lines;
}

// The ships and enemies: which shape, and where it is.
void ReadShapes(SceneFile& scene, ShapeFile& shapes, std::vector<Line>& lines) {
  for (uint32_t i = 0, count = scene.Read<uint32_t>(); i < count; ++i) {
    const uint8_t entry = scene.Read<uint8_t>(), picture = scene.Read<uint8_t>();
    const Matrix place = scene.Read<Matrix>();
    for (Line line : shapes.Lines(entry, picture)) {
      constexpr float kLight = 18, kHalfWidth = 1.1f;
      line.from = Apply(place, line.from), line.to = Apply(place, line.to), line.half_width = kHalfWidth;
      line.color_from = line.color_to = line.color_from * kLight;
      lines.push_back(line);
    }
  }
}

// The colors that lie over the arena, very coarse.
Image ReadLight(SceneFile& scene, int width, int height) {
  Image light(width, height);
  const auto next = [&] { const float v = float(scene.Read<uint8_t>()) / 255; return v * v * 16; };
  for (Color& c : light.pixels) c.r = next(), c.g = next(), c.b = next();
  return light;
}

constexpr float kFloor = -6;  // the grid lies a little deeper than the ships

void DrawGrid(Image& image, SceneFile& scene, const Image& light) {
  scene.Rows(scene.Read<uint32_t>());
  const auto x1 = scene.Places(60), y1 = scene.Places(60), x2 = scene.Places(60), y2 = scene.Places(60), bright = scene.Bytes(40);
  std::vector<Quad<4>> quads;  // place in the light, brightness, place across the line
  for (size_t i = 0; i < x1.size(); ++i) {
    constexpr float kHalfWidth = 0.84375f, kAcross = 1.125f;
    const float dx = x2[i] - x1[i], dy = y2[i] - y1[i], length = std::max(std::hypot(dx, dy), 1e-6f);
    const auto corner = [&](float x, float y, float side) {
      x -= dy / length * side * kHalfWidth, y += dx / length * side * kHalfWidth;
      const Point s = Project({x, y, kFloor});
      return Corner<4>{s.x, s.y, {x / 600 + 0.5f, y / -400 + 0.5f, bright[i], side * kAcross}};
    };
    quads.push_back({corner(x1[i], y1[i], -1), corner(x1[i], y1[i], 1), corner(x2[i], y2[i], 1), corner(x2[i], y2[i], -1)});
  }
  Fill(image, quads, [&](const std::array<float, 4>& v) {
    const Color c = light.Sample(v[0], v[1], true) * v[2];
    return Color{std::min(c.r * c.r, 16.0f), std::min(c.g * c.g, 16.0f), std::min(c.b * c.b, 16.0f)} * Cube(Limit(1 - std::abs(v[3])));
  });
}

void DrawStars(Image& image, SceneFile& scene) {
  scene.Rows(scene.Read<uint32_t>());
  const auto x = scene.Places(4), y = scene.Places(4), z = scene.Places(4), r = scene.Lights(), g = scene.Lights(), b = scene.Lights();
  for (size_t i = 0; i < x.size(); ++i) {
    constexpr float kSize = 9;
    const Point at = Project({x[i], y[i], z[i]});
    for (int py = std::max(0, int(at.y - kSize / 2)); py < std::min(kHeight, int(at.y + kSize / 2) + 1); ++py) {
      for (int px = std::max(0, int(at.x - kSize / 2)); px < std::min(kWidth, int(at.x + kSize / 2) + 1); ++px) {
        const auto near = [&](float a, float to) { return std::max(0.0f, 1 - std::abs(a + 0.5f - to) / (kSize / 3)); };
        image.At(px, py) += Color{r[i], g[i], b[i]} * (near(float(px), at.x) * near(float(py), at.y));
      }
    }
  }
}

// The border of the arena glows in the colors that are near it.
void DrawBorder(Image& image, SceneFile& scene, const Image& light) {
  std::vector<Quad<3>> quads(scene.Read<uint32_t>());  // place in the light, place across the border
  for (auto& quad : quads) {
    for (int i = 0; i < 4; ++i) {
      const auto [x, y, u, v] = scene.Read<std::array<float, 4>>();
      const Point s = Project({x, y, kFloor});
      quad[i] = {s.x, s.y, {u, v, i == 0 || i == 3 ? -1.0f : 1.0f}};
    }
  }
  Fill(image, quads, [&](const std::array<float, 3>& v) {
    Color sum = light.Sample(v[0], v[1], true);
    for (int i = -5; i <= 5; i += 2) sum += light.Sample(v[0] + 0.05f * float(i), v[1], true) + light.Sample(v[0], v[1] + 0.05f * float(i), true);
    return Color{std::max(sum.r - 0.05f, 0.0f), std::max(sum.g - 0.05f, 0.0f), std::max(sum.b - 0.05f, 0.0f)} * (0.5f * Limit(1 - 2 * std::abs(v[2])));
  });
}

// ---- The picture

// The display makes dark parts darker. In and out from 0 to 255.
uint8_t Shown(float v) {
  constexpr float kCurve[][2] = {{0, 0}, {4, 1.5f}, {12, 3}, {20, 5.5f}, {28, 9}, {36, 14}, {44, 21}, {52, 29}, {60, 37}, {68, 45}, {76, 53}, {84, 61}, {100, 77}, {116, 93}, {132, 111},
                                 {148, 127.5f}, {164, 145}, {180, 163}, {196, 180}, {212, 200}, {228, 219}, {244, 239}, {255, 255}};
  size_t i = 1;
  while (i + 1 < std::size(kCurve) && kCurve[i][0] < v) ++i;
  const auto &a = kCurve[i - 1], &b = kCurve[i];
  return uint8_t(std::lround(std::lerp(a[1], b[1], (v - a[0]) / (b[0] - a[0]))));
}

Pixels Compose(const Image& back, const Image& front) {
  const Image back_glow = Glow(back), front_glow = Glow(front);
  Pixels out{kWidth, kRows, std::vector<uint8_t>(size_t(kWidth) * kRows * 4, 255)};
  Parallel(kRows, [&](int row) {
    uint8_t* to = &out.rgba[size_t(row) * kWidth * 4];
    const size_t line = size_t(row + kTop) * kWidth;
    for (int x = 0; x < kWidth; ++x, to += 4) {
      const float u = (float(x) + 0.5f) / kWidth, v = (float(row + kTop) + 0.5f) / kHeight;
      const Color b = back.pixels[line + x] * 0.2f + back_glow.Sample(u, v) * 0.1f, f = front.pixels[line + x] * 0.2f + front_glow.Sample(u, v) * 0.1f;
      // Behind the front and its glow the game takes the background away.
      constexpr float kLeft = 0.15f * 0.15f * 0.15f;
      const float covered = Limit(0.75f * (Limit(f.r) + Limit(f.g) + Limit(f.b)));
      const auto mix = [&](float front_light, float back_light) {
        return Shown(255 * std::sqrt(std::lerp(Limit(front_light + back_light), Limit(front_light + back_light * kLeft), covered)));
      };
      to[0] = mix(f.r, b.r), to[1] = mix(f.g, b.g), to[2] = mix(f.b, b.b);
    }
  });
  return out;
}
}  // namespace

std::optional<Pixels> DrawBackground(const std::string& packed_scene, const std::string& data) try {
  SceneFile scene(packed_scene);
  ShapeFile shapes(data);
  const std::vector<Line> sparks = ReadLines(scene), points = ReadLines(scene);
  std::vector<Line> ships = ReadLines(scene);
  ReadShapes(scene, shapes, ships);
  const Image light = ReadLight(scene, 150, 100), border_light = ReadLight(scene, 18, 12);

  Image back(kWidth, kHeight), front(kWidth, kHeight);
  DrawStars(back, scene);
  DrawGrid(back, scene, light);
  DrawBorder(back, scene, border_light);
  Fill(back, Bodies(sparks), [](const std::array<float, 5>& v) { return LineLight(v) * (4 * (2 - v[3] * v[3])); });
  DrawLines(back, points);
  DrawLines(front, ships);
  return Compose(back, front);
} catch (const std::exception& e) {
  REXLOG_WARN("Steam: the background picture was not drawn: {}", e.what());
  return {};
}

}  // namespace gw2::steam
