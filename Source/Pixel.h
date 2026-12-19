#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// A 640 x 410 pixel canvas, shown at 2x with nearest neighbour, plus crisp text drawn on top at full size.
// The drawing parts follow the dvd.gear look: brushed chassis, sunken screwed panels, cylinder knobs, black glass.
namespace px
{
constexpr int W = 640, H = 410;

namespace col
{
constexpr juce::uint32 desk = 0xff0000aa, dot = 0xff3333cc, ink = 0xff000000, red = 0xffaa0000, redh = 0xffff5555,
    white = 0xffffffff, m1 = 0xffe8e8e8, m2 = 0xffc0c0c0, m3 = 0xff9c9c9c, m4 = 0xff6a6a6a, m5 = 0xff2c2c2c,
    grey = 0xff8c8c8c, lcd = 0xff0e0e0e, dimw = 0xffb8b8b8, cyan = 0xff00aaaa, mag = 0xffaa00aa, green = 0xff00aa00,
    orange = 0xffff8800, blue = 0xff5555ff, yel = 0xffffcc00, silk = 0xff1a1a1a;
}

enum class Face { mono, monoMedium, monoBold, sans, sansBold };

struct Text
{
    juce::String text;
    float x, y, size;
    juce::uint32 colour;
    Face face;
    int align; // -1 left, 0 centre, 1 right
};

class Canvas
{
public:
    // A software image: its pixels stay where they are while we draw. Native images (CoreGraphics on macOS,
    // Direct2D on Windows) only commit writes made while a BitmapData is alive, so the bitmap is held open
    // from begin() to end().
    Canvas() : image(juce::Image::ARGB, W, H, true, juce::SoftwareImageType()) {}

    void begin()
    {
        texts.clear();
        bitmap = std::make_unique<juce::Image::BitmapData>(image, juce::Image::BitmapData::writeOnly);
        pixels = bitmap->data;
        stride = bitmap->lineStride;
        pixelStride = bitmap->pixelStride;
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
                put(x, y, ((x - 2) % 4 == 0 && (y - 2) % 4 == 0) ? col::dot : col::desk);
    }

    void end()
    {
        pixels = nullptr;
        bitmap.reset();
    }

    const juce::Image& picture() const { return image; }
    const std::vector<Text>& labels() const { return texts; }

    static float bayer(int x, int y)
    {
        static constexpr std::array<int, 16> b {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
        return (static_cast<float>(b[static_cast<std::size_t>((y & 3) * 4 + (x & 3))]) + .5f) / 16.0f;
    }
    static float noise(float y) { return std::abs(std::fmod(std::sin(y * 12.9898f) * 43758.5453f, 1.0f)); }

    void p(float fx, float fy, juce::uint32 c)
    {
        const int x = static_cast<int>(std::floor(fx)), y = static_cast<int>(std::floor(fy));
        if (x >= 0 && y >= 0 && x < W && y < H)
            put(x, y, c);
    }
    void sh(float x, float y, float level, juce::uint32 c)
    {
        if (level > bayer(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y))))
            p(x, y, c);
    }
    void rect(float x, float y, float w, float h, juce::uint32 c)
    {
        for (int j = static_cast<int>(y); j < y + h; ++j)
            for (int i = static_cast<int>(x); i < x + w; ++i)
                p(static_cast<float>(i), static_cast<float>(j), c);
    }
    void srect(float x, float y, float w, float h, float level, juce::uint32 c)
    {
        for (int j = static_cast<int>(y); j < y + h; ++j)
            for (int i = static_cast<int>(x); i < x + w; ++i)
                sh(static_cast<float>(i), static_cast<float>(j), level, c);
    }
    void line(float fx0, float fy0, float fx1, float fy1, juce::uint32 c, int dash = 0)
    {
        int x0 = static_cast<int>(fx0), y0 = static_cast<int>(fy0), x1 = static_cast<int>(fx1), y1 = static_cast<int>(fy1);
        const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int e = dx + dy, n = 0;
        for (int guard = 0; guard < 4000; ++guard)
        {
            if (dash == 0 || (n % (dash * 2)) < dash)
                p(static_cast<float>(x0), static_cast<float>(y0), c);
            ++n;
            if (x0 == x1 && y0 == y1)
                break;
            const int e2 = 2 * e;
            if (e2 >= dy) { e += dy; x0 += sx; }
            if (e2 <= dx) { e += dx; y0 += sy; }
        }
    }
    void box(float x, float y, float w, float h, juce::uint32 c)
    {
        line(x, y, x + w - 1, y, c);
        line(x, y + h - 1, x + w - 1, y + h - 1, c);
        line(x, y, x, y + h - 1, c);
        line(x + w - 1, y, x + w - 1, y + h - 1, c);
    }
    void hatch(float x, float y, juce::uint32 c, int gap = 2)
    {
        if (static_cast<int>(y) % gap == 0)
            p(x, y, c);
    }
    void text(const juce::String& s, float x, float y, float size, juce::uint32 c, Face face = Face::mono, int align = -1)
    {
        texts.push_back({s, x, y, size, c, face, align});
    }
    void clearText(float x, float y, float w, float h)
    {
        texts.erase(std::remove_if(texts.begin(), texts.end(), [&](const Text& t)
                    { return t.x >= x - 40 && t.x <= x + w && t.y >= y && t.y <= y + h + 6; }), texts.end());
    }

