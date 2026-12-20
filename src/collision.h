#pragma once
#include <glm/glm.hpp>
#include <vector>

// Eksenlere hizalı kutu (Axis-Aligned Bounding Box): sadece min ve max köşe.
// Kenarları hep x/y/z eksenlerine paralel; o yüzden "içinde mi?" testi 6 karşılaştırma.
struct AABB {
  glm::vec3 min, max;
};

// Lokal kutuyu model matrisiyle dünyaya taşı (PDF madde 14):
// 8 köşeyi tek tek dönüştür, sonra her eksende en küçük/en büyüğü al.
// Sadece min ve max'ı dönüştürmek YETMEZ: döndürülmüş bir kutuda en uçtaki
// noktalar başka köşeler olabilir.
AABB transformAABB(const glm::vec3 &localMin, const glm::vec3 &localMax, const glm::mat4 &M);

// Kameranın çarpışma dünyası: dünya sınırları + collidable instance'ların kutuları.
// Sahne yüklenince BİR KERE kurulur (başlangıç matrisleriyle), sonra değişmez.
class CollisionWorld {
 public:
  CollisionWorld(const glm::vec3 &worldMin, const glm::vec3 &worldMax, float margin)
      : worldMin(worldMin), worldMax(worldMax), margin(margin) {}

  void addBox(const AABB &box) { boxes.push_back(box); }

  // Kamera p noktasında durabilir mi? (dünyanın içinde VE hiçbir kutuya margin'den yakın değil)
  bool isFree(const glm::vec3 &p) const;

  // from → to hareketini dener. Geçersiz kısmı geri alır ve kameranın
  // gerçekten gideceği yeri döndürür.
  glm::vec3 resolve(const glm::vec3 &from, const glm::vec3 &to) const;

  size_t boxCount() const { return boxes.size(); }

 private:
  glm::vec3 worldMin, worldMax;
  float margin;  // kamera "nokta" değil: duvara burnunu sokmasın diye bırakılan pay
  std::vector<AABB> boxes;
};
