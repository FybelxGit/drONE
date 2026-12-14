"""A windy meadow for model3d_v2: rolling grassy ground, instanced grass blades bending in travelling gusts,
small wild flowers. Plugins lie on it; their shadows fall on the grass (shadow map of the sun)."""
import math
import numpy as np, moderngl

GROUND = """
uniform vec4 flatRect;   // xmin zmin xmax zmax: flat ground under the plugins
float hash1(vec2 p){ return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float vn(vec2 p){ vec2 i=floor(p), f=fract(p); f=f*f*(3.0-2.0*f);
  return mix(mix(hash1(i),hash1(i+vec2(1,0)),f.x), mix(hash1(i+vec2(0,1)),hash1(i+vec2(1,1)),f.x), f.y); }
float flatW(vec2 p){ vec2 d = max(vec2(0.0), max(flatRect.xy - p, p - flatRect.zw)); return smoothstep(250.0, 2600.0, length(d)); }
float groundH(vec2 p){
  float w = flatW(p);
  float hills = vn(p / 2600.0) * 0.65 + vn(p / 1150.0 + 7.3) * 0.35;
  return -61.0 + w * (hills * 760.0 - 170.0) + (vn(p / 170.0) - 0.5) * 7.0;
}
float gustAt(vec2 p){ return vn(p / 950.0 + vec2(-time * 0.55, -time * 0.19)) * 0.75 + vn(p / 300.0 + vec2(-time * 1.3, 0.0)) * 0.25; }
"""

VS_GROUND = """
#version 330
in vec2 gp; uniform mat4 vp; uniform float time;
""" + GROUND + """
out vec3 wpos; out vec3 gn;
void main(){
  float h = groundH(gp);
  float e = 25.0;
  float hx = groundH(gp + vec2(e, 0.0)) - groundH(gp - vec2(e, 0.0));
  float hz = groundH(gp + vec2(0.0, e)) - groundH(gp - vec2(0.0, e));
  gn = normalize(vec3(-hx, 2.0 * e, -hz));
  wpos = vec3(gp.x, h, gp.y);
  gl_Position = vp * vec4(wpos, 1.0);
}
"""

def FS_GROUND(common):
    return "#version 330\n" + common + GROUND + """
in vec3 wpos; in vec3 gn; out vec4 o;
void main(){
  vec2 p = wpos.xz;
  // dense turf seen from above: greens at several scales, dry straw patches, tiny flower specks
  float n1 = vn(p / 40.0), n2 = vn(p / 9.0), n3 = vn(p / 420.0);
  vec3 g = mix(vec3(0.055, 0.12, 0.022), vec3(0.20, 0.36, 0.06), n1 * 0.6 + n2 * 0.4);
  g = mix(g, vec3(0.34, 0.38, 0.12), smoothstep(0.62, 0.9, n3) * 0.5);
  vec2 cell = floor(p / 7.0); float hf = hash1(cell);
  vec2 fp = fract(p / 7.0) - 0.5;
  if (hf > 0.985 && length(fp) < 0.22) g = hash1(cell + 3.1) > 0.5 ? vec3(0.85, 0.80, 0.25) : vec3(0.85, 0.85, 0.82);
  vec3 N = normalize(gn + vec3(n2 - 0.5, 0.0, n1 - 0.5) * 0.35);
  vec3 col = shade(wpos, N, g, 0.92, 0.0, 0.3, vec3(0.0));
  o = vec4(fogged(col, wpos), 1.0);
}
"""

