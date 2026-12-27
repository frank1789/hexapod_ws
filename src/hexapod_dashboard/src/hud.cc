/**
 * @file hud.cc
 * @brief What is drawn over the picture of the camera.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/hud.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <format>
#include <numbers>
#include <stdexcept>
#include <utility>

namespace hexapod::dashboard {

namespace {

/** @brief The height the sizes below were drawn for. */
constexpr double kReferenceHeight{480.0};

constexpr Colour kGreen{.r = 0.2, .g = 1.0, .b = 0.4};
constexpr Colour kRed{.r = 1.0, .g = 0.25, .b = 0.2};
constexpr Colour kAmber{.r = 1.0, .g = 0.75, .b = 0.1};
constexpr Colour kWhite{.r = 1.0, .g = 1.0, .b = 1.0};
constexpr Colour kNone{.a = 0.0};

constexpr double kMargin{12.0};
constexpr double kTextSize{16.0};
constexpr double kLineHeight{20.0};
constexpr double kThickness{1.5};
/** @brief The line of text, counted from the top, that says the size and the rate of the camera. */
constexpr double kCameraRow{3.0};

constexpr double kReticleGap{6.0};
constexpr double kReticleArm{16.0};

/** @brief Degrees shown on either side of the heading. */
constexpr double kTapeHalfSpan{45.0};
constexpr double kTapeHalfWidth{120.0};
constexpr double kTapeTop{30.0};
constexpr double kTapeStep{15.0};
constexpr double kTickHeight{8.0};
constexpr double kTurn{360.0};
/** @brief Half the width of a three digit label, so that it sits on its tick. */
constexpr double kLabelHalfWidth{12.0};
/** @brief Between a label of the tape and its tick. */
constexpr double kLabelGap{2.0};

constexpr double kStickDiameter{56.0};
constexpr double kStickDot{8.0};

/** @brief Width a character takes at size 1, to place text from the right edge. */
constexpr double kCharacterWidth{0.6};

/** @brief Draws at the scale of one picture. */
class Canvas {
 public:
  Canvas(const double t_width, const double t_height)
      : width_{t_width}, height_{t_height}, scale_{t_height / kReferenceHeight} {}

  [[nodiscard]] double width() const { return width_; }
  [[nodiscard]] double height() const { return height_; }
  [[nodiscard]] double Scaled(const double t_length) const { return t_length * scale_; }

  void Line(const Point t_from, const Point t_to, const Colour t_colour) {
    hud_.lines.push_back({.from = t_from, .to = t_to, .colour = t_colour, .thickness = Scaled(kThickness)});
  }

  void Circle(const Point t_centre, const double t_diameter, const Colour t_outline, const Colour t_fill) {
    hud_.circles.push_back({.centre = t_centre,
                            .diameter = t_diameter,
                            .outline = t_outline,
                            .fill = t_fill,
                            .thickness = Scaled(kThickness)});
  }

  void Text(const Point t_position, std::string t_text, const Colour t_colour) {
    hud_.texts.push_back(
        {.position = t_position, .text = std::move(t_text), .size = Scaled(kTextSize), .colour = t_colour});
  }

  /** @brief Text that ends at the right margin. */
  void TextFromRight(const double t_y, std::string t_text, const Colour t_colour) {
    const double length = static_cast<double>(t_text.size()) * Scaled(kTextSize) * kCharacterWidth;
    Text({.x = width_ - Scaled(kMargin) - length, .y = t_y}, std::move(t_text), t_colour);
  }

  [[nodiscard]] Hud Take() { return std::move(hud_); }

 private:
  double width_;
  double height_;
  double scale_;
  Hud hud_;
};

/** @brief An angle in degrees from 0 up to 360, clockwise from above as a compass counts. */
double Heading(const double t_yaw) {
  const double degrees = std::fmod(-t_yaw * kTurn / (2.0 * std::numbers::pi), kTurn);
  return degrees < 0.0 ? degrees + kTurn : degrees;
}

