uniform float uHor, uAlto, uRadio, uBravo, uLejos; uniform vec2 uLuna;
uniform float uAv, uEsc, uLinB, uDbB, uTub, uBola; uniform vec4 uTb; uniform vec2 uCor; uniform float uYb[7], uBu[7], uSpl[7], uDf[7], uSz[7];
const vec3 OROB = vec3(1.,.66,.20), ROJB = vec3(1.,.10,.13), AZUB = vec3(.16,.50,1.);
const float K = .125;
float W(){ return uLejos*.5*R.x/R.y; }
float aU(float x){ return .5 + .5*x/W(); }
float ola(vec2 p, float u, float lod){ // x, z → alto de las olas chicas
  float amp = mix(.085, .020, uBal) + uBravo*.22; amp *= .65 + 1.0*energia(clamp(u, 0., 1.));
  vec2 q = p*vec2(.055, .075) + vec2(T*.006, T*.011);
  float a = ruido(q).x - .5, b = ruido(q*2.3 + vec2(-T*.013, T*.010)).y - .5, c = lod > .5 ? ruido(q*5.1 + vec2(T*.02, -T*.016)).z - .5 : 0.;
  return amp*(a*1.5 + b*.95 + c*.42); }
float alto(vec2 p, float lod){
  float u = aU(p.x), f = exp(-p.y*.13)*(.80 + .20*cos(p.y*1.15 - T*.55 + u*3.)); float bo = smoothstep(-.28, 0., u)*smoothstep(1.28, 1., u);
  float d = clamp(dato(u).x, -8.5, 8.5); return d*K*(1.-.40*uAv)*f*bo*uIntro + ola(p, u, lod)*smoothstep(-.2, .9, p.y+.28); }
vec4 rl(vec2 p, float l){ return textureLod(N, p, l); }
// Las olas chicas no mueven el agua: la inclinan, y de ahi salen los destellos. Cada capa trae cuatro tamanos (un canal del ruido por tamano).
// pie = lo que mide un pixel sobre el agua: lo mas fino que eso se alisa y pasa a ser «rugosidad» (perd), que ensancha el reflejo.
void capa(vec2 p, float s, vec2 est, vec2 cs, vec2 der, float pie, float k, inout vec2 g, inout float h, inout float perd){
  vec2 q = vec2(cs.x*p.x - cs.y*p.y, cs.y*p.x + cs.x*p.y)*est*s + der*mod(T, 1000.);   // los corrimientos son multiplos de .001: a los 1000 s la textura calza justo
  float l = max(0., log2(pie*s*360.)), e = max(1.5/256., pie*s*.8); const vec4 w = vec4(.40, .30, .19, .11);
  float c = dot(rl(q, l), w), cx = dot(rl(q + vec2(e, 0.), l), w), cz = dot(rl(q + vec2(0., e), l), w);
  vec2 d = vec2(cx-c, cz-c)/e*est; float a = k/3.8;
  g += a*vec2(cs.x*d.x + cs.y*d.y, -cs.y*d.x + cs.x*d.y); h += a*(c-.5)/s; perd += k*k*smoothstep(.3, 3.2, l); }
vec3 olasFinas(vec2 p, float pie, out float perd){ vec2 g = vec2(0.); float h = 0.; perd = 0.;
  capa(p, .290, vec2(1., 1.60), vec2(.940, -.342), vec2(-.022, -.050), pie, .085, g, h, perd);
  capa(p, 1.07, vec2(1., 1.40), vec2(.921, .390), vec2(.050, -.110), pie, .085, g, h, perd);
  capa(p, 3.30, vec2(1., 1.25), vec2(.970, -.242), vec2(-.090, -.230), pie, .080, g, h, perd);
  return vec3(g, h); }
vec2 id0(float gx, float iy){ return vec2(floor(gx), iy); }
// destellos: facetas mas chicas que un pixel que justo miran a la luna. Celdas que crecen con la distancia (dos tamanos fundidos, para que no salten).
float chispas(vec2 xz, float t, float prob){ float l = log2(max(t, 2.)), n0 = floor(l), f = l - n0, s = 0., px = 1./R.y;
  for(int i=0;i<2;i++){ float tq = exp2(n0 + float(i)), pw = i == 0 ? 1.-f : f, gy = xz.y/(tq*tq*px*2.0/uAlto), iy = floor(gy), gx = xz.x/(tq*px*3.4) + h11(iy*.731 + 5.1*float(i) + n0)*13.;   // cada fila corrida: sin columnas
    vec2 id = vec2(floor(gx), iy), fq = vec2(fract(gx), fract(gy))-.5 - (vec2(h21(id0(gx, iy) + 1.1), h21(id0(gx, iy) + 2.3))-.5)*.44;
    float h0 = h21(id + 7.31*float(i) + n0*1.7), tt = T*(.9 + 2.2*h21(id + 3.7)) + h0*9., h = h21(id + floor(tt)*.37 + 1.3), tw = sin(PI*fract(tt));
    s += pw*step(1.-prob, h)*tw*tw*smoothstep(.31, .05, length(fq))*(.40 + 2.6*h0*h0); }
  return s; }
