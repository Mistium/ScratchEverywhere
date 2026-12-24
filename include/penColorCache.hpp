#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// CPU copy of the pen layer for "touching color". Reading pixels back makes the CPU wait for the GPU, so tiles are
// only read again once something was drawn over them. Coordinates are texture pixels, with y pointing down.
class PenColorCache {
  public:
    struct Rect {
        int x = 0, y = 0, w = 0, h = 0;
    };

    void invalidate() {
        std::fill(stale_.begin(), stale_.end(), uint8_t{1});
        drawn_ = true;
    }

    void release() {
        width_ = height_ = tilesX_ = tilesY_ = 0;
        pixels_ = {};
        stale_ = {};
        drawn_ = true;
    }

    // The area may be larger than what was drawn, never smaller.
    void drew(double left, double top, double right, double bottom) {
        if (stale_.empty()) return;
        drawn_ = true;
        if (!(left > -1e6 && top > -1e6 && right < 1e6 && bottom < 1e6)) {
            invalidate();
            return;
        }
        const int x0 = std::max(0, static_cast<int>(std::floor(left)) - 2) >> tileShift;
        const int y0 = std::max(0, static_cast<int>(std::floor(top)) - 2) >> tileShift;
        const int x1 = std::min(tilesX_ - 1, (static_cast<int>(std::ceil(right)) + 2) >> tileShift);
        const int y1 = std::min(tilesY_ - 1, (static_cast<int>(std::ceil(bottom)) + 2) >> tileShift);
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
                stale_[static_cast<size_t>(y) * tilesX_ + x] = 1;
    }

    // Makes the area [x0, x1) x [y0, y1) readable. read(rect, pixels, pitch) copies RGBA bytes and returns whether it could.
    template <typename Read>
    bool require(int width, int height, int x0, int y0, int x1, int y1, Read &&read) {
        if (width <= 0 || height <= 0 || x1 <= x0 || y1 <= y0) return false;
        if (width != width_ || height != height_) {
            width_ = width;
            height_ = height;
            tilesX_ = (width + tileSize - 1) >> tileShift;
            tilesY_ = (height + tileSize - 1) >> tileShift;
            pixels_.assign(static_cast<size_t>(width) * height * 4, 0);
            stale_.assign(static_cast<size_t>(tilesX_) * tilesY_, 1);
            drawn_ = true;
        }
        Rect area;
        if (!staleArea(x0 >> tileShift, y0 >> tileShift, (x1 - 1) >> tileShift, (y1 - 1) >> tileShift, area)) return true;
        // A second read with nothing drawn in between means many places are being looked at: fetch the rest at once.
        if (!drawn_) staleArea(0, 0, tilesX_ - 1, tilesY_ - 1, area);

        const size_t pitch = static_cast<size_t>(width_) * 4;
        if (!read(area, pixels_.data() + static_cast<size_t>(area.y) * pitch + static_cast<size_t>(area.x) * 4, pitch)) return false;
        for (int y = area.y >> tileShift; y <= (area.y + area.h - 1) >> tileShift; y++)
            for (int x = area.x >> tileShift; x <= (area.x + area.w - 1) >> tileShift; x++)
                stale_[static_cast<size_t>(y) * tilesX_ + x] = 0;
        drawn_ = false;
        return true;
    }

    const uint8_t *pixel(int x, int y) const { return &pixels_[(static_cast<size_t>(y) * width_ + x) * 4]; }

  private:
    static constexpr int tileShift = 5;
    static constexpr int tileSize = 1 << tileShift;

    int width_ = 0, height_ = 0, tilesX_ = 0, tilesY_ = 0;
    bool drawn_ = true;
    std::vector<uint8_t> pixels_;
    std::vector<uint8_t> stale_;

    // The pixels of the smallest block of whole tiles that holds every stale tile in the given range of tiles.
    bool staleArea(int tx0, int ty0, int tx1, int ty1, Rect &out) const {
        int left = tilesX_, top = tilesY_, right = -1, bottom = -1;
        for (int y = ty0; y <= ty1; y++) {
            for (int x = tx0; x <= tx1; x++) {
                if (!stale_[static_cast<size_t>(y) * tilesX_ + x]) continue;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
        if (right < 0) return false;
        out.x = left << tileShift;
        out.y = top << tileShift;
        out.w = std::min(width_, (right + 1) << tileShift) - out.x;
        out.h = std::min(height_, (bottom + 1) << tileShift) - out.y;
        return true;
    }
};