void DrawReticle(Canvas& t_canvas) {
  const Point centre{.x = t_canvas.width() / 2.0, .y = t_canvas.height() / 2.0};
  const double gap = t_canvas.Scaled(kReticleGap);
  const double arm = t_canvas.Scaled(kReticleGap + kReticleArm);
  t_canvas.Line({.x = centre.x - arm, .y = centre.y}, {.x = centre.x - gap, .y = centre.y}, kGreen);
  t_canvas.Line({.x = centre.x + gap, .y = centre.y}, {.x = centre.x + arm, .y = centre.y}, kGreen);
  t_canvas.Line({.x = centre.x, .y = centre.y - arm}, {.x = centre.x, .y = centre.y - gap}, kGreen);
  t_canvas.Line({.x = centre.x, .y = centre.y + gap}, {.x = centre.x, .y = centre.y + arm}, kGreen);
}

void DrawHeadingTape(Canvas& t_canvas, const double t_heading) {
  const double middle = t_canvas.width() / 2.0;
  const double top = t_canvas.Scaled(kTapeTop);
  const double half_width = t_canvas.Scaled(kTapeHalfWidth);
  const double tick = t_canvas.Scaled(kTickHeight);
  const double pointer_end = top + (2.0 * tick);
  const double label_row = top - tick - t_canvas.Scaled(kLabelGap);
  t_canvas.Line({.x = middle - half_width, .y = top}, {.x = middle + half_width, .y = top}, kGreen);
  t_canvas.Line({.x = middle, .y = top}, {.x = middle, .y = pointer_end}, kWhite);

  const auto first = static_cast<std::int64_t>(std::ceil((t_heading - kTapeHalfSpan) / kTapeStep));
  const auto last = static_cast<std::int64_t>(std::floor((t_heading + kTapeHalfSpan) / kTapeStep));
  for (std::int64_t step = first; step <= last; ++step) {
    const double mark = static_cast<double>(step) * kTapeStep;
    const double across = middle + ((mark - t_heading) / kTapeHalfSpan * half_width);
    t_canvas.Line({.x = across, .y = top - tick}, {.x = across, .y = top}, kGreen);
    const double shown = std::fmod(mark + kTurn, kTurn);
    t_canvas.Text({.x = across - t_canvas.Scaled(kLabelHalfWidth), .y = label_row}, std::format("{:03.0f}", shown),
                  kGreen);
  }
}

void DrawGate(Canvas& t_canvas, const Readings& t_readings) {
  const double left = t_canvas.Scaled(kMargin);
  const double first_row = t_canvas.Scaled(kMargin + kLineHeight);
  const double second_row = first_row + t_canvas.Scaled(kLineHeight);
  if (!t_readings.armed) {
    t_canvas.Text({.x = left, .y = first_row}, "BRIDGE SILENT", kAmber);
  } else if (*t_readings.armed) {
    t_canvas.Text({.x = left, .y = first_row}, "ARMED", kRed);
  } else {
    t_canvas.Text({.x = left, .y = first_row}, "STOPPED", kGreen);
  }
  if (!t_readings.servo_ready) {
    t_canvas.Text({.x = left, .y = second_row}, "SERVOS ABSENT", kAmber);
  } else if (*t_readings.servo_ready) {
    t_canvas.Text({.x = left, .y = second_row}, "SERVOS READY", kWhite);
  } else {
    t_canvas.Text({.x = left, .y = second_row}, "SERVOS NOT READY", kAmber);
  }
}

/** @brief Under the two lines of the gate: `640x480 · 30 Hz`. */
void DrawCamera(Canvas& t_canvas, const std::optional<CameraReading>& t_camera) {
  const Point place{.x = t_canvas.Scaled(kMargin), .y = t_canvas.Scaled(kMargin + (kCameraRow * kLineHeight))};
  if (!t_camera) {
    t_canvas.Text(place, "CAMERA SILENT", kAmber);
    return;
  }
  if (const bool usable = std::isfinite(t_camera->rate_hz) && t_camera->rate_hz >= 0.0; !usable) {
    t_canvas.Text(place, "CAMERA UNREADABLE", kAmber);
    return;
  }
  t_canvas.Text(place, std::format("{}x{} \u00b7 {:.0f} Hz", t_camera->width, t_camera->height, t_camera->rate_hz),
                kWhite);
}

