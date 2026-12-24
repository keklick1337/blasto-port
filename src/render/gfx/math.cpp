#include "render/gfx/math.h"

#include <utility>

namespace sh::gfx {

Mat4 inverse(const Mat4& in) {
    Mat4 a = in, r;
    for (int c = 0; c < 4; ++c) {
        int pivot = c;
        for (int i = c + 1; i < 4; ++i)
            if (std::fabs(a.at(i, c)) > std::fabs(a.at(pivot, c))) pivot = i;
        if (std::fabs(a.at(pivot, c)) < 1e-20f) return {};
        for (int k = 0; k < 4; ++k) {
            std::swap(a.at(c, k), a.at(pivot, k));
            std::swap(r.at(c, k), r.at(pivot, k));
        }
        const float d = 1.f / a.at(c, c);
        for (int k = 0; k < 4; ++k) {
            a.at(c, k) *= d;
            r.at(c, k) *= d;
        }
        for (int i = 0; i < 4; ++i) {
            if (i == c) continue;
            const float f = a.at(i, c);
            for (int k = 0; k < 4; ++k) {
                a.at(i, k) -= f * a.at(c, k);
                r.at(i, k) -= f * r.at(c, k);
            }
        }
    }
    return r;
}

namespace {

Vec3 column(const Mat4& m, int c) { return {m.at(0, c), m.at(1, c), m.at(2, c)}; }

bool rigid(const Mat4& m) {
    for (int c = 0; c < 3; ++c)
        if (std::fabs(length(column(m, c)) - 1.f) > 0.01f) return false;
    return std::fabs(dot(column(m, 0), column(m, 1))) < 0.01f && std::fabs(dot(column(m, 0), column(m, 2))) < 0.01f &&
           std::fabs(dot(column(m, 1), column(m, 2))) < 0.01f;
}

}  // namespace

Mat4 interpolate(const Mat4& from, const Mat4& to, float t) {
    Mat4 r;
    for (std::size_t i = 0; i < 16; ++i) r.m[i] = from.m[i] + (to.m[i] - from.m[i]) * t;
    if (!rigid(from) || !rigid(to)) return r;
    const Vec3 x = normalize(column(r, 0));
    const Vec3 y = column(r, 1) - x * dot(x, column(r, 1));
    // Half a turn apart the blend collapses: there is no path between the two, take the new one.
    if (length(column(r, 0)) < 0.1f || length(y) < 0.1f) return to;
    const Vec3 ny = normalize(y);
    Vec3 z = cross(x, ny);
    if (dot(z, column(to, 2)) < 0.f) z = z * -1.f;  // a mirrored basis stays mirrored
    const Vec3 axes[3] = {x, ny, z};
    for (int c = 0; c < 3; ++c) {
        r.at(0, c) = axes[c].x;
        r.at(1, c) = axes[c].y;
        r.at(2, c) = axes[c].z;
    }
    return r;
}

}  // namespace sh::gfx
