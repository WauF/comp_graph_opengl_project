// XML sahne dosyasını Scene yapısına çevirir (pugixml ile).
// OpenGL yok; sadece metin → sayı → struct. Yapı PA1'deki parser'la aynı.
//
// Hocanın görmediğimiz XML'leriyle test edileceği için iki prensip:
//   1. Opsiyonel olan her şeyin makul bir varsayılanı var (eksikse çökme).
//   2. Gerçekten bozuk bir şey varsa (olmayan bir id'ye referans gibi)
//      hangi etiketin bozuk olduğunu söyleyen bir hata fırlat.

#include "pugixml.hpp"
#include "scene.h"

#include <cstdio>
#include <filesystem>
#include <glm/gtc/matrix_transform.hpp>
#include <map>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;

namespace {

// --- Küçük yardımcılar (PA1'dekilerin glm'li hali) -------------------------

[[noreturn]] void fail(const std::string &msg) { throw std::runtime_error("sahne hatasi: " + msg); }

// Metindeki tüm sayıları sırayla okur: "1.0 -1.0  2.5" → {1, -1, 2.5}
std::vector<float> readNumbers(const char *text, const std::string &where) {
  std::istringstream in(text);
  std::vector<float> out;
  float x;
  while (in >> x) out.push_back(x);
  if (!in.eof()) fail("<" + where + "> icinde sayi olmayan deger var");
  return out;
}

std::vector<float> readExactly(pugi::xml_node node, size_t n, const std::string &where) {
  std::vector<float> v = readNumbers(node.child_value(), where);
  if (v.size() != n)
    fail("<" + where + "> " + std::to_string(n) + " sayi bekliyordu, " + std::to_string(v.size()) +
         " buldu");
  return v;
}

glm::vec3 toVec3(pugi::xml_node node, const std::string &where) {
  std::vector<float> v = readExactly(node, 3, where);
  return glm::vec3(v[0], v[1], v[2]);
}

// Opsiyonel çocuk: varsa okur, yoksa varsayılanı döndürür.
glm::vec3 optVec3(pugi::xml_node parent, const char *name, glm::vec3 def) {
  pugi::xml_node n = parent.child(name);
  return n ? toVec3(n, name) : def;
}
float optFloat(pugi::xml_node parent, const char *name, float def) {
  pugi::xml_node n = parent.child(name);
  return n ? readExactly(n, 1, name)[0] : def;
}
int optInt(pugi::xml_node parent, const char *name, int def) {
  return int(optFloat(parent, name, float(def)));
}

pugi::xml_node requireChild(pugi::xml_node parent, const char *name) {
  pugi::xml_node n = parent.child(name);
  if (!n) fail(std::string("<") + parent.name() + "> icinde <" + name + "> eksik");
  return n;
}

int requireId(pugi::xml_node node) {
  pugi::xml_attribute a = node.attribute("id");
  if (!a) fail(std::string("<") + node.name() + "> etiketinde id yok");
  return a.as_int();
}

// "true"/"false" (ya da "1"/"0"). Boşluk ve büyük harf toleranslı.
bool optBool(pugi::xml_node parent, const char *name, bool def) {
  pugi::xml_node n = parent.child(name);
  if (!n) return def;
  std::string s;
  std::istringstream(n.child_value()) >> s;
  for (char &c : s) c = char(tolower(c));
  if (s == "true" || s == "1") return true;
  if (s == "false" || s == "0") return false;
  fail(std::string("<") + name + "> true/false bekliyordu: '" + s + "'");
}

// XML'deki göreli yolu XML dosyasının klasörüne göre çöz.
std::string resolvePath(const fs::path &xmlDir, const std::string &raw) {
  std::string trimmed;
  std::istringstream(raw) >> trimmed;  // baştaki/sondaki boşlukları at
  fs::path p(trimmed);
  return (p.is_absolute() ? p : xmlDir / p).lexically_normal().string();
}

// id → vektör indeksi tablosundan arama; yoksa anlamlı hata.
int lookup(const std::map<int, int> &ids, int id, const std::string &what, const std::string &who) {
  auto it = ids.find(id);
  if (it == ids.end()) fail(who + ": " + what + " id=" + std::to_string(id) + " tanimli degil");
  return it->second;
}

}  // namespace

