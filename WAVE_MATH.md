# Real-Time Water Simulation - Technical Overview

## Quick Summary (For Presentations)

This is an **interactive 3D water simulation** built with OpenGL that combines:
- **Physics-based wave propagation** using radial sine waves
- **Animated normal mapping** (120 frames at 30 FPS) for surface detail
- **Real-time lighting** with Phong shading and Fresnel effects
- **Manual wave spawning** via interactive GUI controls

The water is rendered in a **glass aquarium** with depth-based coloring (shallow = turquoise, deep = dark blue) and transparency effects.

## Height Map Concept

### What is a Height Map?
A **height map** is a 2D grid where each position stores a height (or displacement) value. Think of it like a terrain map where:
- The X and Z coordinates represent positions on a flat surface
- The Y value (height) represents how much that point is raised or lowered

In our water simulation, the height map is **procedurally generated** in real-time rather than stored as a texture. For any point (x, z) on the water surface, we calculate the height by evaluating the wave equation.

### How We Use Height Maps

**1. Vertex Displacement (Geometry)**
- Start with a flat mesh (all vertices at y = 0)
- For each vertex, calculate its height from the wave equation: `h(x, z, t)`
- Displace the vertex upward/downward by this height
- Result: The flat mesh becomes a dynamic, rippling surface

**2. Normal Calculation (Lighting)**
- Sample the height map at neighboring positions around each vertex
- Use finite differences to compute how the surface is tilted
- Calculate the surface normal (perpendicular direction)
- Result: Proper lighting that responds to the wave shapes

**3. Dynamic Animation**
- Height values change over time as waves propagate
- Each frame, we recalculate heights for all vertices
- GPU computes this in parallel (vertex shader)
- Result: Real-time animated water surface

### Procedural vs. Texture-Based Height Maps
Our simulation uses **procedural generation**:
- ✅ Infinite detail (calculate at any resolution)
- ✅ Mathematically accurate wave physics
- ✅ Interactive (spawn waves dynamically)
- ✅ Low memory (just store wave parameters, not height values)

Traditional height maps use **pre-computed textures**:
- Static terrain (mountains, valleys)
- Stored as grayscale image (brightness = height)
- Fast to sample but cannot change dynamically

## Creating the Water Volume

### From Surface to Body of Water
Initially, we only had a **2D surface** (a flat plane that ripples). To make it look like a realistic body of water in an aquarium, we extended it into a **3D volume** that fills the tank from top to bottom.

### How We Added Depth

**1. Top Surface (Wave-Displaced)**
- Original 50×50 grid of vertices at y = 0
- Each vertex displaced by wave equation: `y_new = 0 + h(x, z, t)`
- Creates the animated rippling surface
- **Texture coordinates**: Tiled 2× for detail on top surface

**2. Vertical Side Walls (4 Edges)**
For each edge of the water plane, we created vertical strips:
- **Front/Back edges**: 50 vertices along X-axis
- **Left/Right edges**: 50 vertices along Z-axis
- Each edge vertex has TWO positions:
  - **Top**: Same (x, z) as surface, displaced by waves
  - **Bottom**: Same (x, z) but at y = -1.48 (aquarium floor)
- Connect top and bottom vertices with triangles to form walls
- **Normals**: Point outward from water volume

**3. Selective Wave Displacement**
Key technique: Only displace vertices at the **top surface**, not the sides/bottom:
```glsl
if (aPos.y >= -0.1) {
    // This is a top surface vertex - apply wave displacement
    heightDisplacement = getTotalHeight(xzPos);
} else {
    // This is a side/bottom vertex - keep it static
    heightDisplacement = 0.0;
}
```

This creates a realistic effect where:
- Top surface ripples and waves
- Vertical sides stretch smoothly with the waves
- Bottom edges stay anchored to the floor

**4. Complete Water Volume**
The final mesh consists of:
- **1 top surface**: 2,500 vertices (50×50), animated
- **4 side strips**: ~200 vertices total, partially animated
- **Total**: ~2,700 vertices forming a complete water body

### Why This Approach?

**Visual Realism:**
- See water depth through semi-transparent surface
- Depth-based color gradient (shallow turquoise → deep blue)
- Subsurface scattering effects visible through volume

**Performance:**
- Only top surface needs wave calculations
- Sides use simple vertex displacement
- Bottom vertices are completely static

**Transparency:**
- Can see sandy floor through water volume
- Glass walls visible behind water
- Proper depth sorting (opaque floor → transparent water → transparent walls)

## Wave Model: Radial Sine Waves

### Basic Wave Equation
For a single wave originating at position **(ox, oz)**, the height displacement at any point **(x, z)** is given by:

```
h(x, z, t) = A * sin(k * r - ω * t + φ)
```

Where:
- **h(x, z, t)**: Height displacement at position (x, z) at time t
- **A**: Amplitude (maximum wave height)
- **k**: Wave number = 2π / λ (where λ is wavelength)
- **r**: Radial distance from wave origin = √[(x - ox)² + (z - oz)²]
- **ω**: Angular frequency = 2π * f (where f is frequency)
- **t**: Time elapsed since wave spawn
- **φ**: Phase offset (usually 0)

### Relationship Between Parameters
The wave speed is determined by:
```
v = λ * f = ω / k
```

