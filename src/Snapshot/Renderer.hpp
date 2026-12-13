#pragma once

// Internal
#include "Internal.hpp"

// Maya
#include <maya/MString.h>
#include <maya/MImage.h>

INTERNAL_NAMESPACE_OPEN

namespace Snapshot {

struct Color
{
    unsigned char r, g, b, a;
};

struct Point
{
    float u, v;
};

class Renderer
{
public:
    bool initialize();
    void put_pixel(int x, int y, const Color& color);
    void draw_line(int x0, int y0, int x1, int y1, const Color& color);
    Point uv_to_pixel(float u, float v);
    void draw_grid(float max_u, float max_v);
    void draw_sub_grid(float max_u, float max_v, float step);
    void draw_uv_edge(const Point& a, const Point& b);
    bool save(const MString& path);

    void set_resolution(int w, int h) { width_ = w; height_ = h; }
    void set_min_uv(float u, float v) { min_u_ = u; min_v_ = v; }
    void set_scale(float scale) { scale_ = scale; }
    void set_offset(float x, float y) { offset_x_ = x; offset_y_ = y; }

    float scale() const { return scale_; }

private:
    MImage image_;
    unsigned char* pixels_ = nullptr;

    int width_  = 2048;
    int height_ = 2048;

    float min_u_    = 0.f;
    float min_v_    = 0.f;
    float scale_    = 1.f;
    float offset_x_ = 0.f;
    float offset_y_ = 0.f;

    Color background_       { 25, 25, 29, 255 };
    // Color grid_color_       { 255, 0, 0, 255 };
    Color grid_color_       { 55, 55, 60, 255 };
    Color sub_grid_color_   { 50, 50, 55, 255 };
    Color tile_color_       { 110, 110, 120, 255 };
    Color uv_color_         { 235, 235, 235, 255 };
};

bool calculate_bounds(const MFloatArray& u_array, const MFloatArray& v_array, float& min_u, float& min_v, float& max_u, float& max_v);

} // namespace Snapshot

INTERNAL_NAMESPACE_CLOSE
