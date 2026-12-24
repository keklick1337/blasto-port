#include "scene.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <numbers>
#include <map>
#include <numbers>

namespace blasto::view_export {
namespace {

float dot(const Vec3& a, const Vec3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

Vec3 cross(const Vec3& a, const Vec3& b) {
    return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}

Vec3 minus(const Vec3& a, const Vec3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }

Vec3 unit(const Vec3& a) {
    const float length = std::sqrt(dot(a, a));
    return length > 0 ? Vec3{a[0] / length, a[1] / length, a[2] / length} : a;
}

float colour_scale(bool textured) { return textured ? 1.0f / 128.0f : 1.0f / 255.0f; }

Triangle static_triangle(const fmt::StaticPolygon& polygon, const Vec3& offset, int texture) {
    Triangle out;
    out.translucent = polygon.translucent;
    out.texture = texture;
    const float scale = colour_scale(texture >= 0);
    for (std::size_t i = 0; i < 3; ++i) {
        const fmt::Vec3s& p = polygon.vertices[i];
        const fmt::Rgb8& c = polygon.colours[i];
        out.v[i].position = {offset[0] + p.x, offset[1] + p.y, offset[2] + p.z};
        out.v[i].colour = {c.r * scale, c.g * scale, c.b * scale};
        out.v[i].uv = {static_cast<float>(polygon.uv[i].u), static_cast<float>(polygon.uv[i].v)};
    }
    return out;
}

Triangle marker_triangle(const fmt::StaticPolygon& polygon, const Vec3& offset) {
    static constexpr Vec3 kColours[4] = {
        {0.5f, 0.0f, 0.0f}, {0.0f, 0.4f, 0.0f}, {0.0f, 0.0f, 0.6f}, {0.4f, 0.4f, 0.0f}};
    fmt::StaticPolygon plain = polygon;
    plain.translucent = true;
    Triangle out = static_triangle(plain, offset, -1);
    for (Vertex& v : out.v) {
        v.colour = kColours[(polygon.surface_type() + (polygon.effect() != 0 ? 1 : 0)) % 4];
    }
    return out;
}

}  // namespace

Picture picture_of(const fmt::Texture& texture) {
    std::string name = texture.name;
    std::replace_if(name.begin(), name.end(), [](char c) { return !std::isalnum(static_cast<unsigned char>(c)); }, '_');
    return {std::move(name), texture.width, texture.height, fmt::to_rgba8(texture)};
}

Scene model_scene(const fmt::StaticModel& model) {
    Scene scene;
    for (const fmt::Texture& texture : model.textures) {
        scene.pictures.push_back(picture_of(texture));
    }
    for (const fmt::StaticPolygon& polygon : model.polygons) {
        scene.triangles.push_back(static_triangle(polygon, {}, polygon.texture));
    }
    return scene;
}

namespace {

struct Light {
    Vec3 direction;  // towards the light; not of unit length, the excess saturates
    Vec3 colour;     // 4096 = 1.0
};

// [8003E160] The lights of the game for an actor that is not turned: two fixed ones and the actor's own.
constexpr std::array<Light, 3> kLights = {
    Light{{27000, -5000, 5000}, {165, 165, 165}},
    Light{{-27000, -5000, -5000}, {0, 0, 0}},
    Light{{0, 0, 32000}, {128, 128, 128}},
};
constexpr float kAmbient = 100;

// The factor of the polygon's colour, as the GTE command NCCT works it out.
Vec3 light_of(const fmt::Vec3s& normal) {
    const Vec3 n = {static_cast<float>(normal.x), static_cast<float>(normal.y), static_cast<float>(normal.z)};
    Vec3 sum = {kAmbient * 16, kAmbient * 16, kAmbient * 16};
    for (const Light& light : kLights) {
        const float amount = std::clamp(dot(light.direction, n) / 4096.0f, 0.0f, 32767.0f);
        for (std::size_t c = 0; c < 3; ++c) {
            sum[c] += light.colour[c] * amount / 4096.0f;
        }
    }
    return {sum[0] / 4096.0f, sum[1] / 4096.0f, sum[2] / 4096.0f};
}

// [8007D608] Texel of the mirrored picture for one component of the normal in view space: 0..127.
float mirror_coordinate(std::int16_t component) {
    return std::acos(std::clamp(-component / 32768.0f, -1.0f, 1.0f)) * 128.0f / std::numbers::pi_v<float>;
}

}  // namespace

Scene skin_scene(const fmt::SkinModel& model, int frame, bool lit, const std::optional<Picture>& environment) {
    Scene scene;
    for (std::size_t i = 0; i < model.textures.size(); ++i) {
        scene.pictures.push_back(picture_of(model.textures[i]));
        scene.pictures.back().name = "texture" + std::to_string(i);
    }
    int environment_index = -1;
    if (environment) {
        environment_index = static_cast<int>(scene.pictures.size());
        scene.pictures.push_back(*environment);
    }
    const std::vector<fmt::BoneTransform> bones = fmt::pose(model, frame, frame, 0);
    std::vector<Vec3> positions;
    for (const fmt::SkinVertex& vertex : model.vertices) {
        const fmt::BoneTransform& bone = bones[vertex.bone];
        const Vec3 p = {static_cast<float>(vertex.position.x), static_cast<float>(vertex.position.y),
                        static_cast<float>(vertex.position.z)};
        Vec3 out;
        for (std::size_t r = 0; r < 3; ++r) {
            out[r] = dot(bone.rotation[r], p) + bone.translation[r];
        }
        positions.push_back(out);
    }
    for (const fmt::SkinPolygon& polygon : model.polygons) {
        Triangle triangle;
        triangle.translucent = polygon.translucent;
        const bool mirror = polygon.type == fmt::SkinPolygonType::Environment;
        triangle.texture = mirror ? environment_index : polygon.texture;
        const float scale = colour_scale(triangle.texture >= 0);
        for (std::size_t i = 0; i < 3; ++i) {
            const fmt::Vec3s& normal = polygon.normals[i];
            const Vec3 shade = lit && !mirror ? light_of(normal) : Vec3{1, 1, 1};
            Vertex& v = triangle.v[i];
            v.position = positions[polygon.vertices[i]];
            v.colour = {polygon.colour.r * scale * shade[0], polygon.colour.g * scale * shade[1],
                        polygon.colour.b * scale * shade[2]};
            v.uv = {static_cast<float>(polygon.uv[i].u), static_cast<float>(polygon.uv[i].v)};
            if (mirror) {
                v.uv = {mirror_coordinate(normal.x), mirror_coordinate(normal.y)};
            }
        }
        scene.triangles.push_back(triangle);
    }
    return scene;
}

Scene level_scene(const fmt::Level& level, const TextureLookup& lookup, bool objects, bool markers) {
    Scene scene;
    for (std::size_t i = 0; i < level.textures.size(); ++i) {
        const fmt::Texture& texture = level.textures[i];
        if (texture.width != 0) {
            scene.pictures.push_back(picture_of(texture));
        } else {
            scene.pictures.push_back(
                lookup(level.texture_names[i]).value_or(Picture{level.texture_names[i], 0, 0, {}}));
        }
    }
    const auto add = [&](const std::vector<fmt::StaticPolygon>& polygons, const Vec3& offset, int texture_base) {
        for (const fmt::StaticPolygon& polygon : polygons) {
            if (polygon.visible) {
                const int texture = polygon.texture >= 0 ? polygon.texture + texture_base : -1;
                scene.triangles.push_back(static_triangle(polygon, offset, texture));
            } else if (markers) {
                scene.triangles.push_back(marker_triangle(polygon, offset));
            }
        }
    };
    for (const fmt::LevelCell& cell : level.cells) {
        add(cell.polygons, {static_cast<float>(cell.origin_x), 0.0f, static_cast<float>(cell.origin_z)}, 0);
    }
    if (objects) {
        for (const fmt::LevelObject& object : level.objects) {
            int base = 0;
            if (!object.model.uses_level_textures) {
                base = static_cast<int>(scene.pictures.size());
                for (const fmt::Texture& texture : object.model.textures) {
                    scene.pictures.push_back(picture_of(texture));
                }
            }
            add(object.model.polygons,
                {static_cast<float>(object.position.x), static_cast<float>(object.position.y),
                 static_cast<float>(object.position.z)},
                base);
        }
    }
    return scene;
}

Camera frame_scene(const Scene& scene, float yaw, float pitch, float fov_degrees) {
    Vec3 low = {1e9f, 1e9f, 1e9f};
    Vec3 high = {-1e9f, -1e9f, -1e9f};
    for (const Triangle& triangle : scene.triangles) {
        for (const Vertex& v : triangle.v) {
            for (std::size_t i = 0; i < 3; ++i) {
                low[i] = std::min(low[i], v.position[i]);
                high[i] = std::max(high[i], v.position[i]);
            }
        }
    }
    Camera camera;
    camera.fov_degrees = fov_degrees;
    const Vec3 size = minus(high, low);
    const float radius = 0.5f * std::sqrt(dot(size, size));
    const float distance = radius / std::sin(fov_degrees * std::numbers::pi_v<float> / 360.0f);
    const float y = yaw * std::numbers::pi_v<float> / 180.0f;
    const float p = pitch * std::numbers::pi_v<float> / 180.0f;
    const Vec3 forward = {std::sin(y) * std::cos(p), std::sin(p), std::cos(y) * std::cos(p)};
    for (std::size_t i = 0; i < 3; ++i) {
        camera.target[i] = 0.5f * (low[i] + high[i]);
        camera.eye[i] = camera.target[i] - forward[i] * distance;
    }
    return camera;
}

namespace {

struct Projected {
    float x, y, w;  // w = depth along the view axis
    std::array<float, 3> colour;
    std::array<float, 2> uv;
};

class Raster {
public:
    Raster(const Scene& scene, const Camera& camera, int width, int height, const Fog& fog, bool cull)
        : scene_(scene), fog_(fog), cull_(cull), width_(width), height_(height) {
        forward_ = unit(minus(camera.target, camera.eye));
        const Vec3 down = std::abs(forward_[1]) > 0.999f ? Vec3{0, 0, -1} : Vec3{0, 1, 0};
        right_ = unit(cross(down, forward_));
        down_ = cross(forward_, right_);
        eye_ = camera.eye;
        focal_ = 0.5f * static_cast<float>(height) / std::tan(camera.fov_degrees * std::numbers::pi_v<float> / 360.0f);
        near_ = 40.0f;
        colour_.assign(static_cast<std::size_t>(width) * height * 3, 0.0f);
        for (std::size_t i = 0; i < colour_.size(); ++i) {
            colour_[i] = scene.background[i % 3];
        }
        depth_.assign(static_cast<std::size_t>(width) * height, 0.0f);
    }

