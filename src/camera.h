#pragma once
#include "scene.h"
#include <glm/glm.hpp>

// FPS (free-fly) kamera.
//
// Durum = pozisyon + bakış yönü (front) + dünyanın yukarı yönü (worldUp) + fov.
// Fare front'u döndürür, klavye pozisyonu front/right yönünde taşır,
// scroll fov'u değiştirir. Her kare view() ve projection() bu durumdan
// yeniden hesaplanır.
class Camera {
 public:
  explicit Camera(const SceneCamera &c);

  glm::mat4 view() const;                    // dünya → kamera (lookAt)
  glm::mat4 projection(float aspect) const;  // kamera → ekran (perspective)

  glm::vec3 right() const;  // kameranın sağı: front × worldUp

  // Fare hareketi (piksel). Sağa → sola-sağa döner (yaw), yukarı → yukarı bakar (pitch).
  void look(float dxPixels, float dyPixels);

  // Scroll tekerleği: yukarı = yakınlaş (fov küçülür).
  void zoom(float scrollY);

  // forward/strafe: -1, 0 veya +1 (tuşlardan). Kameranın GİTMEK İSTEDİĞİ
  // yeni pozisyonu döndürür; kabul edip etmemek çağıranın işi (adım 7: çarpışma).
  glm::vec3 proposeMove(float forward, float strafe, float dt) const;

  glm::vec3 position;
  glm::vec3 front;    // birim vektör, bakış yönü
  glm::vec3 worldUp;  // XML'deki up (genelde 0 1 0)
  float fov;          // derece
  float nearDistance, farDistance;

  float moveSpeed = 3.0f;     // birim / saniye
  float sensitivity = 0.1f;   // derece / piksel
};