// ───── la luna ─────
float crater(vec2 p, float e, float s, float dens){ vec2 g = p*e + s, id = floor(g), f = fract(g), b = step(.5, f) - 1.; float r = 0.;   // alcanza con las cuatro celdas de este lado
  for(int y=0;y<=1;y++) for(int x=0;x<=1;x++){ vec2 o = b + vec2(x,y), k = id+o; float h = h21(k+s), hay = step(h21(k+2.7), dens), ra = .09 + .33*h*h*h;
    vec2 c = o+.5+(vec2(h21(k+5.2), h21(k+9.9))-.5)*.8; float d = length(f-c)/ra;
    float pl = smoothstep(.17, .36, ra);
    r += hay*ra*(mix(-.95*max(0., 1.-d*d), -.55*(1.-smoothstep(.58, .98, d)) + .30*exp(-d*d*38.), pl) + .40*exp(-pow((d-1.03)*4.2, 2.)) + .10*exp(-max(0., d-1.)*2.2)*step(1., d)); }
  return r/e; }
float relieve(vec2 s, float mar, float fino){ float al = 1.-.80*mar;   // crateres del tamano de los de verdad: a esta distancia, casi todos son puntos
  return .5*((crater(s, 6.3, 3., .24)*.90 + crater(s, 12.5, 11., .52)*.95)*al + (crater(s, 24.3, 23., .66)*.90*al + crater(s, 45., 41., .72)*.80*(1.-.5*mar))*fino + (rl(s*.55, 0.).y - .5)*.012*(1.-.6*mar) + (rl(s*2.6, 0.).x - .5)*.0040); }
float mareL(vec2 s, vec2 c, vec2 r){ return 1.-length((s-c)/r); }
float rayosLuna(vec2 s, vec2 c, float largo, float sem){ vec2 d = s-c; float r = length(d), a = atan(d.y, d.x);
  float st = rl(vec2(a*.15915 + sem, .37 + sem), 0.).x*.40 + rl(vec2(a*.31831, .71 + sem), 0.).z*.35 + rl(vec2(a*.47746, .13 + sem), 0.).w*.25; st = smoothstep(.50, .74, st);
  return st*exp(-r/largo)*smoothstep(.02, .09, r)*(.55 + .45*rl(s*.30 + sem, 0.).z) + exp(-r*r/(largo*largo*.012)); }