    // ---------- gear parts ----------
    void metalRow(int j, int x0, int x1, juce::uint32 base)
    {
        const float r = noise(static_cast<float>(j));
        for (int i = x0; i < x1; ++i)
        {
            p(static_cast<float>(i), static_cast<float>(j), base);
            sh(static_cast<float>(i), static_cast<float>(j), .03f + .07f * r, col::m3);
            if (r > .94f)
                sh(static_cast<float>(i), static_cast<float>(j), .18f, col::m1);
        }
    }

    void chassis(int x, int y, int w, int h, int c)
    {
        for (int j = y + 3; j < y + h + 3; ++j)
            for (int i = x + 4; i < x + w + 4; ++i)
            {
                const int cx = std::min({i - x - 4, x + w - 1 - i + 4, 99}), cy = std::min({j - y - 3, y + h - 1 - j + 3, 99});
                if (cx + cy >= c)
                    sh(static_cast<float>(i), static_cast<float>(j), .75f, col::ink);
            }
        for (int j = y; j < y + h; ++j)
        {
            const int cut = std::max(0, c - std::min(j - y, y + h - 1 - j));
            metalRow(j, x + cut, x + w - cut, col::m2);
        }
        const auto L = [this](int a, int b, int cc, int d, juce::uint32 k) { line(static_cast<float>(a), static_cast<float>(b), static_cast<float>(cc), static_cast<float>(d), k); };
        L(x + c, y, x + w - 1 - c, y, col::white); L(x, y + c, x, y + h - 1 - c, col::white); L(x, y + c, x + c, y, col::white);
        L(x + w - 1, y + c, x + w - 1, y + h - 1 - c, col::m4); L(x + c, y + h - 1, x + w - 1 - c, y + h - 1, col::m4);
        L(x + w - 1 - c, y + h - 1, x + w - 1, y + h - 1 - c, col::m4); L(x + w - 1 - c, y, x + w - 1, y + c, col::m4);
        L(x, y + h - 1 - c, x + c, y + h - 1, col::m4);
        L(x + c, y - 1, x + w - 1 - c, y - 1, col::ink); L(x - 1, y + c, x - 1, y + h - 1 - c, col::ink);
        L(x + w, y + c, x + w, y + h - 1 - c, col::ink); L(x + c, y + h, x + w - 1 - c, y + h, col::ink);
        L(x - 1, y + c, x + c, y - 1, col::ink); L(x + w - 1 - c, y - 1, x + w, y + c, col::ink);
        L(x - 1, y + h - 1 - c, x + c, y + h, col::ink); L(x + w, y + h - 1 - c, x + w - 1 - c, y + h, col::ink);
    }

