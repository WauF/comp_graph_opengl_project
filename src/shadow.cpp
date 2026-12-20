#include "shadow.h"

#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>

ShadowMaps::ShadowMaps(int lightCount) : count(lightCount) {
  // --- Derinlik texture dizisi ------------------------------------------------
  // Renk değil DERİNLİK tutuyor (GL_DEPTH_COMPONENT32F: piksel başına 1 float).
  // Hiç ışık yoksa bile 1 katman oluştur: shader'daki sampler boşta kalmasın.
  int layers = count > 0 ? count : 1;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D_ARRAY, texture);
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT32F, SIZE, SIZE, layers, 0,
               GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);  // nullptr: veri yok, sadece yer ayır
  // NEAREST: derinlikleri karıştırmak anlamsız (iki yüzeyin ortalaması bir yüzey değil)
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  // Işığın kutusunun DIŞINA düşen noktalar: kenar rengi 1.0 = "çok uzak" = gölge yok
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
  const float border[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, border);

  // --- Framebuffer ---------------------------------------------------------------
  // Şimdiye kadar hep ekrana (framebuffer 0) çizdik. Kendi framebuffer'ımızı
  // bağlayınca çizim ekrana değil, ona iliştirdiğimiz texture'a gider.
  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, texture, 0, 0);
  glDrawBuffer(GL_NONE);  // renk çıktısı yok, sadece derinlik
  glReadBuffer(GL_NONE);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    throw std::runtime_error("Shadow framebuffer eksik");
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ShadowMaps::beginPass(int layer) const {
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  // Framebuffer'ın derinlik eki = texture dizisinin 'layer' numaralı katmanı
  glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, texture, 0, layer);
  glViewport(0, 0, SIZE, SIZE);  // texture'ın boyutu, pencerenin değil
  glClear(GL_DEPTH_BUFFER_BIT);
}

void ShadowMaps::endPass() const { glBindFramebuffer(GL_FRAMEBUFFER, 0); }

namespace {
// Sahneyi saran kürenin yarıçapı: kutunun köşegeninin yarısı (+%5 pay).
float sceneRadius(const AABB &b) { return glm::length(b.max - b.min) * 0.5f * 1.05f; }
}  // namespace

float shadowTexelWorldSize(const AABB &sceneBox) {
  return 2.0f * sceneRadius(sceneBox) / float(ShadowMaps::SIZE);  // kutu genişliği / piksel sayısı
}

glm::mat4 lightSpaceMatrix(const glm::vec3 &lightDir, const AABB &sceneBox) {
  // Sahneyi bir küreyle sar: kutunun merkezi ve köşegeninin yarısı.
  // Küre kullanınca ışık hangi yönden gelirse gelsin sahne kutuya sığar.
  glm::vec3 center = (sceneBox.min + sceneBox.max) * 0.5f;
  float radius = sceneRadius(sceneBox);

  // Işığın "gözü": merkezden ışığın geldiği yöne doğru 2 yarıçap geride.
  glm::vec3 dir = glm::normalize(lightDir);
  glm::vec3 eye = center - dir * (2.0f * radius);
  // lookAt'in up vektörü bakış yönüne paralel olamaz (tam tepeden gelen ışık)
  glm::vec3 up = std::abs(dir.y) > 0.99f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
  glm::mat4 view = glm::lookAt(eye, center, up);

  // Ortografik kutu: x,y'de [-r, r], derinlikte gözden r ile 3r arası (küre tam içinde).
  glm::mat4 proj = glm::ortho(-radius, radius, -radius, radius, radius, 3.0f * radius);
  return proj * view;
}
