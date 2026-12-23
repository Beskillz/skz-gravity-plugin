uniform sampler2D S; uniform vec2 R; uniform float T, uBrillo, uVin, uExp; out vec4 sale;
vec3 muestra(vec2 uv, float l){ vec2 q = exp2(l)/R*.75; return (textureLod(S, uv+q*vec2(1,.4), l).rgb + textureLod(S, uv+q*vec2(-.4,1), l).rgb + textureLod(S, uv+q*vec2(-1,-.4), l).rgb + textureLod(S, uv+q*vec2(.4,-1), l).rgb)*.25; }
vec3 aces(vec3 x){ return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14), 0., 1.); }
float h(vec2 p){ p = fract(p*vec2(123.34,456.21)); p += dot(p,p+45.32); return fract(p.x*p.y); }
void main(){ vec2 uv = vec2(gl_FragCoord.x, R.y-gl_FragCoord.y)/R;   // dado vuelta: la imagen de la ventana empieza arriba
  vec3 c = textureLod(S, uv, 0.).rgb;
  vec3 b = muestra(uv,2.)*.30 + muestra(uv,3.5)*.28 + muestra(uv,5.)*.24 + muestra(uv,6.5)*.18;
  c += b*uBrillo; c *= uExp;
  vec2 q = uv-.5; c *= 1. - uVin*dot(q,q)*1.5;
  c = aces(c*1.05); c = pow(c, vec3(1./2.2));
  c += (h(gl_FragCoord.xy + fract(T)*91.7)-.5)/110.;
  sale = vec4(c, 1.); }