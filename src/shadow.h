#pragma once
#include "collision.h"  // AABB
#include <glad/gl.h>
#include <glm/glm.hpp>

// Directional ışıkların shadow map'leri.
//
// Fikir: sahneyi ÖNCE ışığın gözünden çiz ve her pikselde "ışığın gördüğü en
// yakın yüzeyin derinliğini" bir texture'a yaz (shadow map). Sonra normal
// çizimde her noktayı ışığın gözüne taşı ve sor: "bu nokta, ışığın o yönde
// gördüğü en yakın yüzeyden daha mı uzak?" Uzaksa araya bir şey girmiş: gölgede.
//
// Birden fazla directional ışık olabilir, o yüzden tek bir texture yerine
// katmanlı bir texture (GL_TEXTURE_2D_ARRAY) kullanıyoruz: katman i = ışık i.
class ShadowMaps {
 public:
  static constexpr int MAX_LIGHTS = 4;  // en fazla bu kadar ışık gölge düşürür
  static constexpr int SIZE = 2048;     // her shadow map SIZE x SIZE piksel

  explicit ShadowMaps(int lightCount);

  // Katman 'layer'a çizime hazırlan: framebuffer'ı bağla, derinliği temizle.
  void beginPass(int layer) const;
  // Ekrana (varsayılan framebuffer'a) geri dön.
  void endPass() const;

  int count = 0;       // kaç katman dolu
  GLuint texture = 0;  // derinlik texture dizisi
  GLuint fbo = 0;      // ekran yerine texture'a çizmek için framebuffer
};

// Directional ışığın "kamerası": dünya → ışık uzayı (ortografik).
// Güneş sonsuz uzakta, ışınlar paralel: perspektif değil ORTOGRAFİK projeksiyon.
// Kutu, sahnenin tamamını (sceneBox) kapsayacak kadar büyük seçilir.
glm::mat4 lightSpaceMatrix(const glm::vec3 &lightDir, const AABB &sceneBox);

// Shadow map'in bir pikselinin dünyada kapladığı genişlik (normal offset için).
float shadowTexelWorldSize(const AABB &sceneBox);
