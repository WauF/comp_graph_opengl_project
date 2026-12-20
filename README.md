# CSE 461 PA2: Car Gallery

This program shows a 3D scene in real time. It uses C++, OpenGL 4.1 and shaders.
The program reads the scene from an XML file. It loads all geometry from `.obj` files.

![Overview](screenshots/02_overview.png)

## 1. Build and Run

### Requirements

- A C++17 compiler
- CMake 3.16 or newer
- OpenGL 4.1 (core profile)
- GLFW and GLM

The other libraries (glad, pugixml, stb_image) are in the `third_party/` folder.
If CMake cannot find GLFW or GLM, it downloads them from GitHub. For this, Git must be installed.

Install GLFW and GLM:

- **macOS** (Homebrew):

  ```bash
  brew install glfw glm
  ```

- **Linux** (Ubuntu or Debian):

  ```bash
  sudo apt install build-essential cmake libglfw3-dev libglm-dev
  ```

- **Windows**: Install Visual Studio (with "Desktop development with C++"), CMake and Git.
  You do not need to install GLFW and GLM. CMake downloads them.

### Build

Run these commands in the project folder (on all systems):

```bash
cmake -S . -B build
cmake --build build --config Release
```

### Run

Give the path of the XML scene file to the program.

On macOS and Linux:

```bash
./build/pa2 scenes/gallery/scene.xml
```

On Windows (Visual Studio puts the program in the `Release` folder):

```bash
build\Release\pa2.exe scenes\gallery\scene.xml
```

The program finds the `.obj` and texture files relative to the folder of the XML file.
If the scene file has an error, the program shows a message and stops.

## 2. Controls

| Input | Action |
|---|---|
| Mouse | Look around |
| Scroll wheel | Zoom in and zoom out (changes the field of view) |
| `W` or `↑` | Move forward |
| `S` or `↓` | Move backward |
| `A` or `←` | Move left |
| `D` or `→` | Move right |
| `ESC` | Close the program |

The camera moves in the direction that it looks at. All movement uses the frame time (Δt).
Thus the speed is the same at all frame rates.

## 3. Scene

The scene is a car gallery. The room has a floor and four walls. It has no roof.

- Five cars stand on five round platforms. I made the cars in Blender:
  BMW E93, BMW X5, Mercedes G63, Mercedes Vito and VW Passat.
- The platforms and the cars turn continuously. Each car turns at the same speed as its platform.
- A statue of a man stands in the center of the gallery. It stands on a small platform.
  The head of the statue has a face texture.
- The platform mesh has six instances. Each instance has a different position and size.
- A lamp hangs above each platform. A fill lamp is above the entrance. A lamp is in front of the statue.
- The sun shines into the room through the open roof. The sun makes the shadows.

All models come from my Blender files. The `.obj` and `.blend` files are in `scenes/gallery/models/`.
The textures are in `scenes/gallery/textures/`.

| Object | Texture |
|---|---|
| Floor | Black and white marble tiles |
| Walls | Wall panels and concrete (two textures, blended) |
| Platforms | Steel diamond plate |
| Mercedes G63 | Camouflage |
| Statue head | Face photo |

The scene has 10 materials, 7 point lights and 1 directional light.
On an Apple M4, the program runs at approximately 600 FPS (without vsync).

## 4. Shaders

The program has two shader programs.

**Scene shaders** (`shaders/scene.vert`, `shaders/scene.frag`)

The vertex shader calculates the screen position of each vertex:

```
gl_Position = P · V · M · position
```

`M` is the model matrix, `V` is the view matrix and `P` is the perspective projection.
The vertex shader also sends the world position, the normal and the texture coordinate
to the fragment shader. It changes the normal with the normal matrix `transpose(inverse(mat3(M)))`.
This keeps the normal correct when the scale is not uniform.

The fragment shader calculates the color of each pixel. It does the lighting, the texture
blending and the shadow test.

**Shadow shaders** (`shaders/shadow.vert`, `shaders/shadow.frag`)

These shaders draw the scene from the sun. They only write the depth. They do not write a color.

## 5. Lighting and Blending

The fragment shader uses the Blinn-Phong model:

```
color = ka·Ia + Σ (lights) shadow · [ kd·max(0, n·l) + ks·max(0, n·h)^p ] · E
```

- `n` is the normal. `l` is the direction to the light. `v` is the direction to the camera.
- `h = normalize(l + v)` is the half vector.
- For a point light, `E = I / d²`. `d` is the distance to the light.
- For a directional light, `E = I` and `l = -normalize(direction)`.
- `shadow` is 1 in the light and 0 in the shadow. Only directional lights use it.

The shader divides the result by 255 and clamps it to [0, 1]. This gives `C_shaded`.

Then the shader blends the textures:

```
C_texture = (1 - α)·C_tex1 + α·C_tex2      (α = textureblend)
C_final   = (1 - t)·C_shaded + t·C_texture  (t = texturefactor)
```

If a material has one texture, the shader uses only `C_tex1`.
If a material has no texture, `C_final = C_shaded`.

The XML format has no spot light. Thus I put a point light only 4.5 m above each platform.
The light decreases with `1/d²`, so the platform is bright and the floor around it is darker.

## 6. Shadow Mapping

The sun makes real-time shadows. The program draws each frame in two passes.

1. **Shadow pass.** The program draws the scene from the sun into a depth texture (2048 × 2048).
   The sun uses an orthographic projection, because its rays are parallel.
   The projection box contains the full scene.
2. **Scene pass.** The program draws the scene from the camera. For each pixel, the fragment shader
   finds the pixel in the depth texture. If the pixel is farther from the sun than the stored depth,
   an object is between them. Thus the pixel is in the shadow.

The program does the shadow pass in each frame. Thus the shadows of the turning cars also turn.

Two methods make the shadows better:

- **Normal offset and bias.** The shader moves the test point a small distance along the normal.
  This prevents wrong shadow lines on the surfaces ("shadow acne").
- **PCF (3 × 3).** The shader tests 9 neighbor pixels and uses the average.
  This makes the edges of the shadows soft.

## 7. Bounding-Box Hit Test

Each object is collidable by default. For each collidable object, the program calculates one box
in world space:

1. It takes the 8 corners of the local bounding box of the mesh.
2. It moves the corners with the first model matrix of the object.
3. It takes the minimum and the maximum of the corners.

The program calculates the boxes one time, when it loads the scene.

When the camera moves, the program tests the new position. The camera must stay out of all boxes.
It must also stay in `<worldbounds>`. The test uses a margin of 0.25.
The program tests the movement on each axis (x, y, z) one by one. If the movement on an axis
is not valid, the program cancels it. Thus the camera stops at an object, but it can slide along a wall.

The room has `<collidable>false</collidable>`. Thus the camera can move in the room.

## 8. Screenshots

**Entrance**

![Entrance](screenshots/01_entrance.png)

**Overview**

![Overview](screenshots/02_overview.png)

**Shadows of a car and a platform**

![Shadows](screenshots/03_shadows.png)

**Textures: marble floor, steel platform, camouflage, wall panels**

![Textures](screenshots/04_textures.png)

**Statue with the face texture**

![Statue](screenshots/05_statue.png)
