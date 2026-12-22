// Linux drawing adapter for the procedural texture and glyph bakers.
#pragma once

#include <epoxy/gl.h>
#include <SDL.h>
#include <pango/pangocairo.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>

struct CGPoint { double x, y; };
struct CGSize { double width, height; };
struct CGRect { CGPoint origin; CGSize size; };
static inline CGRect CGRectMake(double x, double y, double w, double h) { return {{x, y}, {w, h}}; }

enum CGColorSpaceRef { DeviceGray, DeviceRGB };
static inline CGColorSpaceRef CGColorSpaceCreateDeviceGray() { return DeviceGray; }
static inline CGColorSpaceRef CGColorSpaceCreateDeviceRGB() { return DeviceRGB; }
static inline void CGColorSpaceRelease(CGColorSpaceRef) {}
enum { kCGImageAlphaNone, kCGImageAlphaPremultipliedLast };

struct LinuxBitmap {
  cairo_t *cr;
  uint8_t *pixels;
  int width, height, stride;
  bool gray;
};
using CGContextRef = LinuxBitmap *;

static inline CGContextRef CGBitmapContextCreate(void *pixels, int w, int h, int, int stride, CGColorSpaceRef cs, int) {
  // Cairo's RGB24 lets black stencil cuts paint over white with normal coverage.
  const bool gray = cs == DeviceGray;
  auto *surface = gray ? cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h)
                       : cairo_image_surface_create_for_data(static_cast<uint8_t *>(pixels), CAIRO_FORMAT_ARGB32, w, h, stride);
  auto *cr = cairo_create(surface);
  cairo_surface_destroy(surface);
  if (cairo_status(cr) != CAIRO_STATUS_SUCCESS) {
    fprintf(stderr, "Could not create a procedural bitmap: %s\n", cairo_status_to_string(cairo_status(cr)));
    std::exit(EXIT_FAILURE);
  }
  // The game draws bottom-up and uploads top-row-first, just as on macOS.
  cairo_translate(cr, 0, h);
  cairo_scale(cr, 1, -1);
  cairo_set_line_width(cr, 1);
  return new LinuxBitmap{cr, static_cast<uint8_t *>(pixels), w, h, stride, gray};
}
static inline void CGContextRelease(CGContextRef g) {
  auto *surface = cairo_get_target(g->cr);
  cairo_surface_flush(surface);
  const auto *data = cairo_image_surface_get_data(surface);
  const int stride = cairo_image_surface_get_stride(surface);
  for (int y = 0; y < g->height; y++) {
    const uint8_t *src = data + y * stride;
    uint8_t *dst = g->pixels + y * g->stride;
    for (int x = 0; x < g->width; x++, src += 4) {
      uint32_t argb;
      std::memcpy(&argb, src, sizeof argb);
      const uint8_t r = argb >> 16, green = argb >> 8, b = argb;
      if (g->gray) {
        *dst++ = (54 * r + 183 * green + 19 * b + 128) >> 8;
      } else {
        // Keep the premultiplied channels for Atlas::finish to unpremultiply.
        *dst++ = r;
        *dst++ = green;
        *dst++ = b;
        *dst++ = argb >> 24;
      }
    }
  }
  cairo_destroy(g->cr);
  delete g;
}

static constexpr auto kCGLineCapRound = CAIRO_LINE_CAP_ROUND;
static constexpr auto kCGBlendModeClear = CAIRO_OPERATOR_CLEAR;
static inline void CGContextSetRGBFillColor(CGContextRef g, double r, double green, double b, double a) {
  cairo_set_source_rgba(g->cr, r, green, b, a);
}
// Paint::col always sets the same color for fills and strokes.
static inline void CGContextSetRGBStrokeColor(CGContextRef g, double r, double green, double b, double a) {
  CGContextSetRGBFillColor(g, r, green, b, a);
}
static inline void CGContextSetGrayFillColor(CGContextRef g, double v, double a) { CGContextSetRGBFillColor(g, v, v, v, a); }
static inline void CGContextSetBlendMode(CGContextRef g, cairo_operator_t op) { cairo_set_operator(g->cr, op); }
static inline void CGContextSetLineWidth(CGContextRef g, double w) { cairo_set_line_width(g->cr, w); }
static inline void CGContextSetLineCap(CGContextRef g, cairo_line_cap_t cap) { cairo_set_line_cap(g->cr, cap); }
static inline void CGContextSaveGState(CGContextRef g) { cairo_save(g->cr); }
static inline void CGContextRestoreGState(CGContextRef g) { cairo_restore(g->cr); }
static inline void CGContextTranslateCTM(CGContextRef g, double x, double y) { cairo_translate(g->cr, x, y); }
static inline void CGContextScaleCTM(CGContextRef g, double x, double y) { cairo_scale(g->cr, x, y); }
static inline void CGContextMoveToPoint(CGContextRef g, double x, double y) { cairo_new_sub_path(g->cr); cairo_move_to(g->cr, x, y); }
static inline void CGContextAddLineToPoint(CGContextRef g, double x, double y) { cairo_line_to(g->cr, x, y); }
static inline void CGContextAddQuadCurveToPoint(CGContextRef g, double x, double y, double endX, double endY) {
  double startX, startY;
  cairo_get_current_point(g->cr, &startX, &startY);
  cairo_curve_to(g->cr, (startX + 2 * x) / 3, (startY + 2 * y) / 3, (endX + 2 * x) / 3, (endY + 2 * y) / 3, endX, endY);
}
static inline void CGContextClosePath(CGContextRef g) { cairo_close_path(g->cr); }
static inline void CGContextFillPath(CGContextRef g) { cairo_fill(g->cr); }
static inline void CGContextStrokePath(CGContextRef g) { cairo_stroke(g->cr); }

