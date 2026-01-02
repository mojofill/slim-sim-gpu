#version 440

layout (local_size_x = 16, local_size_y = 16) in;

layout (binding = 0, rgba32f) readonly uniform image2D slimeTexREAD;
layout (binding = 1, rgba32f) writeonly uniform image2D slimeTexWRITE;

uniform uint WIDTH;
uniform uint HEIGHT;

void main() {
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (p.x >= WIDTH || p.y >= HEIGHT) return;
    vec4 c = imageLoad(slimeTexREAD, p);

    imageStore(slimeTexWRITE, p, c * 0.98f);
}
