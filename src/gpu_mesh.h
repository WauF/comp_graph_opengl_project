#pragma once
#include "obj_loader.h"
#include <glad/gl.h>

// GPU'ya yüklenmiş bir mesh. Her base mesh için BİR tane olur;
// aynı mesh'in tüm instance'ları bunu farklı model matrisiyle tekrar çizer.
struct GpuMesh {
  GLuint vao = 0, vbo = 0;
  GLsizei vertexCount = 0;

  void draw() const {
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vertexCount);
  }
};

// MeshData'yı (RAM) VBO'ya (GPU belleği) kopyalar ve VAO'da formatını tarif
// eder.
GpuMesh uploadMesh(const MeshData &mesh);
