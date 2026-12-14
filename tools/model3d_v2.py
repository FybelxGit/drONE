"""drONE as a real 3D model (OpenGL, physically based shading), rendered from the live plugin.

Per frame, drone_trailer (EXPORT3D=1) writes the panel artwork without knob bodies / keys / cables
(the decal) and a JSON with every knob, button and key. This module turns that into geometry:
  * the panel is a relief mesh: plates, scope housing, aluminium strip, wood cheeks, keybed,
    buttons are real raised / recessed surfaces (height field), each with its own material
  * knobs are modelled cylinders (knurled skirt, satin cap, spun aluminium insert, printed pointer)
  * keys are individual boxes that go down when played, cables are tubes, the scope has glass
It is lit by a spot lamp with a shadow map, a soft box for reflections and a dim fill.
"""
import os, json, math
import numpy as np, cv2, moderngl

# --------------------------------------------------------------------------- layout (editor px = mm)
# Relief of each module in its own design coordinates (x, y, w, h, height, material);
# materials: 0 crinkle panel, 1 brushed aluminium, 2 walnut, 3 cream paint, 4 screen, 5 button plastic,
#            6 felt keybed, 7 black plastic bar, 8 glass bezel (dark paint)
SEC = {
  ("synth", "SOURCE"):   [(6, 10, 287, 350, 3, 0)],
  ("synth", "SCOPE"):    [(0, 10, 324, 348, 16, 3), (14, 26, 296, 224, 11, 8), (24, 36, 276, 204, 8, 4)],
  ("synth", "TEXTURE"):  [(5, 10, 287, 350, 3, 0)],
  ("synth", "PAGES"):    [(0, 0, 920, 74, 6, 1), (10, 82, 900, 158, 2, 0)],
  ("synth", "KEYBOARD"): [(0, 0, 920, 17, 8, 2), (310, 1, 300, 13, 10, 1), (0, 17, 920, 111, -22, 6), (8, 20, 80, 106, -10, 7)],
  ("fx", "SCOPE"):       [(6, 10, 324, 348, 16, 3), (20, 26, 296, 224, 11, 8), (30, 36, 276, 204, 8, 4)],
  ("fx", "PROCESSOR"):   [(4, 10, 578, 350, 3, 0)],
  ("fx", "PAGES"):       [(0, 0, 920, 74, 6, 1), (10, 82, 900, 158, 2, 0)],
}
# cables between the scope inputs and the jacks (only drawn when every module is open)
CABLES = {"synth": [((282, 379), (352, 400)), ((678, 379), (608, 400))],
          "fx":    [((560, 381), (60, 400)), ((640, 381), (316, 400))]}

def layout(kind, scene):
    W, H = int(scene["w"]), int(scene["h"])
    R = []
    if kind in ("slite", "flite"):
        R.append((0, 0, W, H, 0, 7))
        R.append((0, 0, 18, H, 24, 2)); R.append((W - 18, 0, W, H, 24, 2))
        R.append((26, 10, W - 26, H - 10, 3, 0))
        return W, H, R
    R.append((0, 0, W, 40, 4, 7))                                  # top bar
    R.append((0, 40, 20, H - 22, 24, 2)); R.append((W - 20, 40, W, H - 22, 24, 2))   # walnut cheeks
    R.append((20, 40, W - 20, H - 22, -3, 0))                       # base panel (gaps between modules)
    for sct in scene.get("sections", []):
        sx = sct["w"] / max(1.0, sct["dw"]); sy = sct["h"] / max(1.0, sct["dh"])
        for x, y, w, h, hh, m in SEC.get((kind, sct["name"]), []):
            R.append((int(sct["x"] + x * sx), int(sct["y"] + y * sy), int(sct["x"] + (x + w) * sx), int(sct["y"] + (y + h) * sy), hh, m))
    for r in scene.get("rails", []):
        R.append((int(r["x"]), int(r["y"]), int(r["x"] + r["w"]), int(r["y"] + r["h"]), 6, 1))
    R.append((0, H - 22, W, H, 2, 7))                              # info bar
    return W, H, R

def prophet_key(x, y, w, h):
    """the cap of a Prophet push button inside a button's bounds (legend printed above it)"""
    y += 13; h -= 13
    kw = min(w, max(26.0, h * 1.25))
    return x + (w - kw) / 2 + 1, y, kw - 2, h - 1