void DrawWalk(Canvas& t_canvas, const std::optional<WalkReading>& t_walk) {
  const double first_row = t_canvas.Scaled(kMargin + kLineHeight);
  const double second_row = first_row + t_canvas.Scaled(kLineHeight);
  const double third_row = second_row + t_canvas.Scaled(kLineHeight);
  if (!t_walk) {
    t_canvas.TextFromRight(first_row, "GAIT SILENT", kAmber);
    return;
  }
  std::string gait = t_walk->gait;
  std::ranges::transform(gait, gait.begin(),
                         [](const unsigned char t_letter) { return static_cast<char>(std::toupper(t_letter)); });
  t_canvas.TextFromRight(first_row, t_walk->selected == t_walk->gait ? gait : gait + " > " + t_walk->selected, kWhite);
  t_canvas.TextFromRight(second_row, std::format("SPEED x{:.2f}", t_walk->pace), kWhite);
  t_canvas.TextFromRight(third_row, t_walk->walking ? "WALKING" : "STANDING", t_walk->walking ? kGreen : kWhite);

  DrawHeadingTape(t_canvas, Heading(t_walk->yaw));
  const Point way{.x = (t_canvas.width() / 2.0) - t_canvas.Scaled(kTapeHalfWidth),
                  .y = t_canvas.height() - t_canvas.Scaled(kMargin)};
  t_canvas.Text(way, std::format("AHEAD {:+.2f} m  LEFT {:+.2f} m", t_walk->x, t_walk->y), kWhite);
}

void DrawStick(Canvas& t_canvas, const Point t_centre, const double t_across, const double t_up) {
  const double diameter = t_canvas.Scaled(kStickDiameter);
  t_canvas.Circle(t_centre, diameter, kGreen, kNone);
  const double reach = diameter / 2.0;
  // Up on the stick is up in the picture, where y grows downwards.
  const Point dot{.x = t_centre.x + (std::clamp(t_across, -1.0, 1.0) * reach),
                  .y = t_centre.y - (std::clamp(t_up, -1.0, 1.0) * reach)};
  t_canvas.Circle(dot, t_canvas.Scaled(kStickDot), kWhite, kWhite);
}

void DrawSticks(Canvas& t_canvas, const std::optional<SticksReading>& t_sticks) {
  const double half_ring = kStickDiameter / 2.0;
  const double inset = t_canvas.Scaled(kMargin + half_ring);
  const double row = t_canvas.height() - inset;
  const Point warning{.x = t_canvas.Scaled(kMargin), .y = t_canvas.height() - t_canvas.Scaled(kMargin)};
  if (!t_sticks) {
    t_canvas.Text(warning, "NO JOYPAD", kAmber);
    return;
  }
  const bool usable = std::isfinite(t_sticks->left_x) && std::isfinite(t_sticks->left_y) &&
                      std::isfinite(t_sticks->right_x) && std::isfinite(t_sticks->right_y);
  if (!usable) {
    t_canvas.Text(warning, "JOYPAD UNREADABLE", kAmber);
    return;
  }
  DrawStick(t_canvas, {.x = inset, .y = row}, t_sticks->left_x, t_sticks->left_y);
  DrawStick(t_canvas, {.x = t_canvas.width() - inset, .y = row}, t_sticks->right_x, t_sticks->right_y);
}

}  // namespace

Hud ComposeHud(const double t_width, const double t_height, const Readings& t_readings) {
  if (const bool usable = t_width > 0.0 && t_height > 0.0; !usable) {
    throw std::invalid_argument("the picture needs a width and a height above zero");
  }
  Canvas canvas{t_width, t_height};
  DrawReticle(canvas);
  DrawGate(canvas, t_readings);
  DrawCamera(canvas, t_readings.camera);
  DrawWalk(canvas, t_readings.walk);
  DrawSticks(canvas, t_readings.sticks);
  return canvas.Take();
}

}  // namespace hexapod::dashboard
