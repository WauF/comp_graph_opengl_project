#version 410 core

// Shadow pass: sahneyi IŞIĞIN gözünden çiz. Sadece pozisyon lazım;
// normal, UV, ışık hesabı yok. GPU derinliği kendisi depth texture'a yazar.
layout(location = 0) in vec3 aPos;

uniform mat4 uLightSpace;  // ışığın projection * view'ı (kameradaki P * V'nin karşılığı)
uniform mat4 uModel;       // animasyonlu model matrisi: dönen nesnenin gölgesi de döner

void main() {
  gl_Position = uLightSpace * uModel * vec4(aPos, 1.0);
}
