#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>
#include <fstream>
#include <sstream>
#include <cmath>

// STB image loading
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

// ImGui includes
#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_opengl3.h"

// Window dimensions
const GLuint WIDTH = 1920, HEIGHT = 1200;

// Camera parameters
float cameraRadius = 5.0f;
float cameraTheta = 0.0f;  // Horizontal angle
float cameraPhi = M_PI / 4.0f;  // Vertical angle (45 degrees)
glm::vec3 cameraTarget = glm::vec3(0.0f, 0.0f, 0.0f);

// Mouse control
double lastX = WIDTH / 2.0;
double lastY = HEIGHT / 2.0;
bool firstMouse = true;
bool mousePressed = false;

// Plane parameters
int planeResolution = 50;  // Number of vertices per side (adjustable via GUI)

// Wave simulation parameters
struct Wave {
    glm::vec2 origin;      // (x, z) position where wave spawned
    float amplitude;       // Wave height
    float wavelength;      // Distance between peaks
    float speed;           // Propagation speed
    float spawnTime;       // Time when wave was created
    bool active;           // Whether this wave slot is in use
};

const int MAX_WAVES = 10;
Wave waves[MAX_WAVES];
float currentTime = 0.0f;

// Wave parameters (adjustable via GUI)
float waveAmplitude = 0.15f;
float waveWavelength = 0.8f;
float waveSpeed = 1.0f;

// Rendering options
bool wireframeMode = false;

// Shader sources
GLuint shaderProgram;
GLuint boxShaderProgram;
GLuint VAO, VBO, EBO;
GLuint boxVAO, boxVBO, boxEBO;
int indexCount;
int boxIndexCount;

// Textures
const int NORMAL_MAP_FRAME_COUNT = 120;
GLuint waterNormalMaps[120];
int currentNormalMapFrame = 0;
float normalMapFrameTime = 0.0f;
const float NORMAL_MAP_FPS = 30.0f;  // Animate at 30 FPS

// Function prototypes
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_button_callback(GLFWwindow* window, int button, int action, int mods);
void cursor_position_callback(GLFWwindow* window, double xpos, double ypos);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow* window);
std::string loadShaderSource(const char* filepath);
GLuint compileShader(const char* source, GLenum shaderType);
GLuint createShaderProgram(const char* vertexPath, const char* fragmentPath);
void generatePlaneMesh(std::vector<float>& vertices, std::vector<unsigned int>& indices);
void generateBoxMesh(std::vector<float>& vertices, std::vector<unsigned int>& indices);
void regenerateMesh();
glm::vec3 getCameraPosition();
void initializeWaves();
void spawnWave();
void updateWaves();
void checkGLError(const char* location);
GLuint loadTexture(const char* filepath);

