#version 410 core

// PA1'deki shade() fonksiyonunun GPU'daki hali. Her piksel için çalışır.
//
//   renk = ka·Ia + Σ_ışıklar [ kd·max(0, n·l) + ks·max(0, n·h)^p ] · E
//     E = I / d²   (point light: uzaklığın karesiyle azalır)
//     E = I        (directional light: azalma yok)
//   sonra /255 ve [0,1]'e clamp.
//
// Texture (PDF 2.3):
//   C_texture = (1-α)·C_tex1 + α·C_tex2      α = textureblend
//   C_final   = (1-t)·C_shaded + t·C_texture  t = texturefactor
//
// Gölge: directional ışığın katkısı shadowFactor() ile çarpılır (shadow mapping).

in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;

out vec4 FragColor;

// C++ tarafındaki sabitlerle (main.cpp) AYNI olmalı
const int MAX_POINT_LIGHTS = 32;
const int MAX_DIR_LIGHTS = 8;

uniform vec3 uCameraPos;

// Işıklar (0-255 ölçeğinde, XML'deki gibi)
uniform vec3 uAmbientLight;
uniform int  uNumPointLights;
uniform vec3 uPointLightPos[MAX_POINT_LIGHTS];
uniform vec3 uPointLightIntensity[MAX_POINT_LIGHTS];
uniform int  uNumDirLights;
uniform vec3 uDirLightDir[MAX_DIR_LIGHTS];        // ışığın GİTTİĞİ yön (normalize)
uniform vec3 uDirLightIntensity[MAX_DIR_LIGHTS];

// Materyal
uniform vec3  uKa;
uniform vec3  uKd;
uniform vec3  uKs;
uniform float uPhong;

// Texture'lar. Birim 0 = tex1, birim 1 = tex2 (main.cpp'de ayarlanıyor)
uniform sampler2D uTex1;
uniform sampler2D uTex2;
uniform bool  uHasTex1;        // materyalin hiç texture'ı yoksa false
uniform bool  uHasTex2;        // ikinci texture (blend) varsa true
uniform float uTextureFactor;  // t
uniform float uTextureBlend;   // α

// Gölgeler (sadece directional ışıklar). Katman i = directional ışık i'nin shadow map'i.
// Birim 2'ye bağlı (0 ve 1 texture'larda).
uniform sampler2DArray uShadowMaps;
uniform int  uNumShadowMaps;                  // ilk kaç directional ışığın gölgesi var
uniform mat4 uLightSpace[MAX_DIR_LIGHTS];     // dünya → ışık i'nin uzayı
uniform float uShadowTexelWorld;              // shadow map'in bir pikselinin dünyadaki boyu

// 1.0 = tamamen aydınlık, 0.0 = tamamen gölgede, arası = yumuşak kenar.
float shadowFactor(int i, vec3 n, vec3 l) {
  if (i >= uNumShadowMaps) return 1.0;

  // 1) Bu pikselin dünyadaki noktasını ışığın gözüne taşı (vertex shader'daki P*V*M gibi).
  //    Noktayı önce yüzeyden normali yönünde ~1.5 texel dışarı itiyoruz (normal offset):
  //    shadow map'in bir pikseli yüzeyde eğik bir şerit kaplar, şeridin ışıktan uzak
  //    yarısı kendini "gölgede" sanmasın. Texel boyu sahneye göre hesaplandığı için
  //    küçük de büyük de her sahnede aynı işe yarar.
  vec3 pos = vWorldPos + n * (1.5 * uShadowTexelWorld);
  vec4 ls = uLightSpace[i] * vec4(pos, 1.0);
  // 2) NDC [-1,1] → texture koordinatı [0,1]. xy = shadow map'te nereye bakılacak,
  //    z = bu noktanın ışığa olan derinliği.
  vec3 p = ls.xyz / ls.w * 0.5 + 0.5;
  if (p.z > 1.0) return 1.0;  // ışığın kutusunun ötesinde: gölge hesaplama

  // 3) Bias: kalan küçük yuvarlama hataları için derinlikte de az bir pay.
  //    İkisi de olmazsa yüzey kendi kendine gölge düşürür: zeminde çizgili/halkalı
  //    desen çıkar (shadow acne).
  float bias = 0.0005;

  // 4) PCF (Percentage Closer Filtering): tek texel yerine 3x3 komşuya bak,
  //    kaçının aydınlık olduğunun oranını al. Gölge kenarları tırtıklı değil yumuşak olur.
  vec2 texel = 1.0 / vec2(textureSize(uShadowMaps, 0).xy);
  float lit = 0.0;
  for (int x = -1; x <= 1; x++)
    for (int y = -1; y <= 1; y++) {
      float closest = texture(uShadowMaps, vec3(p.xy + vec2(x, y) * texel, float(i))).r;
      lit += (p.z - bias > closest) ? 0.0 : 1.0;   // ışığın gördüğünden uzaksam gölgedeyim
    }
  return lit / 9.0;
}

// Tek bir ışığın katkısı: diffuse + specular. l = yüzeyden ışığa giden birim vektör.
vec3 blinnPhong(vec3 n, vec3 v, vec3 l, vec3 E) {
  float nl = dot(n, l);
  if (nl <= 0.0) return vec3(0.0);  // ışık yüzeyin arkasında: ne diffuse ne specular

  vec3 h = normalize(l + v);        // half vector: l ile v'nin tam ortası
  vec3 diffuse  = uKd * nl;
  // max(.., 1e-6): pow(0, 0) GLSL'de tanımsız (phongexponent 0 verilirse)
  vec3 specular = uKs * pow(max(dot(n, h), 1e-6), uPhong);
  return (diffuse + specular) * E;
}

void main() {
  vec3 n = normalize(vNormal);
  // Yüzeyin arka tarafını görüyorsak normali çevir (iki taraflı aydınlatma).
  // Örn. normalleri DIŞARI bakan bir odanın içindeysek duvarlar yine de aydınlanır.
  if (!gl_FrontFacing) n = -n;

  vec3 v = normalize(uCameraPos - vWorldPos);  // yüzeyden kameraya

  vec3 color = uKa * uAmbientLight;

  for (int i = 0; i < uNumPointLights; i++) {
    vec3 toLight = uPointLightPos[i] - vWorldPos;
    float d2 = dot(toLight, toLight);          // d² (karekök almaya gerek yok)
    vec3 l = toLight / sqrt(d2);               // normalize
    color += blinnPhong(n, v, l, uPointLightIntensity[i] / d2);
  }

  for (int i = 0; i < uNumDirLights; i++) {
    vec3 l = -uDirLightDir[i];                 // ışık bu yönden GELİYOR
    // Gölgedeyse bu ışığın diffuse + specular katkısı söner (ambient kalır)
    color += shadowFactor(i, n, l) * blinnPhong(n, v, l, uDirLightIntensity[i]);
  }

  vec3 shaded = clamp(color / 255.0, 0.0, 1.0);

  // --- Texture ---------------------------------------------------------------
  vec3 finalColor = shaded;
  if (uHasTex1) {
    vec3 texColor = texture(uTex1, vUV).rgb;
    if (uHasTex2)
      texColor = mix(texColor, texture(uTex2, vUV).rgb, uTextureBlend);  // (1-α)·a + α·b
    finalColor = mix(shaded, texColor, uTextureFactor);                 // (1-t)·a + t·b
  }

  FragColor = vec4(finalColor, 1.0);
}
