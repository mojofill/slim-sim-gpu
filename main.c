#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <time.h>
#include <glad/glad.h>
#include <math.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define WIDTH 1024
#define HEIGHT 1024

// hard limit: 125999

#define NUM_INSTANCES 300000
#define SPAWN_RADIUS 0.015f

#define PI 3.1415926535

#define speed 0.1f

void glfw_error_callback(int error, const char *description) {
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

void framebuffer_size_callback(GLFWwindow *window, int width, int height) {
    glViewport(0, 0, width, height);
}

struct Agent {
    float x, y;
    float vx, vy;
};

unsigned int load_shader(unsigned int type, const char *path) {
    FILE *f;
    char *text;
    long len;

    f = fopen(path, "rb");
    if (f == NULL) {
        fprintf(stderr, "Could not find path at %s\n", path);
        glfwTerminate();
        exit(-1);
    }

    fseek(f, 0, SEEK_END);
    len = ftell(f);
    assert(len > 0);
    fseek(f, 0, SEEK_SET);
    text = malloc(len + 1);
    assert(text != NULL);
    fread(text, 1, len, f);
    text[len] = '\0';
    fclose(f);

    unsigned int shader = glCreateShader(type);
    glShaderSource(shader, 1, (const GLchar* const*) &text, NULL);
    glCompileShader(shader);

    GLuint compiled;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);

    if (compiled == 0) {
        fprintf(stderr, "Shader at path %s failed to compile\n", path);
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, NULL, infoLog);
        fprintf(stderr, "Error log:\n%s\n", infoLog);
        free(text);
        glfwTerminate();
        exit(-1);
    }

    free(text);
    return shader;
}

void swap(int *a, int *b) {
    int temp = *a;
    *a = *b;
    *b = temp;
}

float randf() {
    float r = (float)rand() / (float)RAND_MAX;
    return r;
}