int main() {
    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return -1;
    }

    // Configure GLFW
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    #ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    #endif

    // Create window
    GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "Water Simulation", nullptr, nullptr);
    if (window == nullptr) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetMouseButtonCallback(window, mouse_button_callback);
    glfwSetCursorPosCallback(window, cursor_position_callback);
    glfwSetScrollCallback(window, scroll_callback);

    // Initialize GLEW
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW" << std::endl;
        return -1;
    }

    // Configure OpenGL
    glEnable(GL_DEPTH_TEST);
    glViewport(0, 0, WIDTH, HEIGHT);

    // Initialize ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();

    // Increase font size for better readability
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(1.3f);  // Scale all UI elements by 1.3x
    io.FontGlobalScale = 1.3f;   // Scale font size by 1.3x

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // Build and compile shaders
    shaderProgram = createShaderProgram("shader.vert", "shader.frag");

    if (shaderProgram == 0) {
        std::cerr << "Failed to create shader program!" << std::endl;
        return -1;
    }

    std::cout << "Shader program created successfully" << std::endl;

    // Generate plane mesh
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    generatePlaneMesh(vertices, indices);
    indexCount = indices.size();

    std::cout << "Generated mesh: " << (vertices.size() / 8) << " vertices, "
              << (indices.size() / 3) << " triangles" << std::endl;

    // Create buffers
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    // Position attribute (location = 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // Normal attribute (location = 1)
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    // Texture coordinate attribute (location = 2)
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);

    // Build and compile box shaders
    boxShaderProgram = createShaderProgram("box.vert", "box.frag");

    if (boxShaderProgram == 0) {
        std::cerr << "Failed to create box shader program!" << std::endl;
        return -1;
    }

    // Generate box mesh
    std::vector<float> boxVertices;
    std::vector<unsigned int> boxIndices;
    generateBoxMesh(boxVertices, boxIndices);
    boxIndexCount = boxIndices.size();

    std::cout << "Generated box: " << (boxVertices.size() / 6) << " vertices, "
              << (boxIndices.size() / 3) << " triangles" << std::endl;

    // Create box buffers
    glGenVertexArrays(1, &boxVAO);
    glGenBuffers(1, &boxVBO);
    glGenBuffers(1, &boxEBO);

    glBindVertexArray(boxVAO);

    glBindBuffer(GL_ARRAY_BUFFER, boxVBO);
    glBufferData(GL_ARRAY_BUFFER, boxVertices.size() * sizeof(float), boxVertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, boxEBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, boxIndices.size() * sizeof(unsigned int), boxIndices.data(), GL_STATIC_DRAW);

    // Position attribute
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // Normal attribute
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    // Load animated normal map sequence
    std::cout << "Loading animated normal maps..." << std::endl;
    for (int i = 0; i < NORMAL_MAP_FRAME_COUNT; i++) {
        char filename[256];
        snprintf(filename, sizeof(filename), "assets/%04d.png", i + 1);
        waterNormalMaps[i] = loadTexture(filename);
    }
    std::cout << "Loaded " << NORMAL_MAP_FRAME_COUNT << " normal map frames" << std::endl;

    // Initialize wave system
    initializeWaves();

    std::cout << "Controls:" << std::endl;
    std::cout << "  - Left mouse button + drag: Rotate camera" << std::endl;
    std::cout << "  - Scroll wheel: Zoom in/out" << std::endl;
    std::cout << "  - ESC: Exit" << std::endl;

    // Render loop
    while (!glfwWindowShouldClose(window)) {
        // Update time
        currentTime = glfwGetTime();

        // Update normal map animation
        normalMapFrameTime += ImGui::GetIO().DeltaTime;
        if (normalMapFrameTime >= 1.0f / NORMAL_MAP_FPS) {
            normalMapFrameTime = 0.0f;
            currentNormalMapFrame = (currentNormalMapFrame + 1) % NORMAL_MAP_FRAME_COUNT;
        }

        // Update wave simulation
        updateWaves();

        processInput(window);

        // Clear buffers
        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Start ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        // Create ImGui window
        ImGui::Begin("Water Simulation Controls");

        // Rendering options
        if (ImGui::CollapsingHeader("Rendering Options", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::Checkbox("Wireframe Mode", &wireframeMode);
            ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
        }

        // Mesh settings
        if (ImGui::CollapsingHeader("Mesh Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
            int previousResolution = planeResolution;
            ImGui::SliderInt("Resolution", &planeResolution, 10, 200, "%d");

            // Show triangle count
            int triangleCount = (planeResolution - 1) * (planeResolution - 1) * 2;
            ImGui::Text("Triangles: %d", triangleCount);

            // Regenerate mesh if resolution changed
            if (planeResolution != previousResolution) {
                regenerateMesh();
            }
        }

        // Wave parameters
        if (ImGui::CollapsingHeader("Wave Parameters", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("Amplitude", &waveAmplitude, 0.01f, 0.5f, "%.3f");
            ImGui::SliderFloat("Wavelength", &waveWavelength, 0.2f, 2.0f, "%.2f");
            ImGui::SliderFloat("Speed", &waveSpeed, 0.1f, 3.0f, "%.2f");

            ImGui::Separator();

            // Count active waves
            int activeWaveCount = 0;
            for (int i = 0; i < MAX_WAVES; i++) {
                if (waves[i].active) activeWaveCount++;
            }
            ImGui::Text("Active Waves: %d / %d", activeWaveCount, MAX_WAVES);

            // Manual wave spawn button
            if (ImGui::Button("Spawn Wave Now")) {
                spawnWave();
            }
        }

        ImGui::End();

        // Set polygon mode based on wireframe toggle
        if (wireframeMode) {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        } else {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        // Use shader
        glUseProgram(shaderProgram);

        // Set up matrices
        glm::mat4 model = glm::mat4(1.0f);

        glm::vec3 cameraPos = getCameraPosition();
        glm::mat4 view = glm::lookAt(cameraPos, cameraTarget, glm::vec3(0.0f, 1.0f, 0.0f));

        glm::mat4 projection = glm::perspective(glm::radians(45.0f),
                                                (float)WIDTH / (float)HEIGHT,
                                                0.1f, 100.0f);

        // Set uniforms
        GLint modelLoc = glGetUniformLocation(shaderProgram, "model");
        GLint viewLoc = glGetUniformLocation(shaderProgram, "view");
        GLint projLoc = glGetUniformLocation(shaderProgram, "projection");
        GLint cameraPosLoc = glGetUniformLocation(shaderProgram, "cameraPos");
        GLint lightPosLoc = glGetUniformLocation(shaderProgram, "lightPos");

        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projLoc, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(cameraPosLoc, 1, glm::value_ptr(cameraPos));

        glm::vec3 lightPos = glm::vec3(5.0f, 10.0f, 5.0f);
        glUniform3fv(lightPosLoc, 1, glm::value_ptr(lightPos));

        // Bind current animated normal map frame
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, waterNormalMaps[currentNormalMapFrame]);
        glUniform1i(glGetUniformLocation(shaderProgram, "waterNormalMap"), 0);

        // Set wave uniforms
        GLint timeLoc = glGetUniformLocation(shaderProgram, "time");
        glUniform1f(timeLoc, currentTime);

        // Pass wave data to shader
        for (int i = 0; i < MAX_WAVES; i++) {
            std::string baseName = "waves[" + std::to_string(i) + "].";

            GLint originLoc = glGetUniformLocation(shaderProgram, (baseName + "origin").c_str());
            GLint amplitudeLoc = glGetUniformLocation(shaderProgram, (baseName + "amplitude").c_str());
            GLint wavelengthLoc = glGetUniformLocation(shaderProgram, (baseName + "wavelength").c_str());
            GLint speedLoc = glGetUniformLocation(shaderProgram, (baseName + "speed").c_str());
            GLint spawnTimeLoc = glGetUniformLocation(shaderProgram, (baseName + "spawnTime").c_str());
            GLint isActiveLoc = glGetUniformLocation(shaderProgram, (baseName + "isActive").c_str());

            glUniform2fv(originLoc, 1, glm::value_ptr(waves[i].origin));
            glUniform1f(amplitudeLoc, waves[i].amplitude);
            glUniform1f(wavelengthLoc, waves[i].wavelength);
            glUniform1f(speedLoc, waves[i].speed);
            glUniform1f(spawnTimeLoc, waves[i].spawnTime);
            glUniform1i(isActiveLoc, waves[i].active ? 1 : 0);
        }

        // ===== RENDER OPAQUE OBJECTS FIRST =====
        // Draw box (aquarium walls and floor)
        glUseProgram(boxShaderProgram);

        // Set up matrices (same as water)
        GLint boxModelLoc = glGetUniformLocation(boxShaderProgram, "model");
        GLint boxViewLoc = glGetUniformLocation(boxShaderProgram, "view");
        GLint boxProjLoc = glGetUniformLocation(boxShaderProgram, "projection");
        GLint boxCameraPosLoc = glGetUniformLocation(boxShaderProgram, "cameraPos");
        GLint boxLightPosLoc = glGetUniformLocation(boxShaderProgram, "lightPos");
        GLint boxColorLoc = glGetUniformLocation(boxShaderProgram, "objectColor");
        GLint boxAlphaLoc = glGetUniformLocation(boxShaderProgram, "alpha");

        glUniformMatrix4fv(boxModelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(boxViewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(boxProjLoc, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(boxCameraPosLoc, 1, glm::value_ptr(cameraPos));
        glUniform3fv(boxLightPosLoc, 1, glm::value_ptr(lightPos));

        // Draw floor (opaque, sandy color)
        glUniform3f(boxColorLoc, 0.76f, 0.70f, 0.50f);  // Sandy beige
        glUniform1f(boxAlphaLoc, 1.0f);
        glBindVertexArray(boxVAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);  // First quad (floor)
        glBindVertexArray(0);

        // ===== RENDER TRANSPARENT OBJECTS (with depth writes disabled) =====
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);  // Disable depth writes for transparent objects

        // Draw water volume
        glUseProgram(shaderProgram);
        // (uniforms already set above)
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        // Draw walls (semi-transparent glass)
        glUseProgram(boxShaderProgram);
        glUniform3f(boxColorLoc, 0.7f, 0.85f, 0.9f);  // Light cyan/glass color
        glUniform1f(boxAlphaLoc, 0.15f);  // Very transparent
        glBindVertexArray(boxVAO);
        glDrawElements(GL_TRIANGLES, boxIndexCount - 6, GL_UNSIGNED_INT, (void*)(6 * sizeof(unsigned int)));  // Remaining quads (walls)
        glBindVertexArray(0);

        // Re-enable depth writes
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);

        // Render ImGui
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup
    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteProgram(shaderProgram);

    glDeleteVertexArrays(1, &boxVAO);
    glDeleteBuffers(1, &boxVBO);
    glDeleteBuffers(1, &boxEBO);
    glDeleteProgram(boxShaderProgram);

    // Cleanup ImGui
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwTerminate();
    return 0;
}

void generatePlaneMesh(std::vector<float>& vertices, std::vector<unsigned int>& indices) {
    float size = 2.18f;  // Plane extends from -size to +size (slightly smaller than aquarium to prevent z-fighting)
    float step = (2.0f * size) / (planeResolution - 1);
    float waterBottom = -1.48f;  // Bottom of water (slightly above aquarium floor to prevent z-fighting)

    // Helper lambda to add a vertex with position, normal, and texture coordinates
    auto addVertex = [&](float x, float y, float z, float nx, float ny, float nz, float u, float v) {
        vertices.push_back(x);
        vertices.push_back(y);
        vertices.push_back(z);
        vertices.push_back(nx);
        vertices.push_back(ny);
        vertices.push_back(nz);
        vertices.push_back(u);
        vertices.push_back(v);
    };

    // ===== TOP SURFACE (wave-displaced water surface) =====
    for (int z = 0; z < planeResolution; z++) {
        for (int x = 0; x < planeResolution; x++) {
            float xPos = -size + x * step;
            float zPos = -size + z * step;
            float yPos = 0.0f;  // Will be displaced by waves in shader

            // Texture coordinates (0-1 range, tiled 2x for detail)
            float u = (float)x / (planeResolution - 1) * 2.0f;
            float v = (float)z / (planeResolution - 1) * 2.0f;

            addVertex(xPos, yPos, zPos, 0.0f, 1.0f, 0.0f, u, v);  // Normal pointing up
        }
    }

    // Generate indices for top surface triangles
    for (int z = 0; z < planeResolution - 1; z++) {
        for (int x = 0; x < planeResolution - 1; x++) {
            int topLeft = z * planeResolution + x;
            int topRight = topLeft + 1;
            int bottomLeft = (z + 1) * planeResolution + x;
            int bottomRight = bottomLeft + 1;

            // First triangle
            indices.push_back(topLeft);
            indices.push_back(bottomLeft);
            indices.push_back(topRight);

            // Second triangle
            indices.push_back(topRight);
            indices.push_back(bottomLeft);
            indices.push_back(bottomRight);
        }
    }

    // ===== VERTICAL SIDES (to create water volume) =====
    unsigned int baseVertexCount = planeResolution * planeResolution;

    // FRONT SIDE (negative Z edge)
    for (int x = 0; x < planeResolution; x++) {
        float xPos = -size + x * step;
        float u = (float)x / (planeResolution - 1) * 2.0f;
        // Top vertex (will be displaced by waves)
        addVertex(xPos, 0.0f, -size, 0.0f, 0.0f, -1.0f, u, 0.0f);
        // Bottom vertex (static)
        addVertex(xPos, waterBottom, -size, 0.0f, 0.0f, -1.0f, u, 1.0f);
    }
    for (int x = 0; x < planeResolution - 1; x++) {
        unsigned int base = baseVertexCount + x * 2;
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 2);
        indices.push_back(base + 1);
        indices.push_back(base + 3);
    }
    baseVertexCount += planeResolution * 2;

    // BACK SIDE (positive Z edge)
    for (int x = 0; x < planeResolution; x++) {
        float xPos = -size + x * step;
        float u = (float)x / (planeResolution - 1) * 2.0f;
        addVertex(xPos, 0.0f, size, 0.0f, 0.0f, 1.0f, u, 0.0f);
        addVertex(xPos, waterBottom, size, 0.0f, 0.0f, 1.0f, u, 1.0f);
    }
    for (int x = 0; x < planeResolution - 1; x++) {
        unsigned int base = baseVertexCount + x * 2;
        indices.push_back(base + 2);
        indices.push_back(base + 1);
        indices.push_back(base);
        indices.push_back(base + 3);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }
    baseVertexCount += planeResolution * 2;

    // LEFT SIDE (negative X edge)
    for (int z = 0; z < planeResolution; z++) {
        float zPos = -size + z * step;
        float u = (float)z / (planeResolution - 1) * 2.0f;
        addVertex(-size, 0.0f, zPos, -1.0f, 0.0f, 0.0f, u, 0.0f);
        addVertex(-size, waterBottom, zPos, -1.0f, 0.0f, 0.0f, u, 1.0f);
    }
    for (int z = 0; z < planeResolution - 1; z++) {
        unsigned int base = baseVertexCount + z * 2;
        indices.push_back(base + 2);
        indices.push_back(base + 1);
        indices.push_back(base);
        indices.push_back(base + 3);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
    }
    baseVertexCount += planeResolution * 2;

    // RIGHT SIDE (positive X edge)
    for (int z = 0; z < planeResolution; z++) {
        float zPos = -size + z * step;
        float u = (float)z / (planeResolution - 1) * 2.0f;
        addVertex(size, 0.0f, zPos, 1.0f, 0.0f, 0.0f, u, 0.0f);
        addVertex(size, waterBottom, zPos, 1.0f, 0.0f, 0.0f, u, 1.0f);
    }
    for (int z = 0; z < planeResolution - 1; z++) {
        unsigned int base = baseVertexCount + z * 2;
        indices.push_back(base);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 2);
        indices.push_back(base + 1);
        indices.push_back(base + 3);
    }
}

void generateBoxMesh(std::vector<float>& vertices, std::vector<unsigned int>& indices) {
    // Box dimensions - slightly larger than water plane (which is 4x4)
    float width = 2.2f;   // Half-width in X
    float height = 1.5f;  // Height in Y
    float depth = 2.2f;   // Half-depth in Z

    // Helper lambda to add a vertex with position and normal
    auto addVertex = [&](float x, float y, float z, float nx, float ny, float nz) {
        vertices.push_back(x);
        vertices.push_back(y);
        vertices.push_back(z);
        vertices.push_back(nx);
        vertices.push_back(ny);
        vertices.push_back(nz);
    };

    // Helper lambda to add a quad (two triangles) given 4 vertex indices
    auto addQuad = [&](unsigned int v0, unsigned int v1, unsigned int v2, unsigned int v3) {
        indices.push_back(v0);
        indices.push_back(v1);
        indices.push_back(v2);
        indices.push_back(v0);
        indices.push_back(v2);
        indices.push_back(v3);
    };

    unsigned int baseIndex = 0;

    // FLOOR (bottom face, facing up)
    addVertex(-width, -height, -depth,  0.0f,  1.0f,  0.0f);
    addVertex( width, -height, -depth,  0.0f,  1.0f,  0.0f);
    addVertex( width, -height,  depth,  0.0f,  1.0f,  0.0f);
    addVertex(-width, -height,  depth,  0.0f,  1.0f,  0.0f);
    addQuad(baseIndex, baseIndex+1, baseIndex+2, baseIndex+3);
    baseIndex += 4;

    // FRONT WALL (negative Z, facing toward +Z)
    addVertex(-width, -height, -depth,  0.0f,  0.0f,  1.0f);
    addVertex( width, -height, -depth,  0.0f,  0.0f,  1.0f);
    addVertex( width,  height, -depth,  0.0f,  0.0f,  1.0f);
    addVertex(-width,  height, -depth,  0.0f,  0.0f,  1.0f);
    addQuad(baseIndex, baseIndex+1, baseIndex+2, baseIndex+3);
    baseIndex += 4;

    // BACK WALL (positive Z, facing toward -Z)
    addVertex( width, -height,  depth,  0.0f,  0.0f, -1.0f);
    addVertex(-width, -height,  depth,  0.0f,  0.0f, -1.0f);
    addVertex(-width,  height,  depth,  0.0f,  0.0f, -1.0f);
    addVertex( width,  height,  depth,  0.0f,  0.0f, -1.0f);
    addQuad(baseIndex, baseIndex+1, baseIndex+2, baseIndex+3);
    baseIndex += 4;

    // LEFT WALL (negative X, facing toward +X)
    addVertex(-width, -height,  depth,  1.0f,  0.0f,  0.0f);
    addVertex(-width, -height, -depth,  1.0f,  0.0f,  0.0f);
    addVertex(-width,  height, -depth,  1.0f,  0.0f,  0.0f);
    addVertex(-width,  height,  depth,  1.0f,  0.0f,  0.0f);
    addQuad(baseIndex, baseIndex+1, baseIndex+2, baseIndex+3);
    baseIndex += 4;

    // RIGHT WALL (positive X, facing toward -X)
    addVertex( width, -height, -depth, -1.0f,  0.0f,  0.0f);
    addVertex( width, -height,  depth, -1.0f,  0.0f,  0.0f);
    addVertex( width,  height,  depth, -1.0f,  0.0f,  0.0f);
    addVertex( width,  height, -depth, -1.0f,  0.0f,  0.0f);
    addQuad(baseIndex, baseIndex+1, baseIndex+2, baseIndex+3);
}

void regenerateMesh() {
    // Generate new mesh data with current resolution
    std::vector<float> vertices;
    std::vector<unsigned int> indices;
    generatePlaneMesh(vertices, indices);
    indexCount = indices.size();

    std::cout << "Regenerated mesh: " << (vertices.size() / 6) << " vertices, "
              << (indices.size() / 3) << " triangles (resolution: "
              << planeResolution << ")" << std::endl;

    // Update GPU buffers with new data
    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);
}

glm::vec3 getCameraPosition() {
    float x = cameraRadius * sin(cameraPhi) * cos(cameraTheta);
    float y = cameraRadius * cos(cameraPhi);
    float z = cameraRadius * sin(cameraPhi) * sin(cameraTheta);
    return cameraTarget + glm::vec3(x, y, z);
}

void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    (void)window;  // Suppress unused parameter warning
    glViewport(0, 0, width, height);
}