Scene loadScene(const std::string &xmlPath) {
  pugi::xml_document doc;
  pugi::xml_parse_result res = doc.load_file(xmlPath.c_str());
  if (!res) fail(xmlPath + " okunamadi: " + res.description());
  pugi::xml_node root = doc.child("scene");
  if (!root) fail("<scene> kok etiketi yok");

  fs::path xmlDir = fs::path(xmlPath).parent_path();
  Scene s;

  // --- background, worldbounds -------------------------------------------
  s.background = optVec3(root, "background", glm::vec3(0.0f));
  if (pugi::xml_node wb = root.child("worldbounds")) {
    s.worldMin = toVec3(requireChild(wb, "min"), "worldbounds/min");
    s.worldMax = toVec3(requireChild(wb, "max"), "worldbounds/max");
  }

  // --- camera ---------------------------------------------------------------
  pugi::xml_node cam = requireChild(root, "camera");
  SceneCamera &c = s.camera;
  c.position = optVec3(cam, "position", c.position);
  c.gaze = optVec3(cam, "gaze", c.gaze);
  c.up = optVec3(cam, "up", c.up);
  c.fov = optFloat(cam, "fov", c.fov);
  c.nearDistance = optFloat(cam, "neardistance", c.nearDistance);
  c.farDistance = optFloat(cam, "fardistance", c.farDistance);
  if (pugi::xml_node r = cam.child("imageresolution")) {
    std::vector<float> v = readExactly(r, 2, "imageresolution");
    c.width = int(v[0]);
    c.height = int(v[1]);
  }
  if (glm::length(c.gaze) < 1e-6f) fail("camera gaze sifir vektor");
  if (glm::length(c.up) < 1e-6f) fail("camera up sifir vektor");
  // gaze ile up paralelse kameranın "sağ" yönü tanımsız (cross = 0)
  if (glm::length(glm::cross(glm::normalize(c.gaze), glm::normalize(c.up))) < 1e-3f)
    fail("camera gaze ile up paralel olamaz");
  if (!(c.nearDistance > 0 && c.nearDistance < c.farDistance)) fail("0 < near < far olmali");

  // --- lights ----------------------------------------------------------------
  if (pugi::xml_node lights = root.child("lights")) {
    s.ambientLight = optVec3(lights, "ambientlight", glm::vec3(0.0f));
    for (pugi::xml_node n : lights.children("pointlight"))
      s.pointLights.push_back({toVec3(requireChild(n, "position"), "pointlight/position"),
                               toVec3(requireChild(n, "intensity"), "pointlight/intensity")});
    for (pugi::xml_node n : lights.children("directionallight")) {
      glm::vec3 d = toVec3(requireChild(n, "direction"), "directionallight/direction");
      if (glm::length(d) < 1e-6f) fail("directionallight yonu sifir vektor");
      s.directionalLights.push_back(
          {glm::normalize(d), toVec3(requireChild(n, "intensity"), "directionallight/intensity")});
    }
  }

  // --- textures: id → indeks ------------------------------------------------
  std::map<int, int> textureIds;
  for (pugi::xml_node n : root.child("textures").children("texture")) {
    textureIds[requireId(n)] = int(s.textures.size());
    s.textures.push_back(resolvePath(xmlDir, n.child_value()));
  }

  // --- materials -------------------------------------------------------------
  std::map<int, int> materialIds;
  for (pugi::xml_node n : root.child("materials").children("material")) {
    int id = requireId(n);
    std::string who = "material " + std::to_string(id);
    Material m;
    m.ambient = optVec3(n, "ambient", m.ambient);
    m.diffuse = optVec3(n, "diffuse", m.diffuse);
    m.specular = optVec3(n, "specular", m.specular);
    m.phongExponent = optFloat(n, "phongexponent", m.phongExponent);
    m.mirror = optVec3(n, "mirrorreflectance", m.mirror);
    m.textureFactor = optFloat(n, "texturefactor", m.textureFactor);

    // Tek texture: <textureid>. İki texture: <texture1id> + <texture2id> + <textureblend>.
    // 0 ya da eksik = texture yok.
    int t1 = optInt(n, "textureid", 0);
    if (t1 == 0) t1 = optInt(n, "texture1id", 0);
    int t2 = optInt(n, "texture2id", 0);
    if (t1 != 0) m.texture1 = lookup(textureIds, t1, "texture", who);
    if (t2 != 0) m.texture2 = lookup(textureIds, t2, "texture", who);
    m.textureBlend = optFloat(n, "textureblend", 0.0f);

    materialIds[id] = int(s.materials.size());
    s.materials.push_back(m);
  }
  // Hiç materyal yoksa varsayılan bir tane ekle; mesh'ler indeks 0'ı kullanır.
  if (s.materials.empty()) s.materials.push_back(Material());

  // --- transformations: (tür, id) → matris ----------------------------------
  // t1, s1, r1 ayrı şeylerdir: aynı id farklı türlerde tekrar kullanılabilir.
  std::map<std::pair<char, int>, glm::mat4> transforms;
  const glm::mat4 I(1.0f);
  for (pugi::xml_node n : root.child("transformations").children()) {
    std::string tag = n.name();
    int id = requireId(n);
    if (tag == "translation") {
      transforms[{'t', id}] = glm::translate(I, toVec3(n, "translation"));
    } else if (tag == "scaling") {
      transforms[{'s', id}] = glm::scale(I, toVec3(n, "scaling"));
    } else if (tag == "rotation") {
      std::vector<float> v = readExactly(n, 4, "rotation");  // açı(derece) x y z
      glm::vec3 axis(v[1], v[2], v[3]);
      if (glm::length(axis) < 1e-6f) fail("rotation " + std::to_string(id) + " ekseni sifir");
      transforms[{'r', id}] = glm::rotate(I, glm::radians(v[0]), glm::normalize(axis));
    }
  }

  pugi::xml_node objects = requireChild(root, "objects");

  // --- meshes (sadece tanım, çizilmez) ---------------------------------------
  std::map<int, int> meshIds;
  for (pugi::xml_node n : objects.children("mesh")) {
    int id = requireId(n);
    std::string who = "mesh " + std::to_string(id);
    MeshAsset m;
    m.objPath = resolvePath(xmlDir, requireChild(n, "objfile").child_value());
    if (pugi::xml_node mat = n.child("materialid"))
      m.material = lookup(materialIds, int(readExactly(mat, 1, "materialid")[0]), "material", who);
    meshIds[id] = int(s.meshes.size());
    s.meshes.push_back(m);
  }

  // --- instances (sahnede çizilenler) ----------------------------------------
  for (pugi::xml_node n : objects.children("instance")) {
    Instance inst;
    inst.id = n.attribute("id").as_int();
    std::string who = "instance " + std::to_string(inst.id);

    int meshId = int(readExactly(requireChild(n, "basemeshid"), 1, "basemeshid")[0]);
    inst.mesh = lookup(meshIds, meshId, "mesh", who);
    inst.material = s.meshes[inst.mesh].material;  // varsayılan: mesh'in materyali
    if (pugi::xml_node mat = n.child("materialid"))
      inst.material = lookup(materialIds, int(readExactly(mat, 1, "materialid")[0]), "material", who);

    // "t1 r1 s1" → M = T1 · R1 · S1. Soldan sağa SAĞDAN çarpıyoruz;
    // noktaya etkisi sağdan sola olur: önce S1, sonra R1, en son T1.
    if (pugi::xml_node tn = n.child("transformations")) {
      std::istringstream tokens(tn.child_value());
      std::string tok;
      while (tokens >> tok) {
        char kind = char(tolower(tok[0]));
        int id = 0;
        try {
          id = std::stoi(tok.substr(1));
        } catch (...) {
          fail(who + ": gecersiz donusum '" + tok + "'");
        }
        auto it = transforms.find({kind, id});
        if (it == transforms.end()) fail(who + ": donusum '" + tok + "' tanimli degil");
        inst.model = inst.model * it->second;
      }
    }

    inst.collidable = optBool(n, "collidable", true);

    if (pugi::xml_node an = n.child("animation")) {
      inst.animation.enabled = true;
      inst.animation.axis = optVec3(an, "axis", glm::vec3(0, 1, 0));
      inst.animation.speed = optFloat(an, "speed", 0.0f);
      if (glm::length(inst.animation.axis) < 1e-6f) fail(who + ": animasyon ekseni sifir");
      inst.animation.axis = glm::normalize(inst.animation.axis);
    }

    s.instances.push_back(inst);
  }

  return s;
}

void printSceneSummary(const Scene &s) {
  printf("Sahne: %zu mesh, %zu instance, %zu materyal, %zu texture\n", s.meshes.size(),
         s.instances.size(), s.materials.size(), s.textures.size());
  printf("Isik:  ambient (%.0f %.0f %.0f), %zu point, %zu directional\n", s.ambientLight.x,
         s.ambientLight.y, s.ambientLight.z, s.pointLights.size(), s.directionalLights.size());
  printf("Kamera: pos (%.2f %.2f %.2f), fov %.1f, %dx%d\n", s.camera.position.x,
         s.camera.position.y, s.camera.position.z, s.camera.fov, s.camera.width, s.camera.height);
}
