#include "camera.h"

#include <algorithm>
#include <glm/gtc/matrix_transform.hpp>

namespace {

// v vektörünü 'axis' ekseni etrafında 'degrees' derece döndür.
glm::vec3 rotate(const glm::vec3 &v, float degrees, const glm::vec3 &axis) {
  return glm::mat3(glm::rotate(glm::mat4(1.0f), glm::radians(degrees), axis)) * v;
}

}  // namespace

Camera::Camera(const SceneCamera &c)
    : position(c.position),
      front(glm::normalize(c.gaze)),
      worldUp(glm::normalize(c.up)),
      fov(c.fov),
      nearDistance(c.nearDistance),
      farDistance(c.farDistance) {}

glm::mat4 Camera::view() const {
  // lookAt bakılan NOKTAYI ister: pozisyon + yön
  return glm::lookAt(position, position + front, worldUp);
}

glm::mat4 Camera::projection(float aspect) const {
  return glm::perspective(glm::radians(fov), aspect, nearDistance, farDistance);
}

glm::vec3 Camera::right() const { return glm::normalize(glm::cross(front, worldUp)); }

void Camera::look(float dxPixels, float dyPixels) {
  // YAW: sola-sağa bakmak = front'u dünyanın yukarı ekseni etrafında döndürmek.
  // Fare sağa gidince (dx > 0) sağa dönmeliyiz; sağ el kuralında bu negatif açı.
  front = rotate(front, -dxPixels * sensitivity, worldUp);

  // PITCH: yukarı-aşağı bakmak = front'u kameranın SAĞ ekseni etrafında döndürmek.
  // Ekran y'si aşağı doğru artar: fare yukarı gidince dy < 0, yukarı bakmalıyız.
  glm::vec3 candidate = rotate(front, -dyPixels * sensitivity, right());

  // Tam yukarı/aşağı bakmaya izin verme: front ile worldUp paralel olursa
  // right() = cross(front, up) sıfır olur ve kamera "takla atar" (gimbal sorunu).
  // ~85 dereceden fazla eğilmeyi reddet.
  if (std::abs(glm::dot(candidate, worldUp)) < 0.996f) front = candidate;

  front = glm::normalize(front);  // birikmiş kayan nokta hatalarını temizle
}

void Camera::zoom(float scrollY) {
  fov = std::clamp(fov - scrollY * 2.0f, 10.0f, 100.0f);
}

glm::vec3 Camera::proposeMove(float forward, float strafe, float dt) const {
  // Free-fly: front'un kendisi yönünde gidiyoruz (yukarı bakıp W'ye basınca yükselir).
  glm::vec3 dir = forward * front + strafe * right();
  if (glm::length(dir) < 1e-6f) return position;
  // Normalize: W+D birlikte basınca çapraz hız √2 kat olmasın.
  return position + glm::normalize(dir) * moveSpeed * dt;
}
