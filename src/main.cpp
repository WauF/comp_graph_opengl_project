// XML sahnesini oku, her mesh'i bir kere GPU'ya yükle, her instance'ı kendi
// model matrisiyle çiz. FPS kamera: fare = bakış, WASD/oklar = hareket,
// scroll = zoom, ESC = çıkış. Aydınlatma: Blinn-Phong (shaders/scene.frag).
// Kullanım:  ./build/pa2 scene.xml
//
// OpenGL fonksiyonlarını glad'dan alıyoruz (adım 0'daki açıklama).

#include <glad/gl.h>       // glad HER ZAMAN GLFW'den önce include edilir
#define GLFW_INCLUDE_NONE  // GLFW kendi OpenGL header'ını eklemesin
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "camera.h"
#include "collision.h"
#include "gpu_mesh.h"
#include "obj_loader.h"
#include "scene.h"
#include "shader.h"
#include "shadow.h"
#include "texture.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>
#include <vector>

// GPU'daki mesh + lokal AABB'si (adım 7'de çarpışma kutuları için lazım).
struct LoadedMesh {
  GpuMesh gpu;
  glm::vec3 boundsMin, boundsMax;
};

// scene.frag'daki dizi boyutlarıyla AYNI olmalı
constexpr int MAX_POINT_LIGHTS = 32;
constexpr int MAX_DIR_LIGHTS = 8;

// Sahnedeki ışıkları shader'daki dizilere yazar.
// GLSL'de dizi boyutu sabit olmak zorunda; kaç tanesinin dolu olduğunu
// uNumPointLights / uNumDirLights ile söylüyoruz.
void uploadLights(const Shader &shader, const Scene &scene) {
  int numPoint = std::min(int(scene.pointLights.size()), MAX_POINT_LIGHTS);
  int numDir = std::min(int(scene.directionalLights.size()), MAX_DIR_LIGHTS);
  if (numPoint < int(scene.pointLights.size()) || numDir < int(scene.directionalLights.size()))
    fprintf(stderr, "Uyari: isik sayisi sinirini asti, fazlasi yok sayildi\n");

  // Struct dizisini iki ayrı vec3 dizisine ayır (shader'da öyle tutuluyor)
  std::vector<glm::vec3> pos, posI, dir, dirI;
  for (int i = 0; i < numPoint; i++) {
    pos.push_back(scene.pointLights[i].position);
    posI.push_back(scene.pointLights[i].intensity);
  }
  for (int i = 0; i < numDir; i++) {
    dir.push_back(scene.directionalLights[i].direction);  // parser normalize etti
    dirI.push_back(scene.directionalLights[i].intensity);
  }

  shader.use();  // uniform göndermeden önce program aktif olmalı
  shader.set("uAmbientLight", scene.ambientLight);
  shader.set("uNumPointLights", numPoint);
  shader.setArray("uPointLightPos", pos.data(), numPoint);
  shader.setArray("uPointLightIntensity", posI.data(), numPoint);
  shader.set("uNumDirLights", numDir);
  shader.setArray("uDirLightDir", dir.data(), numDir);
  shader.setArray("uDirLightIntensity", dirI.data(), numDir);
}

// Bir instance'ın BU KAREDEKİ model matrisi.
// Animasyon yoksa XML'deki matris aynen kullanılır. Varsa nesne, kendi pivotu
// (lokal orijininin dünyadaki yeri) etrafında, dünya uzayındaki eksende döner:
//
//   M_anim = T(p) · R(açı, eksen) · T(-p) · M        p = M · (0,0,0,1)
//
// Sağdan sola: nesneyi yerine koy (M) → pivotu orijine getir → döndür → geri götür.
// Neden M · R değil? R'yi M'nin SAĞINA koymak dönmeyi ölçekten ÖNCE yapar;
// eşit olmayan ölçekli (ör. s 1 3 1) bir nesne dönerken şekli bozulur (shear).
glm::mat4 animatedModel(const Instance &inst, float angleDeg) {
  if (!inst.animation.enabled) return inst.model;
  glm::vec3 pivot = glm::vec3(inst.model[3]);  // 4. sütun = öteleme = orijinin gittiği yer
  const glm::mat4 I(1.0f);
  return glm::translate(I, pivot) *
         glm::rotate(I, glm::radians(angleDeg), inst.animation.axis) *
         glm::translate(I, -pivot) * inst.model;
}

