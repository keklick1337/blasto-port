#version 450
// The colour leaves premultiplied, with the share of the background it takes away in alpha (render/gfx/blend.h). Opaque
// draws of a scene with a FarFade leave the share of the background that is to be seen instead (mesh3d.h).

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
SH_VARYING(2) in float v_depth;
SH_VARYING(3) in float v_fog;
SH_VARYING(4) in vec3 v_far;

layout(location = 0) out vec4 fragColor;

SH_SAMPLER(0) uniform sampler2D s_texture;

SH_UBO(0) uniform MeshFs {
    vec4 u_blend;  // x: weight of the drawn colour, y: weight of the background, z: 1 = texel alpha picks the texels
                   // that blend (PlayStation STP bit), w: alpha test reference
    vec4 u_fog;    // factor = clamp(x + y * depth + z / depth, 0, w)
    vec4 u_fogColor;
    vec4 u_mode;   // x: 1 = opaque pass, 2 = the same with a FarFade, y: brightest colour, z: 1 = the fog of the corners,
                   // w: 1 = the fog takes the place of the light, under the texture
    vec4 u_far;    // x, y: steepness of the fade on the ground and in height, 0 = none; z: Material::presence
};

void main() {
    vec4 t = texture(s_texture, v_uv);
    float there = 1.0;
    if (u_far.x > 0.0) {
        // Of the squares, which spares the root and begins gently; the curve ends gently, too.
        there = clamp(min((1.0 - dot(v_far.xy, v_far.xy)) * u_far.x, (1.0 - abs(v_far.z)) * u_far.y), 0.0, 1.0);
        there *= there * (3.0 - 2.0 * there);
    }
    there *= u_far.z;
    if (t.a * v_color.a < u_blend.w || there <= 0.0) discard;
    // With the STP rule a texel of full alpha is opaque, one of half alpha blends and an empty one is a hole; in
    // between (filtered edges) the three mix.
    float blends = u_blend.z > 0.5 ? clamp((1.0 - t.a) * 2.0, 0.0, 1.0) : 1.0;
    float cover = (u_blend.z > 0.5 ? min(t.a * 2.0, 1.0) : t.a) * v_color.a;
    float source = mix(1.0, u_blend.x, blends);
    float keep = mix(0.0, u_blend.y, blends);

    float fog = u_mode.z > 0.5 ? v_fog : clamp(u_fog.x + u_fog.y * v_depth + u_fog.z / max(v_depth, 1e-4), 0.0, u_fog.w);
    // Light added to the picture fades out in the fog; a surface turns into it.
    vec3 fogColor = keep > 0.75 ? vec3(0.0) : u_fogColor.rgb;
    vec3 rgb = u_mode.w > 0.5 ? min(t.rgb * mix(v_color.rgb, fogColor, fog), vec3(u_mode.y))
                              : mix(min(t.rgb * v_color.rgb, vec3(u_mode.y)), fogColor, fog);

    if (u_mode.x > 1.5) fragColor = vec4(rgb * there, 1.0 - there);
    else if (u_mode.x > 0.5) fragColor = vec4(rgb * there, there);
    else fragColor = vec4(rgb * source * cover, cover * (1.0 - keep)) * there;
}