vec3 luna(vec2 p, out float alfa){ // p en radios
  float r = length(p); alfa = smoothstep(1., .985, r); if(r > 1.) return vec3(0.);
  vec3 n = vec3(p, sqrt(max(0., 1.-r*r)));
  // el mapa: la cara de siempre con el sur arriba, como se la ve desde Cordoba. sl = longitud y latitud (los mares); s = lo mismo, sin pellizco en los polos (crateres y manchas)
  vec3 nf = vec3(-p, n.z); vec2 sl = vec2(atan(nf.x, nf.z), asin(clamp(nf.y, -1., 1.))), s = nf.xy/(.60+.40*n.z);
  vec2 sw = sl + (vec2(rl(sl*.19 + .11, 0.).x, rl(sl*.19 + .53, 0.).y)-.5)*.30 + (vec2(rl(sl*.70 + .31, 0.).z, rl(sl*.70 + .77, 0.).w)-.5)*.10;
  float mr = mareL(sw, vec2(-.28, .58), vec2(.33, .29)); mr = max(mr, mareL(sw, vec2(.31, .49), vec2(.19, .18))); mr = max(mr, mareL(sw, vec2(.54, .15), vec2(.25, .20)));
  mr = max(mr, mareL(sw, vec2(1.03, .30), vec2(.16, .13))); mr = max(mr, mareL(sw, vec2(.89, -.14), vec2(.15, .22))); mr = max(mr, mareL(sw, vec2(.61, -.26), vec2(.10, .10)));
  mr = max(mr, mareL(sw, vec2(-.90, .38), vec2(.36, .44))); mr = max(mr, mareL(sw, vec2(-.80, -.03), vec2(.30, .26))); mr = max(mr, mareL(sw, vec2(-.68, -.42), vec2(.12, .12)));
  mr = max(mr, mareL(sw, vec2(-.30, -.37), vec2(.22, .17))); mr = max(mr, mareL(sw, vec2(-.40, -.10), vec2(.20, .14))); mr = max(mr, mareL(sw, vec2(.02, 1.0 - sw.x*sw.x*.10), vec2(.80, .10))*.55);
  mr = max(mr, mareL(sw, vec2(.07, .23), vec2(.08, .07))); mr = max(mr, mareL(sl, vec2(-.16, .90), vec2(.050, .045))*1.6); mr = max(mr, mareL(sl, vec2(-1.19, -.09), vec2(.08, .09))*1.4);
  vec4 nA = rl(s*.21 + .17, 0.), nB = rl(s*.42 + .23, 0.), nC = rl(s*1.0 + .31, 0.);
  float mar = smoothstep(-.13, .13, mr + (nA.z-.5)*.30 + (nA.w-.5)*.20 + (nB.z-.5)*.14 + (nB.w-.5)*.09 + (nC.w-.5)*.05);
  float t1 = rl(s*.16 + .3, 0.).x - .5, t2 = nB.z - .5, t3 = nC.w - .5, t4 = nA.w - .5;
  float alb = mix(.585 + t1*.15 + t4*.10 + t2*.11 + t3*.09, .185 + t1*.07 + t4*.075 + t2*.045 + t3*.03, mar);
  float ry = rayosLuna(sl, vec2(-.19, -.75), .62, .0)*.40 + rayosLuna(sl, vec2(-.35, .17), .22, .41)*.30 + rayosLuna(sl, vec2(-.66, .14), .13, .73)*.24 + exp(-dot(sl-vec2(-.83,.41), sl-vec2(-.83,.41))*900.)*.30 + exp(-dot(sl-vec2(.82,.28), sl-vec2(.82,.28))*1400.)*.22;
  alb += ry*(1.-.45*mar);
  // el relieve: crateres de cuatro tamanos (muchos en las tierras altas, pocos en los mares) y su sombra del lado de la noche
  float fino = smoothstep(26., 80., uRadio*R.y), e = .006, h0 = relieve(s, mar, fino), hx = relieve(s + vec2(e, 0.), mar, fino), hy = relieve(s + vec2(0., e), mar, fino);
  float a = PI*(1.-uShape*uPeso*.97), rel = .20 + .80*smoothstep(.05, .75, sin(a)); vec3 L = normalize(vec3(-sin(a), .10*sin(a), cos(a)));   // con la luna llena el relieve no se ve: solo las manchas
  alb *= 1. + clamp(-h0*24., 0., .40)*(1.-.4*mar);   // los crateres jovenes son mas claros: es lo que se ve con la luna llena
  vec3 gt = vec3(hx-h0, hy-h0, 0.)/e; gt -= n*dot(n, gt); vec3 m = normalize(n + gt*1.9*rel);
  float mu0n = dot(n, L), mu0 = max(0., dot(m, L)); vec2 ls = -(L.xy - n.xy*mu0n); float ll = length(ls);
  float hs = relieve(s + ls/max(ll, 1e-3)*.014, mar, fino), sombra = smoothstep(-.004, .006, mu0n*.028/max(ll, .05) - (hs-h0));
  float term = smoothstep(-.03, .13, mu0n), lse = 2.*mu0/(mu0 + max(m.z, 0.) + .03), luz = mix(mu0, min(lse, 1.25)*.66, mix(.92, .58, rel))*term*sombra;
  vec3 tono = mix(vec3(1., .962, .895), vec3(.90, .93, 1.), mar*.55);
  vec3 c = tono*alb*luz*1.42;
  c += vec3(.010, .017, .031)*alb*(1.-term)*(.45 + .55*(1.-uShape*uPeso));          // la luz cenicienta: la parte de noche, apenas
  c *= .90 + .10*smoothstep(0., .35, n.z);
  return c; }
float cj(vec2 p, vec2 b, float rr){ vec2 q = abs(p)-b+rr; return length(max(q,0.))+min(max(q.x,q.y),0.)-rr; }
float claro(){ return .10 + .90*pow(uShape*uPeso, .8); }
vec3 estrellas(vec2 q, float y){ vec3 c = vec3(0.);
  for(int k=0;k<3;k++){ float fk = float(k); vec2 g = q*(34. + 31.*fk) + 13.7*fk, id = floor(g); float h = h21(id + fk*7.), mag = h21(id + 4.1);
    vec2 o = (vec2(h21(id+3.1), h21(id+7.7))-.5)*.72; float d = length(fract(g)-.5-o), br = pow(mag, 6.5 - 1.5*fk);
    float tit = .74 + .26*sin(T*(1.2 + 2.4*h) + h*90.)*(.35 + .65*exp(-y*5.));
    vec3 tono = mix(vec3(.70, .81, 1.), vec3(1., .88, .70), smoothstep(.30, .90, h21(id+1.9)));
    c += tono*step(.80 - .05*fk, h)*smoothstep(.050 + .050*br, 0., d)*(.09 + 2.2*br)*tit; }
  return c*smoothstep(.012, .17, y); }