VS_BLADE = """
#version 330
in vec2 bp;                     // blade vertex: x = side (-0.5..0.5), y = height fraction (0..1)
in vec4 ib;                     // instance: x, z, height, random
in vec2 ib2;                    // instance: width, facing angle
uniform mat4 vp; uniform vec3 camRight; uniform vec3 camUp; uniform int flower; uniform float time; uniform float fscale;
""" + GROUND + """
out vec3 wpos; out vec3 bn; out float hv; out float rnd; out vec2 fq;
vec3 bladePoint(float v, float side, out vec3 nrm){
  vec2 p = ib.xy; float h = ib.z; float r = ib.w; float w = ib2.x;
  vec2 dirB = vec2(cos(ib2.y), sin(ib2.y));
  float gust = gustAt(p);
  float bend = 0.15 + 1.05 * gust + 0.07 * sin(time * 4.3 + r * 40.0);
  vec2 wind = normalize(vec2(1.0, 0.35));
  vec2 lean = vec2(cos(r * 31.0), sin(r * 31.0)) * 0.28;
  vec2 off = (wind * bend + lean) * h * v * v * 0.55;
  float y = groundH(p) + h * v * (1.0 - 0.28 * bend * v);
  float ww = w * (1.0 - v * 0.88);
  nrm = normalize(vec3(-dirB.y, 0.35 + 0.6 * v, dirB.x));
  return vec3(p.x + dirB.x * side * ww + off.x, y, p.y + dirB.y * side * ww + off.y);
}
void main(){
  vec3 n;
  if (flower == 1) {
    vec3 c = bladePoint(1.0, 0.0, n);
    float s = (2.4 + 1.8 * fract(ib.w * 13.0)) * fscale;
    wpos = c + (camRight * bp.x + camUp * (bp.y - 0.5)) * s * 2.0;
    bn = vec3(0.0, 1.0, 0.0); hv = 1.0;
  } else {
    wpos = bladePoint(bp.y, bp.x, n); bn = n; hv = bp.y;
  }
  rnd = ib.w; fq = bp;
  gl_Position = vp * vec4(wpos, 1.0);
}
"""

def FS_BLADE(common):
    return "#version 330\n" + common + GROUND + """
in vec3 wpos; in vec3 bn; in float hv; in float rnd; in vec2 fq; out vec4 o;
uniform int flower; uniform int fpal;
void main(){
  vec3 V = normalize(camPos - wpos);
  vec3 L = normalize(Lpos - wpos);
  vec3 alb;
  if (flower == 1) {
    vec2 q = vec2(fq.x, fq.y - 0.5) * 2.0;
    float ang = atan(q.y, q.x), rr = length(q);
    float petal = 0.72 + 0.28 * cos(ang * 5.0 + rnd * 20.0);          // five petals
    if (rr > petal) discard;
    bool yellow = fract(rnd * 7.0) > 0.55;
    alb = rr < 0.3 ? vec3(0.95, 0.72, 0.12) : (yellow ? vec3(0.95, 0.83, 0.20) : vec3(0.93, 0.93, 0.89));
    if (fpal == 1) {        // agapanthus / hydrangea umbels: blue, lavender, white
      float c = fract(rnd * 7.0);
      alb = c < 0.5 ? vec3(0.16, 0.26, 0.78) : (c < 0.8 ? vec3(0.42, 0.40, 0.86) : vec3(0.86, 0.88, 0.96));
      if (rr < 0.25) alb = mix(alb, vec3(0.95), 0.5);
    }
  }
  else {
    vec3 base = vec3(0.025, 0.07, 0.012);
    vec3 tip = mix(vec3(0.20, 0.42, 0.06), vec3(0.40, 0.50, 0.14), fract(rnd * 17.0));
    if (fract(rnd * 29.0) < 0.08) tip = vec3(0.55, 0.52, 0.30);       // a few dry stalks
    alb = mix(base, tip, smoothstep(0.0, 0.85, hv));
  }
  vec3 N = bn; if (dot(N, V) < 0.0) N = -N;
  float sh = shadowAt(wpos, vec3(0.0, 1.0, 0.0)) * clouds(wpos);
  float dif = max(dot(N, L), 0.0) * 0.75 + 0.25;                          // wrapped: thin blades scatter light
  float trans = pow(max(dot(-V, L), 0.0), 3.0) * 0.6 * hv;                  // sun shining through the blades
  if (flower == 1) { dif = 0.55 + 0.25 * max(dot(vec3(0.0, 1.0, 0.0), L), 0.0); trans *= 0.15; }
  vec3 sky = mix(gndCol, skyCol, 0.75) * ambient;
  float ao = mix(0.28, 1.0, hv);
  vec3 col = alb * (Lcol * (dif / 3.14159 + trans) * sh + sky) * ao;
  vec3 Hh = normalize(L + V);
  col += Lcol * 0.025 * pow(max(dot(N, Hh), 0.0), 40.0) * sh * hv;        // waxy sheen
  o = vec4(fogged(col, wpos), 1.0);
}
"""

FS_LIN = "#version 330\nin vec3 wpos; out vec4 o; uniform vec3 camPos; void main(){ o = vec4(length(wpos-camPos)); }"