# --------------------------------------------------------------------------- shaders
COMMON = """
uniform vec3 camPos;
uniform vec3 Lpos; uniform vec3 Ldir; uniform float Lcos0; uniform float Lcos1; uniform vec3 Lcol;
uniform mat4 Lvp; uniform sampler2D shadowMap;
uniform vec3 fillDir; uniform vec3 fillCol; uniform float ambient; uniform float envBox;
uniform float time; uniform float cloudAmt; uniform vec3 skyCol; uniform vec3 gndCol; uniform vec3 fogCol; uniform float fogDen;
const float PI = 3.14159265;
float hash(vec2 p){ return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float vnoise(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
  return mix(mix(hash(i),hash(i+vec2(1,0)),f.x), mix(hash(i+vec2(0,1)),hash(i+vec2(1,1)),f.x), f.y); }
float D_GGX(float nh, float a){ float a2=a*a; float d=nh*nh*(a2-1.0)+1.0; return a2/(PI*d*d); }
float G_S(float nv, float nl, float a){ float k=(a+1.0)*(a+1.0)/8.0; return nv/(nv*(1.0-k)+k) * nl/(nl*(1.0-k)+k); }
vec3 F_S(float vh, vec3 f0){ return f0 + (1.0-f0)*pow(1.0-vh, 5.0); }
float shadowAt(vec3 wp, vec3 n){
  vec4 lp = Lvp * vec4(wp + n * 1.2, 1.0); vec3 p = lp.xyz / lp.w * 0.5 + 0.5;
  if (p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0||p.z>1.0) return 1.0;
  float s=0.0; vec2 ts = 1.0/vec2(textureSize(shadowMap,0));
  for (int x=-1;x<=1;x++) for(int y=-1;y<=1;y++){ float d=texture(shadowMap, p.xy+vec2(x,y)*ts*2.0).r; s += (p.z-0.0015 > d) ? 0.0 : 1.0; }
  return s/9.0;
}
vec3 env(vec3 R, float rough){
  // open sky over a meadow: bright hazy sky above, green below
  vec3 sky = mix(fogCol * 1.05, skyCol, clamp(R.y * 1.6, 0.0, 1.0));
  vec3 e = R.y > 0.0 ? sky : mix(fogCol * 0.8, gndCol * 0.7, clamp(-R.y * 5.0, 0.0, 1.0));
  return e * envBox;
}
float clouds(vec3 wp){
  // slow cloud shadows drifting over the meadow and the plugins
  vec2 q = wp.xz / 4300.0 + vec2(time * 0.032, time * 0.011);
  float n = vnoise(q) * 0.6 + vnoise(q * 2.3 + 4.1) * 0.4;
  return 1.0 - cloudAmt * smoothstep(0.42, 0.72, n);
}
vec3 fogged(vec3 col, vec3 wp){
  float f = 1.0 - exp(-max(length(wp - camPos) - 3200.0, 0.0) * fogDen);
  return mix(col, fogCol, clamp(f, 0.0, 1.0));
}
vec3 shade(vec3 wp, vec3 N, vec3 albedo, float rough, float metal, float spec, vec3 emis){
  vec3 V = normalize(camPos - wp);
  float nv = max(dot(N,V), 1e-3);
  vec3 f0 = mix(vec3(0.04*spec/0.5), albedo, metal);
  vec3 dif = albedo * (1.0 - metal);
  float a = max(rough*rough, 0.002);
  vec3 col = vec3(0.0);
  // spot lamp
  vec3 L = Lpos - wp; float dist = length(L); L /= dist;
  float cone = smoothstep(Lcos1, Lcos0, dot(-L, Ldir));
  float nl = max(dot(N,L), 0.0);
  if (cone > 0.0 && nl > 0.0) {
    vec3 Hh = normalize(L+V); float nh=max(dot(N,Hh),0.0), vh=max(dot(V,Hh),0.0);
    vec3 F = F_S(vh, f0);
    vec3 specT = D_GGX(nh,a)*G_S(nv,nl,a)*F/(4.0*nv*nl+1e-4);
    vec3 kd = (1.0-F);
    col += (kd*dif/PI + specT) * Lcol * nl * cone * shadowAt(wp, N) * clouds(wp);
  }
  // fill
  float fl = max(dot(N, -fillDir), 0.0); col += dif * fillCol * fl;
  col += dif * mix(gndCol, skyCol, N.y * 0.5 + 0.5) * ambient;
  // reflections of the soft box
  vec3 R = reflect(-V, N);
  vec3 Fr = F_S(nv, f0);
  col += env(R, rough) * Fr * (1.0 - rough*0.6);
  return col + emis;
}
"""

