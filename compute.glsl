#version 440

layout (local_size_x = 256) in;

struct Agent {
    vec2 pos;
    vec2 v;
};

layout (std430, binding = 0) buffer Agents {
    Agent agents[];
};

layout (binding = 1, rgba32f) readonly uniform image2D slimeTexREAD;
layout (binding = 2, rgba32f) writeonly uniform image2D slimeTexWRITE;

uniform int WIDTH;
uniform int HEIGHT;
uniform int NUM_INSTANCES;
uniform float speed;
uniform float dt;

const float PI_OVER_4 = 0.785398163397;

const float rotAngle = PI_OVER_4;
const float sensorDist = 0.01;
const float sensorAngle = PI_OVER_4;

const int borderWidth = 4;

vec2 to_uv(vec2 pos) {
    return pos * 0.5 + 0.5;
}

ivec2 clamp_uv(ivec2 p) {
    return clamp(p, ivec2(0), ivec2(WIDTH - 1, HEIGHT - 1));
}

// float rand(vec2 co) {
//     return fract(sin(dot(co.xy ,vec2(12.9898,78.233))) * 43758.5453);
// }

float rand(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 78.233);
    return fract(p.x * p.y);
}

bool is_oob(ivec2 v) {
    return v.x < borderWidth || v.x >= WIDTH - borderWidth || v.y < borderWidth || v.y >= HEIGHT - borderWidth;
}

void main() {
    uint i = gl_GlobalInvocationID.x;

    if (i >= NUM_INSTANCES) return;

    struct Agent agent = agents[i];
    agent.pos += agent.v * dt;

    ivec2 p = ivec2(to_uv(agents[i].pos) * ivec2(WIDTH, HEIGHT));
    p = clamp(p, ivec2(0), ivec2(WIDTH - 1, HEIGHT - 1));

    vec4 prev = imageLoad(slimeTexREAD, p);
    imageStore(slimeTexWRITE, p, 0.0 * prev + vec4(1.0));

    float angle = atan(agent.v.y, agent.v.x);

    vec2 fp = agent.pos + sensorDist * vec2(cos(angle + 0),           sin(angle + 0));
    vec2 lp = agent.pos + sensorDist * vec2(cos(angle - sensorAngle), sin(angle - sensorAngle));
    vec2 rp = agent.pos + sensorDist * vec2(cos(angle + sensorAngle), sin(angle + sensorAngle));

    ivec2 f_uv = ivec2(to_uv(fp) * ivec2(WIDTH, HEIGHT));
    ivec2 l_uv = ivec2(to_uv(lp) * ivec2(WIDTH, HEIGHT));
    ivec2 r_uv = ivec2(to_uv(rp) * ivec2(WIDTH, HEIGHT));

    bool f_oob = is_oob(f_uv);
    bool l_oob = is_oob(l_uv);
    bool r_oob = is_oob(r_uv);

    if (f_oob) {
        // force a turn
        angle += (rand(agent.pos) < 0.5 ? rotAngle : -rotAngle);
    }
    else if (l_oob && !r_oob) {
        angle += rotAngle;   // turn right
    }
    else if (r_oob && !l_oob) {
        angle -= rotAngle;   // turn left
    }
    else {
        f_uv = clamp_uv(f_uv);
        l_uv = clamp_uv(l_uv);
        r_uv = clamp_uv(r_uv);

        float f = imageLoad(slimeTexREAD, f_uv).r;
        float l = imageLoad(slimeTexREAD, l_uv).r;
        float r = imageLoad(slimeTexREAD, r_uv).r;

        if (f > l && f > r) {
            angle += (rand(agent.pos) * 2 - 1) * 0.1;
        }
        else if (f < l && f < r) {
            if (rand(agent.pos) < 0.5) {
                angle += rotAngle;
            }
            else {
                angle -= rotAngle;
            }
        }
        else if (l > r) {
            angle -= rotAngle;
        }
        else if (r > l) {
            angle += rotAngle;
        }
    }

    agent.v.x = speed * cos(angle);
    agent.v.y = speed * sin(angle);

    agents[i] = agent;
}