    void screw(int x, int y)
    {
        for (int j = -2; j <= 2; ++j)
            for (int i = -2; i <= 2; ++i)
                if (std::hypot(static_cast<float>(i), static_cast<float>(j)) <= 2.4f)
                    p(static_cast<float>(x + i), static_cast<float>(y + j), (i + j) < 0 ? col::m1 : col::m4);
        line(static_cast<float>(x - 1), static_cast<float>(y + 1), static_cast<float>(x + 1), static_cast<float>(y - 1), col::ink);
    }

    void panel(int x, int y, int w, int h, const juce::String& title, juce::uint32 colour, bool active = false)
    {
        for (int j = y; j < y + h; ++j)
            metalRow(j + 31, x, x + w, col::m2);
        const float X = static_cast<float>(x), Y = static_cast<float>(y), Wd = static_cast<float>(w), Ht = static_cast<float>(h);
        srect(X + 1, Y + 1, Wd - 2, 3, .35f, col::m4);
        srect(X + 1, Y + 1, 2, Ht - 2, .35f, col::m4);
        line(X, Y, X + Wd - 1, Y, col::m4); line(X, Y, X, Y + Ht - 1, col::m4);
        line(X + 1, Y + 1, X + Wd - 2, Y + 1, col::ink); line(X + 1, Y + 1, X + 1, Y + Ht - 2, col::ink);
        line(X + Wd - 1, Y, X + Wd - 1, Y + Ht - 1, col::white); line(X, Y + Ht - 1, X + Wd - 1, Y + Ht - 1, col::white);
        screw(x + 6, y + 6); screw(x + w - 7, y + 6); screw(x + 6, y + h - 7); screw(x + w - 7, y + h - 7);
        if (title.isNotEmpty())
        {
            if (colour != 0)
                rect(X + 12, Y + 5, 3, 10, colour);
            text(title, X + (colour != 0 ? 18.0f : 12.0f), Y + 14, 12.5f, active ? col::red : col::silk, Face::sansBold);
        }
    }

    void glass(float x, float y, float w, float h)
    {
        line(x - 2, y - 2, x + w + 1, y - 2, col::m4); line(x - 2, y - 2, x - 2, y + h + 1, col::m4);
        line(x + w + 1, y - 2, x + w + 1, y + h + 1, col::white); line(x - 2, y + h + 1, x + w + 1, y + h + 1, col::white);
        box(x - 1, y - 1, w + 2, h + 2, col::ink);
        rect(x, y, w, h, col::lcd);
        srect(x, y, w, 2, .3f, col::m5);
    }

    void glare(float x, float y, float w, float h)
    {
        for (int k = 1; k < h - 1; ++k)
        {
            const float a = std::floor(x + w * .72f + static_cast<float>(k) * .55f), b = std::floor(x + w * .78f + static_cast<float>(k) * .55f);
            if (a < x + w - 1 && k % 2 == 0) p(a, y + static_cast<float>(k), col::m5);
            if (b < x + w - 1 && k % 3 == 0) p(b, y + static_cast<float>(k), col::m5);
        }
    }

    void led(float x, float y, bool on, juce::uint32 c = col::red)
    {
        rect(x - 1, y - 1, 6, 6, col::ink);
        rect(x, y, 4, 4, on ? c : col::m5);
        if (on)
            p(x, y, col::white);
    }

