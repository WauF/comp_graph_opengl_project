#include "texture.h"

#define STB_IMAGE_IMPLEMENTATION  // stb_image'ın kodu SADECE bu dosyada derlenir
#include "stb_image.h"

#include <cstdio>

namespace {

// RAM'deki RGBA pikselleri GPU'ya kopyala ve nasıl okunacağını ayarla.
GLuint upload(const unsigned char *pixels, int w, int h) {
  GLuint tex;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);

  // Mipmap: resmin yarı, çeyrek, ... boyutlu küçültülmüş kopyaları.
  // Uzaktaki yüzeyde bir piksele resmin çok sayıda pikseli düşer; mipmap
  // olmadan bunlardan rastgele biri seçilir ve desen titrer/karıncalanır.
  glGenerateMipmap(GL_TEXTURE_2D);

  // Küçültürken: iki uygun mipmap seviyesinden de lineer oku ve karıştır
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  // Büyütürken: komşu 4 pikseli lineer karıştır (bulanık ama kare kare değil)
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  // UV 0..1 dışına çıkınca tekrar et (zemin UV'si 0..4: 4 kez tekrar)
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  return tex;
}

}  // namespace

GLuint loadTexture(const std::string &path) {
  // Resim dosyalarında ilk satır ÜSTTEKİ satırdır; OpenGL'de UV (0,0) SOL ALT
  // köşedir. Okurken dikey çevir ki ikisi uyuşsun (PDF de bunu istiyor).
  stbi_set_flip_vertically_on_load(true);

  int w, h, channels;
  // Son parametre 4: dosya RGB, gri ya da RGBA olsun, hep RGBA'ya çevir.
  // Böylece GPU'ya hep aynı formatta gönderiyoruz.
  unsigned char *pixels = stbi_load(path.c_str(), &w, &h, &channels, 4);
  if (!pixels) {
    fprintf(stderr, "Uyari: texture okunamadi (%s): %s, beyaz kullaniliyor\n", path.c_str(),
            stbi_failure_reason());
    return whiteTexture();
  }

  GLuint tex = upload(pixels, w, h);
  stbi_image_free(pixels);  // GPU'ya kopyalandı, RAM'deki kopyaya gerek yok
  printf("  %s: %dx%d\n", path.c_str(), w, h);
  return tex;
}

GLuint whiteTexture() {
  static GLuint tex = 0;  // bir kere oluştur, sonra hep aynısını döndür
  if (tex == 0) {
    const unsigned char white[4] = {255, 255, 255, 255};
    tex = upload(white, 1, 1);
  }
  return tex;
}