void mouse_button_callback(GLFWwindow* window, int button, int action, int mods) {
    (void)window; (void)mods;  // Suppress unused parameter warnings

    // Don't process mouse input if ImGui wants to capture it
    if (ImGui::GetIO().WantCaptureMouse)
        return;

    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        if (action == GLFW_PRESS) {
            mousePressed = true;
            firstMouse = true;
        } else if (action == GLFW_RELEASE) {
            mousePressed = false;
        }
    }
}

void cursor_position_callback(GLFWwindow* window, double xpos, double ypos) {
    (void)window;  

    if (!mousePressed)
        return;

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.005f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    cameraTheta += xoffset;
    cameraPhi += yoffset;

    if (cameraPhi < 0.1f)
        cameraPhi = 0.1f;
    if (cameraPhi > M_PI - 0.1f)
        cameraPhi = M_PI - 0.1f;
}

void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    (void)window; (void)xoffset;  // Suppress unused parameter warnings

    cameraRadius -= (float)yoffset * 0.5f;
    if (cameraRadius < 1.0f)
        cameraRadius = 1.0f;
    if (cameraRadius > 20.0f)
        cameraRadius = 20.0f;
}

std::string loadShaderSource(const char* filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "Failed to open shader file: " << filepath << std::endl;
        return "";
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

GLuint compileShader(const char* source, GLenum shaderType) {
    GLuint shader = glCreateShader(shaderType);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetShaderInfoLog(shader, 512, nullptr, infoLog);
        std::cerr << "Shader compilation failed:\n" << infoLog << std::endl;
    }
    return shader;
}

