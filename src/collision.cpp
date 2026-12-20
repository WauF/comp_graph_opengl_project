#include "collision.h"

#include <cfloat>

AABB transformAABB(const glm::vec3 &lo, const glm::vec3 &hi, const glm::mat4 &M) {
  AABB out{glm::vec3(FLT_MAX), glm::vec3(-FLT_MAX)};
  // 8 köşe: her eksende ya lo ya hi → 2·2·2 = 8 kombinasyon.
  // i'nin bitleri hangisini seçeceğimizi söylüyor: bit0 → x, bit1 → y, bit2 → z.
  for (int i = 0; i < 8; i++) {
    glm::vec3 corner((i & 1) ? hi.x : lo.x,
                     (i & 2) ? hi.y : lo.y,
                     (i & 4) ? hi.z : lo.z);
    glm::vec3 w = glm::vec3(M * glm::vec4(corner, 1.0f));  // w=1: nokta, öteleme uygulanır
    out.min = glm::min(out.min, w);
    out.max = glm::max(out.max, w);
  }
  return out;
}

bool CollisionWorld::isFree(const glm::vec3 &p) const {
  // 1) Dünya sınırları: kamera her eksende [min + margin, max - margin] içinde kalmalı
  for (int a = 0; a < 3; a++)
    if (p[a] < worldMin[a] + margin || p[a] > worldMax[a] - margin) return false;

  // 2) Kutular: her kutuyu margin kadar ŞİŞİR, kamera (bir nokta) içine düşüyor mu?
  //    "Küre kutuya değiyor mu?" sorusunun basitleştirilmiş hali.
  for (const AABB &b : boxes) {
    bool inside = true;
    for (int a = 0; a < 3; a++)
      if (p[a] < b.min[a] - margin || p[a] > b.max[a] + margin) inside = false;
    if (inside) return false;
  }
  return true;
}

glm::vec3 CollisionWorld::resolve(const glm::vec3 &from, const glm::vec3 &to) const {
  // Kamera zaten geçersiz bir yerdeyse (ör. XML'deki başlangıç pozisyonu bir
  // kutunun içinde) onu kilitlemeyelim: hareketi kabul et ki çıkabilsin.
  if (!isFree(from)) return to;

  // Hareketi eksen eksen dene: x, sonra y, sonra z. Geçersiz olan ekseni geri al.
  // Böylece duvara çapraz yürüyünce tamamen durmak yerine duvar boyunca KAYARSIN.
  // (Hepsini birden geri almak da PDF'e uyar ama duvara her değdiğinde takılırsın.)
  glm::vec3 p = from;
  for (int a = 0; a < 3; a++) {
    glm::vec3 candidate = p;
    candidate[a] = to[a];
    if (isFree(candidate)) p = candidate;  // bu eksen geçerli: kabul et
    // değilse p[a] eski değerinde kalır: o eksendeki hareket geri alınmış olur
  }
  return p;
}
