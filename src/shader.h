#pragma once
#include <glad/gl.h>
#include <glm/glm.hpp>
#include <string>

// Vertex + fragment shader'dan oluşan bir program.
// Shader'lar ayrı dosyalarda (shaders/*.vert, *.frag): demo'da canlı değişiklik
// isterlerse sadece o dosyayı düzenleyip programı yeniden başlatmak yeter,
// C++ tarafını tekrar derlemeye gerek kalmaz.
class Shader {
 public:
  // Dosyaları okur, derler, link eder. Hata olursa runtime_error (log'uyla).
  Shader(const std::string &vertPath, const std::string &fragPath);

  void use() const { glUseProgram(id); }

  // Uniform gönderme kısayolları (çağırmadan önce use() yapılmış olmalı)
  void set(const char *name, int v) const;
  void set(const char *name, float v) const;
  void set(const char *name, const glm::vec3 &v) const;
  void set(const char *name, const glm::mat3 &m) const;
  void set(const char *name, const glm::mat4 &m) const;
  // Dizi uniform'u: "uniform vec3 x[N]" içine count tane vec3 gönderir.
  void setArray(const char *name, const glm::vec3 *values, int count) const;
  void setArray(const char *name, const glm::mat4 *values, int count) const;

  GLuint id = 0;
};