static inline void linuxRect(CGContextRef g, CGRect r) {
  cairo_new_path(g->cr);
  cairo_rectangle(g->cr, r.origin.x, r.origin.y, r.size.width, r.size.height);
}
static inline void CGContextFillRect(CGContextRef g, CGRect r) { linuxRect(g, r); cairo_fill(g->cr); }
static inline void CGContextStrokeRect(CGContextRef g, CGRect r) { linuxRect(g, r); cairo_stroke(g->cr); }
static inline void CGContextClipToRect(CGContextRef g, CGRect r) { linuxRect(g, r); cairo_clip(g->cr); }
static inline void CGContextClearRect(CGContextRef g, CGRect r) {
  cairo_save(g->cr);
  cairo_set_operator(g->cr, CAIRO_OPERATOR_CLEAR);
  CGContextFillRect(g, r);
  cairo_restore(g->cr);
}
static inline void linuxEllipse(CGContextRef g, CGRect r) {
  const double rx = r.size.width / 2, ry = r.size.height / 2;
  cairo_new_path(g->cr);
  if (rx <= 0 || ry <= 0) return;
  cairo_save(g->cr);
  cairo_translate(g->cr, r.origin.x + rx, r.origin.y + ry);
  cairo_scale(g->cr, rx, ry);
  cairo_arc(g->cr, 0, 0, 1, 0, 6.283185307179586);
  cairo_close_path(g->cr);
  cairo_restore(g->cr);
}
static inline void CGContextFillEllipseInRect(CGContextRef g, CGRect r) { linuxEllipse(g, r); cairo_fill(g->cr); }
static inline void CGContextStrokeEllipseInRect(CGContextRef g, CGRect r) { linuxEllipse(g, r); cairo_stroke(g->cr); }

// Pango resolves the locally installed typefaces, including missing characters in signs.
static inline PangoFontDescription *linuxFont(const char *name, double size) {
  using Entry = const char *[2];
  static const Entry fonts[] = {
      {"HelveticaNeue-CondensedBlack", "QTHelvetCnd-Black,DejaVu Sans Ultra-Bold Condensed"},
      {"HelveticaNeue-CondensedBold", "DejaVu Sans Bold Condensed"},
      {"Helvetica-Bold", "Liberation Sans,Arial,Sans Bold"},
      {"MarkerFelt-Wide", "QTMagicMarker,DejaVu Sans Bold"},
      {"Impact", "Anton,Liberation Sans Narrow,Sans Bold"},
      {"Futura-CondensedExtraBold", "League Spartan,DejaVu Sans Bold Condensed"},
      {"Copperplate-Bold", "Cinzel,Liberation Serif Bold"},
      {"BrushScriptMT", "TeX Gyre Chorus,URW Chancery L,Sans Italic"},
      {"Rockwell-Bold", "Roboto Slab,DejaVu Serif Bold"},
      {"Chalkduster", "QTMagicMarker,DejaVu Sans Bold"},
      {"Menlo-Bold", "DejaVu Sans Mono,Monospace Bold"},
      {"DINCondensed-Bold", "Roboto Condensed,DejaVu Sans Bold Condensed"}};
  const char *desc = "Sans Bold";
  for (const auto &font : fonts)
    if (!std::strcmp(name, font[0])) {
      desc = font[1];
      break;
    }
  auto *fd = pango_font_description_from_string(desc);
  pango_font_description_set_absolute_size(fd, size * PANGO_SCALE);
  return fd;
}

static inline PangoLayout *linuxLayout(cairo_t *cr, PangoFontDescription *fd) {
  auto *layout = pango_cairo_create_layout(cr);
  pango_layout_set_font_description(layout, fd);
  pango_layout_set_single_paragraph_mode(layout, TRUE);
  pango_context_set_round_glyph_positions(pango_layout_get_context(layout), FALSE);
  return layout;
}