vec3 cielo(vec2 q){ // q: plano de la pantalla, con el horizonte en 0. Esto es lo que tambien se refleja en el agua
  float y = max(0., q.y); vec3 c = mix(vec3(.0046,.0086,.0185), vec3(.0004,.0008,.0024), smoothstep(0., .42, y));
  c += vec3(.15,.078,.024)*exp(-y*24.)*.12*(.6+.4*uGolpe) + vec3(.020,.034,.060)*exp(-y*9.)*.10;
  vec2 l = q - uLuna; float d = length(l)/uRadio, cl = claro();
  c += vec3(.42,.54,.74)*(exp(-d*1.5)*.10 + exp(-d*.45)*.016)*cl + vec3(.62,.70,.82)*exp(-max(0., d-1.)*7.)*.012*cl;
  c += vec3(1.,.95,.86)*cl*exp(-pow(l.x/uRadio/1.7, 2.))*exp(-y*26.)*.016;
  return c; }
vec3 cieloFino(vec2 q){ // y esto, lo que solo se ve mirando al cielo: la via lactea, las estrellas, la luna y las nubes
  vec3 c = cielo(q); float y = max(0., q.y); vec2 l = q - uLuna; float d = length(l)/uRadio, cl = claro();
  {
    float via = exp(-pow((q.y - .50 - q.x*.26)*3.6, 2.)), pol = fbm(q*vec2(.34, .50) + vec2(.21, .63)), pol2 = ruido(q*vec2(2.2, 3.0) + .37).y;
    c += vec3(.0050, .0062, .0100)*via*(.25 + 1.5*smoothstep(.30, .75, pol))*(.55 + .9*pol2)*smoothstep(.03, .22, y)*(1. - .6*cl*exp(-d*.25));
    c += estrellas(q, y)*(1. - .75*cl*exp(-d*.55))*(.75 + .9*via*smoothstep(.35, .7, pol));
    float al; vec3 lu = luna(l/uRadio, al); c = mix(c, lu, al);
    vec2 qn = vec2(q.x*.20 + T*.0016, q.y*.95 - .1); float tor = ruido(qn*1.9 + 3.1).x, nu = fbm(qn + (tor-.5)*.05)*.74 + (ruido(qn*3.1 + vec2(T*.0011, .4)).z*.62 + ruido(qn*6.3 + vec2(.2, T*.0009)).w*.38)*.26;
    float den = smoothstep(.47, .80, nu)*smoothstep(.0, .10, y)*smoothstep(.58, .20, y)*(1. - .85*smoothstep(1.9, 1.05, d));
    vec3 cn = vec3(.0036,.0056,.0105) + vec3(.55,.62,.75)*(exp(-d*.80)*.42 + exp(-d*.30)*.05)*cl*(.55 + .75*(1.-den)) + vec3(.10,.05,.015)*exp(-y*9.)*.16; c = mix(c, cn, den*.84);
  }
  return c; }
// lo que ve una bola de acero abajo del agua: la ventana de luz de la superficie arriba, el azul a los costados y lo negro abajo
vec3 bajoAgua(vec3 r, float cl){
  float y = r.y, on = ruido(r.xz*.30 + vec2(T*.010, 0.)).x*.6 + ruido(r.xz*.80 - vec2(0., T*.013)).y*.4, lz = .22+.78*cl;
  vec3 c = mix(vec3(.004,.010,.015), vec3(.085,.175,.225)*lz, smoothstep(-.02, .62, y));                                   // el agua, más clara para arriba
  c = mix(c, mix(vec3(.115,.140,.160)*(.45+.55*cl), vec3(.020,.026,.032), smoothstep(-.34, -.95, y)), smoothstep(-.05, -.22, y)); // abajo, el acero levanta la luz del fondo
  float w = smoothstep(.50, .74, y + (on-.5)*.16); c = mix(c, vec3(.62,.82,.92)*lz*(.55+.75*smoothstep(.35, .70, on)), w);     // la superficie, vista desde abajo
  vec2 m = r.xz - vec2(-.20, -.10); c += vec3(1.,.96,.87)*exp(-dot(m, m)*26.)*step(0., y)*lz*2.6;                          // la luna
  vec2 q = r.xy/(1.1+max(r.z, -.4)); c += vec3(.80,.92,1.)*smoothstep(.16, -.10, cj(q - vec2(-.50, .22), vec2(.10, .15), .10))*lz*.42;  // el brillo largo del costado
  c *= 1.-.72*smoothstep(.50, .97, abs(r.x)); c += OROB*smoothstep(-.35, -.85, y)*.070;
  return c; }