GLuint createShaderProgram(const char* vertexPath, const char* fragmentPath) {
    std::string vertexSource = loadShaderSource(vertexPath);
    std::string fragmentSource = loadShaderSource(fragmentPath);

    GLuint vertexShader = compileShader(vertexSource.c_str(), GL_VERTEX_SHADER);
    GLuint fragmentShader = compileShader(fragmentSource.c_str(), GL_FRAGMENT_SHADER);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    GLint success;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success) {
        char infoLog[512];
        glGetProgramInfoLog(program, 512, nullptr, infoLog);
        std::cerr << "Shader program linking failed:\n" << infoLog << std::endl;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

void initializeWaves() {
    // Initialize all wave slots as inactive
    for (int i = 0; i < MAX_WAVES; i++) {
        waves[i].active = false;
        waves[i].origin = glm::vec2(0.0f);
        waves[i].amplitude = 0.0f;
        waves[i].wavelength = 1.0f;
        waves[i].speed = 1.0f;
        waves[i].spawnTime = 0.0f;
    }
}

void spawnWave() {
    // Find an inactive wave slot
    int slotIndex = -1;
    for (int i = 0; i < MAX_WAVES; i++) {
        if (!waves[i].active) {
            slotIndex = i;
            break;
        }
    }

    // If no slots available, replace the oldest wave
    if (slotIndex == -1) {
        float oldestTime = currentTime;
        for (int i = 0; i < MAX_WAVES; i++) {
            if (waves[i].spawnTime < oldestTime) {
                oldestTime = waves[i].spawnTime;
                slotIndex = i;
            }
        }
    }

    // Spawn wave at random position within plane bounds
    float spawnRange = 1.5f;  // Spawn within center region of the plane
    float randomX = ((float)rand() / RAND_MAX) * 2.0f * spawnRange - spawnRange;
    float randomZ = ((float)rand() / RAND_MAX) * 2.0f * spawnRange - spawnRange;

    waves[slotIndex].origin = glm::vec2(randomX, randomZ);
    waves[slotIndex].amplitude = waveAmplitude;
    waves[slotIndex].wavelength = waveWavelength;
    waves[slotIndex].speed = waveSpeed;
    waves[slotIndex].spawnTime = currentTime;
    waves[slotIndex].active = true;
}

void updateWaves() {
    // Automatic wave spawning disabled - use manual spawning via GUI button

    // Deactivate waves that have propagated too far or are too old
    const float MAX_WAVE_LIFETIME = 10.0f;
    for (int i = 0; i < MAX_WAVES; i++) {
        if (waves[i].active) {
            float age = currentTime - waves[i].spawnTime;
            if (age > MAX_WAVE_LIFETIME) {
                waves[i].active = false;
            }
        }
    }
}

void checkGLError(const char* location) {
    GLenum err;
    while ((err = glGetError()) != GL_NO_ERROR) {
        std::cerr << "OpenGL error at " << location << ": " << err << std::endl;
    }
}

GLuint loadTexture(const char* filepath) {
    GLuint textureID;
    glGenTextures(1, &textureID);

    int width, height, nrChannels;
    unsigned char* data = stbi_load(filepath, &width, &height, &nrChannels, 0);
    if (data) {
        GLenum format = GL_RGB;
        if (nrChannels == 1)
            format = GL_RED;
        else if (nrChannels == 3)
            format = GL_RGB;
        else if (nrChannels == 4)
            format = GL_RGBA;

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);

        // Set texture wrapping and filtering
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
        std::cout << "Loaded texture: " << filepath << " (" << width << "x" << height << ")" << std::endl;
    } else {
        std::cerr << "Failed to load texture: " << filepath << std::endl;
        stbi_image_free(data);
    }

    return textureID;
}