// Shader klasörünü bul. Öncelik CMake'in gömdüğü tam yol (SHADER_DIR). Proje
// derlendikten sonra başka yere taşındıysa o yol artık yoktur; o zaman
// programın yanındaki ../shaders ve çalışılan klasördeki shaders/ denenir.
std::string findShaderDir(const char *argv0) {
  namespace fs = std::filesystem;
  std::vector<fs::path> candidates = {
      SHADER_DIR,
      fs::path(argv0).parent_path() / ".." / "shaders",  // build/pa2 → shaders/
      fs::path(argv0).parent_path() / "shaders",
      fs::current_path() / "shaders",
  };
  for (const fs::path &dir : candidates)
    if (fs::exists(dir / "scene.vert")) return (dir / "").string();
  return SHADER_DIR;  // hiçbiri yoksa: Shader hata mesajı bu yolu gösterir
}

int main(int argc, char **argv) {
  if (argc < 2) {
    fprintf(stderr, "Kullanim: %s <scene.xml>\n", argv[0]);
    return 1;
  }

  // XML'i pencereyi açmadan ÖNCE oku: pencere boyutu XML'den geliyor,
  // ayrıca sahne bozuksa boşuna pencere açılmasın.
  Scene scene;
  try {
    scene = loadScene(argv[1]);
  } catch (const std::exception &e) {
    fprintf(stderr, "Hata: %s\n", e.what());
    return 1;
  }
  printSceneSummary(scene);

  if (!glfwInit()) {
    fprintf(stderr, "GLFW baslatilamadi\n");
    return 1;
  }
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);  // macOS için şart

  GLFWwindow *window =
      glfwCreateWindow(scene.camera.width, scene.camera.height, "PA2", nullptr, nullptr);
  if (!window) {
    fprintf(stderr, "Pencere acilamadi (OpenGL 4.1 destegi yok mu?)\n");
    glfwTerminate();
    return 1;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);  // vsync

  int version = gladLoadGL(glfwGetProcAddress);  // context'ten SONRA
  if (version == 0) {
    fprintf(stderr, "glad OpenGL fonksiyonlarini yukleyemedi\n");
    return 1;
  }
  printf("OpenGL %d.%d  |  %s\n", GLAD_VERSION_MAJOR(version), GLAD_VERSION_MINOR(version),
         glGetString(GL_RENDERER));

  try {
    const std::string shaderDir = findShaderDir(argv[0]);
    Shader shader(shaderDir + "scene.vert", shaderDir + "scene.frag");
    Shader shadowShader(shaderDir + "shadow.vert", shaderDir + "shadow.frag");

    // Her <mesh> için OBJ'yi BİR KERE oku ve GPU'ya yükle.
    // Aynı mesh'in kaç instance'ı olursa olsun GPU'da tek kopyası var.
    std::vector<LoadedMesh> meshes;
    for (const MeshAsset &asset : scene.meshes) {
      MeshData data = loadObj(asset.objPath);
      meshes.push_back({uploadMesh(data), data.boundsMin, data.boundsMax});
      // Lokal kutuyu da yaz: Blender'dan gelen modelin boyutunu ve nerede durduğunu
      // görüp XML'deki translation/scaling değerlerini ona göre ayarlamak için.
      const glm::vec3 &lo = data.boundsMin, &hi = data.boundsMax;
      printf("  %s: %zu ucgen, kutu (%.2f %.2f %.2f) - (%.2f %.2f %.2f)\n", asset.objPath.c_str(),
             data.vertices.size() / 3, lo.x, lo.y, lo.z, hi.x, hi.y, hi.z);
    }

    // Her <texture>'ı bir kere GPU'ya yükle. textures[i] = scene.textures[i]'nin
    // GPU'daki adı; materyallerdeki texture1/texture2 indeksleri buna işaret ediyor.
    std::vector<GLuint> textures;
    for (const std::string &path : scene.textures) textures.push_back(loadTexture(path));

    // --- Çarpışma kutuları: BİR KERE, başlangıç matrisleriyle (PDF madde 14) ---
    // Mesh'in lokal [min,max] kutusu instance'ın model matrisiyle dünyaya taşınır.
    // Animasyonlu nesnelerde de başlangıç matrisi kullanılır; kutu dönmez.
    CollisionWorld collision(scene.worldMin, scene.worldMax, 0.25f);
    for (const Instance &inst : scene.instances) {
      if (!inst.collidable) continue;  // ör. oda kabuğu: içinde gezebilmek için
      const LoadedMesh &mesh = meshes[inst.mesh];
      collision.addBox(transformAABB(mesh.boundsMin, mesh.boundsMax, inst.model));
    }
    printf("Carpisma: %zu kutu\n", collision.boxCount());
    if (!collision.isFree(scene.camera.position))
      fprintf(stderr, "Uyari: kamera baslangicta bir kutunun icinde ya da dunya disinda\n");

    glEnable(GL_DEPTH_TEST);  // Z-buffer

    // --- Işıkları shader'a BİR KERE gönder ------------------------------------
    // Işıklar hiç değişmiyor. Uniform değerleri program içinde saklanır, her kare
    // tekrar göndermeye gerek yok.
    uploadLights(shader, scene);

    // Sampler'lara hangi texture BİRİMİNDEN okuyacaklarını söyle (bir kere yeter).
    // Birim = GPU'daki numaralı yuva. Çizimden önce texture'ları bu yuvalara takacağız.
    shader.set("uTex1", 0);
    shader.set("uTex2", 1);

    // --- Shadow map'ler (directional ışıklar) -----------------------------------
    // Işık matrisi, sahnenin TAMAMINI kapsayan bir kutuya göre seçilir. Kutuyu
    // bütün instance'ların (oda dahil) dünya kutularının birleşimi olarak buluyoruz.
    AABB sceneBox{glm::vec3(FLT_MAX), glm::vec3(-FLT_MAX)};
    for (const Instance &inst : scene.instances) {
      const LoadedMesh &mesh = meshes[inst.mesh];
      AABB b = transformAABB(mesh.boundsMin, mesh.boundsMax, inst.model);
      sceneBox.min = glm::min(sceneBox.min, b.min);
      sceneBox.max = glm::max(sceneBox.max, b.max);
    }

    int numShadows = std::min(int(scene.directionalLights.size()), ShadowMaps::MAX_LIGHTS);
    if (numShadows < int(scene.directionalLights.size()))
      fprintf(stderr, "Uyari: sadece ilk %d directional isik golge dusurur\n", numShadows);
    ShadowMaps shadows(numShadows);

    // Işıklar ve sahne sabit → ışık matrisleri de sabit: bir kere hesapla.
    // (Nesneler dönse de matris aynı; dönen nesneyi her kare shadow map'e yeniden çiziyoruz.)
    std::vector<glm::mat4> lightSpace;
    for (int i = 0; i < numShadows; i++)
      lightSpace.push_back(lightSpaceMatrix(scene.directionalLights[i].direction, sceneBox));

    shader.set("uShadowMaps", 2);  // birim 2 (0 ve 1 texture'larda)
    shader.set("uNumShadowMaps", numShadows);
    shader.setArray("uLightSpace", lightSpace.data(), numShadows);
    shader.set("uShadowTexelWorld", shadowTexelWorldSize(sceneBox));

    // Arka plan 0-255 → OpenGL 0-1
    glm::vec3 bg = scene.background / 255.0f;

    // --- Kamera ve input kurulumu ---------------------------------------------
    Camera camera(scene.camera);

    // İmleci gizle ve pencereye kilitle: fare sınırsız dönebilsin (FPS oyunları gibi).
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // Scroll'u sorgulayamayız, sadece callback ile haber alırız. Callback'in
    // kameraya ulaşabilmesi için kameranın adresini pencereye "iliştiriyoruz".
    glfwSetWindowUserPointer(window, &camera);
    glfwSetScrollCallback(window, [](GLFWwindow *w, double /*xoff*/, double yoff) {
      static_cast<Camera *>(glfwGetWindowUserPointer(w))->zoom(float(yoff));
    });

    double lastTime = glfwGetTime();
    double lastMouseX = 0, lastMouseY = 0;
    bool firstMouse = true;  // ilk karede fare farkı anlamsız (önceki konum yok)
    int frameCount = 0;
    double fpsTimer = 0;

    // Her instance'ın şu anki dönme açısı (derece). Animasyonsuzlar 0'da kalır.
    // XML verisi (Scene) sabit kalsın diye çalışma anı durumunu ayrı tutuyoruz.
    std::vector<float> angles(scene.instances.size(), 0.0f);

    while (!glfwWindowShouldClose(window)) {
      // --- Zaman ---------------------------------------------------------------
      double now = glfwGetTime();
      float dt = float(now - lastTime);
      lastTime = now;

      // FPS'i her saniye pencere başlığına yaz (ödev: en az 30 FPS)
      frameCount++;
      fpsTimer += dt;
      if (fpsTimer >= 1.0) {
        char title[64];
        snprintf(title, sizeof(title), "PA2  |  %d FPS", frameCount);
        glfwSetWindowTitle(window, title);
        frameCount = 0;
        fpsTimer = 0;
      }

      // --- Input ---------------------------------------------------------------
      if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);

      // Fare: bu karedeki konum - önceki karedeki konum = bu karede ne kadar kaydı.
      // dt ile ÇARPILMAZ: fare farkı zaten "bu karede kat edilen mesafe".
      double mx, my;
      glfwGetCursorPos(window, &mx, &my);
      if (firstMouse) {
        lastMouseX = mx;
        lastMouseY = my;
        firstMouse = false;
      }
      camera.look(float(mx - lastMouseX), float(my - lastMouseY));
      lastMouseX = mx;
      lastMouseY = my;

      // Klavye: tuşlar basılı olduğu SÜRECE hareket → dt ile çarpılır.
      auto down = [&](int key) { return glfwGetKey(window, key) == GLFW_PRESS; };
      float forward = 0, strafe = 0;
      if (down(GLFW_KEY_W) || down(GLFW_KEY_UP)) forward += 1;
      if (down(GLFW_KEY_S) || down(GLFW_KEY_DOWN)) forward -= 1;
      if (down(GLFW_KEY_D) || down(GLFW_KEY_RIGHT)) strafe += 1;
      if (down(GLFW_KEY_A) || down(GLFW_KEY_LEFT)) strafe -= 1;

      // Kamera gitmek istediği yeri önerir, çarpışma dünyası geçersiz kısmı geri alır.
      glm::vec3 next = camera.proposeMove(forward, strafe, dt);
      camera.position = collision.resolve(camera.position, next);

      // --- Animasyon -----------------------------------------------------------
      // açı += hız (derece/sn) × dt (sn). FPS ne olursa olsun saniyede aynı açı.
      for (size_t i = 0; i < scene.instances.size(); i++) {
        const Animation &a = scene.instances[i].animation;
        if (a.enabled) angles[i] = std::fmod(angles[i] + a.speed * dt, 360.0f);
      }

      // Bu karede her instance'ın (animasyonlu) model matrisi: iki geçiş de kullanır.
      std::vector<glm::mat4> models(scene.instances.size());
      for (size_t i = 0; i < scene.instances.size(); i++)
        models[i] = animatedModel(scene.instances[i], angles[i]);

      // --- GEÇİŞ 1: shadow map'ler (ışığın gözünden, sadece derinlik) -----------
      // Her kare yeniden çiziliyor: dönen mücevherin gölgesi de döner.
      shadowShader.use();
      for (int s = 0; s < shadows.count; s++) {
        shadows.beginPass(s);
        shadowShader.set("uLightSpace", lightSpace[s]);
        for (size_t i = 0; i < scene.instances.size(); i++) {
          shadowShader.set("uModel", models[i]);
          meshes[scene.instances[i].mesh].gpu.draw();
        }
      }
      shadows.endPass();  // tekrar ekrana çiz

      // --- GEÇİŞ 2: sahne (kameranın gözünden) -------------------------------------
      int fbw, fbh;
      glfwGetFramebufferSize(window, &fbw, &fbh);
      glViewport(0, 0, fbw, fbh);  // shadow pass viewport'u değiştirdi, geri al

      // Shadow map'leri birim 2'ye tak: fragment shader okuyacak
      glActiveTexture(GL_TEXTURE2);
      glBindTexture(GL_TEXTURE_2D_ARRAY, shadows.texture);

      glm::mat4 V = camera.view();
      glm::mat4 P = camera.projection(float(fbw) / float(fbh));

      glClearColor(bg.r, bg.g, bg.b, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

      shader.use();
      // Her instance için aynı olanlar: döngü dışında bir kere
      shader.set("uView", V);
      shader.set("uProj", P);
      shader.set("uCameraPos", camera.position);  // specular için (v vektörü)

      for (size_t i = 0; i < scene.instances.size(); i++) {
        const Instance &inst = scene.instances[i];
        // Instance'a özel: model matrisi (animasyonlu), normal matrisi, materyal
        const glm::mat4 &M = models[i];
        glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(M)));
        shader.set("uModel", M);
        shader.set("uNormalMatrix", normalMatrix);

        const Material &m = scene.materials[inst.material];
        shader.set("uKa", m.ambient);
        shader.set("uKd", m.diffuse);
        shader.set("uKs", m.specular);
        shader.set("uPhong", m.phongExponent);

        // Texture'lar: materyalin texture'ını ilgili yuvaya tak. Texture yoksa
        // yuvaya beyaz texture takılır (boş sampler'dan okumak tanımsız).
        bool has1 = m.texture1 >= 0, has2 = m.texture2 >= 0;
        glActiveTexture(GL_TEXTURE0);  // yuva 0'ı seç...
        glBindTexture(GL_TEXTURE_2D, has1 ? textures[m.texture1] : whiteTexture());  // ...tak
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, has2 ? textures[m.texture2] : whiteTexture());
        shader.set("uHasTex1", int(has1));  // GLSL bool'u C++'tan int olarak gönderilir
        shader.set("uHasTex2", int(has2));
        shader.set("uTextureFactor", m.textureFactor);
        shader.set("uTextureBlend", m.textureBlend);

        meshes[inst.mesh].gpu.draw();
      }

      glfwSwapBuffers(window);
      glfwPollEvents();
    }
  } catch (const std::exception &e) {
    fprintf(stderr, "Hata: %s\n", e.what());
    glfwTerminate();
    return 1;
  }

  glfwDestroyWindow(window);
  glfwTerminate();
  return 0;
}
