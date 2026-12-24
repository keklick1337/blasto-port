#version 450
// Triangles of the 3D layer (render/mesh3d). GLSL 450 for every backend: glslc compiles it with SH_RHI_VULKAN and
// SH_RHI_CLIP_Z01, the GL backend swaps the #version line.

#ifdef SH_RHI_VULKAN
#define SH_UBO(slot) layout(std140, set = 1, binding = slot)
#define SH_VARYING(n) layout(location = n)
#else
#define SH_UBO(slot) layout(std140)
#define SH_VARYING(n)
#endif

layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in vec4 a_color;
layout(location = 3) in ivec4 a_normal;  // -127..127

SH_VARYING(0) out vec2 v_uv;
SH_VARYING(1) out vec4 v_color;
SH_VARYING(2) out float v_depth;
SH_VARYING(3) out float v_fog;
SH_VARYING(4) out vec3 v_far;  // from the eye, 1 = where it is gone: x and y on the ground, z the height

SH_UBO(0) uniform MeshVs {
    mat4 u_mvp;
    vec4 u_depthRow;    // eye depth (positive in front of the camera) = dot(u_depthRow, position)
    vec4 u_tint;
    vec4 u_uv;          // xy: scale, zw: offset
    vec4 u_params;      // x: vertex colour scale, y: number of lights, z: clip z offset (depth_pull)
    vec4 u_ambient;
    vec4 u_lightDir[3];    // towards the light, model space
    vec4 u_lightColor[3];
    vec4 u_cornerFog;   // u_fog of mesh.frag: OpenGL wants every name of a uniform block once in a program
    vec4 u_sway;        // x: amplitude in clip space, y: frequency, z: phase
    vec4 u_farRows[3];  // v_far = the rows times the position
    vec4 u_glass;       // xyz: the eye in the space of the model, w: Material::glass
};

void main() {
    v_uv = a_uv * u_uv.xy + u_uv.zw;
    vec4 color = vec4(a_color.rgb * u_params.x, a_color.a);
    int lights = int(u_params.y + 0.5);
    if (lights > 0) {
        vec3 n = normalize(vec3(a_normal.xyz) + vec3(0.0, 0.0, 1e-6));
        vec3 light = u_ambient.rgb;
        for (int i = 0; i < 3; ++i) {
            if (i < lights - 1) light += u_lightColor[i].rgb * max(dot(n, u_lightDir[i].xyz), 0.0);
        }
        color.rgb *= light;
    }
    if (u_glass.w > 0.0) {
        // A pane seen from the side mirrors more light than one seen straight on.
        float side = 1.0 - abs(dot(normalize(vec3(a_normal.xyz)), normalize(u_glass.xyz - a_pos)));
        vec3 seen = min(color.rgb * mix(0.6, 2.0, side * side * side), max(color.rgb * 0.8, vec3(0.45)));
        color.rgb = mix(color.rgb, seen, u_glass.w);
    }
    v_color = color * u_tint;
    vec4 pos = vec4(a_pos, 1.0);
    v_depth = dot(u_depthRow, pos);
    v_fog = clamp(u_cornerFog.x + u_cornerFog.y * v_depth + u_cornerFog.z / max(v_depth, 1e-4), 0.0, u_cornerFog.w);
    v_far = vec3(dot(u_farRows[0], pos), dot(u_farRows[1], pos), dot(u_farRows[2], pos));
    gl_Position = u_mvp * pos;
    gl_Position.z += u_params.z;
    if (u_sway.x != 0.0 && gl_Position.w > 0.0)
        gl_Position.x += u_sway.x * cos(u_sway.y * (0.5 - 0.5 * gl_Position.y / gl_Position.w) + u_sway.z) * gl_Position.w;
#ifdef SH_RHI_CLIP_Z01
    gl_Position.z = (gl_Position.z + gl_Position.w) * 0.5;
#endif
}
