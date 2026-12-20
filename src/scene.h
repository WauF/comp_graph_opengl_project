#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

// Sahnenin XML'den okunmuş hali. Sadece VERİ tutar, OpenGL'e dokunmaz.
//
// Kurallar (PA1'deki gibi, parser bunları uygular):
//   - XML'deki id'ler (materialid, basemeshid, textureid...) okurken vektör
//     İNDEKSİNE çevrilir. Render sırasında id araması yapılmaz:
//     scene.materials[inst.material] diye doğrudan erişilir.
//   - id'lerin 1,2,3 diye sıralı olması gerekmez (id="7" de olabilir).
//   - Renk/ışık değerleri XML'deki gibi ham tutulur (0-255). Ölçekleme shader'ın işi.
//   - Dosya yolları XML dosyasının klasörüne göre çözülmüş tam yollardır.

struct SceneCamera {
  glm::vec3 position{0, 0, 0}, gaze{0, 0, -1}, up{0, 1, 0};
  float fov = 60;  // dikey, derece
  float nearDistance = 0.1f, farDistance = 100;
  int width = 1280, height = 720;  // <imageresolution>
};

struct PointLight {
  glm::vec3 position;
  glm::vec3 intensity;  // 0-255 ölçeği, d² ile azalır
};

struct DirectionalLight {
  glm::vec3 direction;  // ışığın GİTTİĞİ yön; yüzeye gelen yön = -normalize(direction)
  glm::vec3 intensity;
};

struct Material {
  glm::vec3 ambient{0.2f}, diffuse{0.8f}, specular{0.0f};
  float phongExponent = 1;
  glm::vec3 mirror{0.0f};    // PA1'den kalma, okunur ama kullanılmaz
  float textureFactor = 0;   // t: 0 = sadece shading, 1 = sadece texture
  int texture1 = -1;         // scene.textures indeksi, -1 = yok
  int texture2 = -1;         // ikinci texture (blend için), -1 = yok
  float textureBlend = 0;    // α: C_tex = (1-α)·tex1 + α·tex2
};

struct MeshAsset {
  std::string objPath;
  int material = 0;  // varsayılan materyal (scene.materials indeksi)
};

struct Animation {
  bool enabled = false;
  glm::vec3 axis{0, 1, 0};
  float speed = 0;  // derece / saniye
};

struct Instance {
  int id = 0;
  int mesh = 0;      // scene.meshes indeksi
  int material = 0;  // override yoksa mesh'in materyali
  glm::mat4 model{1.0f};  // "t1 r1 s1" → T1·R1·S1, parser hesaplar
  bool collidable = true;
  Animation animation;
};

struct Scene {
  glm::vec3 background{0.0f};  // 0-255
  glm::vec3 worldMin{-1e9f}, worldMax{1e9f};
  SceneCamera camera;

  glm::vec3 ambientLight{0.0f};  // 0-255
  std::vector<PointLight> pointLights;
  std::vector<DirectionalLight> directionalLights;

  std::vector<std::string> textures;  // texture dosya yolları
  std::vector<Material> materials;
  std::vector<MeshAsset> meshes;
  std::vector<Instance> instances;
};

// XML sahne dosyasını okur. Hata olursa std::runtime_error fırlatır
// (mesaj hangi etiketin bozuk olduğunu söyler).
Scene loadScene(const std::string &xmlPath);

// Debug: okunan sahnenin özeti (kaç ışık, kaç mesh, ...)
void printSceneSummary(const Scene &scene);