VS_FIELD = """
#version 330
in vec2 uv;
uniform sampler2D heightTex; uniform mat4 model; uniform mat4 vp; uniform vec2 size;
out vec2 vuv; out vec3 wpos;
void main(){ float h = texture(heightTex, uv).r; vec4 w = model * vec4(uv.x*size.x, h, uv.y*size.y, 1.0);
  vuv = uv; wpos = w.xyz; gl_Position = vp * w; }
"""
FS_FIELD = "#version 330\n" + COMMON + """
in vec2 vuv; in vec3 wpos; out vec4 o;
uniform sampler2D albedoTex; uniform sampler2D heightTex; uniform sampler2D matTex; uniform mat3 nmat; uniform vec2 size;
void main(){
  vec2 ts = 1.0/vec2(textureSize(heightTex,0));
  float hl=texture(heightTex,vuv-vec2(ts.x,0)).r, hr=texture(heightTex,vuv+vec2(ts.x,0)).r;
  float hd=texture(heightTex,vuv-vec2(0,ts.y)).r, hu=texture(heightTex,vuv+vec2(0,ts.y)).r;
  float px = size.x*ts.x, pz = size.y*ts.y;
  vec3 albedo = pow(texture(albedoTex, vuv).rgb, vec3(2.2));
  int m = int(texture(matTex, vuv).r*255.0+0.5);
  // material table
  float rough=0.6, metal=0.0, spec=0.5, bump=0.0; vec3 emis=vec3(0.0);
  vec2 P = vuv*size;
  float micro=0.0; vec2 mg=vec2(0.0);
  if (m==0){ rough=0.62; bump=1.4; mg = vec2(vnoise(P*1.7)-vnoise(P*1.7+vec2(.6,0)), vnoise(P*1.7)-vnoise(P*1.7+vec2(0,.6)))*0.35; }       // crinkle powder coat
  else if (m==1){ rough=0.30; metal=1.0; bump=0.5; albedo = mix(albedo, vec3(0.62,0.62,0.60), 0.35);
                  mg = vec2(0.0, vnoise(vec2(P.x*0.02, P.y*6.0))-0.5)*0.5; }                                                   // brushed aluminium (lines along x)
  else if (m==2){ rough=0.28; spec=0.6; bump=0.6; }                                                                               // lacquered walnut
  else if (m==3){ rough=0.48; bump=0.8; }                                                                                         // cream paint
  else if (m==4){ rough=0.05; spec=0.8; emis = albedo*1.35 + vec3(0.004,0.006,0.005); albedo*=0.15; }                         // screen under glass
  else if (m==5){ rough=0.42; }
  else if (m==6){ rough=0.95; albedo*=0.6; }
  else if (m==7){ rough=0.45; }
  else if (m==8){ rough=0.35; }
  // printed LEDs / 7-segment glow
  vec3 a0 = texture(albedoTex, vuv).rgb;
  if (a0.r > 0.55 && a0.r > a0.g*2.2 && a0.r > a0.b*2.2 && m!=4) emis += pow(a0, vec3(2.2))*2.2;
  // relief from the artwork itself (fine texture of each surface)
  float l0 = dot(texture(albedoTex,vuv).rgb, vec3(0.33));
  float lx = dot(texture(albedoTex,vuv+vec2(ts.x*0.5,0)).rgb, vec3(0.33)) - l0;
  float ly = dot(texture(albedoTex,vuv+vec2(0,ts.y*0.5)).rgb, vec3(0.33)) - l0;
  vec3 n = normalize(vec3(-(hr-hl)/(2.0*px) - lx*bump - mg.x, 1.0, -(hu-hd)/(2.0*pz) - ly*bump - mg.y));
  vec3 N = normalize(nmat * n);
  o = vec4(fogged(shade(wpos, N, albedo, rough, metal, spec, emis), wpos), 1.0);
}
"""
VS_MESH = """
#version 330
in vec3 pos; in vec3 nrm; uniform mat4 model; uniform mat4 vp; uniform mat3 nmat;
out vec3 wpos; out vec3 wn; out vec3 lpos;
void main(){ vec4 w = model*vec4(pos,1.0); wpos=w.xyz; wn=normalize(nmat*nrm); lpos=pos; gl_Position = vp*w; }
"""
FS_MESH = "#version 330\n" + COMMON + """
in vec3 wpos; in vec3 wn; in vec3 lpos; out vec4 o;
uniform vec3 albedo; uniform float rough; uniform float metal; uniform int pattern; uniform float spec;
void main(){
  vec3 N = normalize(wn); vec3 a = pow(albedo, vec3(2.2)); float r = rough;
  if (pattern==1){ // spun aluminium: radial brushing -> highlight along circles
    float ang = atan(lpos.z, lpos.x); r = rough + 0.08*vnoise(vec2(length(lpos.xz)*40.0, 0.0));
    N = normalize(N + 0.10*vec3(-sin(ang),0.0,cos(ang))*(vnoise(vec2(ang*60.0,1.0))-0.5)); }
  if (pattern==2){ a *= 0.92 + 0.08*vnoise(lpos.xz*30.0); }
  o = vec4(fogged(shade(wpos, N, a, r, metal, spec, vec3(0.0)), wpos), 1.0);
}
"""
VS_DEPTH = """
#version 330
in vec3 pos; uniform mat4 model; uniform mat4 vp; void main(){ gl_Position = vp*model*vec4(pos,1.0); }
"""
VS_DEPTH_FIELD = """
#version 330
in vec2 uv; uniform sampler2D heightTex; uniform mat4 model; uniform mat4 vp; uniform vec2 size;
void main(){ float h=texture(heightTex,uv).r; gl_Position = vp*model*vec4(uv.x*size.x,h,uv.y*size.y,1.0); }
"""
FS_DEPTH = "#version 330\nvoid main(){}"
FS_LINDEPTH = "#version 330\nin vec3 wpos; out vec4 o; uniform vec3 camPos; void main(){ o = vec4(length(wpos-camPos)); }"
VS_LIN_MESH = """
#version 330
in vec3 pos; uniform mat4 model; uniform mat4 vp; out vec3 wpos; void main(){ vec4 w=model*vec4(pos,1.0); wpos=w.xyz; gl_Position=vp*w; }
"""
VS_LIN_FIELD = """
#version 330
in vec2 uv; uniform sampler2D heightTex; uniform mat4 model; uniform mat4 vp; uniform vec2 size; out vec3 wpos;
void main(){ float h=texture(heightTex,uv).r; vec4 w=model*vec4(uv.x*size.x,h,uv.y*size.y,1.0); wpos=w.xyz; gl_Position=vp*w; }
"""

# --------------------------------------------------------------------------- math
def perspective(fovy, aspect, n, f):
    t = 1 / math.tan(math.radians(fovy) / 2)
    return np.array([[t / aspect, 0, 0, 0], [0, t, 0, 0], [0, 0, (f + n) / (n - f), 2 * f * n / (n - f)], [0, 0, -1, 0]], np.float32)

