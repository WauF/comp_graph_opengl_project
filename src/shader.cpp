#include "shader.h"

#include <fstream>
#include <glm/gtc/type_ptr.hpp>
#include <sstream>
#include <stdexcept>

namespace {

std::string readFile(const std::string &path) {
  std::ifstream f(path);
  if (!f)
    throw std::runtime_error("Shader dosyasi acilamadi: " + path);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

// Playground 03'teki compile() fonksiyonunun aynısı, sadece hata mesajına
// dosya adını ekliyor.
GLuint compile(GLenum type, const std::string &path) {
  std::string src = readFile(path);
  const char *p = src.c_str();
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &p, nullptr);
  glCompileShader(s);
  GLint ok;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[2048];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    throw std::runtime_error("Shader derlenemedi: " + path + "\n" + log);
  }
  return s;
}

} // namespace

Shader::Shader(const std::string &vertPath, const std::string &fragPath) {
  GLuint vs = compile(GL_VERTEX_SHADER, vertPath);
  GLuint fs = compile(GL_FRAGMENT_SHADER, fragPath);
  id = glCreateProgram();
  glAttachShader(id, vs);
  glAttachShader(id, fs);
  glLinkProgram(id);
  glDeleteShader(vs);
  glDeleteShader(fs);

  GLint ok;
  glGetProgramiv(id, GL_LINK_STATUS,
                 &ok); // ör: vert'in "out"u frag'da "in" değilse
  if (!ok) {
    char log[2048];
    glGetProgramInfoLog(id, sizeof(log), nullptr, log);
    throw std::runtime_error("Shader link edilemedi: " + vertPath + " + " +
                             fragPath + "\n" + log);
  }
}

// glGetUniformLocation: shader'da o isimde uniform yoksa (ya da derleyici
// kullanılmadığı için sildiyse) -1 döner; -1'e glUniform* sessizce hiçbir şey
// yapmaz.
void Shader::set(const char *name, int v) const {
  glUniform1i(glGetUniformLocation(id, name), v);
}
void Shader::set(const char *name, float v) const {
  glUniform1f(glGetUniformLocation(id, name), v);
}
void Shader::set(const char *name, const glm::vec3 &v) const {
  glUniform3fv(glGetUniformLocation(id, name), 1, glm::value_ptr(v));
}
void Shader::set(const char *name, const glm::mat3 &m) const {
  glUniformMatrix3fv(glGetUniformLocation(id, name), 1, GL_FALSE,
                     glm::value_ptr(m));
}
void Shader::set(const char *name, const glm::mat4 &m) const {
  glUniformMatrix4fv(glGetUniformLocation(id, name), 1, GL_FALSE,
                     glm::value_ptr(m));
}
// Dizinin adı (köşeli parantezsiz) ilk elemanın konumunu verir; glUniform3fv
// oradan başlayıp count tane vec3'ü art arda yazar.
void Shader::setArray(const char *name, const glm::vec3 *values, int count) const {
  if (count > 0) glUniform3fv(glGetUniformLocation(id, name), count, glm::value_ptr(values[0]));
}
void Shader::setArray(const char *name, const glm::mat4 *values, int count) const {
  if (count > 0)
    glUniformMatrix4fv(glGetUniformLocation(id, name), count, GL_FALSE, glm::value_ptr(values[0]));
}