    void button(float x, float y, float w, float h, const juce::String& label, bool on, bool hot, float size = 10.0f,
                juce::uint32 colour = col::red)
    {
        rect(x + 1, y + 2, w, h, col::ink);
        rect(x, y + h - 1, w, 2, col::m4);
        const float oy = on ? 1.0f : 0.0f;
        rect(x, y + oy, w, h - 1, on ? colour : col::m1);
        if (!on)
        {
            srect(x + 1, y + 1, w - 2, h - 3, .12f, col::m3);
            line(x, y, x + w - 1, y, col::white);
            line(x, y, x, y + h - 2, col::white);
        }
        box(x, y + oy, w, h - 1, hot ? col::red : col::ink);
        const bool light = on && colour != col::yel && colour != col::orange && colour != col::green && colour != col::cyan;
        text(label, x + w / 2, y + oy + h / 2 + size * .18f + 1, size, light ? col::white : col::ink, Face::monoMedium, 0);
    }

    // mods: list of (depth, highlighted)
    void knob(float cx, float cy, float r, float v, const juce::String& label, const std::vector<std::pair<float, bool>>& mods,
              bool hot, const juce::String& value, juce::uint32 colour, bool open)
    {
        const float a0 = -3.14159265f * 1.25f, span = 3.14159265f * 1.5f;
        for (float j = -r; j <= r + 3; ++j)
            for (float i = -r; i <= r + 3; ++i)
                if (std::hypot(i - 3, (j - 4) / .88f) <= r)
                    sh(cx + i, cy + j, .5f, col::m4);
        for (const auto& [depth, lit] : mods)
        {
            const float a = a0 + v * span, b = a0 + std::clamp(v + depth, 0.0f, 1.0f) * span;
            for (float q = std::min(a, b); q <= std::max(a, b); q += .03f)
                for (int k = 0; k < 2; ++k)
                {
                    const float rr = r + 4 + static_cast<float>(k);
                    p(cx + std::cos(q) * rr, cy + std::sin(q) * rr * .9f, lit ? col::red : col::m5);
                }
        }
        for (int k = 0; k <= 10; ++k)
        {
            const float b = a0 + static_cast<float>(k) / 10.0f * span;
            p(cx + std::cos(b) * (r + 7), cy + std::sin(b) * (r + 7) * .9f, col::ink);
            if (k % 5 == 0)
                p(cx + std::cos(b) * (r + 8), cy + std::sin(b) * (r + 8) * .9f, col::ink);
        }
        for (int j = 0; j < 4; ++j)
            for (float i = -r; i <= r; ++i)
            {
                const float yb = std::sqrt(std::max(0.0f, 1.0f - (i / r) * (i / r))) * r * .88f;
                p(cx + i, cy + yb + static_cast<float>(j), j == 3 ? col::ink : (i < -r * .3f ? col::m4 : col::m5));
            }
        for (float j = -r; j <= r; ++j)
            for (float i = -r; i <= r; ++i)
            {
                const float d = std::hypot(i, j / .88f);
                if (d > r)
                    continue;
                p(cx + i, cy + j, d > r - 1 ? (hot || open ? col::red : col::ink) : col::m2);
                if (d <= r - 1)
                {
                    sh(cx + i, cy + j, .18f + (i + j) / (4 * r), col::m3);
                    if (i + j < -r * .5f)
                        sh(cx + i, cy + j, .6f, col::m1);
                    if (d < r * .32f && colour != 0)
                        p(cx + i, cy + j, colour);
                }
            }
        const float a = a0 + v * span;
        for (float k = 3; k < r; ++k)
        {
            p(cx + std::cos(a) * k, cy + std::sin(a) * k * .88f, col::red);
            p(cx + std::cos(a) * k + .7f, cy + std::sin(a) * k * .88f + .7f, col::red);
        }
        text(label, cx, cy + r + 14, 10.5f, hot || open ? col::red : col::silk, Face::monoMedium, 0);
        text(value, cx, cy + r + 23.5f, 10.0f, hot || open ? col::red : col::m4, Face::mono, 0);
    }