def look_at(eye, tgt, up=(0, 1, 0), roll=0.0):
    eye = np.array(eye, np.float32); tgt = np.array(tgt, np.float32)
    f = tgt - eye; f /= np.linalg.norm(f)
    u = np.array(up, np.float32)
    s = np.cross(f, u); s /= np.linalg.norm(s); u = np.cross(s, f)
    if roll:
        c, sn = math.cos(math.radians(roll)), math.sin(math.radians(roll))
        s, u = s * c + u * sn, -s * sn + u * c
    M = np.eye(4, dtype=np.float32)
    M[0, :3] = s; M[1, :3] = u; M[2, :3] = -f
    M[:3, 3] = -M[:3, :3] @ eye
    return M

def translate(x, y, z):
    M = np.eye(4, dtype=np.float32); M[:3, 3] = (x, y, z); return M
def rot_y(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return np.array([[c, 0, s, 0], [0, 1, 0, 0], [-s, 0, c, 0], [0, 0, 0, 1]], np.float32)
def rot_x(deg):
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    return np.array([[1, 0, 0, 0], [0, c, -s, 0], [0, s, c, 0], [0, 0, 0, 1]], np.float32)
def scale(x, y, z):
    return np.diag([x, y, z, 1]).astype(np.float32)

def gl(m): return m.T.astype("f4").tobytes()
def nmat(m):
    n = np.linalg.inv(m[:3, :3]).T
    return n.T.astype("f4").tobytes()

# --------------------------------------------------------------------------- meshes
def mesh_arrays(tris_pos, tris_nrm):
    return np.hstack([np.array(tris_pos, np.float32).reshape(-1, 3), np.array(tris_nrm, np.float32).reshape(-1, 3)]).astype("f4")

def cylinder(n=64, r0=1.0, r1=1.0, y0=0.0, y1=1.0, ribs=0, rib_depth=0.0, cap=True, bottom=False):
    P, N = [], []
    def rad(a, r):
        if ribs: return r * (1 - rib_depth * (0.5 + 0.5 * math.cos(a * ribs)))
        return r
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        p = []
        for a, y, r in ((a0, y0, r0), (a1, y0, r0), (a1, y1, r1), (a0, y1, r1)):
            rr = rad(a, r); p.append((math.cos(a) * rr, y, math.sin(a) * rr))
        def nn(a):
            if ribs:
                da = 0.002; ra, rb = rad(a - da, 1), rad(a + da, 1)
                t = np.array([math.cos(a + da) * rb - math.cos(a - da) * ra, 0, math.sin(a + da) * rb - math.sin(a - da) * ra])
                nv = np.cross(t, [0, 1, 0]); nv /= np.linalg.norm(nv)
                if nv @ [math.cos(a), 0, math.sin(a)] < 0: nv = -nv
                return nv
            slope = (r0 - r1) / max(1e-6, (y1 - y0))
            v = np.array([math.cos(a), slope, math.sin(a)]); return v / np.linalg.norm(v)
        n0, n1 = nn(a0), nn(a1)
        P += [p[0], p[2], p[1], p[0], p[3], p[2]]; N += [n0, n1, n1, n0, n0, n1]
        if cap:
            P += [(0, y1, 0), (math.cos(a1) * r1, y1, math.sin(a1) * r1), (math.cos(a0) * r1, y1, math.sin(a0) * r1)]; N += [(0, 1, 0)] * 3
        if bottom:
            P += [(0, y0, 0), (math.cos(a0) * r0, y0, math.sin(a0) * r0), (math.cos(a1) * r0, y0, math.sin(a1) * r0)]; N += [(0, -1, 0)] * 3
    return mesh_arrays(P, N)

def box():
    P, N = [], []
    faces = [((0, 1, 0), [(0, 1, 0), (1, 1, 0), (1, 1, 1), (0, 1, 1)]), ((0, -1, 0), [(0, 0, 1), (1, 0, 1), (1, 0, 0), (0, 0, 0)]),
             ((0, 0, 1), [(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)][::-1]), ((0, 0, -1), [(0, 1, 0), (1, 1, 0), (1, 0, 0), (0, 0, 0)][::-1]),
             ((1, 0, 0), [(1, 0, 0), (1, 1, 0), (1, 1, 1), (1, 0, 1)][::-1]), ((-1, 0, 0), [(0, 0, 1), (0, 1, 1), (0, 1, 0), (0, 0, 0)][::-1])]
    for n, q in faces:
        P += [q[0], q[1], q[2], q[0], q[2], q[3]]; N += [n] * 6
    return mesh_arrays(P, N)

def rounded_box(bevel=0.08, n=4):
    """unit box with rounded top front edge (piano key)"""
    return box()

def tube(points, radius, sides=12):
    P, N = [], []
    pts = np.array(points, np.float32)
    frames = []
    for i in range(len(pts)):
        t = pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]; t /= np.linalg.norm(t)
        a = np.array([0, 1, 0], np.float32) if abs(t[1]) < 0.9 else np.array([1, 0, 0], np.float32)
        b1 = np.cross(t, a); b1 /= np.linalg.norm(b1); b2 = np.cross(t, b1)
        frames.append((b1, b2))
    for i in range(len(pts) - 1):
        for k in range(sides):
            a0, a1 = 2 * math.pi * k / sides, 2 * math.pi * (k + 1) / sides
            def v(j, a):
                b1, b2 = frames[j]; nn = b1 * math.cos(a) + b2 * math.sin(a); return pts[j] + nn * radius, nn
            (p00, n00), (p01, n01), (p10, n10), (p11, n11) = v(i, a0), v(i, a1), v(i + 1, a0), v(i + 1, a1)
            P += [p00, p10, p11, p00, p11, p01]; N += [n00, n10, n11, n00, n11, n01]
    return mesh_arrays(P, N)