    void draw(bool translucent_pass) {
        for (const Triangle& triangle : scene_.triangles) {
            draw(triangle, translucent_pass);
        }
    }

    Image finish() const {
        Image out{width_, height_, {}};
        for (std::size_t i = 0; i < depth_.size(); ++i) {
            for (std::size_t c = 0; c < 3; ++c) {
                out.rgba.push_back(
                    static_cast<std::uint8_t>(std::clamp(colour_[i * 3 + c], 0.0f, 1.0f) * 255.0f + 0.5f));
            }
            out.rgba.push_back(255);
        }
        return out;
    }

private:
    void draw(const Triangle& triangle, bool translucent_pass) {
        const Picture* picture =
            triangle.texture >= 0 ? &scene_.pictures[static_cast<std::size_t>(triangle.texture)] : nullptr;
        if (translucent_pass && !triangle.translucent) {
            return;
        }
        if (!translucent_pass && triangle.translucent && picture == nullptr) {
            return;
        }
        // View space, clipped against the near plane.
        std::vector<Projected> polygon;
        for (const Vertex& v : triangle.v) {
            const Vec3 p = minus(v.position, eye_);
            polygon.push_back({dot(p, right_), dot(p, down_), dot(p, forward_), v.colour, v.uv});
        }
        std::vector<Projected> clipped;
        for (std::size_t i = 0; i < polygon.size(); ++i) {
            const Projected& a = polygon[i];
            const Projected& b = polygon[(i + 1) % polygon.size()];
            if (a.w >= near_) {
                clipped.push_back(a);
            }
            if ((a.w >= near_) != (b.w >= near_)) {
                const float t = (near_ - a.w) / (b.w - a.w);
                Projected m = a;
                m.x += (b.x - a.x) * t;
                m.y += (b.y - a.y) * t;
                m.w = near_;
                for (std::size_t c = 0; c < 3; ++c) {
                    m.colour[c] += (b.colour[c] - a.colour[c]) * t;
                }
                m.uv[0] += (b.uv[0] - a.uv[0]) * t;
                m.uv[1] += (b.uv[1] - a.uv[1]) * t;
                clipped.push_back(m);
            }
        }
        if (clipped.size() < 3) {
            return;
        }
        for (Projected& p : clipped) {
            p.x = p.x * focal_ / p.w + 0.5f * static_cast<float>(width_);
            p.y = p.y * focal_ / p.w + 0.5f * static_cast<float>(height_);
        }
        for (std::size_t i = 1; i + 1 < clipped.size(); ++i) {
            fill(clipped[0], clipped[i], clipped[i + 1], picture, translucent_pass, triangle.translucent);
        }
    }