vec3 hondura(vec3 col, float dh){
  float s = uEsc/R.x; vec2 p = vec2(gl_FragCoord.x, R.y-gl_FragCoord.y)*s; float aa = s*.9, cl = claro();
  float tw = uTb.z/7., hw = min(tw*.245, 40.), ix = clamp(floor((p.x-uTb.x)/tw), 0., 6.); int k = int(ix);
  vec2 ct = vec2(uTb.x + tw*(ix+.5), uTb.y + uTb.w*.5), hT = vec2(hw, uTb.w*.5); float dT = cj(p-ct, hT, hw), x = (p.x-ct.x)/hw;
  float e = E[k], dif = uDf[k], y = uYb[k], fu = smoothstep(uSz[k]*.6, uSz[k]*1.15, abs(dif)), tub = uTub*uBola, rb = hw*.86;
  vec3 tono = mix(vec3(.80,.92,1.)*.5, dif > 0. ? ROJB : AZUB, fu);
  if(dh > 0.) col += tono*fu*(.020+.050*e)*exp(-x*x*.75)*tub*smoothstep(0., .25, dh)*smoothstep(uTb.y+90., uTb.y-40., p.y);            // la ola o el pozo tiñe el agua hasta su tubo
  col *= 1. - .45*tub*exp(-max(dT, 0.)*.07);
  float li = abs(p.y-uLinB), hecha = smoothstep(0., .1, uTub*1.1 - abs(p.x/uEsc-.5)*2.);
  if(dT > 0.){
    col += OROB*(smoothstep(.75+aa, .75, li)*.62 + exp(-li*.25)*.018)*hecha*uBola;
    for(int m=-2;m<=2;m++){ if(m == 0) continue; float dy = abs(p.y-(uLinB-float(m)*3.*uDbB)), dx = abs(abs(p.x-ct.x)-hw-9.); col += vec3(.34,.46,.56)*smoothstep(.6+aa, .6, dy)*smoothstep(4.5, 4., dx)*.35*tub; }
  }
  if(dT < aa){
    vec3 c = col*.50 + vec3(.0010,.0040,.0070)*(1.3-abs(x)); c *= .35+.65*smoothstep(0., 12., -dT);
    float a = min(y, uLinB), b = max(y, uLinB), den = smoothstep(a-1., a+1., p.y)*smoothstep(b+1., b-1., p.y), hilo = .55+.45*sin(p.y*.50 - sign(dif)*T*9.);  // el campo entre la bola y la línea
    c += tono*den*(exp(-x*x*3.2)*(.12+.34*e) + exp(-x*x*40.)*(.55+.9*e)*hilo)*smoothstep(0., 1., uTub);
    float dB = min(p.y-uTb.y, uTb.y+uTb.w-p.y), vu = fract(dB/5.4)*2.-1., bob = smoothstep(36.8, 36., dB);                                                 // las bobinas de cobre
    float cil = sqrt(max(0., 1.-x*x)), hil = sqrt(max(0., 1.-vu*vu)); vec3 cob = vec3(.40,.135,.045)*(.030 + .16*cl*cil + .75*cl*pow(max(0., 1.-abs(x+.42)*1.5), 2.))*(.22+.78*hil) + vec3(1.,.70,.44)*pow(max(0., 1.-abs(x+.46)*3.4), 3.)*pow(hil, 6.)*(.05+.50*cl) + vec3(.55,.75,.95)*pow(max(0., 1.-abs(x-.80)*6.), 2.)*hil*.05*cl; cob += OROB*(.010+.17*e)*pow(hil, 2.)*cil*smoothstep(36., 22., dB); cob *= smoothstep(-.5, 5., dB);
    c = mix(c, cob, bob*.94); c += OROB*exp(-max(0., dB-36.)*.055)*(.014+.15*e)*step(36., dB)*(1.-x*x*.55);
    c += OROB*(smoothstep(1.2+aa, 1.2-aa, li)*1.10 + exp(-li*.26)*.11)*hecha;
    if(uFoco > -.5 && abs(ix-uFoco) < .5) c += OROB*.022*(1.-x*x);
    if(uApr >= 0.){ float yy = uTb.y + uTb.w*(.5+.5*sin(T*3.2 - ix*.55)); c += vec3(.6,.85,1.)*exp(-abs(p.y-yy)*.09)*.5; }
    col = mix(col, c, tub*smoothstep(aa, -aa, dT));
  }
  // burbujas: muchas cuando la bola se mueve rápido, dos o tres cuando está quieta
  if(abs(p.x-ct.x) < hw*1.25 && dh > .02) for(int i=0;i<9;i++){ float h = h21(vec2(ix*3.1+1.7, float(i)*7.3+2.1)), h2 = h21(vec2(float(i)*5.7+.9, ix+4.4)), rec = 70.+150.*h2, av = mod(T*(46.+70.*h) + h2*400., rec), fz = i < 2 ? max(uBu[k], .30) : uBu[k];
    vec2 cb = vec2(ct.x + (h-.5)*hw*1.25 + sin(T*2.6 + h*40.)*3.5, y - rb*.35 - av); float rr = 1.2+3.0*h2*h, d = length(p-cb), vis = fz*smoothstep(0., 14., av)*smoothstep(rec, rec*.55, av)*uBola;
    col += vec3(.62,.84,.96)*vis*(smoothstep(1.1, .0, abs(d-rr))*.40 + smoothstep(rr, 0., length(p-cb+rr*.35))*.35)*(.30+.80*cl); }
  // la bola
  vec2 w = p - vec2(ct.x, y); float l = length(w)/rb; if(dT < 0.) col *= 1.-.55*uBola*smoothstep(1.35, .7, length(w-vec2(0.,9.))/rb);
  if(l < 1.+aa/rb){ float z = sqrt(max(0., 1.-l*l)); vec3 nb = vec3(w.x/rb, -w.y/rb, z), rf = vec3(2.*z*nb.x, 2.*z*nb.y, 2.*z*z-1.); vec3 c = bajoAgua(rf, cl);
    float ca = ruido(vec2(p.x*.0030 + T*.012, p.y*.0036 - T*.009)).x*.5 + ruido(vec2(p.x*.0062 - T*.014, p.y*.0070)).y*.5; c += vec3(.42,.60,.68)*pow(max(0., nb.y*.8+.30), 1.6)*pow(max(0., 1.-abs(ca-.5)*8.), 3.)*(.03+.20*cl);   // la luz que baila sobre el acero
    c *= .80+.20*z; c += OROB*exp(-pow((rf.y + (uLinB-y)/rb*.42)*6., 2.))*smoothstep(1., .3, abs(rf.x))*.34*hecha;                                          // la línea reflejada
    c += tono*pow(max(0., -nb.y*sign(dif)), 1.6)*(.30+.9*e)*fu*uTub + OROB*pow(max(0., abs(nb.y)-.35), 2.)*e*.30*uTub + vec3(.50,.64,.74)*pow(l, 10.)*(.04+.13*cl);
    col = mix(col, c, smoothstep(1.+aa/rb, 1.-aa/rb, l)*uBola); }
  if(dT < 0.){ float cae = smoothstep(0., 26., -dT); col += vec3(.75,.92,1.)*((exp(-pow((x+.70)*9., 2.))*.075 + exp(-pow((x-.80)*16., 2.))*.040)*cae + smoothstep(2.4, 0., -dT)*.10*(.4+.6*smoothstep(.3, -.6, (p.y-ct.y)/hT.y)))*(.30+.80*cl)*tub; }
  return col; }