# --------------------------------------------------------------------------- renderer
class Renderer:
    def __init__(self, W=1920, H=1080, samples=4):
        self.W, self.H = W, H
        self.ctx = moderngl.create_standalone_context(backend="egl")
        ctx = self.ctx
        ctx.enable(moderngl.DEPTH_TEST)
        self.p_field = ctx.program(vertex_shader=VS_FIELD, fragment_shader=FS_FIELD)
        self.p_mesh = ctx.program(vertex_shader=VS_MESH, fragment_shader=FS_MESH)
        self.p_dmesh = ctx.program(vertex_shader=VS_DEPTH, fragment_shader=FS_DEPTH)
        self.p_dfield = ctx.program(vertex_shader=VS_DEPTH_FIELD, fragment_shader=FS_DEPTH)
        self.p_lmesh = ctx.program(vertex_shader=VS_LIN_MESH, fragment_shader=FS_LINDEPTH)
        self.p_lfield = ctx.program(vertex_shader=VS_LIN_FIELD, fragment_shader=FS_LINDEPTH)
        self.msfbo = ctx.framebuffer(color_attachments=[ctx.renderbuffer((W, H), 4, samples=samples, dtype="f2")],
                                     depth_attachment=ctx.depth_renderbuffer((W, H), samples=samples))
        self.color = ctx.texture((W, H), 4, dtype="f2")
        self.fbo = ctx.framebuffer(color_attachments=[self.color])
        self.ltex = ctx.texture((W // 2, H // 2), 1, dtype="f4")
        self.lfbo = ctx.framebuffer(color_attachments=[self.ltex], depth_attachment=ctx.depth_renderbuffer((W // 2, H // 2)))
        self.SM = 2048
        self.smap = ctx.depth_texture((self.SM, self.SM)); self.smap.compare_func = ""; self.smap.repeat_x = False; self.smap.repeat_y = False
        self.sfbo = ctx.framebuffer(depth_attachment=self.smap)
        # static meshes
        self.meshes = {}
        def add(name, arr):
            vbo = ctx.buffer(arr.tobytes())
            self.meshes[name] = dict(
                main=ctx.vertex_array(self.p_mesh, [(vbo, "3f 3f", "pos", "nrm")]),
                depth=ctx.vertex_array(self.p_dmesh, [(vbo, "3f 12x", "pos")]),
                lin=ctx.vertex_array(self.p_lmesh, [(vbo, "3f 12x", "pos")]))
        # Prophet-5 knobs: a finely knurled skirt, a flat cap with a rounded edge, a printed pointer
        add("skirt", cylinder(120, 1.0, 0.97, 0.0, 0.62, ribs=60, rib_depth=0.035, cap=True))
        add("cap", cylinder(72, 0.80, 0.80, 0.62, 0.74, cap=False))
        add("capTop", cylinder(72, 0.80, 0.76, 0.74, 0.77, cap=True))
        add("dimple", cylinder(24, 0.08, 0.06, 0.77, 0.765, cap=True))
        add("box", box())
        add("floor", mesh_arrays([(-1, 0, -1), (1, 0, 1), (1, 0, -1), (-1, 0, -1), (-1, 0, 1), (1, 0, 1)], [(0, 1, 0)] * 6))
        self.inst = {}; self.current = {}
        self.extras = []   # extra boxes (model matrix, colour, roughness, metal): e.g. a greenhouse around the plugins
        import meadow
        self.meadow = meadow.Meadow(ctx, COMMON)

    def instrument(self, kind, scene):
        W0, H0 = int(scene["w"]), int(scene["h"])
        key = (kind, W0, H0)
        if key in self.inst: return self.inst[key]
        ctx = self.ctx
        EW, H, rects = layout(kind, scene)
        gw, gh = EW // 2, H // 2
        u = (np.arange(gw + 1) / gw).astype(np.float32); v = (np.arange(gh + 1) / gh).astype(np.float32)
        U, V = np.meshgrid(u, v)
        verts = np.stack([U, V], -1).reshape(-1, 2).astype("f4")
        idx = []
        I = np.arange((gw + 1) * (gh + 1)).reshape(gh + 1, gw + 1)
        a = I[:-1, :-1].ravel(); b = I[:-1, 1:].ravel(); c = I[1:, :-1].ravel(); d = I[1:, 1:].ravel()
        idx = np.stack([a, c, b, b, c, d], 1).ravel().astype("i4")
        vbo = ctx.buffer(verts.tobytes()); ibo = ctx.buffer(idx.tobytes())
        inst = dict(H=H, W=EW, rects=rects,
                    main=ctx.vertex_array(self.p_field, [(vbo, "2f", "uv")], ibo),
                    depth=ctx.vertex_array(self.p_dfield, [(vbo, "2f", "uv")], ibo),
                    lin=ctx.vertex_array(self.p_lfield, [(vbo, "2f", "uv")], ibo),
                    htex=ctx.texture((EW * 2, H * 2), 1, dtype="f4"),
                    mtex=ctx.texture((EW * 2, H * 2), 1, dtype="f1"),
                    atex=ctx.texture((EW * 2, H * 2), 3))
        for t in (inst["htex"], inst["mtex"], inst["atex"]):
            t.repeat_x = False; t.repeat_y = False
        inst["mtex"].filter = (moderngl.NEAREST, moderngl.NEAREST)
        inst["atex"].build_mipmaps(); inst["atex"].filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR); inst["atex"].anisotropy = 8.0
        inst["cables"] = []
        if kind in CABLES:
            for (x0, y0), (x1, y1) in CABLES[kind]:
                pts = []
                for i in range(25):
                    t = i / 24
                    x = x0 + (x1 - x0) * t; z = y0 + (y1 - y0) * t + 30 * math.sin(math.pi * t)
                    yy = 10 + 14 * math.sin(math.pi * t)
                    pts.append((x, yy, z))
                vb = ctx.buffer(tube(pts, 3.2).tobytes())
                inst["cables"].append(dict(main=ctx.vertex_array(self.p_mesh, [(vb, "3f 3f", "pos", "nrm")]),
                                           depth=ctx.vertex_array(self.p_dmesh, [(vb, "3f 12x", "pos")]),
                                           lin=ctx.vertex_array(self.p_lmesh, [(vb, "3f 12x", "pos")])))
        self.inst[key] = inst
        return inst

    def update(self, kind, img_bgr, scene):
        """upload the artwork and rebuild the relief for this frame"""
        inst = self.instrument(kind, scene)
        self.current[kind] = inst
        H, EW = inst["H"], inst["W"]
        gw, gh = EW * 2, H * 2
        img = cv2.resize(img_bgr, (gw, gh), interpolation=cv2.INTER_AREA) if img_bgr.shape[1] != gw else img_bgr
        inst["atex"].write(cv2.cvtColor(img, cv2.COLOR_BGR2RGB)[::-1].copy().tobytes() if False else cv2.cvtColor(img, cv2.COLOR_BGR2RGB).tobytes())
        inst["atex"].build_mipmaps()
        hm = np.zeros((gh, gw), np.float32) - 3; mm = np.zeros((gh, gw), np.uint8)
        for x0, y0, x1, y1, h, m in inst["rects"]:
            hm[y0 * 2:y1 * 2, x0 * 2:x1 * 2] = h; mm[y0 * 2:y1 * 2, x0 * 2:x1 * 2] = m
        for b in scene.get("buttons", []):
            bx, by, bw, bh = b["x"], b["y"], b["w"], b["h"]
            if b.get("toggle") or b["style"] in ("prophet", "scope"): bx, by, bw, bh = prophet_key(bx, by, bw, bh)
            x0, y0 = int(bx * 2), int(by * 2); x1, y1 = int((bx + bw) * 2), int((by + bh) * 2)
            base = hm[max(0, y0):y1, max(0, x0):x1]
            if base.size == 0: continue
            raise_ = 3.0 if b["down"] else 5.5
            if b["style"] in ("flat",): raise_ = 2.0
            hm[y0:y1, x0:x1] = np.median(base) + raise_; mm[y0:y1, x0:x1] = 5
        hm = cv2.GaussianBlur(hm, (0, 0), 0.9)
        hm[:3, :] = -60; hm[-3:, :] = -60; hm[:, :3] = -60; hm[:, -3:] = -60     # chassis walls
        inst["hmap"] = hm
        inst["htex"].write(hm.tobytes()); inst["mtex"].write(mm.tobytes())
        inst["scene"] = scene

    def draw(self, cam, light, placements, floor=True, floor_albedo=0.22, mode="main"):
        """placements: list of (kind, model_matrix)"""
        ctx = self.ctx
        progs = []
        def set_common(p):
            def put(k, v):
                if k in p: p[k].value = v
            put("camPos", tuple(cam["eye"]))
            put("Lpos", tuple(light["pos"])); put("Ldir", tuple(light["dir"]))
            if light.get("sun"): put("Lcos0", -0.999); put("Lcos1", -1.0)
            else: put("Lcos0", math.cos(math.radians(light["inner"]))); put("Lcos1", math.cos(math.radians(light["outer"])))
            put("Lcol", tuple(light["col"]))
            if "Lvp" in p: p["Lvp"].write(gl(light["vp"]))
            put("fillDir", tuple(light["fillDir"])); put("fillCol", tuple(light["fillCol"]))
            put("ambient", light["ambient"]); put("envBox", light["envBox"])
            for k, dv in (("time", 0.0), ("cloudAmt", 0.0), ("skyCol", (0.7, 0.75, 0.8)), ("gndCol", (0.08, 0.13, 0.04)),
                          ("fogCol", (0.8, 0.83, 0.82)), ("fogDen", 0.0)):
                put(k, light.get(k, dv))
            put("shadowMap", 3)
        vp = cam["vp"] if mode != "shadow" else light["vp"]
        for kind, M in placements:
            inst = self.current[kind]; H, EW = inst["H"], inst["W"]
            p = {"main": self.p_field, "shadow": self.p_dfield, "lin": self.p_lfield}[mode]
            if mode == "main": set_common(p)
            if mode == "lin": p["camPos"].value = tuple(cam["eye"])
            p["model"].write(gl(M)); p["vp"].write(gl(vp)); p["size"].value = (EW, H)
            inst["htex"].use(0); p["heightTex"].value = 0
            if mode == "main":
                inst["atex"].use(1); p["albedoTex"].value = 1
                inst["mtex"].use(2); p["matTex"].value = 2
                self.smap.use(3)
                p["nmat"].write(nmat(M))
            inst[mode if mode != "shadow" else "depth"].render()
            # knobs
            sc = inst["scene"]
            for k in sc.get("knobs", []):
                r = k["size"] * 0.5
                if r < 8: continue
                x, z = k["x"], k["y"]
                gy = float(inst["hmap"][int(min(H * 2 - 1, z * 2)), int(min(EW * 2 - 1, x * 2))])
                ang = k["angle"]
                chrome = k["kind"] == "scope"
                Mk = M @ translate(x, gy, z) @ rot_y(-math.degrees(ang)) @ scale(r, r * 0.62, r)
                if chrome:   # spun aluminium knob (VOLUME / drONE)
                    parts = [("skirt", (0.07, 0.07, 0.07), 0.35, 0.0, 0, 0.5), ("cap", (0.80, 0.80, 0.78), 0.24, 1.0, 1, 0.5),
                             ("capTop", (0.86, 0.86, 0.84), 0.20, 1.0, 1, 0.5), ("dimple", (0.3, 0.3, 0.3), 0.4, 1.0, 0, 0.5)]
                else:        # moulded black knob
                    parts = [("skirt", (0.045, 0.045, 0.045), 0.42, 0.0, 0, 0.5), ("cap", (0.06, 0.06, 0.058), 0.30, 0.0, 0, 0.5),
                             ("capTop", (0.065, 0.065, 0.063), 0.26, 0.0, 0, 0.5)]
                for name, col, ro, me, pat, sp in parts:
                    self._mesh(name, Mk, vp, mode, set_common, col, ro, me, pat, sp)
                # pointer: printed line from the centre to the edge of the cap
                Mp = Mk @ translate(-0.03, 0.771, -0.76) @ scale(0.06, 0.006, 0.70)
                self._mesh("box", Mp, vp, mode, set_common, (0.04, 0.04, 0.04) if chrome else (0.93, 0.91, 0.86), 0.5, 0.0, 0, 0.5)
            # keys
            for key in sc.get("keys", []):
                black = key["black"]
                x0, z0, w, l = key["x"], key["y"], key["w"], key["h"]
                base = -22.0
                if black:
                    hh, gap = 20.0, 0.0
                    Mkey = M @ translate(x0 + 0.5, base, z0 - 4) @ rot_x(3.0 if key["down"] else 0.0) @ scale(w - 1.0, hh, l + 4)
                    col, ro = (0.03, 0.03, 0.03), 0.22
                else:
                    hh = 16.0
                    Mkey = M @ translate(x0 + 0.6, base, z0 - 4) @ rot_x(2.2 if key["down"] else 0.0) @ scale(w - 1.2, hh, l + 4)
                    col, ro = (0.88, 0.86, 0.80), 0.18
                self._mesh("box", Mkey, vp, mode, set_common, col, ro, 0.0, 2 if not black else 0, 0.6)
            for cb in (inst["cables"] if sc.get("mask", 0) == 0 else []):
                if mode == "main":
                    pm = self.p_mesh; set_common(pm); pm["model"].write(gl(M)); pm["vp"].write(gl(vp)); pm["nmat"].write(nmat(M))
                    pm["albedo"].value = (0.03, 0.03, 0.03); pm["rough"].value = 0.55; pm["metal"].value = 0.0; pm["pattern"].value = 0; pm["spec"].value = 0.5
                    self.smap.use(3); cb["main"].render()
                elif mode == "shadow":
                    self.p_dmesh["model"].write(gl(M)); self.p_dmesh["vp"].write(gl(vp)); cb["depth"].render()
                else:
                    self.p_lmesh["model"].write(gl(M)); self.p_lmesh["vp"].write(gl(vp)); self.p_lmesh["camPos"].value = tuple(cam["eye"]); cb["lin"].render()
            # chassis underside block (so it casts a solid shadow and has a bottom)
            Mc = M @ translate(0, -60, 0) @ scale(EW, 2, H)
            self._mesh("box", Mc, vp, mode, set_common, (0.02, 0.02, 0.02), 0.6, 0.0, 0, 0.5)
        for Mx, colx, rox, mex in self.extras:
            self._mesh("box", Mx, vp, mode, set_common, colx, rox, mex, 2, 0.35)
        if floor and mode != "shadow" and getattr(self, "meadow", None) is not None:
            fps = []
            for kind, M in placements:
                inst = self.current[kind]
                cs = np.array([[0, 0, 0, 1], [inst["W"], 0, 0, 1], [inst["W"], 0, inst["H"], 1], [0, 0, inst["H"], 1]], np.float32)
                w = (M @ cs.T).T
                fps.append(w[:, [0, 2]])
            self.meadow.draw(mode, cam, set_common, fps, light.get("time", 0.0))
        elif floor:
            Mf = translate(0, -61, 0) @ scale(20000, 1, 20000)
            self._mesh("floor", Mf, vp, mode, set_common, (floor_albedo,) * 3, 0.85, 0.0, 0, 0.3)

    def _mesh(self, name, M, vp, mode, set_common, col, ro, me, pat, sp):
        m = self.meshes[name]
        if mode == "main":
            p = self.p_mesh; set_common(p)
            p["model"].write(gl(M)); p["vp"].write(gl(vp)); p["nmat"].write(nmat(M))
            p["albedo"].value = col; p["rough"].value = ro; p["metal"].value = me; p["pattern"].value = pat; p["spec"].value = sp
            self.smap.use(3)
            m["main"].render()
        elif mode == "shadow":
            self.p_dmesh["model"].write(gl(M)); self.p_dmesh["vp"].write(gl(vp)); m["depth"].render()
        else:
            self.p_lmesh["model"].write(gl(M)); self.p_lmesh["vp"].write(gl(vp)); self.p_lmesh["camPos"].value = tuple(cam_eye_holder[0]); m["lin"].render()

    def render(self, cam, light, placements, floor_albedo=0.22):
        ctx = self.ctx
        cam_eye_holder[0] = cam["eye"]
        # shadow pass
        self.sfbo.use(); self.sfbo.clear(depth=1.0); ctx.viewport = (0, 0, self.SM, self.SM)
        self.draw(cam, light, placements, floor=False, mode="shadow")
        # main pass
        fc = light.get("fogCol", (0.0, 0.0, 0.0))
        self.msfbo.use(); self.msfbo.clear(fc[0], fc[1], fc[2], 1.0, depth=1.0); ctx.viewport = (0, 0, self.W, self.H)
        self.draw(cam, light, placements, floor_albedo=floor_albedo, mode="main")
        ctx.copy_framebuffer(self.fbo, self.msfbo)
        img = np.frombuffer(self.color.read(), np.float16).reshape(self.H, self.W, 4)[::-1, :, :3].astype(np.float32)
        # distance pass (for depth of field)
        self.lfbo.use(); self.lfbo.clear(1e6, 0, 0, 0, depth=1.0); ctx.viewport = (0, 0, self.W // 2, self.H // 2)
        self.draw(cam, light, placements, floor=True, mode="lin")
        dist = np.frombuffer(self.ltex.read(), np.float32).reshape(self.H // 2, self.W // 2)[::-1]
        return img, dist

cam_eye_holder = [(0, 0, 0)]

def make_camera(target, az, el, dist, fov=32.0, roll=0.0, aspect=16 / 9):
    t = np.array(target, np.float32)
    a, e = math.radians(az), math.radians(el)
    eye = t + dist * np.array([math.sin(a) * math.cos(e), math.sin(e), math.cos(a) * math.cos(e)], np.float32)
    V = look_at(eye, t, roll=roll)
    P = perspective(fov, aspect, max(5.0, dist * 0.05), dist * 20 + 5000)
    return dict(eye=eye, vp=P @ V, dist=dist, target=t, view=V)

def make_light(pos, target, inner=14, outer=34, power=1.0, fillCol=(0.02, 0.02, 0.022), ambient=0.006, envBox=0.9):
    pos = np.array(pos, np.float32); target = np.array(target, np.float32)
    d = target - pos; dist = np.linalg.norm(d); d /= dist
    V = look_at(pos, target, up=(0, 0, -1) if abs(d[1]) > 0.95 else (0, 1, 0))
    P = perspective(outer * 2 + 6, 1.0, dist * 0.3, dist * 3.5)
    col = np.array([1.0, 0.97, 0.92]) * 3.2 * power
    return dict(pos=pos, dir=d, inner=inner, outer=outer, col=col, vp=P @ V,
                fillDir=(0.3, -0.5, -0.8), fillCol=fillCol, ambient=ambient, envBox=envBox)


def make_sun(target, az, el, cover, power=1.0, time=0.0, clouds=0.45, fog=0.00009):
    """the sun: a very distant lamp (no cone), shadow map fitted to a disc of radius `cover` around target"""
    t = np.array(target, np.float32)
    a, e = math.radians(az), math.radians(el)
    d = np.array([math.sin(a) * math.cos(e), math.sin(e), math.cos(a) * math.cos(e)], np.float32)
    dist = 30000.0
    pos = t + d * dist
    V = look_at(pos, t, up=(0, 1, 0) if abs(d[1]) < 0.95 else (0, 0, -1))
    fov = math.degrees(2 * math.atan(cover / dist))
    P = perspective(fov, 1.0, dist - 2500.0, dist + 2500.0)
    col = np.array([1.0, 0.95, 0.84]) * 3.4 * power
    return dict(pos=pos, dir=-d, inner=0, outer=0, col=col, vp=P @ V, sun=True,
                fillDir=(0.3, -0.5, -0.8), fillCol=(0.0, 0.0, 0.0), ambient=0.55, envBox=0.85,
                time=time, cloudAmt=clouds, skyCol=(0.62, 0.70, 0.80), gndCol=(0.09, 0.15, 0.04),
                fogCol=(0.80, 0.84, 0.84), fogDen=fog)