class Meadow:
    def __init__(self, ctx, common, grid=360, extent=46000.0, centre=(720.0, 450.0)):
        self.ctx = ctx
        self.p_ground = ctx.program(vertex_shader=VS_GROUND, fragment_shader=FS_GROUND(common))
        self.p_ground_lin = ctx.program(vertex_shader=VS_GROUND, fragment_shader=FS_LIN)
        self.p_blade = ctx.program(vertex_shader=VS_BLADE, fragment_shader=FS_BLADE(common))
        self.p_blade_lin = ctx.program(vertex_shader=VS_BLADE, fragment_shader=FS_LIN)
        # ground grid: finer near the centre
        t = np.linspace(-1, 1, grid + 1)
        t = np.sign(t) * np.abs(t) ** 1.8
        xs = centre[0] + t * extent / 2; zs = centre[1] + t * extent / 2
        X, Z = np.meshgrid(xs, zs)
        verts = np.stack([X, Z], -1).reshape(-1, 2).astype("f4")
        I = np.arange((grid + 1) ** 2).reshape(grid + 1, grid + 1)
        a = I[:-1, :-1].ravel(); b = I[:-1, 1:].ravel(); c = I[1:, :-1].ravel(); d = I[1:, 1:].ravel()
        idx = np.stack([a, c, b, b, c, d], 1).ravel().astype("i4")
        vb = ctx.buffer(verts.tobytes()); ib = ctx.buffer(idx.tobytes())
        self.ground = ctx.vertex_array(self.p_ground, [(vb, "2f", "gp")], ib)
        self.ground_lin = ctx.vertex_array(self.p_ground_lin, [(vb, "2f", "gp")], ib)
        # blade: 4 segments, a strip
        segs = 4
        bverts = []
        for i in range(segs):
            v0, v1 = i / segs, (i + 1) / segs
            bverts += [(-0.5, v0), (0.5, v0), (-0.5, v1), (0.5, v0), (0.5, v1), (-0.5, v1)]
        bverts += [(-0.5, 1.0), (0.5, 1.0), (0.0, 1.0)]   # degenerate cap (keeps the count simple)
        self.blade_vb = ctx.buffer(np.array(bverts, "f4").tobytes())
        self.quad_vb = ctx.buffer(np.array([(-0.5, 0), (0.5, 0), (-0.5, 1), (0.5, 0), (0.5, 1), (-0.5, 1)], "f4").tobytes())
        self.cache = {}

    def instances(self, footprints, spacing=10.5, margin=1700.0, seed=5):
        """footprints: list of 4x2 arrays (world xz corners of each plugin)"""
        key = tuple(np.round(np.concatenate(footprints).ravel(), 0))
        if key in self.cache: return self.cache[key]
        allp = np.concatenate(footprints)
        x0, z0 = allp.min(0) - margin; x1, z1 = allp.max(0) + margin
        rng = np.random.default_rng(seed)
        gx = np.arange(x0, x1, spacing); gz = np.arange(z0, z1, spacing)
        X, Z = np.meshgrid(gx, gz)
        X = (X + (rng.random(X.shape) - 0.5) * spacing * 1.3).ravel(); Z = (Z + (rng.random(Z.shape) - 0.5) * spacing * 1.3).ravel()
        # density falls off away from the plugins
        dx = np.maximum(0, np.maximum(allp[:, 0].min() - X, X - allp[:, 0].max()))
        dz = np.maximum(0, np.maximum(allp[:, 1].min() - Z, Z - allp[:, 1].max()))
        dd = np.sqrt(dx * dx + dz * dz)
        keep = rng.random(X.shape) < np.clip(1.15 - dd / margin, 0.25, 1.0)
        # nothing grows through the plugins (a little inset so blades lean against their sides)
        for fp in footprints:
            inside = np.ones(X.shape, bool)
            for i in range(4):
                ax, az = fp[i]; bx, bz = fp[(i + 1) % 4]
                inside &= ((bx - ax) * (Z - az) - (bz - az) * (X - ax)) * np.sign(self._area(fp)) > 8.0 * math.hypot(bx - ax, bz - az)
            keep &= ~inside
        X, Z = X[keep], Z[keep]
        n = len(X)
        r = rng.random(n)
        edge = np.clip(1.0 - (dd[keep] - margin * 0.6) / (margin * 0.4), 0.2, 1.0)
        H = (55 + 85 * rng.random(n) ** 1.6) * edge * (1.0 + getattr(self, 'lush', 0.0) * np.clip(dd[keep] / 1200.0, 0, 1))
        Wd = 3.2 + 2.6 * rng.random(n)
        A = rng.random(n) * math.pi * 2
        inst = np.stack([X, Z, H, r], 1).astype("f4")
        inst2 = np.stack([Wd, A], 1).astype("f4")
        ib = self.ctx.buffer(inst.tobytes()); ib2 = self.ctx.buffer(inst2.tobytes())
        fl = np.where(r < getattr(self, "flower_rate", 0.035))[0]
        finst, finst2 = inst[fl], inst2[fl]
        clusters = getattr(self, "clusters", [])
        if clusters:   # umbels of small florets on a stem, in bushes
            fi, fi2, st, st2 = [], [], [], []
            for cx, cz, nb in clusters:
                for b in range(nb):
                    ux, uz = cx + rng.normal(0, 70), cz + rng.normal(0, 70)
                    uh = rng.uniform(95, 175) * getattr(self, 'umbel_scale', 1.0)
                    st.append((ux, uz, uh - 10, rng.uniform(0.5, 1))); st2.append((2.4, rng.uniform(0, 6.28)))
                    m = int(rng.integers(40, 70) * getattr(self, 'umbel_scale', 1.0) ** 2)
                    v = rng.normal(0, 1, (m, 3)); v /= np.linalg.norm(v, axis=1, keepdims=True); v *= rng.uniform(8, 20) * getattr(self, 'umbel_scale', 1.0)
                    for k in range(m):
                        fi.append((ux + v[k, 0], uz + v[k, 2], uh + v[k, 1], rng.random())); fi2.append((1.0, 0.0))
            inst = np.concatenate([inst, np.array(st, "f4")]); inst2 = np.concatenate([inst2, np.array(st2, "f4")])
            finst = np.concatenate([finst, np.array(fi, "f4")]); finst2 = np.concatenate([finst2, np.array(fi2, "f4")])
            ib = self.ctx.buffer(inst.tobytes()); ib2 = self.ctx.buffer(inst2.tobytes()); n = len(inst)
        fl = np.arange(len(finst))
        fb = self.ctx.buffer(finst.astype("f4").tobytes()); fb2 = self.ctx.buffer(finst2.astype("f4").tobytes())
        mk = lambda prog, vb, a, b: self.ctx.vertex_array(prog, [(vb, "2f", "bp"), (a, "4f/i", "ib"), (b, "2f/i", "ib2")])
        entry = dict(n=n, nf=len(fl), flat=(x0 + margin * 0.6, z0 + margin * 0.6, x1 - margin * 0.6, z1 - margin * 0.6),
                     main=mk(self.p_blade, self.blade_vb, ib, ib2), lin=mk(self.p_blade_lin, self.blade_vb, ib, ib2),
                     fmain=mk(self.p_blade, self.quad_vb, fb, fb2), flin=mk(self.p_blade_lin, self.quad_vb, fb, fb2))
        if len(self.cache) > 6: self.cache.clear()
        self.cache[key] = entry
        return entry

    @staticmethod
    def _area(fp):
        return sum(fp[i][0] * fp[(i + 1) % 4][1] - fp[(i + 1) % 4][0] * fp[i][1] for i in range(4))

    def draw(self, mode, cam, set_common, footprints, time):
        allp = np.concatenate(footprints)
        flat = (allp[:, 0].min() - 120, allp[:, 1].min() - 120, allp[:, 0].max() + 120, allp[:, 1].max() + 120)
        ent = self.instances(footprints)
        V = cam["view"]
        right = tuple(float(v) for v in V[0, :3]); up = tuple(float(v) for v in V[1, :3])
        for prog in ((self.p_ground, self.p_blade) if mode == "main" else (self.p_ground_lin, self.p_blade_lin)):
            if mode == "main": set_common(prog)
            for k, v in (("vp", None), ("camPos", tuple(cam["eye"])), ("flatRect", flat), ("time", time), ("camRight", right), ("camUp", up), ("fscale", getattr(self, "fscale", 1.0))):
                if k in prog:
                    if k == "vp": prog[k].write(cam["vp"].T.astype("f4").tobytes())
                    else: prog[k].value = v
        if mode == "main":
            self.ground.render()
            self.p_blade["flower"].value = 0; ent["main"].render(instances=ent["n"])
            self.p_blade["flower"].value = 1
            if "fpal" in self.p_blade: self.p_blade["fpal"].value = getattr(self, "fpal", 0)
            if "fscale" in self.p_blade: self.p_blade["fscale"].value = getattr(self, "fscale", 1.0)
            ent["fmain"].render(instances=ent["nf"])
        else:
            self.ground_lin.render()
            if "flower" in self.p_blade_lin: self.p_blade_lin["flower"].value = 0
            ent["lin"].render(instances=ent["n"])
