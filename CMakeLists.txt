cmake_minimum_required(VERSION 3.16)
project(pa2 LANGUAGES C CXX)   # C: glad'ın gl.c dosyası C ile yazılmış

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)   # clangd için (PA1'deki gibi)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- GLFW (pencere + input) ve GLM (matematik) ---
# Önce sistemde ara (brew install glfw glm). Yoksa GitHub'dan indirip derle,
# böylece proje başka bir makinede de tek komutla derlenir.
include(FetchContent)

find_package(glfw3 3.3 QUIET)
if(NOT glfw3_FOUND)
  message(STATUS "GLFW sistemde yok, GitHub'dan indiriliyor")
  set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  # Linux: GLFW 3.4 varsayılan olarak Wayland'ı da derlemeye çalışır; Wayland geliştirme
  # paketleri kurulu değilse derleme durur. X11 her Linux masaüstünde var (XWayland dahil).
  set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4)
  FetchContent_MakeAvailable(glfw)
endif()

find_package(glm CONFIG QUIET)
if(NOT glm_FOUND)
  message(STATUS "GLM sistemde yok, GitHub'dan indiriliyor")
  set(GLM_BUILD_LIBRARY OFF CACHE BOOL "" FORCE)  # GLM sadece header, derlemeye gerek yok
  FetchContent_Declare(glm GIT_REPOSITORY https://github.com/g-truc/glm.git GIT_TAG 1.0.1)
  FetchContent_MakeAvailable(glm)
endif()

# --- glad (OpenGL fonksiyon yükleyici), third_party'de hazır üretilmiş ---
add_library(glad STATIC third_party/glad/src/gl.c)
target_include_directories(glad PUBLIC third_party/glad/include)

# --- pugixml (XML okuma), PA1'deki gibi küçük bir statik kütüphane ---
add_library(pugixml STATIC third_party/pugixml/pugixml.cpp)
target_include_directories(pugixml PUBLIC third_party/pugixml)

# --- Asıl program ---
add_executable(pa2
  src/main.cpp
  src/obj_loader.cpp
  src/shader.cpp
  src/gpu_mesh.cpp
  src/scene_parser.cpp
  src/camera.cpp
  src/texture.cpp
  src/collision.cpp
  src/shadow.cpp
  # yeni .cpp ekledikçe buraya yaz
)

target_include_directories(pa2 PRIVATE src)
# stb_image: tek header'lık resim okuyucu. SYSTEM: onun uyarılarını gösterme
target_include_directories(pa2 SYSTEM PRIVATE third_party/stb)
# Shader dosyalarının tam yolu koda gömülür: program her klasörden çalıştırılabilir
target_compile_definitions(pa2 PRIVATE SHADER_DIR="${CMAKE_SOURCE_DIR}/shaders/")
target_link_libraries(pa2 PRIVATE glad glfw glm::glm pugixml)
# Uyarı bayrakları derleyiciye göre: GCC/Clang (macOS, Linux) ve MSVC (Windows).
# /utf-8: kaynak dosyalardaki Türkçe yorumlar MSVC'de kodlama uyarısı vermesin.
if(MSVC)
  target_compile_options(pa2 PRIVATE /W3 /utf-8)
  target_compile_options(pugixml PRIVATE /utf-8)
else()
  target_compile_options(pa2 PRIVATE -Wall -Wextra)
endif()
