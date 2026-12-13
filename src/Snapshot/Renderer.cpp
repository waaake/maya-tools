// STD
#include <cmath>
#include <iostream>

// Maya
#include <maya/MFloatArray.h>

// Internal
#include "Renderer.hpp"

INTERNAL_NAMESPACE_OPEN

namespace Snapshot {

bool Renderer::initialize()
{
    image_.create(width_, height_, 4, MImage::kByte);
    pixels_ = image_.pixels();
    if (!pixels_) return false;

    for (int i = 0; i < width_ * height_; ++i)
    {
        pixels_[i * 4 + 0] = background_.r;
        pixels_[i * 4 + 1] = background_.g;
        pixels_[i * 4 + 2] = background_.b;
        pixels_[i * 4 + 3] = 255;
    }

    return true;
}

void Renderer::put_pixel(int x, int y, const Color& color)
{
    if (!pixels_ || x < 0 || y < 0 || x >= width_ || y >= height_)
        return;

    int index = (y * width_ + x) * 4;
    pixels_[index + 0] = color.r;
    pixels_[index + 1] = color.g;
    pixels_[index + 2] = color.b;
    pixels_[index + 3] = color.a;
}

void Renderer::draw_line(int x0, int y0, int x1, int y1, const Color& color)
{
    // Bresenham line rasterization
    int dx = std::abs(x1 - x0);
    int dy = std::abs(y1 - y0);

    int sx = x0 < x1 ? 1 : -1;
    int sy = y0 < y1 ? 1 : -1;

    int error = dx - dy;

    while (true)
    {
        put_pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;

        int e2 = 2 * error;
        if (e2 > -dy)
        {
            error -= dy;
            x0 += sx;
        }

        if (e2 < dx)
        {
            error += dx;
            y0 += sy;
        }
    }
}

Point Renderer::uv_to_pixel(float u, float v)
{
    return { offset_x_ + (u - min_u_) * scale_, height_ - (offset_x_ + (v - min_v_) * scale_) };
}

void Renderer::draw_grid(float max_u, float max_v)
{
    const int start_u = static_cast<int>(std::floor(min_u_));
    const int end_u = static_cast<int>(std::ceil(max_u));

    const int start_v = static_cast<int>(std::floor(min_v_));
    const int end_v = static_cast<int>(std::ceil(max_v));

    std::cout << "Start u: " << start_u << ", end u: " << end_u << std::endl;
    for (int u = start_u; u <= end_u; ++u)
    {
        const Color c = (u == 0) ? tile_color_ : grid_color_;

        const Point a = uv_to_pixel(static_cast<float>(u), min_v_);
        const Point b = uv_to_pixel(static_cast<float>(u), max_v);

        draw_line((int)a.u, (int)a.v, (int)b.u, (int)b.v, c);
    }

    std::cout << "Start v: " << start_v << ", end v: " << end_u << std::endl;
    for (int v = start_v; v <= end_v; ++v)
    {
        const Color c = (v == 0) ? tile_color_ : grid_color_;

        const Point a = uv_to_pixel(min_u_, static_cast<float>(v));
        const Point b = uv_to_pixel(max_u, static_cast<float>(v));

        draw_line((int)a.u, (int)a.v, (int)b.u, (int)b.v, c);
    }
}

void Renderer::draw_sub_grid(float max_u, float max_v, float step)
{
    /// u +ve
    for (float u = step; u <= max_u; u += step)
    {
        const Point a = uv_to_pixel(u, min_v_);
        const Point b = uv_to_pixel(u, max_v);

        draw_line((int)a.u, (int)a.v, (int)b.u, (int)b.v, sub_grid_color_);
    }

    /// u -ve
    for (float u = -step; u >= min_u_; u -= step)
    {
        const Point a = uv_to_pixel(u, min_v_);
        const Point b = uv_to_pixel(u, max_v);

        draw_line((int)a.u, (int)a.v, (int)b.u, (int)b.v, sub_grid_color_);
    }

    /// v +ve
    for (float v = step; v <= max_v; v += step)
    {
        const Point a = uv_to_pixel(min_u_, v);
        const Point b = uv_to_pixel(max_u, v);

        draw_line((int)a.u, (int)a.v, (int)b.u, (int)b.v, sub_grid_color_);
    }

    /// v -ve
    for (float v = -step; v >= min_v_; v -= step)
    {
        const Point a = uv_to_pixel(min_u_, v);
        const Point b = uv_to_pixel(max_u, v);

        draw_line((int)a.u, (int)a.v, (int)b.u, (int)b.v, sub_grid_color_);
    }
}

void Renderer::draw_uv_edge(const Point& a, const Point& b)
{
    const Point p1 = uv_to_pixel(a.u, a.v);
    const Point p2 = uv_to_pixel(b.u, b.v);

    draw_line((int)p1.u, (int)p1.v,  (int)p2.u, (int)p2.v, uv_color_);
}

bool Renderer::save(const MString& path)
{
    // Invert Y
    image_.verticalFlip();
    return image_.writeToFile(path, "png");
}

bool calculate_bounds(const MFloatArray& u_array, const MFloatArray& v_array, float& min_u, float& min_v, float& max_u, float& max_v)
{
    if (u_array.length() == 0 || u_array.length() != v_array.length())
            return false;

    min_u = max_u = u_array[0];
    min_v = max_v = v_array[0];

    for (unsigned int i = 0; i < u_array.length(); ++i)
    {
        min_u = std::min(min_u, u_array[i]);
        max_u = std::max(max_u, u_array[i]);

        min_v = std::min(min_v, v_array[i]);
        max_v = std::max(max_v, v_array[i]);
    }

    return true;
}

} // namespace Snapshot

INTERNAL_NAMESPACE_CLOSE
