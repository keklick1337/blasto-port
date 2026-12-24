#version 450
// The colour leaves premultiplied, with the share of the background it takes away in alpha (render/gfx/blend.h); the
// blend rules are those of mesh.frag.

#ifdef SH_RHI_VULKAN
#define SH_UBO(slot) layout(std140, set = 3, binding = slot)
#define SH_SAMPLER(slot) layout(set = 2, binding = slot)
#define SH_VARYING(n) layout(location = n)
#else
#define SH_UBO(slot) layout(std140)
#define SH_SAMPLER(slot)
#define SH_VARYING(n)
#endif

SH_VARYING(0) in vec2 v_uv;
SH_VARYING(1) in vec4 v_color;

layout(location = 0) out vec4 fragColor;

SH_SAMPLER(0) uniform sampler2D s_texture;

SH_UBO(0) uniform CanvasFs {
    vec4 u_blend;  // x: weight of the drawn colour, y: weight of the background, z: 1 = texel alpha picks the texels
                   // that blend, w: 1 = the texture's alpha is not read
};

void main() {
    vec4 t = texture(s_texture, v_uv);
    if (u_blend.w > 0.5) t.a = 1.0;
    float blends = u_blend.z > 0.5 ? clamp((1.0 - t.a) * 2.0, 0.0, 1.0) : 1.0;
    float cover = (u_blend.z > 0.5 ? min(t.a * 2.0, 1.0) : t.a) * clamp(v_color.a, 0.0, 1.0);
    float keep = mix(0.0, u_blend.y, blends);
    fragColor = vec4(min(t.rgb * v_color.rgb, vec3(1.0)) * mix(1.0, u_blend.x, blends) * cover, cover * (1.0 - keep));
}
