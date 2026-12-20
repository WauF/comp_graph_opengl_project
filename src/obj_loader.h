#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

// GPU'ya gidecek bir köşe. Bellekte art arda: 3 + 3 + 2 = 8 float.
// VAO'daki attribute tarifleri bu sıraya göre yapılır (gpu_mesh.cpp).
struct Vertex {
  glm::vec3 position;
  glm::vec3 normal;
  glm::vec2 uv;
};

// OBJ dosyasından okunmuş, GPU'ya gitmeye hazır mesh.
// Her 3 köşe = 1 üçgen (index yok, glDrawArrays ile çizilir).
struct MeshData {
  std::vector<Vertex> vertices;
  glm::vec3 boundsMin, boundsMax;  // lokal AABB: çarpışma testi için (adım 7)
};

// Wavefront .obj okur: v, vt, vn ve f satırları. Diğer satırları atlar.
// Hata olursa std::runtime_error fırlatır.
MeshData loadObj(const std::string &path);