static inline void linuxPaintText(CGContextRef g, const char *s, const char *font, double size, double x, double y,
                                  unsigned color, double maxWidth, int align, unsigned outlineColor, double outline, double rot) {
  if (!*s || size <= 0 || maxWidth <= 0) return;
  auto *cr = g->cr;
  cairo_save(cr);
  cairo_translate(cr, x, y);
  cairo_rotate(cr, rot);
  cairo_scale(cr, 1, -1);
  auto *fd = linuxFont(font, size);
  auto *layout = linuxLayout(cr, fd);
  pango_layout_set_text(layout, s, -1);
  int width;
  pango_layout_get_size(layout, &width, nullptr);
  if (width > maxWidth * PANGO_SCALE) {
    pango_font_description_set_absolute_size(fd, size * (maxWidth * PANGO_SCALE / width) * PANGO_SCALE);
    pango_layout_set_font_description(layout, fd);
    pango_layout_get_size(layout, &width, nullptr);
  }
  const double w = double(width) / PANGO_SCALE;
  pango_layout_set_text(layout, "H", 1);
  PangoRectangle ink;
  pango_layout_get_extents(layout, &ink, nullptr);
  const double cap = double(pango_layout_get_baseline(layout) - ink.y) / PANGO_SCALE;
  pango_layout_set_text(layout, s, -1);
  const double baseline = double(pango_layout_get_baseline(layout)) / PANGO_SCALE;
  cairo_new_path(cr);
  cairo_move_to(cr, align < 0 ? 0 : align > 0 ? -w : -w / 2, cap / 2 - baseline);
  pango_cairo_layout_path(cr, layout);
  auto source = [cr](unsigned c) { cairo_set_source_rgb(cr, (c >> 16 & 255) / 255., (c >> 8 & 255) / 255., (c & 255) / 255.); };
  if (outline > 0) {
    source(outlineColor);
    cairo_set_line_width(cr, outline);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_stroke_preserve(cr);
  }
  source(color);
  cairo_fill(cr);
  g_object_unref(layout);
  pango_font_description_free(fd);
  cairo_restore(cr);
}

// Bake reusable outlines on the main thread. SDF jobs only read those paths,
// so they can keep using the game's existing parallel rasterization.
using UniChar = uint16_t;
using CGGlyph = uint16_t;
enum { kCTFontOrientationHorizontal };
struct LinuxGlyph {
  cairo_path_t *path = nullptr;
  CGRect bounds{};
  double advance = 0;
};
struct LinuxFont {
  LinuxGlyph glyphs[128];
};
using CTFontRef = LinuxFont *;

static inline CTFontRef glyphFont(const char *name, double size) {
  auto *surface = cairo_recording_surface_create(CAIRO_CONTENT_ALPHA, nullptr);
  auto *cr = cairo_create(surface);
  cairo_surface_destroy(surface);
  auto *fd = linuxFont(name, size);
  auto *layout = linuxLayout(cr, fd);
  auto *font = new LinuxFont{};
  for (int c = 32; c < 127; c++) {
    const char ch = static_cast<char>(c);
    pango_layout_set_text(layout, &ch, 1);
    const double baseline = double(pango_layout_get_baseline(layout)) / PANGO_SCALE;
    int width;
    pango_layout_get_size(layout, &width, nullptr);
    cairo_new_path(cr);
    cairo_move_to(cr, 0, -baseline);
    pango_cairo_layout_path(cr, layout);
    double x0, y0, x1, y1;
    cairo_path_extents(cr, &x0, &y0, &x1, &y1);
    font->glyphs[c] = {cairo_copy_path(cr), CGRectMake(x0, -y1, x1 - x0, y1 - y0), double(width) / PANGO_SCALE};
  }
  g_object_unref(layout);
  pango_font_description_free(fd);
  cairo_destroy(cr);
  return font;
}
static inline void releaseGlyphFont(CTFontRef font) {
  for (const auto &glyph : font->glyphs)
    if (glyph.path) cairo_path_destroy(glyph.path);
  delete font;
}
static inline double CTFontGetCapHeight(CTFontRef f) { return f->glyphs['H'].bounds.size.height; }
static inline void CTFontGetGlyphsForCharacters(CTFontRef, const UniChar *u, CGGlyph *g, int n) {
  for (int i = 0; i < n; i++) g[i] = u[i] >= 32 && u[i] < 127 ? u[i] : '?';
}
static inline void CTFontGetBoundingRectsForGlyphs(CTFontRef f, int, const CGGlyph *g, CGRect *r, int n) {
  for (int i = 0; i < n; i++) r[i] = f->glyphs[g[i]].bounds;
}
static inline void CTFontGetAdvancesForGlyphs(CTFontRef f, int, const CGGlyph *g, CGSize *ad, int n) {
  for (int i = 0; i < n; i++) ad[i] = {f->glyphs[g[i]].advance, 0};
}
static inline void CTFontDrawGlyphs(CTFontRef f, const CGGlyph *g, const CGPoint *p, int n, CGContextRef ctx) {
  auto *cr = ctx->cr;
  cairo_new_path(cr);
  for (int i = 0; i < n; i++) {
    cairo_save(cr);
    cairo_translate(cr, p[i].x, p[i].y);
    cairo_scale(cr, 1, -1);
    cairo_append_path(cr, f->glyphs[g[i]].path);
    cairo_restore(cr);
  }
  cairo_fill(cr);
}
