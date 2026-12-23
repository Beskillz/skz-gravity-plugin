uniform vec2 R; uniform float T; uniform sampler2D D, N; uniform float E[7]; uniform vec2 M;
uniform float uShape, uBal, uGolpe, uPeso, uApr, uFoco, uIntro, uPx, uNivel;
out vec4 sale;
#define PI 3.14159265
float h11(float n){ return fract(sin(n)*43758.5453); }
float h21(vec2 p){ p = fract(p*vec2(123.34, 456.21)); p += dot(p, p+45.32); return fract(p.x*p.y); }
vec4 ruido(vec2 p){ return texture(N, p); }
float fbm(vec2 p){ return ruido(p).x*.5 + ruido(p*2.03+.17).y*.25 + ruido(p*4.01+.31).z*.125 + ruido(p*8.1+.7).w*.0625; }
vec4 dato(float u){ return texture(D, vec2(clamp(u, .002, .998), .5)); }
float energia(float u){ float x = clamp(u*7.-.5, 0., 6.); int i = int(floor(x)); int j = min(i+1, 6); return mix(E[i], E[j], smoothstep(0., 1., fract(x))); }