    void fill(const Projected& a, const Projected& b, const Projected& c, const Picture* picture, bool translucent_pass,
              bool translucent) {
        const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (area == 0 || (cull_ && area < 0)) {
            return;
        }
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min({a.x, b.x, c.x}))));
        const int x1 = std::min(width_ - 1, static_cast<int>(std::ceil(std::max({a.x, b.x, c.x}))));
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min({a.y, b.y, c.y}))));
        const int y1 = std::min(height_ - 1, static_cast<int>(std::ceil(std::max({a.y, b.y, c.y}))));
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                const float px = static_cast<float>(x) + 0.5f;
                const float py = static_cast<float>(y) + 0.5f;
                const float wb = ((px - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y)) / area;
                const float wc = ((b.x - a.x) * (py - a.y) - (px - a.x) * (b.y - a.y)) / area;
                const float wa = 1.0f - wb - wc;
                if (wa < 0 || wb < 0 || wc < 0) {
                    continue;
                }
                const float ia = wa / a.w;
                const float ib = wb / b.w;
                const float ic = wc / c.w;
                const float inverse_depth = ia + ib + ic;
                const std::size_t at = static_cast<std::size_t>(y) * width_ + x;
                if (inverse_depth <= depth_[at]) {
                    continue;
                }
                const auto mix = [&](float va, float vb, float vc) {
                    return (va * ia + vb * ib + vc * ic) / inverse_depth;
                };
                std::array<float, 3> colour;
                for (std::size_t i = 0; i < 3; ++i) {
                    colour[i] = mix(a.colour[i], b.colour[i], c.colour[i]);
                }
                bool blend = translucent;
                if (picture != nullptr) {
                    if (picture->width == 0) {
                        colour = {1.0f, 0.0f, 1.0f};
                    } else {
                        const int u =
                            std::clamp(static_cast<int>(mix(a.uv[0], b.uv[0], c.uv[0])), 0, picture->width - 1);
                        const int v =
                            std::clamp(static_cast<int>(mix(a.uv[1], b.uv[1], c.uv[1])), 0, picture->height - 1);
                        const std::uint8_t* texel =
                            &picture->rgba[(static_cast<std::size_t>(v) * picture->width + u) * 4];
                        if (texel[3] == fmt::kAlphaHole) {
                            continue;
                        }
                        blend = translucent && texel[3] == fmt::kAlphaTranslucent;
                        for (std::size_t i = 0; i < 3; ++i) {
                            colour[i] *= texel[i] / 255.0f;
                        }
                    }
                }
                if (blend != translucent_pass) {
                    continue;
                }
                if (fog_.on) {
                    const float f = std::clamp((1.0f / inverse_depth - fog_.start) / fog_.length, 0.0f, 1.0f);
                    for (std::size_t i = 0; i < 3; ++i) {
                        colour[i] += ((blend ? 0.0f : scene_.background[i]) - colour[i]) * f;
                    }
                }
                for (std::size_t i = 0; i < 3; ++i) {
                    float& pixel = colour_[at * 3 + i];
                    pixel = blend ? pixel + std::min(colour[i], 1.0f) : std::min(colour[i], 1.0f);
                }
                if (!blend) {
                    depth_[at] = inverse_depth;
                }
            }
        }
    }

    const Scene& scene_;
    Fog fog_;
    bool cull_;
    int width_;
    int height_;
    float focal_ = 1;
    float near_ = 1;
    Vec3 eye_{};
    Vec3 forward_{};
    Vec3 right_{};
    Vec3 down_{};
    std::vector<float> colour_;
    std::vector<float> depth_;
};

}  // namespace

Image render(const Scene& scene, const Camera& camera, int width, int height, const Fog& fog, bool cull) {
    Raster raster(scene, camera, width, height, fog, cull);
    raster.draw(false);
    raster.draw(true);
    return raster.finish();
}

}  // namespace blasto::view_export
