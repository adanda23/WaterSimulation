# Water Simulation

An OpenGL-based water simulation project featuring an orbital camera system and a real-time physics-based water surface simulation with interactive controls.

**Note:** The program may take a moment to initialize when first launched.

## Features

- **Orbital Camera System**: Smooth camera controls using spherical coordinates with mouse-based rotation and zoom
- **Real-time Water Physics Simulation**: Dynamic wave propagation using numerical methods
- **High-resolution Surface Mesh**: 50x50 triangulated plane mesh with per-vertex displacement
- **Phong Lighting**: Realistic lighting with ambient, diffuse, and specular components
- **Interactive Mouse Controls**: Intuitive camera manipulation with drag-to-rotate and scroll-to-zoom
- **ImGui-based GUI**: Clean interface for rendering options and simulation controls
- **Wireframe Mode**: Toggle between solid and wireframe rendering for visualization
- **FPS Display**: Real-time performance monitoring

## Dependencies

- OpenGL 3.3+
- GLEW (OpenGL Extension Wrangler)
- GLFW3 (windowing and input)
- GLM (mathematics library)
- ImGui (included in repository)

### Installing Dependencies

**Ubuntu/Debian:**
```bash
sudo apt-get install libglew-dev libglfw3-dev libglm-dev
```

**macOS (with Homebrew):**
```bash
brew install glew glfw glm
```

**Arch Linux:**
```bash
sudo pacman -S glew glfw-x11 glm
```

## Building

### Using Makefile
```bash
make
./water_sim
```

### Using CMake
```bash
mkdir build && cd build
cmake ..
make
./water_sim
```

## Controls

- **Left mouse button + drag**: Rotate camera around the water surface
- **Scroll wheel**: Zoom in/out
- **GUI window**: Toggle wireframe mode and view real-time FPS
- **ESC**: Exit application

## Screenshots

### Regular Rendering Mode
![Regular rendering with Phong shading](screenshots/Regular.png)

The water surface rendered with Phong lighting, showing the dynamic wave simulation with realistic shading and specular highlights.

### Wireframe Mode
![Wireframe mode showing mesh structure](screenshots/Wireframe.png)

Wireframe view displaying the underlying 50x50 triangulated mesh structure and vertex displacement from the water simulation.

## Implementation Details

### Rendering Pipeline
- **Vertex Shader**: Transforms vertices using model-view-projection matrices with dynamic displacement
- **Fragment Shader**: Implements Phong lighting model with configurable ambient, diffuse, and specular components
- **Mesh Generation**: Procedural triangle mesh generation with indexed drawing for efficiency

### Camera System
- Spherical coordinate system (radius, theta, phi) for smooth orbital movement
- View matrix calculated using `glm::lookAt()` centered on the water plane
- Mouse capture detection prevents unwanted camera movement when interacting with GUI

### Water Simulation
- Physics-based wave propagation with per-vertex height displacement
- Normal recalculation for accurate lighting on dynamic surfaces
- Time-based animation integrated into the render loop

## Future Enhancements

- Advanced wave models (FFT-based ocean simulation)
- Water surface reflections and refractions
- Foam and spray particle effects
- Interactive wave generation (mouse click creates ripples)
- Multiple wave sources and interference patterns