int main() {
    glfwSetErrorCallback(glfw_error_callback);

    if (!glfwInit()) {
        fprintf(stderr, "Could not initialize GLFW\n");
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 4);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GL_TRUE);

    GLFWwindow *window = glfwCreateWindow(WIDTH, HEIGHT, "Slime Simulation", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Could not create GLFW window\n");
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    
    if (!gladLoadGLLoader((GLADloadproc) glfwGetProcAddress)) {
        fprintf(stderr, "Failed to initialize glad\n");
        return -1;
    }

    srand(time(NULL));

    glViewport(0, 0, WIDTH, HEIGHT);

    float quad[24] = {
        // ndc      // uv 
       -1.f, -1.f,  0.f, 0.f,
        1.f, -1.f,  1.f, 0.f,
        1.f,  1.f,  1.f, 1.f,

        1.f,  1.f,  1.f, 1.f,
       -1.f,  1.f,  0.f, 1.f,
       -1.f, -1.f,  0.f, 0.f,
    };

    unsigned int VAO, VBO; // vbo only for full screen quad

    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    glGenBuffers(1, &VBO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, 24 * sizeof(float), quad, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*) 0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*) (2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // do not need to add agent buffer to screen program, just the texture

    // instantiate agents
    struct Agent *agents = malloc(NUM_INSTANCES * sizeof(struct Agent));
    if (!agents) {
        fprintf(stderr, "Failed to allocate agents\n"); exit(-1);
    }
    for (int i = 0; i < NUM_INSTANCES; i++) {
        float angle = randf() * 2 * PI;
        float dist = sqrt(randf()) * SPAWN_RADIUS * 50;

        struct Agent agent = (struct Agent) {
            .x = dist * cos(angle) + (2 * randf() - 1) * 0.01,
            .y = dist * sin(angle) + (2 * randf() - 1) * 0.01,
            .vx = speed * (cos(angle + PI)),
            .vy = speed * (sin(angle + PI))
        };
        agents[i] = agent;
    }

    unsigned int agentVBO;
    glGenBuffers(1, &agentVBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, agentVBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, NUM_INSTANCES * sizeof(struct Agent), agents, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, agentVBO); // for compute shader

    // create slime textures
    unsigned int readTex = 0;
    unsigned int writeTex = 1;

    unsigned int slimeTex[2];
    glGenTextures(2, slimeTex);

    for (int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, slimeTex[i]);

        glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA32F, WIDTH, HEIGHT);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        float zero[4] = {0.f, 0.f, 0.f, 0.f};
        glClearTexImage(slimeTex[i], 0, GL_RGBA, GL_FLOAT, zero);
    }

    unsigned int screen_program = glCreateProgram();

    glAttachShader(screen_program, load_shader(GL_VERTEX_SHADER, "./shader.vert"));
    glAttachShader(screen_program, load_shader(GL_FRAGMENT_SHADER, "./shader.frag"));
    glLinkProgram(screen_program);

    GLint linked;
    glGetProgramiv(screen_program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512];
        glGetProgramInfoLog(screen_program, 512, NULL, log);
        fprintf(stderr, "Screen program link error:\n%s\n", log);
        exit(-1);
    }

    unsigned int compute_program = glCreateProgram();

    glAttachShader(compute_program, load_shader(GL_COMPUTE_SHADER, "./compute.glsl"));
    glLinkProgram(compute_program);

    GLint linked_compute;
    glGetProgramiv(compute_program, GL_LINK_STATUS, &linked_compute);
    if (!linked_compute) {
        char log[512];
        glGetProgramInfoLog(compute_program, 512, NULL, log);
        fprintf(stderr, "Compute program link error:\n%s\n", log);
        exit(-1);
    }

    unsigned int decay_program = glCreateProgram(); // decay works both as decaying the trails as well as a forward pass, passing data from WRITE to READ
    glAttachShader(decay_program, load_shader(GL_COMPUTE_SHADER, "./decay.glsl"));
    glLinkProgram(decay_program);

    GLint linked_decay;
    glGetProgramiv(decay_program, GL_LINK_STATUS, &linked_decay);
    if (!linked_decay) {
        char log[512];
        glGetProgramInfoLog(decay_program, 512, NULL, log);
        fprintf(stderr, "Decay program link error:\n%s\n", log);
        exit(-1);
    }

    while (!glfwWindowShouldClose(window)) {
        glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(compute_program);

        glBindImageTexture(1, slimeTex[readTex], 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
        glBindImageTexture(2, slimeTex[writeTex], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);

        int groups = (NUM_INSTANCES + 255) / 256; // ceil divide by 256

        glUniform1i(glGetUniformLocation(compute_program, "WIDTH"), WIDTH);
        glUniform1i(glGetUniformLocation(compute_program, "HEIGHT"), HEIGHT);
        glUniform1i(glGetUniformLocation(compute_program, "NUM_INSTANCES"), NUM_INSTANCES);
        glUniform1f(glGetUniformLocation(compute_program, "speed"), speed);
        glUniform1f(glGetUniformLocation(compute_program, "dt"), 0.01f);

        // float zero[4] = {0, 0, 0, 0};
        // glClearTexImage(slimeTex[writeTex], 0, GL_RGBA, GL_FLOAT, zero);

        glDispatchCompute(groups, 1, 1);

        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

        swap(&readTex, &writeTex);

        glUseProgram(decay_program);
        glUniform1ui(glGetUniformLocation(decay_program, "WIDTH"), WIDTH);
        glUniform1ui(glGetUniformLocation(decay_program, "HEIGHT"), HEIGHT);
        glBindImageTexture(0, slimeTex[readTex], 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
        glBindImageTexture(1, slimeTex[writeTex], 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);

        int gx = (WIDTH  + 15) / 16;
        int gy = (HEIGHT + 15) / 16;
        glDispatchCompute(gx, gy, 1);

        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

        glUseProgram(screen_program);

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, slimeTex[readTex]);
        glUniform1i(glGetUniformLocation(screen_program, "tex"), 0);

        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    return 0;
}
