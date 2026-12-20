#pragma once
#include <glad/gl.h>
#include <string>

// Resim dosyasını (PNG, JPG, ...) okur ve GPU'ya texture olarak yükler.
// Dosya okunamazsa uyarı yazar ve 1x1 beyaz bir yedek texture döndürür:
// hocanın test sahnesinde eksik bir resim yüzünden program çökmesin.
GLuint loadTexture(const std::string &path);

// 1x1 beyaz texture. Texture'ı olmayan materyallerde boş kalan birimlere
// bağlanır (bağlı olmayan sampler'dan okumak tanımsız davranış).
GLuint whiteTexture();