In our implementation:
- **Wavelength (λ)**: Distance between consecutive wave peaks
- **Speed (v)**: How fast the wave propagates
- **Frequency (f)**: v / λ
- **Angular frequency (ω)**: 2π * f = 2π * v / λ

### Wave Superposition
When multiple waves are active simultaneously, the total displacement is the sum of all individual wave contributions:

```
H(x, z, t) = Σ hi(x, z, t)
```

This creates complex interference patterns where waves constructively and destructively interfere.

## Normal Vector Calculation

### Why Recalculate Normals?
The original mesh has normals pointing straight up (0, 1, 0). After displacing vertices with wave heights, we must recalculate normals to ensure proper lighting on the deformed surface.

### Finite Difference Method
We calculate normals by sampling the height field at neighboring positions and computing tangent vectors:

```
1. Sample heights:
   h_center = H(x, z, t)
   h_right  = H(x + δx, z, t)
   h_left   = H(x - δx, z, t)
   h_up     = H(x, z + δz, t)
   h_down   = H(x, z - δz, t)

2. Compute tangent vectors (using central differences):
   tangent_x = (x + δx, h_right, z) - (x - δx, h_left, z)
            = (2*δx, h_right - h_left, 0)

   tangent_z = (x, h_up, z + δz) - (x, h_down, z - δz)
            = (0, h_up - h_down, 2*δz)

3. Normal via cross product:
   normal = normalize(tangent_z × tangent_x)
```

For a uniform grid with δx = δz = δ:
```
tangent_x = (2*δ, h_right - h_left, 0)
tangent_z = (0, h_up - h_down, 2*δ)

normal = normalize(cross(tangent_z, tangent_x))
       = normalize((-(h_right - h_left)*2*δ, 4*δ², -(h_up - h_down)*2*δ))
       = normalize((-(h_right - h_left), 2*δ, -(h_up - h_down)))
```

Simplifying by absorbing 2*δ into the normalization:
```
normal = normalize((h_left - h_right, 1.0, h_down - h_up))
```

## Wave Damping (Optional)
Waves can be damped over distance or time to simulate energy dissipation:

### Distance Damping
```
h(x, z, t) = A * e^(-α*r) * sin(k*r - ω*t)
```
Where α is the damping coefficient.

### Time Damping
```
h(x, z, t) = A * e^(-β*t) * sin(k*r - ω*t)
```
Where β controls how quickly waves fade.

## Key Features

### Visual Features
1. **Animated Normal Maps** - 120-frame sequence creates flowing water texture (30 FPS)
2. **Dynamic Wave Displacement** - Manual wave spawning with radial propagation
3. **Glass Aquarium** - Semi-transparent walls (15% opacity) with sandy floor
4. **Depth-Based Coloring** - Realistic color gradient from shallow to deep water
5. **Fresnel Effects** - Water appears more reflective at grazing angles
6. **Subsurface Scattering** - Light penetrates shallow water for translucency
7. **Wave Decay** - Exponential amplitude falloff as waves propagate

### Interactive Features
- **Orbital Camera** - Mouse drag to rotate, scroll to zoom
- **Resolution Slider** - Adjust mesh detail (10-200 vertices per side)
- **Wave Parameters** - Real-time control of amplitude, wavelength, and speed
- **Manual Wave Spawning** - Click button to spawn waves at random positions
- **Wireframe Toggle** - View mesh topology
- **FPS Counter** - Monitor performance

### Technical Implementation
- **GPU-Accelerated** - All wave calculations in vertex shader
- **Transparency Rendering** - Proper depth sorting (opaque first, then transparent)
- **Wave Superposition** - Up to 10 simultaneous waves with interference patterns
- **Normal Recalculation** - Dynamic normals for accurate lighting on deformed surface
- **Texture Animation** - Frame-based normal map cycling

## Implementation Parameters

### Default Values
- **Amplitude**: 0.15 units (adjustable: 0.01 - 0.5)
- **Wavelength**: 0.8 units (adjustable: 0.2 - 2.0)
- **Speed**: 1.0 units/second (adjustable: 0.1 - 3.0)
- **Maximum active waves**: 10 (oldest removed when full)
- **Wave lifetime**: 10 seconds before deactivation
- **Mesh resolution**: 50x50 default (adjustable: 10-200)
- **Normal map strength**: 0.5 (50% blend with geometric normals)
- **Water transparency**: 75-85% opacity (depth-dependent)

### Wave Decay Function
```
amplitude_decay = exp(-0.8 * distance / wavelength)
front_falloff = smoothstep(2.0, 0.0, distance_from_front / wavelength)
final_height = amplitude * amplitude_decay * front_falloff * sin(k*r - ω*t)
```

### Aquarium Dimensions
- **Size**: 4.4 x 4.4 x 3.0 units (width × depth × height)
- **Water volume**: 4.36 x 4.36 x 2.98 units (small gap to prevent z-fighting)
- **Floor**: Sandy beige color (0.76, 0.70, 0.50)
- **Walls**: Light cyan glass (0.7, 0.85, 0.9) at 15% opacity

## Shader Implementation Notes
- **Vertex Shader**: Wave calculations, normal recalculation, texture coordinates
- **Fragment Shader**: Normal mapping, Phong lighting, Fresnel, subsurface scattering
- **Texture Units**: Animated normal map on texture unit 0
- **Wave Parameters**: Passed as uniform array (10 wave structs)
- **Selective Displacement**: Only vertices at y >= -0.1 displaced by waves (top surface only)