void main(){
  vec2 q = (gl_FragCoord.xy - .5*R)/R.y; q.y -= uHor; vec3 ro = vec3(0., uAlto, -uLejos), rd = vec3(q, 1.); vec3 col;
  vec2 ml = uLuna; float cl = claro(), px = 1.2/R.y*uLejos;
  // el corte de adelante (el vidrio)
  vec3 f = ro + rd*uLejos; float u = aU(f.x); vec4 d = dato(u); float h0 = alto(vec2(f.x, 0.), 1.);
  if(uAv > .01){ int ks = int(clamp(floor(u*7.), 0., 6.)); float xs = (fract(clamp(u, 0., .9999)*7.)-.5)*2.; h0 += uSpl[ks]*(.34*exp(-xs*xs*26.) - .16*exp(-pow((abs(xs)-.42)*5., 2.)))*cos(T*9.)*(1.-smoothstep(.75, 1., abs(xs))); }   // la salpicada de la bola al entrar
  float dh = h0 - f.y;
  if(q.y >= -.0005) col = cieloFino(q);
  else {
    float t = uLejos; if(f.y > 1.1) t = (uAlto-1.1)/-rd.y; float tf = (uAlto+1.15)/-rd.y; vec3 p = ro + rd*t; float paso = (min(tf, 90.)-t), pt = t, hit = 0.;
    if(paso > 0.){ for(int i=0;i<44;i++){ p = ro + rd*t; float s = p.y - alto(p.xz, 0.); if(s < .0015*t){ hit = 1.; break; } pt = t; t += max(s*.62, .012*t*.4); if(t > 90.) break; }
      if(hit > .5){ float a = pt, b = t; for(int i=0;i<5;i++){ float m = .5*(a+b); p = ro+rd*m; if(p.y < alto(p.xz, 0.)) b = m; else a = m; } t = b; p = ro + rd*t; } }
    if(t > 60. || hit < .5){ t = min(60., uAlto/max(1e-4, -rd.y)); p = ro + rd*t; }
    float e = .012 + t*.0032; vec2 xz = p.xz; float hc = alto(xz, 1.), hx = alto(xz+vec2(e,0.), 1.), hz = alto(xz+vec2(0.,e), 1.);
    vec2 gr = vec2(hx-hc, hz-hc)/e; float uu = aU(xz.x), uc = clamp(uu, 0., 1.), en = energia(uc);
    float brav = (mix(1., .40, uBal) + uBravo*1.5)*(.70 + .75*en), pie = t/R.y*sqrt(max(1., t/uAlto))*.75, perd; vec3 of = olasFinas(xz, pie, perd);
    gr += of.xy*brav; float lej = smoothstep(26., 62., t);
    vec3 n = normalize(mix(normalize(vec3(-gr.x, 1., -gr.y)), vec3(0.,1.,0.), lej)); float rug2 = .0010 + brav*brav*perd*1.3 + .006*lej;
    vec3 v = normalize(rd), r = reflect(v, n); r.y = abs(r.y); float nv = max(1e-3, dot(-v, n)), fr = min(.02 + .98*pow(1.-nv, 5.), .90)*mix(1., .78, lej);
    vec2 rq = r.xy/max(.12, r.z); vec3 ref = cielo(rq);
    // la luna en el agua: cada ola la refleja si justo mira para ahi (por eso el camino de luz es largo y angosto); lo que ya no se ve de las olas lo ensancha
    vec3 Lm = normalize(vec3(ml, 1.)), hv = normalize(Lm - v); float nh = max(dot(n, hv), 0.), t2 = (1.-nh*nh)/max(nh*nh, 1e-4), aL2 = uRadio*uRadio*.34, a2 = aL2 + rug2;
    float fh = .02 + .98*pow(1.-max(0., dot(-v, hv)), 5.); vec3 cLuna = vec3(1.,.95,.86)*cl;
    vec3 brillo = cLuna*fh*(exp(-t2/a2)*aL2/a2*3.0 + (exp(-t2/(a2*3.+.004))*.11 + exp(-t2/(a2*12.+.03))*.022)*(1.-.55*lej));
    float prob = clamp(exp(-t2/(a2 + .030))*.85, 0., .9)*step(t, 57.); if(prob > .004) brillo += cLuna*fh*chispas(xz, t, prob)*3.2*smoothstep(57., 18., t);   // hasta donde llega el trazado: mas alla el agua es un plano y los destellos se verian como rayas
    float alt = hc + of.z*brav; vec3 agua = vec3(.0022,.0054,.0098) + vec3(.009,.027,.040)*smoothstep(-.12, .55, alt)*cl;
    col = mix(agua, ref, fr);
    // el color de cada ola: rojo donde sobra, azul donde falta (la luz le sale de adentro: mas en la cara de la ola que mira para aca)
    vec4 dd = dato(uc); float fu = smoothstep(dd.w*.6, dd.w*1.5, abs(dd.x))*exp(-xz.y*.16)*step(0., uu)*step(uu, 1.)*uIntro;
    float cara = clamp(.62 + gr.y*2.6, .15, 1.9);
    vec3 tin = dd.x>0. ? vec3(.62,.020,.042) : vec3(.016,.105,.36);
    if(fu > .002) col += tin*fu*((.016 + .30*pow(1.-nv, 3.))*cara + (t < 50. ? chispas(xz + 31.7, t, .05 + .16*en)*.55*smoothstep(50., 8., t) : 0.))*(.55+1.1*en);
    if(uFoco > -.5 && abs(floor(uu*7.)-uFoco) < .5) col += vec3(.9,.65,.25)*.035*exp(-xz.y*.2)*(1.+8.*(.02 + .98*pow(1.-max(1e-3, -v.y), 5.)));
    if(uApr >= 0.){ float sb = fract(T*.28), ab = exp(-pow((uu - sb)*9., 2.)); col += vec3(.8,.92,1.)*ab*(.05+.55*mix(.02 + .98*pow(1.-max(1e-3, -v.y), 5.), fr, .3))*exp(-xz.y*.06); }
    float nieb = 1.-exp(-max(0., t-9.)*.040); col = mix(col, cielo(vec2(q.x, .004))*.95, clamp(nieb*1.04, 0., 1.)) + brillo*(1.-.62*nieb) + cLuna*exp(-pow((q.x-ml.x)/uRadio/1.3, 2.))*.016*nieb*nieb;
    // el hueco que falta hasta la línea
    if(f.y < 0. && dh < 0.){ float velo = .55 + .45*fbm(vec2(f.x*.30 + T*.004, f.y*.8 - T*.007));   // el agua que falta: un velo azul, mas lleno contra la linea
      col = col*.72 + (vec3(.020,.090,.30)*(.20 + .55*exp(f.y*4.))*velo + vec3(.05,.17,.46)*exp(dh*30.)*.22)*uIntro*smoothstep(0., .03, -dh); }
  }
  if(dh > 0.){ // adentro del agua, contra el vidrio
    float pr = dh; float rayos = pow(max(0., fbm(vec2(f.x*.10 + f.y*.05 + T*.004, .3 + T*.003)) + .12), 3.)*2.2;
    vec3 c = vec3(.0010,.0035,.0070) + vec3(.012,.036,.056)*exp(-pr*mix(1.7, .52, uAv))*(.18+.22*uAv+cl*rayos*2.8) + vec3(.05,.07,.085)*exp(-pr*9.)*cl;
    for(int k=0;k<2;k++){ float fk = float(k); vec2 g = vec2(f.x + sin(T*.11 + fk)*.05, f.y + T*(.010 + .006*fk))*(7. + 6.*fk) + 3.3*fk, id = floor(g); float h = h21(id + fk*5.);   // lo que flota en el agua
      vec2 o = (vec2(h21(id+1.7), h21(id+8.3))-.5)*.7; c += vec3(.75,.88,1.)*step(.74, h)*smoothstep(.10 + .10*h, 0., length(fract(g)-.5-o))*(.012 + .05*cl)*(.4 + .6*sin(T*(.5+h) + h*30.))*exp(-pr*.7); }
    float cau = rl(vec2(f.x*.21 + T*.013, pr*.10 - T*.010), 0.).x - rl(vec2(f.x*.19 - T*.011, pr*.12 + T*.008 + .5), 0.).y; c += vec3(.30,.50,.62)*pow(max(0., 1.-abs(cau)*7.), 3.)*exp(-pr*3.4)*(.02 + .10*cl);   // la luz que baila justo abajo de la superficie
    float e = energia(u); c += vec3(.55,.30,.06)*e*exp(-pow((fract(u*7.)-.5)*3.2, 2.))*exp(-pr*1.5)*.10*(1.-uAv*.8);
    if(f.y > 0.) c = mix(c, vec3(.46,.012,.028)*(.24+.85*e)*(.34 + .66*exp(-pr*2.6))*(.80 + rayos*1.6) + vec3(1.,.16,.12)*exp(-pr*20.)*.07, smoothstep(0., .02, f.y)*.90*uIntro);   // lo que sobra: agua roja, mas viva contra la superficie
    if(uFoco > -.5 && abs(floor(u*7.)-uFoco) < .5) c += vec3(.10,.065,.02)*exp(-pr*1.2);
    col = c; }
  float e = energia(u); vec3 tono = mix(vec3(.86,.94,1.), d.x>0. ? vec3(1.,.36,.36) : vec3(.50,.78,1.), smoothstep(d.w*.55, d.w*1.15, abs(d.x)));
  float g = max(.014, px); col += tono*exp(-pow(dh/g, 2.))*(.85+1.1*e) + tono*exp(-abs(dh)*13.)*.085;
  // la línea del estilo: nivel de agua quieta, con la marca de cada zona
  float hecho = smoothstep(0., .12, uIntro*1.12 - abs(u-.5)*2.); float gl = max(.0075, px*.75);
  col += vec3(1.,.70,.20)*exp(-pow(f.y/gl, 2.))*1.05*hecho + vec3(1.,.6,.15)*exp(-abs(f.y)*26.)*.05*hecho;
  float z = abs(fract(u*7.+.5)-.5)/7.*2.*W(); col += vec3(1.,.70,.20)*exp(-pow(z/gl, 2.))*smoothstep(.13, .12, abs(f.y))*.75*hecho;
  if(uAv > .01){ float hs = clamp(d.y, -8.5, 8.5)*K*(1.-.40*uAv); col += vec3(.75,.88,1.)*exp(-pow((f.y-hs)/(px*.8), 2.))*.30*uAv*step(.45, fract(gl_FragCoord.x/R.x*uEsc/9.))*step(.02, abs(d.x-d.y));   // cómo estaba antes de SHAPE
    col = mix(col, hondura(col, dh), smoothstep(0., .25, uAv));
    float uc = gl_FragCoord.x/R.x, fue = max(smoothstep(uCor.x, uCor.x-.002, uc)*step(.001, uCor.x), smoothstep(uCor.y, uCor.y+.002, uc)*step(uCor.y, .999)); col *= 1.-.80*fue*uAv*smoothstep(0., -.03, q.y); }   // la cortina: afuera no trabaja
  sale = vec4(max(col, 0.), 1.); }