    void fader(float x, float y, float h, float v, const juce::String& label, const juce::String& value, bool hot)
    {
        line(x - 3, y - 2, x + 3, y - 2, col::m4); line(x - 3, y - 2, x - 3, y + h + 1, col::m4);
        line(x + 3, y - 2, x + 3, y + h + 1, col::white);
        rect(x - 2, y - 1, 5, h + 2, col::ink);
        for (int k = 0; k <= 8; ++k)
            line(x + 7, std::floor(y + static_cast<float>(k) * h / 8), x + (k % 4 == 0 ? 12.0f : 9.0f), std::floor(y + static_cast<float>(k) * h / 8), col::ink);
        const float fy = std::floor(y + (1 - v) * h);
        srect(x - 5, fy - 3, 14, 12, .5f, col::m4);
        rect(x - 6, fy - 5, 13, 11, col::ink);
        rect(x - 6, fy - 6, 13, 10, hot ? col::red : col::m2);
        if (!hot)
        {
            srect(x - 5, fy - 5, 11, 8, .2f, col::m3);
            line(x - 6, fy - 6, x + 6, fy - 6, col::white);
        }
        line(x - 5, fy - 1, x + 5, fy - 1, hot ? col::white : col::red);
        box(x - 6, fy - 6, 13, 10, col::ink);
        text(label, x, y + h + 14, 10.5f, hot ? col::red : col::silk, Face::monoMedium, 0);
        text(value, x, y + h + 23.5f, 10.0f, hot ? col::red : col::m4, Face::mono, 0);
    }

    void arrow(float x0, float y0, float x1, float y1)
    {
        const float d = (x1 > x0) - (x1 < x0), e = (y1 > y0) - (y1 < y0);
        line(x0, y0, x1, y1, col::ink);
        if (d != 0.0f)
        {
            line(x1 - d, y1 - 1, x1 - d, y1 + 1, col::ink);
            line(x1 - 2 * d, y1 - 2, x1 - 2 * d, y1 + 2, col::ink);
        }
        else
        {
            line(x1 - 1, y1 - e, x1 + 1, y1 - e, col::ink);
            line(x1 - 2, y1 - 2 * e, x1 + 2, y1 - 2 * e, col::ink);
        }
    }

    void disc(float cx, float cy, float rx, float ry, float rot, bool active, juce::uint32 c)
    {
        for (float x = -rx; x <= rx; ++x)
        {
            const float yb = cy + ry * std::sqrt(std::max(0.0f, 1.0f - (x / rx) * (x / rx)));
            p(cx + x, std::round(yb) + 1, (static_cast<int>(cx + x) & 1) ? c : col::ink);
            p(cx + x, std::round(yb) + 2, col::ink);
        }
        for (float y = -ry; y <= ry; ++y)
            for (float x = -rx; x <= rx; ++x)
            {
                const float dx = x / rx, dy = y / ry, r = std::hypot(dx, dy);
                if (r > 1)
                    continue;
                const float X = cx + x, Y = cy + y;
                if (r > .86f) { p(X, Y, active ? col::red : col::ink); continue; }
                if (r < .28f) { p(X, Y, r < .14f ? col::m2 : col::ink); continue; }
                const float a = std::atan2(dy, dx) + rot;
                p(X, Y, col::white);
                sh(X, Y, .25f + .2f * std::sin(a * 3) + .12f * std::sin(r * 18), col::ink);
            }
    }

private:
    void put(int x, int y, juce::uint32 c)
    {
        auto* d = pixels + y * stride + x * pixelStride;
        // ARGB image memory is BGRA on little endian.
        d[0] = static_cast<juce::uint8>(c);
        d[1] = static_cast<juce::uint8>(c >> 8);
        d[2] = static_cast<juce::uint8>(c >> 16);
        d[3] = 0xff;
    }

    juce::Image image;
    std::unique_ptr<juce::Image::BitmapData> bitmap;
    juce::uint8* pixels = nullptr;
    int stride = 0, pixelStride = 4;
    std::vector<Text> texts;
};
}
