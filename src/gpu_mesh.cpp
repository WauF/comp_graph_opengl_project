#include "gpu_mesh.h"

#include <cstddef> // offsetof
#include <iostream>

// Playground 04'teki interleaved veri ile aynı mantık. Tek fark: stride ve
// offset'leri elle saymak yerine Vertex struct'ından alıyoruz.
//   sizeof(Vertex)             = bir köşeden sonrakine kaç byte (stride)
//   offsetof(Vertex, normal)   = köşenin başından normal'e kaç byte
GpuMesh uploadMesh(const MeshData &mesh) {
  GpuMesh g;
  g.vertexCount = GLsizei(mesh.vertices.size());

  glGenVertexArrays(1, &g.vao);
  std::cout << "vao index: " << g.vao << std::endl;
  glBindVertexArray(g.vao);

  glGenBuffers(1, &g.vbo);
  glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
  glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(Vertex),
               mesh.vertices.data(), GL_STATIC_DRAW);

  GLsizei stride = sizeof(Vertex);
  // location 0: pozisyon (vec3)
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                        (void *)offsetof(Vertex, position));
  glEnableVertexAttribArray(0);
  // location 1: normal (vec3)
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                        (void *)offsetof(Vertex, normal));
  glEnableVertexAttribArray(1);
  // location 2: uv (vec2)
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                        (void *)offsetof(Vertex, uv));
  glEnableVertexAttribArray(2);

  glBindVertexArray(0); // yanlışlıkla bu VAO'yu değiştirmeyelim diye bağı çöz
  return g;
}
