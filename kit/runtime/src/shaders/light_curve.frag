#version 450
// The light picture of a game that stores its scene in 8 bits with the curve of sRGB (light_scene.inc, second part): the finished picture as the game shows it, and on top the light that its scene cut off above white.
// In: the display's code, 1 = white. Out: the same, going on above. Where the scene cut nothing off this is the game's own picture; what the game darkens or fades afterwards darkens the light too.
layout(set = 0, binding = 0) uniform sampler2D shown; layout(set = 0, binding = 1) uniform sampler2D scene; layout(location = 0) out vec4 colour;
layout(push_constant) uniform P { float above; };                     // how much of the light beyond white is shown
vec3 beyond(vec2 at) {                                                // linear light above white; what glows many times over is held together, or all fire would be one white
    vec3 c = max(textureLod(scene, at, 0.0).rgb, vec3(0)); if (max(c.r, max(c.g, c.b)) <= 1.0) return vec3(0); vec3 l = max(pow((c + 0.055) / 1.055, vec3(2.4)) - 1.0, vec3(0)); float m = max(l.r, max(l.g, l.b)); return m > 0.0 ? l * (log(1.0 + m) / m) : l;
}
void main() {
    vec2 at = gl_FragCoord.xy / vec2(textureSize(shown, 0)), d = 0.75 / vec2(textureSize(scene, 0)); vec3 more = 4.0 * beyond(at);      // a small tent: the game smooths its edges after the scene, so the light needs soft ones too
    for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++) if (x != 0 || y != 0) more += (x == 0 || y == 0 ? 2.0 : 1.0) * beyond(at + d * vec2(x, y));
    colour = vec4(texelFetch(shown, ivec2(gl_FragCoord.xy), 0).rgb, 1); if (more != vec3(0)) colour.rgb *= pow(1.0 + more / 16.0 * above, vec3(1.0 / 2.2));
}
