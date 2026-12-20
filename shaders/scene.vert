#version 410 core

// VAO'daki attribute'lar (gpu_mesh.cpp'deki sırayla aynı olmalı)
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uModel;         // nesne → dünya
uniform mat4 uView;          // dünya → kamera
uniform mat4 uProj;          // kamera → ekran (perspektif)
uniform mat3 uNormalMatrix;  // normal'ler için: transpose(inverse(mat3(uModel)))

// Fragment shader'a gidenler. Üçgenin içinde ara değerlenirler.
out vec3 vWorldPos;  // ışığa / kameraya olan yönü hesaplamak için
out vec3 vNormal;    // dünya uzayında
out vec2 vUV;        // adım 5'te texture için

void main() {
  vec4 world = uModel * vec4(aPos, 1.0);
  vWorldPos = world.xyz;
  vNormal = uNormalMatrix * aNormal;
  vUV = aUV;
  gl_Position = uProj * uView * world;  // = P * V * M * pos
}
