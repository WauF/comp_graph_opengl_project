#include "obj_loader.h"

#include <cfloat>
#include <fstream>
#include <sstream>
#include <stdexcept>

// OBJ'de pozisyon, UV ve normal AYRI listelerde durur ve face her köşe için
// üç ayrı index verir:  f 1/1/1 2/3/1 3/4/1   (v/vt/vn)
// OpenGL ise köşe başına TEK index ister. En basit çözüm: her face köşesini
// (pozisyon, normal, uv) üçlüsü olarak açıp vertices listesine eklemek.
// Bazı köşeler tekrar eder, ama kod basit kalır ve bu boyutlarda sorun olmaz.

namespace {

struct Corner {
  int v = 0, vt = 0, vn = 0; // 1'den başlar, 0 = verilmemiş
};

// "7", "7/2", "7//3", "7/2/3" biçimlerinin hepsini okur.
Corner parseCorner(const std::string &tok) {
  Corner c;
  size_t s1 = tok.find('/');
  c.v = std::stoi(tok.substr(0, s1));
  if (s1 == std::string::npos)
    return c;
  size_t s2 = tok.find('/', s1 + 1);
  std::string vt = tok.substr(
      s1 + 1, s2 == std::string::npos ? std::string::npos : s2 - s1 - 1);
  if (!vt.empty())
    c.vt = std::stoi(vt);
  if (s2 != std::string::npos && s2 + 1 < tok.size())
    c.vn = std::stoi(tok.substr(s2 + 1));
  return c;
}

// OBJ index'i (1'den başlar, negatifse sondan sayar) → vektör index'i (0'dan)
int toIndex(int objIdx, size_t count) {
  return objIdx > 0 ? objIdx - 1 : int(count) + objIdx;
}

} // namespace

MeshData loadObj(const std::string &path) {
  std::ifstream file(path);
  if (!file)
    throw std::runtime_error("OBJ acilamadi: " + path);

  std::vector<glm::vec3> positions, normals;
  std::vector<glm::vec2> uvs;
  MeshData mesh;
  mesh.boundsMin = glm::vec3(FLT_MAX);
  mesh.boundsMax = glm::vec3(-FLT_MAX);

  std::string line;
  int lineNo = 0;
  while (std::getline(file, line)) {
    lineNo++;
    std::istringstream ss(line);
    std::string type;
    ss >> type;

    if (type == "v") {
      glm::vec3 p;
      ss >> p.x >> p.y >> p.z;
      positions.push_back(p);
      mesh.boundsMin = glm::min(mesh.boundsMin, p);
      mesh.boundsMax = glm::max(mesh.boundsMax, p);
    } else if (type == "vt") {
      glm::vec2 t;
      ss >> t.x >> t.y;
      uvs.push_back(t);
    } else if (type == "vn") {
      glm::vec3 n;
      ss >> n.x >> n.y >> n.z;
      float len = glm::length(n);
      // Sıfır uzunlukta normal (bozuk dosya) normalize edilirse NaN olur → siyah leke
      normals.push_back(len > 1e-12f ? n / len : glm::vec3(0, 1, 0));
    } else if (type == "f") {
      std::vector<Corner> poly;
      std::string tok;
      while (ss >> tok)
        poly.push_back(parseCorner(tok));
      if (poly.size() < 3)
        throw std::runtime_error(path + ":" + std::to_string(lineNo) +
                                 " face'te 3'ten az kose var");

      // Dörtgen veya daha büyük poligonu "yelpaze" gibi üçgenlere böl:
      // (0,1,2), (0,2,3), (0,3,4) ...
      for (size_t i = 1; i + 1 < poly.size(); i++) {
        Corner tri[3] = {poly[0], poly[i], poly[i + 1]};
        Vertex out[3];
        for (int k = 0; k < 3; k++) {
          int vi = toIndex(tri[k].v, positions.size());
          if (vi < 0 || vi >= int(positions.size()))
            throw std::runtime_error(path + ":" + std::to_string(lineNo) +
                                     " gecersiz vertex index");
          out[k].position = positions[vi];
          out[k].uv = tri[k].vt ? uvs.at(toIndex(tri[k].vt, uvs.size()))
                                : glm::vec2(0.0f);
          out[k].normal = tri[k].vn
                              ? normals.at(toIndex(tri[k].vn, normals.size()))
                              : glm::vec3(0.0f);
        }
        // OBJ'de normal yoksa üçgenin kendi (flat) normalini hesapla.
        // PA1'deki gibi: cross(b - a, c - a), köşe sırası saat yönünün tersi.
        if (tri[0].vn == 0 || tri[1].vn == 0 || tri[2].vn == 0) {
          glm::vec3 n = glm::cross(out[1].position - out[0].position,
                                   out[2].position - out[0].position);
          float len = glm::length(n);
          n = len > 1e-12f ? n / len
                           : glm::vec3(0, 1, 0); // dejenere üçgende NaN olmasın
          for (Vertex &v : out)
            v.normal = n;
        }
        mesh.vertices.insert(mesh.vertices.end(), out, out + 3);
      }
    }
    // "o", "g", "s", "usemtl", "mtllib", "#" ... → bizim için gereksiz, atla
  }

  if (mesh.vertices.empty())
    throw std::runtime_error("OBJ'de hic ucgen yok: " + path);
  return mesh;
}
