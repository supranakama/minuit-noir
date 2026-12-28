// Moteur 3D "raymarching" autonome : aucun logiciel externe, aucune carte graphique.
// gcc -O3 -march=native -ffast-math -fopenmp moteur.c -o moteur -lm
// usage : moteur LARGEUR HAUTEUR FPS plans.txt [images,a,extraire] > video.rgb
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>

typedef struct { float x, y, z; } V;
#define I static inline __attribute__((always_inline))
I V v(float x, float y, float z) { V r = {x, y, z}; return r; }
I V add(V a, V b) { return v(a.x + b.x, a.y + b.y, a.z + b.z); }
I V sub(V a, V b) { return v(a.x - b.x, a.y - b.y, a.z - b.z); }
I V mul(V a, float s) { return v(a.x * s, a.y * s, a.z * s); }
I V had(V a, V b) { return v(a.x * b.x, a.y * b.y, a.z * b.z); }
I float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
I float len(V a) { return sqrtf(dot(a, a)); }
I V norm(V a) { return mul(a, 1.f / (len(a) + 1e-9f)); }
I V cross(V a, V b) { return v(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
I V mix(V a, V b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
I float mn(float a, float b) { return a < b ? a : b; }
I float mx(float a, float b) { return a > b ? a : b; }
I float cl(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
I float lerp(float a, float b, float t) { return a + (b - a) * t; }
I float smooth(float a, float b, float x) { x = cl((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
I float smin(float a, float b, float k) { float h = mx(k - fabsf(a - b), 0) / k; return mn(a, b) - h * h * k * .25f; }
I float hash3(int x, int y, int z) {
  uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u;
  h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 0xffffff) / 16777216.f;
}
static float noise(V p) {
  float fx = floorf(p.x), fy = floorf(p.y), fz = floorf(p.z);
  int X = fx, Y = fy, Z = fz; float x = p.x - fx, y = p.y - fy, z = p.z - fz;
  x = x * x * (3 - 2 * x); y = y * y * (3 - 2 * y); z = z * z * (3 - 2 * z);
#define H(a, b, c) hash3(X + a, Y + b, Z + c)
  return lerp(lerp(lerp(H(0,0,0), H(1,0,0), x), lerp(H(0,1,0), H(1,1,0), x), y),
              lerp(lerp(H(0,0,1), H(1,0,1), x), lerp(H(0,1,1), H(1,1,1), x), y), z);
#undef H
}
static float fbm(V p) { return .55f * noise(p) + .3f * noise(mul(p, 2.1f)) + .15f * noise(mul(p, 4.3f)); }
I float box(V p, float a, float b, float c) {
  float x = fabsf(p.x) - a, y = fabsf(p.y) - b, z = fabsf(p.z) - c;
  float X = mx(x, 0), Y = mx(y, 0), Z = mx(z, 0);
  return sqrtf(X * X + Y * Y + Z * Z) + mn(mx(x, mx(y, z)), 0);
}
I float boxr(V p, float a, float b, float c, float r) { return box(p, a - r, b - r, c - r) - r; }
I float caps(V p, V a, V b, float r1, float r2) {
  V pa = sub(p, a), ba = sub(b, a); float h = cl(dot(pa, ba) / (dot(ba, ba) + 1e-9f), 0, 1);
  return len(sub(pa, mul(ba, h))) - lerp(r1, r2, h);
}
I float cylY(V p, float r, float h) {
  float d = sqrtf(p.x * p.x + p.z * p.z) - r, e = fabsf(p.y) - h;
  return mn(mx(d, e), 0) + sqrtf(mx(d, 0) * mx(d, 0) + mx(e, 0) * mx(e, 0));
}
I float cylX(V p, float r, float h) { return cylY(v(p.y, p.x, p.z), r, h); }
I float cylZ(V p, float r, float h) { return cylY(v(p.x, p.z, p.y), r, h); }

enum { COULOIR, HOPITAL, HOTEL, CHAMBRE, FORET, ROUTE, CAVE, MAISON, BAIN, CIMETIERE, ASCENSEUR, OBJET, NSET };
enum { AVANCE, RECULE, TRAVEL, ORBITE, PLONGEE, CONTRE, GROS, SUIT, SUBJ, CHOCZ, MONSTRE, FIXE };
enum { DEBOUT, MARCHE, DOS, FUIT, ASSIS, COUCHE, PEUR, BRAS, PENCHE, APPROCHE };
enum { E_FLICK = 1, E_ECLAIR = 2, E_CHOC = 4, E_GLITCH = 8, E_VHS = 16, E_ROUGE = 32, E_NOIR = 64, E_TREMBLE = 128,
       E_PLUIE = 256, E_PORTE = 512, E_LAMPE = 1024, E_APPARAIT = 2048, E_FONDU = 4096, E_NEIGE = 8192 };

typedef struct { float h, r, sh, hd; V top, pants, skin, hair; int hairT, dress, eyes, mouth; } Type;
// cheveux : 0 court 1 long 2 chauve 3 rideau 4 capuche   yeux : 0 normal 1 blancs lumineux 2 noirs creux 3 rouges
// bouche : 0 normale 1 sourire géant 2 aucune 3 hurle
static const Type TY[] = {
  /*homme*/   {1.76, .058, .20, .125, {.10,.22,.42}, {.09,.09,.12}, {.80,.55,.42}, {.10,.06,.04}, 0, 0, 0, 0},
  /*femme*/   {1.66, .050, .17, .125, {.62,.13,.12}, {.10,.13,.24}, {.86,.62,.50}, {.20,.09,.04}, 1, 0, 0, 0},
  /*garcon*/  {1.22, .046, .13, .120, {.80,.52,.10}, {.12,.18,.32}, {.86,.62,.50}, {.32,.18,.07}, 0, 0, 0, 0},
  /*fille*/   {1.18, .042, .12, .120, {.75,.30,.42}, {.80,.75,.72}, {.88,.66,.54}, {.42,.22,.08}, 1, 1, 0, 0},
  /*vieux*/   {1.68, .055, .18, .125, {.30,.27,.20}, {.13,.11,.10}, {.76,.55,.44}, {.72,.72,.70}, 0, 0, 0, 0},
  /*vieille*/ {1.56, .052, .16, .125, {.28,.20,.33}, {.20,.15,.20}, {.78,.58,.48}, {.75,.75,.74}, 1, 1, 0, 0},
  /*ombre*/   {2.40, .040, .17, .120, {.006,.006,.008}, {.006,.006,.008}, {.008,.008,.01}, {.004,.004,.005}, 2, 0, 1, 2},
  /*dame*/    {1.80, .046, .16, .125, {.62,.63,.60}, {.6,.6,.58}, {.55,.60,.58}, {.012,.010,.012}, 3, 1, 2, 2},
  /*sourire*/ {2.12, .050, .20, .130, {.02,.02,.025}, {.02,.02,.025}, {.78,.76,.70}, {.01,.01,.01}, 0, 0, 2, 1},
  /*blafard*/ {1.20, .040, .12, .125, {.34,.36,.36}, {.22,.23,.25}, {.68,.72,.72}, {.03,.03,.03}, 0, 0, 2, 0},
  /*poupee*/  {.95, .040, .10, .150, {.52,.06,.08}, {.8,.78,.74}, {.92,.84,.78}, {.10,.04,.02}, 1, 1, 2, 1},
  /*capuche*/ {1.86, .060, .21, .120, {.05,.045,.045}, {.05,.05,.05}, {.02,.02,.02}, {.05,.045,.045}, 4, 1, 3, 2},
};
typedef struct {
  const Type *t; int type, pose, spot, on, refl; V pos, r, u, f, hr, hu, hf;
  V pelv, chest, neck, head, hip[2], kn[2], ft[2], so[2], el[2], ha[2]; float R, HR; V bc; float br;
} Actor;
typedef struct { V p, c; float fall; int shadow, spot, glow; V d; float ca, cb; } Light;
static struct {
  int set, cam, obj, seed, fx, n, na, flip; float t, u, dur, porte, fl;
  Actor a[4]; Light L[5]; int nl; V amb, fogc, sky; float fog, tmax, vfog; V carp, cart; float bulb;
} S;
static _Thread_local int REFL;

// ---------- personnages ----------
static void build(Actor *a, V pos, float yaw, float t) {
  const Type *T = a->t; float h = T->h, k = h / 1.75f;
  a->f = v(sinf(yaw), 0, cosf(yaw)); a->u = v(0, 1, 0);
  if (a->pose == COUCHE) { a->u = v(0, 0, 1); a->f = v(0, 1, 0); }
  a->r = cross(a->u, a->f); a->pos = pos; a->R = T->r; a->HR = T->hd * (h > 1.5f ? 1.12f : 1.18f);
  float br = sinf(t * 1.7f + a->type) * .006f, py = .50f * h, bend = 0, lean = 0;
  int walk = a->pose == MARCHE || a->pose == FUIT || a->pose == APPROCHE;
  float w = a->pose == FUIT ? 11 : (a->pose == APPROCHE ? 3.2f : 6.2f), ph = t * w;
  if (walk) { py += fabsf(sinf(ph)) * .025f * k - .02f; lean = a->pose == FUIT ? .16f : .04f; }
  if (a->pose == PEUR) { py -= .07f * h; lean = .06f; bend = .1f; }
  if (a->pose == ASSIS) py = .09f * h;
  if (a->type >= 6) lean += .03f;
#define W(X, Y, Z) add(a->pos, add(add(mul(a->r, X), mul(a->u, Y)), mul(a->f, Z)))
  a->pelv = W(0, py, 0); float cy = py + .235f * h + br, cz = lean * h * .5f;
  a->chest = W(0, cy, cz); float ny = cy + .10f * h, nz = cz + lean * .08f; a->neck = W(0, ny, nz);
  for (int s = 0; s < 2; s++) {
    float sg = s ? 1 : -1, p = ph + (s ? 3.14159f : 0), hw = .085f * h * (T->h > 2 ? .7f : 1);
    a->hip[s] = W(sg * hw, py, 0);
    if (a->pose == ASSIS) { a->kn[s] = W(sg * hw * 1.2f, py + .02f, .24f * h); a->ft[s] = W(sg * hw * 1.1f, py - .23f * h, .25f * h); }
    else if (walk) {
      float sw = sinf(p) * (a->pose == FUIT ? .24f : .15f) * h, lf = mx(cosf(p), 0) * .07f * h;
      a->kn[s] = W(sg * hw, .27f * h + lf * .6f, sw * .55f + .045f * h); a->ft[s] = W(sg * hw, .045f * h + lf, sw);
    } else { a->kn[s] = W(sg * hw * 1.1f, py * .54f, bend * h * .8f + .012f * h); a->ft[s] = W(sg * hw * 1.15f, .04f * h, 0); }
    float sy = cy + .055f * h, sx = T->sh * k * .82f; a->so[s] = W(sg * sx, sy, cz);
    float al = T->h > 2 && a->type != 8 ? 1.25f : 1;
    if (a->pose == PEUR) { a->el[s] = W(sg * (sx + .03f), sy - .15f * h, cz + .11f * h); a->ha[s] = W(sg * .08f * k, sy + .035f * h, cz + .15f * h); }
    else if (a->pose == BRAS || a->pose == APPROCHE) {
      float o = sinf(t * 2.3f + s * 2) * .02f;
      a->el[s] = W(sg * (sx + .06f), sy - .06f * h, cz + .15f * h * al); a->ha[s] = W(sg * (sx - .02f), sy + .01f * h + o, cz + .33f * h * al);
    } else if (a->pose == ASSIS) { a->el[s] = W(sg * (sx + .03f), sy - .16f * h, cz + .03f); a->ha[s] = W(sg * sx * .6f, py + .055f * h, cz + .17f * h); }
    else {
      float sw = walk ? -sinf(p) * (a->pose == FUIT ? .16f : .09f) * h : sinf(t * 1.1f + s) * .006f;
      a->el[s] = W(sg * (sx + .035f), sy - .17f * h * al, cz + sw * .4f - .01f); a->ha[s] = W(sg * (sx + .03f), sy - .33f * h * al, cz + sw + (a->pose == FUIT ? .1f : .03f) * h);
    }
  }
  float hy = ny + a->HR * .98f; a->head = W(0, hy, nz + a->HR * .12f);
  float tilt = a->pose == PENCHE ? .55f + .05f * sinf(t * 9) : (a->type >= 6 ? .10f * sinf(t * .9f) : .05f * sinf(t * .8f));
  float turn = a->type < 6 ? .22f * sinf(t * .7f + a->type) : 0; if (a->pose == PEUR) turn = .06f * sinf(t * 21);
  V f = norm(add(a->f, mul(a->r, turn))); V r = cross(a->u, f);
  a->hf = f; a->hr = norm(add(mul(r, cosf(tilt)), mul(a->u, sinf(tilt)))); a->hu = cross(a->hf, a->hr);
  a->bc = W(0, h * (a->pose == ASSIS ? .15f : .5f), .05f * h); a->br = h * (a->pose == ASSIS ? .46f : .60f);
}
// parties : 0 haut 1 jambes 2 tête 3 cheveux 4 chaussures 5 mains
static float actorSDF(const Actor *a, V p, int *M, int base) {
  float bd = len(sub(p, a->bc)) - a->br; if (bd > .25f) return bd;
  const Type *T = a->t; float k = T->h / 1.75f, R = a->R * (T->h > 1.5f ? 1 : .95f), r, d; int m = 0;
  r = caps(p, add(a->pelv, mul(a->u, .065f * T->h)), a->chest, R * (T->dress ? 1.7f : 1.95f), R * 2.35f);
  r = smin(r, caps(p, a->so[0], a->so[1], R * 1.15f, R * 1.15f), .07f * k);
  for (int s = 0; s < 2; s++) {
    float e = mn(caps(p, a->so[s], a->el[s], R * 1.05f, R * .9f), caps(p, a->el[s], a->ha[s], R * .92f, R * .8f));
    r = smin(r, e, .03f);
  }
  if (T->dress) {
    V q = sub(p, a->pelv); float y = dot(q, a->u), rx = len(sub(q, mul(a->u, y)));
    float top = .06f * T->h, bot = a->pose == ASSIS ? -.05f * T->h : -.40f * T->h;
    float rad = lerp(R * 1.7f, R * 3.6f, cl((top - y) / (top - bot), 0, 1));
    float ang = atan2f(dot(q, a->r), dot(q, a->f)); rad += .010f * sinf(ang * 9) * cl(-y * 3, 0, 1);
    d = mx((rx - rad) * .82f, mx(y - top, bot - y)); r = smin(r, d, .06f * k);
  }
  if (!T->dress) { d = caps(p, add(a->pelv, mul(a->r, -.035f * k)), add(a->pelv, mul(a->r, .035f * k)), R * 1.95f, R * 1.95f); if (d < r) { r = d; m = 1; } }
  for (int s = 0; s < 2; s++) {
    if (!T->dress || a->pose == ASSIS || bd < 0) {
      d = smin(caps(p, a->hip[s], a->kn[s], R * 1.55f, R * 1.1f), caps(p, a->kn[s], a->ft[s], R * 1.1f, R * .85f), .02f);
      if (T->dress) d += R * .35f;
      if (d < r) { r = d; m = 1; }
    }
    V f1 = add(a->ft[s], mul(a->f, .075f * k)); d = caps(p, sub(a->ft[s], mul(a->u, .005f)), f1, R * .95f, R * .85f); if (d < r) { r = d; m = 4; }
    V hd = norm(sub(a->ha[s], a->el[s])); float L = a->type == 6 ? .14f : .045f * k;
    d = caps(p, a->ha[s], add(a->ha[s], mul(hd, L)), R * .85f, a->type == 6 ? .008f : R * .7f); if (d < r) { r = d; m = 5; }
    if (a->type == 6) for (int g = -1; g < 2; g += 2) { d = caps(p, a->ha[s], add(a->ha[s], add(mul(hd, .16f), mul(a->r, g * .05f))), .018f, .005f); if (d < r) { r = d; m = 5; } }
  }
  d = caps(p, a->chest, a->head, R * .95f, R * .85f); if (d < r) { r = d; m = T->hairT == 4 ? 0 : 2; }
  V q = sub(p, a->head); q = v(dot(q, a->hr), dot(q, a->hu), dot(q, a->hf)); float h = a->HR;
  float e = len(v(q.x * 1.08f, q.y * .92f, q.z * 1.02f)) - h * .98f;
  e = smin(e, len(v(q.x, q.y + h * .52f, q.z - h * .16f)) - h * .55f, h * .35f);
  if (T->mouth != 2) e = smin(e, len(v(q.x, q.y + h * .12f, q.z - h * .98f)) - h * .10f, h * .10f);
  e = smin(e, len(v(fabsf(q.x) - h * .94f, q.y + h * .05f, q.z)) - h * .16f, h * .05f);
  if (e < r) { r = e; m = 2; }
  int H = T->hairT;
  if (H != 2) {
    float c = len(v(q.x, q.y - h * .10f, q.z + h * .12f)) - h * 1.13f;
    if (H == 0 || H == 1) {
      float cut = (q.z - h * lerp(-.12f, .42f, smooth(-.05f, .42f, q.y / h))) * .8f + (q.y < h * .42f ? 0 : -(q.y - h * .42f) * 1.6f);
      float low = -(q.y + h * (H ? .9f : .30f + .55f * cl(-q.z / h, 0, 1))); c = mx(c, mx(cut, low)); c += .012f * h * sinf(q.x * 60) * (H ? 1 : .5f);
      if (H == 1) { float l = box(v(q.x, q.y + h * .75f, q.z + h * .62f), h * .72f, h * 1.05f, h * .16f) - h * .18f; c = smin(c, l + .004f * sinf(q.x * 90), h * .3f); }
    } else if (H == 3) {
      float l = box(v(q.x, q.y + h * 1.0f, q.z - h * .02f), h * .72f, h * 1.55f, h * .80f) - h * .28f;
      c = smin(c, l, h * .3f) + .008f * sinf(q.x * 85) + .004f * sinf(q.x * 190);
      float slit = fabsf(q.x - h * .28f + .05f * h * sinf(q.y * 18)) - h * .17f; c = mx(c, -mx(slit, -q.z));
    } else { c = mx(len(v(q.x, q.y - h * .06f, q.z + h * .1f)) - h * 1.45f, -(len(v(q.x, q.y, q.z - h * .75f)) - h * 1.12f)); }
    if (c < r) { r = c; m = 3; }
  }
  *M = base + m; return r;
}

// ---------- décors ----------
#define U(e, mm) { float _d = (e); if (_d < r) { r = _d; m = mm; } }
enum { M_MUR = 1, M_SOL, M_PLAF, M_BOIS, M_PORTE, M_TAPIS, M_LAMPE, M_CADRE, M_DRAP, M_OREI, M_VITRE, M_TERRE, M_ARBRE, M_BITUME,
       M_CARO, M_VERRE, M_PNEU, M_PHARE, M_METAL, M_PIERRE, M_TOIT, M_BLANC, M_MIROIR, M_NOIR, M_ECRAN, M_BOUGIE, M_FLAMME, M_TELE, M_LAITON, M_PHOTO, M_ROUGE, M_FEU };
I float porteSDF(V p, float w, float h, float ang) { // charnière en x=0
  float c = cosf(ang), s = sinf(ang); V q = v(c * p.x - s * p.z, p.y, s * p.x + c * p.z);
  float d = boxr(v(q.x - w * .5f, q.y - h * .5f, q.z), w * .5f, h * .5f, .03f, .008f);
  float pan = box(v(q.x - w * .5f, fabsf(q.y - h * .5f) - h * .24f, fabsf(q.z) - .035f), w * .32f, h * .17f, .012f); return mx(d, -pan);
}
static float trees(V p, int *m, float clear) {
  float r = 1e9; const float C = 2.7f; float gx = floorf(p.x / C - .5f), gz = floorf(p.z / C - .5f);
  for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) {
    int X = gx + i, Z = gz + j; float a = hash3(X, 7, Z), b = hash3(X, 19, Z), c = hash3(X, 31, Z);
    float cx = (X + .5f + (a - .5f) * .55f) * C, cz = (Z + .5f + (b - .5f) * .55f) * C;
    if (fabsf(cx) < clear) continue;
    V q = v(p.x - cx, p.y, p.z - cz); q.x += .14f * sinf(p.y * .38f + c * 6); q.z += .10f * sinf(p.y * .33f + a * 6);
    float dx = sqrtf(q.x * q.x + q.z * q.z); if (dx > 1.3f) { r = mn(r, dx - 1.1f); continue; }
    float rad = .15f + .15f * c, d = dx - rad * mx(1 - .055f * p.y, .25f) - .12f * expf(-p.y * 3.5f); d += .012f * sinf(atan2f(q.z, q.x) * 7 + p.y * 2);
    for (int g = 0; g < 3; g++) {
      float hy = 1.7f + g * .9f + a * .7f, an = (b + g * .37f) * 6.28f;
      V A = v(0, hy, 0), B = v(cosf(an) * .85f, hy + .55f, sinf(an) * .85f); d = smin(d, caps(q, A, B, .055f, .012f), .06f);
    }
    r = mn(r, d);
  }
  r = mn(r, 1.2f); *m = M_ARBRE; return r * .8f;
}
static float solDehors(V p) { return p.y - .10f * noise(v(p.x * .9f, 0, p.z * .9f)) - .03f * noise(v(p.x * 4, 1, p.z * 4)) + .05f; }
static float voiture(V q, int *mm) {
  float b = box(v(q.x, q.y - .75f, q.z), 1.1f, .8f, 2.2f); if (b > .4f) { *mm = M_CARO; return b + .05f; }
  float r = 1e9; int m = 0; V s = v(fabsf(q.x), q.y, q.z);
  float body = boxr(v(q.x, q.y - .58f, q.z), .86f, .27f, 2.05f, .12f);
  float cab = boxr(v(q.x * (1 + .12f * mx(q.y - .8f, 0)), q.y - 1.05f, q.z - .15f + (q.y - 1.05f) * .0f), .74f, .36f, 1.05f, .16f);
  cab = mx(cab, (fabsf(q.z - .15f) - 1.18f + (q.y - .8f) * .75f) * .8f);
  float w = cylX(v(s.x - .78f, q.y - .32f, fabsf(q.z) - 1.28f), .39f, .2f); body = mx(body, -w);
  U(body, M_CARO) U(cab, (q.y > .86f && q.y < 1.3f) ? M_VERRE : M_CARO)
  U(cylX(v(s.x - .78f, q.y - .32f, fabsf(q.z) - 1.28f), .32f, .11f) - .01f, M_PNEU)
  U(cylZ(v(s.x - .58f, q.y - .64f, q.z + 2.03f), .12f, .05f), M_PHARE) U(boxr(v(s.x - .6f, q.y - .66f, q.z - 2.04f), .17f, .06f, .04f, .02f), M_ROUGE)
  *mm = m; return r;
}
static float setSDF(V p, int *M) {
  float r = 1e9; int m = 0;
  switch (S.set) {
  case COULOIR: case HOPITAL: case HOTEL: {
    float ax = fabsf(p.x); float hole = box(v(p.x, p.y - 1.05f, p.z - 10.0f), .5f, 1.06f, 1.1f);
    U(1.3f - ax, M_MUR) U(mx(9.f - p.z, -hole), M_MUR) if (p.z > 9 && hole < 0) { r = 1e9; U(-hole, M_NOIR) }
    U(p.z + 3.2f, M_MUR) U(p.y, M_SOL) U(2.7f - p.y, M_PLAF)
    float zc = p.z - 3.f * floorf(p.z / 3.f) - 1.5f;
    if (p.z < 8.6f) {
      float dx = ax - 1.3f; U(mx(boxr(v(dx, p.y - 1.05f, zc), .07f, 1.12f, .55f, .02f), -box(v(dx, p.y - 1.0f, zc), .2f, 1.03f, .45f)), M_BOIS)
      U(mx(box(v(dx, p.y - 1.02f, zc), .03f, 1.02f, .46f), -box(v(dx + .03f, fabsf(p.y - 1.05f) - .48f, zc), .015f, .34f, .3f)), M_PORTE)
      U(len(v(dx + .08f, p.y - 1.0f, zc - .34f)) - .035f, M_LAITON)
      float zf = p.z - 3.f * floorf(p.z / 3.f + .5f);
      if (S.set != HOPITAL) U(box(v(dx, p.y - 1.6f, zf), .03f, .26f, .2f), M_CADRE) else U(boxr(v(dx, p.y - .95f, zf), .06f, .05f, .8f, .02f), M_METAL)
      if (S.set == HOPITAL) U(boxr(v(p.x, p.y - 2.68f, zf), .14f, .04f, .7f, .01f), M_LAMPE) else U(len(v(p.x, (p.y - 2.62f) * 1.6f, zf)) - .16f, M_LAMPE)
    }
    U(box(v(ax - 1.3f, p.y - .07f, p.z), .025f, .07f, 12), M_BOIS)
    if (p.z > 7) { U(mx(boxr(v(p.x, p.y - 1.05f, p.z - 9.f), .6f, 1.16f, .07f, .02f), -box(v(p.x, p.y - 1.f, p.z - 9.f), .5f, 1.06f, .2f)), M_BOIS)
      U(porteSDF(v(p.x + .5f, p.y, p.z - 8.98f), 1.f, 2.1f, S.porte * 1.75f), M_PORTE) }
  } break;
  case CHAMBRE: {
    U(2.4f - fabsf(p.x), M_MUR) U(3.f - p.z, M_MUR) U(p.z + 2.7f, M_MUR) U(p.y, M_SOL) U(2.7f - p.y, M_PLAF)
    V b = v(p.x + .8f, p.y, p.z - 1.95f);
    if (box(v(b.x, b.y - .6f, b.z), 1, .7f, 1.2f) < .3f) {
      U(boxr(v(b.x, b.y - .27f, b.z), .8f, .10f, 1.06f, .02f), M_BOIS) U(boxr(v(b.x, b.y - .47f, b.z), .74f, .13f, 1.0f, .06f), M_OREI)
      float dr = boxr(v(b.x, b.y - .52f - .02f * sinf(b.x * 9 + b.z * 4) , b.z + .32f), .79f, .13f, .74f, .07f); U(dr * .9f, M_DRAP)
      U(boxr(v(b.x, b.y - .66f, b.z - .72f), .42f, .09f, .22f, .08f), M_OREI) U(boxr(v(b.x, b.y - .65f, b.z - 1.05f), .82f, .55f, .04f, .03f), M_BOIS)
      for (int i = 0; i < 1; i++) U(box(v(fabsf(b.x) - .74f, b.y - .1f, fabsf(b.z) - 1.f), .04f, .1f, .04f), M_BOIS)
    } else U(box(v(b.x, b.y - .6f, b.z), 1, .7f, 1.2f), M_BOIS)
    V w = v(p.x - 1.7f, p.y, p.z - 2.55f); float o = S.porte;
    U(mx(boxr(v(w.x, w.y - 1.12f, w.z), .66f, 1.12f, .45f, .02f), -box(v(w.x, w.y - 1.12f, w.z + .1f), .60f, 1.04f, .47f)), M_BOIS)
    U(porteSDF(v(w.x + .61f, w.y - .06f, w.z + .43f), .60f, 2.08f, o * 1.6f), M_PORTE)
    U(porteSDF(v(.61f - w.x, w.y - .06f, w.z + .43f), .60f, 2.08f, o * .5f), M_PORTE)
    V n = v(p.x - .42f, p.y, p.z - 2.7f); U(boxr(v(n.x, n.y - .27f, n.z), .22f, .27f, .22f, .02f), M_BOIS)
    U(cylY(v(n.x, n.y - .64f, n.z), .025f, .1f), M_LAITON) U(cylY(v(n.x, n.y - .82f, n.z), .15f - (n.y - .82f) * .3f, .11f) * .9f, M_LAMPE)
    U(mx(box(v(p.x + 2.4f, p.y - 1.5f, p.z - .4f), .06f, .62f, .5f), -box(v(p.x + 2.4f, p.y - 1.5f, p.z - .4f), .2f, .56f, .44f)), M_BOIS)
    U(box(v(p.x + 2.4f, p.y - 1.5f, p.z - .4f), .015f, .57f, .45f), M_VITRE)
    U(box(v(p.x - .2f, p.y - 2.f, p.z - 2.98f), .3f, .22f, .02f), M_CADRE)
  } break;
  case FORET: { U(solDehors(p) * .85f, M_TERRE) int k; float d = trees(p, &k, 1.5f); U(d, k) } break;
  case ROUTE: {
    U(p.y, fabsf(p.x) < 3.2f ? M_BITUME : M_TERRE) int k; float d;
    if (fabsf(p.x) > 2.5f) { d = trees(p, &k, 4.6f); U(d, k) } else U(mx(4.6f - fabsf(p.x) - 1.5f, .3f), M_ARBRE)
    d = voiture(v(p.x - 1.35f, p.y, p.z - 2.6f), &k); U(d, k)
    V l = v(p.x + 3.3f, p.y, p.z - 4.f); U(caps(l, v(0, 0, 0), v(0, 4.6f, 0), .07f, .045f), M_METAL) U(caps(l, v(0, 4.6f, 0), v(1.1f, 4.9f, 0), .045f, .03f), M_METAL) U(boxr(v(l.x - 1.2f, l.y - 4.87f, l.z), .24f, .05f, .1f, .03f), M_LAMPE)
  } break;
  case CAVE: {
    U(2.2f - fabsf(p.x), M_PIERRE) U(5.f - p.z, M_PIERRE) U(p.z + 2.9f, M_PIERRE) U(p.y, M_SOL) U(4.4f - p.y, M_BOIS)
    V s = v(p.x - .95f, p.y, p.z - .9f); if (s.z > -.5f) {
      float st = .28f, i = cl(floorf(s.z / st), 0, 10); for (int g = 0; g < 2; g++) { float k = cl(i + g, 0, 10); U(box(v(s.x, s.y - .105f * (k + 1) , s.z - (k * st + 1.6f)), .62f, .105f * (k + 1), 1.6f), M_BOIS) }
      U(caps(v(s.x + .62f, s.y, s.z), v(0, 1.1f, 0), v(0, 3.3f, 3.f), .03f, .03f), M_LAITON) }
    U(mx(boxr(v(p.x - .95f, p.y - 3.4f, p.z - 4.98f), .55f, 1.1f, .08f, .02f), -box(v(p.x - .95f, p.y - 3.35f, p.z - 5), .45f, 1.f, .3f)), M_BOIS) U(box(v(p.x - .95f, p.y - 3.35f, p.z - 5), .45f, 1.f, .02f), M_VITRE)
    V b = v(p.x + 1.6f, p.y, p.z - 3.6f); U(cylY(v(b.x, b.y - .5f, b.z), .36f + .07f * cosf((b.y - .5f) * 3), .5f) * .9f, M_PORTE) U(cylY(v(b.x - .75f, b.y - .4f, b.z - .5f), .3f, .4f), M_PORTE)
    V e = v(p.x + 2.05f, p.y, p.z + .2f); U(mn(box(v(e.x, fabsf(e.y - 1.1f) - .4f, e.z), .22f, .025f, .8f), box(v(e.x, e.y - .9f, fabsf(e.z) - .8f), .22f, .9f, .03f)), M_BOIS)
    U(boxr(v(e.x, e.y - .84f, e.z + .3f), .14f, .12f, .2f, .02f), M_CADRE) U(cylY(v(e.x, e.y - 1.65f, e.z - .2f), .09f, .13f), M_VERRE)
    V B = v(p.x + .3f - S.bulb, p.y, p.z - .9f); U(len(v(B.x, B.y - 2.45f, B.z)) - .07f, M_LAMPE) U(caps(v(p.x + .3f, p.y, p.z - .9f), v(0, 4.4f, 0), v(S.bulb, 2.5f, 0), .008f, .008f), M_NOIR)
  } break;
  case MAISON: {
    U(solDehors(p) * .85f, M_TERRE) V h = v(p.x, p.y, p.z - 9.f); float bb = box(v(h.x, h.y - 2.9f, h.z), 3.6f, 3.f, 3.8f);
    if (bb < .6f) {
      U(box(v(h.x, h.y - 1.8f, h.z), 3.f, 1.9f, 2.6f), M_MUR)
      float rf = (fabsf(h.x) * .75f + (h.y - 5.9f) * .66f); rf = mx(mx(rf, 3.55f - h.y), fabsf(h.z) - 2.95f); U(rf, M_TOIT)
      U(box(v(h.x - 1.7f, h.y - 5.2f, h.z), .25f, .9f, .25f), M_PIERRE)
      U(boxr(v(h.x, h.y - .15f, h.z + 3.1f), 1.3f, .15f, .6f, .02f), M_BOIS) U(cylY(v(fabsf(h.x) - 1.2f, h.y - 1.3f, h.z + 3.5f), .06f, 1.2f), M_BOIS) U(box(v(h.x, h.y - 2.55f, h.z + 3.1f), 1.4f, .07f, .65f), M_TOIT)
      U(mx(boxr(v(h.x, h.y - 1.35f, h.z + 2.6f), .56f, 1.1f, .06f, .01f), -box(v(h.x, h.y - 1.3f, h.z + 2.6f), .46f, 1.05f, .2f)), M_BOIS)
      U(porteSDF(v(h.x + .46f, h.y - .28f, h.z + 2.63f), .92f, 2.05f, S.porte * 1.5f), M_PORTE)
      V q = v(fabsf(h.x) - 1.95f, h.y, h.z + 2.6f); for (int i = 0; i < 2; i++) { float wy = h.y - (i ? 3.05f : 1.5f);
        U(mx(box(v(q.x, wy, q.z), .5f, .5f, .07f), -box(v(q.x, wy, q.z), .43f, .43f, .3f)), M_BOIS) U(box(v(q.x, wy, q.z), .44f, .44f, .02f), M_VITRE) }
      U(box(v(h.x, h.y - 4.55f, h.z + 2.55f), .32f, .32f, .4f), M_VITRE)
    } else U(bb, M_MUR)
    float ax = fabsf(p.x); V f = v(ax, p.y, p.z - 3.3f); if (ax > .7f) { float xc = f.x - .22f * roundf(f.x / .22f); U(box(v(xc, f.y - .5f, f.z), .035f, .5f, .02f), M_BLANC) U(box(v(ax - 6.9f, f.y - .7f, f.z), 6.f, .035f, .015f), M_BLANC) } else U(mx(box(v(ax - .8f, f.y - .5f, f.z), .1f, .5f, .02f), .05f), M_BLANC)
    if (ax > 2.8f) { int k; float d = trees(v(p.x, p.y, p.z), &k, 4.4f); U(d, k) } else U(4.4f - ax - 1.1f, M_ARBRE)
  } break;
  case BAIN: {
    U(1.6f - fabsf(p.x), M_MUR) U(1.8f - p.z, M_MUR) U(p.z + 2.1f, M_MUR) U(p.y, M_SOL) U(2.5f - p.y, M_PLAF)
    U(boxr(v(p.x, p.y - 1.62f, p.z - 1.79f), .62f, .56f, .03f, .01f), M_BOIS) U(box(v(p.x, p.y - 1.62f, p.z - 1.77f), .56f, .50f, .02f), M_MIROIR)
    U(mx(boxr(v(p.x, p.y - .84f, p.z - 1.52f), .42f, .1f, .27f, .05f), -(len(v(p.x * .75f, (p.y - 1.f) * 1.3f, p.z - 1.48f)) - .22f)), M_BLANC) U(cylY(v(p.x, p.y - .37f, p.z - 1.58f), .1f, .38f), M_BLANC)
    U(caps(p, v(0, .94f, 1.70f), v(0, 1.08f, 1.70f), .02f, .02f), M_METAL) U(caps(p, v(0, 1.08f, 1.70f), v(0, 1.05f, 1.56f), .02f, .017f), M_METAL)
    U(mx(boxr(v(p.x + 1.2f, p.y - .3f, p.z - .3f), .38f, .3f, .85f, .1f), -boxr(v(p.x + 1.2f, p.y - .42f, p.z - .3f), .31f, .3f, .77f, .1f)), M_BLANC)
    U(box(v(p.x + 1.2f - .28f - .03f * sinf(p.z * 22), p.y - 1.25f, p.z - .95f), .012f, .95f, .32f) * .7f, M_DRAP)
    U(boxr(v(p.x, p.y - 2.3f, p.z - 1.74f), .3f, .04f, .05f, .02f), M_LAMPE)
  } break;
  case CIMETIERE: {
    U(solDehors(p) * .85f, M_TERRE) const float C = 1.9f; float gx = floorf(p.x / C), gz = floorf(p.z / C); float hx = hash3(gx, 3, gz), hk = hash3(gx, 5, gz);
    V q = v(p.x - (gx + .5f) * C, p.y, p.z - (gz + .5f) * C); float cx = fabsf((gx + .5f) * C); q.x += (hx - .5f) * .5f; float tl = (hk - .5f) * .3f; q.x += q.y * tl;
    float edge = mn(C * .5f - fabsf(q.x), C * .5f - fabsf(q.z)); edge = mx(edge, 0) + .25f;
    if (cx > 1.2f) {
      float d; if (hk < .3f) d = mn(boxr(v(q.x, q.y - .55f, q.z), .075f, .62f, .06f, .015f), boxr(v(q.x, q.y - .8f, q.z), .28f, .075f, .06f, .015f));
      else { float hh = .5f + .3f * hx; d = mx(mn(box(v(q.x, q.y - hh * .5f, q.z), .27f, hh * .5f, .07f), cylZ(v(q.x, q.y - hh, q.z), .27f, .07f)), -1) - .015f; }
      U(d * .92f, M_PIERRE) U(boxr(v(q.x, q.y - .05f, q.z), .4f, .09f, .16f, .02f), M_PIERRE)
    }
    U(edge, M_PIERRE)
    if (p.z > 9 || fabsf(p.x) > 6) { int k; float d = trees(p, &k, p.z > 9 ? .5f : 6.6f); U(d, k) } else U(mx(mn(10.2f - p.z, 7.5f - fabsf(p.x)), .3f), M_ARBRE)
  } break;
  case ASCENSEUR: {
    float in = box(v(p.x, p.y - 1.2f, p.z), 1.05f, 1.2f, 1.15f), hall = box(v(p.x, p.y - 1.25f, p.z - 5.f), 1.3f, 1.25f, 3.8f), hole = box(v(p.x, p.y - 1.05f, p.z - 1.2f), .62f, 1.05f, .25f);
    float o = S.porte * .6f; U(-mn(in, mn(hall, hole)), p.z < 1.21f ? (p.y < .01f ? M_SOL : (p.y > 2.38f ? M_PLAF : M_METAL)) : (p.y < .01f ? M_SOL : M_MUR))
    U(box(v(fabsf(p.x) - .31f - o, p.y - 1.05f, p.z - 1.22f), .305f, 1.05f, .03f), M_METAL)
    if (p.z < 1.3f) { U(boxr(v(p.x - .86f, p.y - 1.2f, p.z - 1.13f), .11f, .32f, .02f, .01f), M_CARO) U(cylZ(v(p.x - .86f, p.y - 1.2f - .1f * cl(roundf((p.y - 1.2f) / .1f), -2, 2), p.z - 1.10f), .028f, .02f), M_PHARE) U(box(v(p.x, p.y - 2.22f, p.z - 1.14f), .16f, .07f, .02f), M_ROUGE)
      U(caps(v(fabsf(p.x), p.y, p.z), v(.98f, .95f, -1), v(.98f, .95f, 1), .025f, .025f), M_LAITON) U(box(v(p.x, p.y - 2.38f, p.z), .5f, .02f, .5f), M_LAMPE) }
  } break;
  case OBJET: {
    U(3.4f - p.z, M_MUR) U(p.y, M_SOL) U(boxr(v(p.x, p.y - .70f, p.z), .85f, .05f, .6f, .015f), M_BOIS) U(box(v(fabsf(p.x) - .75f, p.y - .33f, fabsf(p.z) - .5f), .04f, .33f, .04f), M_BOIS) U(4 - fabsf(p.x), M_MUR) U(3.5f - p.y, M_PLAF) U(p.z + 4, M_MUR)
    V q = v(p.x, p.y - .75f, p.z); float bb = box(v(q.x, q.y - .3f, q.z), .5f, .35f, .45f); if (bb > .2f) { U(bb, M_BOIS) break; }
    if (S.obj == 0) { float c = cosf(-.5f), s = sinf(-.5f); V k = v(q.x, q.y - .16f, q.z); k = v(k.x, c * k.y - s * k.z, s * k.y + c * k.z); U(boxr(k, .105f, .2f, .014f, .012f), M_NOIR) U(box(v(k.x, k.y, k.z + .012f), .094f, .185f, .004f), M_ECRAN) U(boxr(v(q.x, q.y - .05f, q.z - .11f), .09f, .05f, .05f, .02f), M_LAITON) }
    else if (S.obj == 1) { V k = q; U(boxr(v(k.x, k.y - .24f, k.z), .36f, .23f, .22f, .04f), M_CARO) U(boxr(v(k.x + .05f, k.y - .25f, k.z + .2f), .25f, .175f, .03f, .025f), M_TELE) U(cylZ(v(k.x - .28f, fabsf(k.y - .25f) - .07f, k.z + .22f), .03f, .02f), M_LAITON) U(caps(v(fabsf(k.x), k.y, k.z), v(.02f, .46f, 0), v(.22f, .66f, 0), .007f, .004f), M_METAL) }
    else if (S.obj == 2) { U(cylY(v(q.x, q.y - .01f, q.z), .15f, .012f), M_LAITON) U(cylY(v(q.x, q.y - .11f, q.z), .05f + .006f * sinf(atan2f(q.z, q.x) * 5), .11f) * .9f, M_BOUGIE) float fl = .012f * sinf(S.t * 9); U(caps(q, v(0, .235f, 0), v(.0f, .25f, 0), .004f, .004f), M_NOIR) U(caps(q, v(0, .265f, 0), v(fl, .335f, 0), .02f, .003f), M_FLAMME) }
    else if (S.obj == 3) { float c = cosf(-.22f), s = sinf(-.22f); V k = v(q.x, q.y - .24f, q.z); k = v(k.x, c * k.y - s * k.z, s * k.y + c * k.z); U(mx(boxr(k, .21f, .25f, .025f, .01f), -box(v(k.x, k.y, k.z + .03f), .165f, .205f, .02f)), M_LAITON) U(box(v(k.x, k.y, k.z), .17f, .21f, .012f), M_PHOTO) }
    else { V k = v(q.x, q.y, q.z); U(boxr(v(k.x, k.y - .09f, k.z), .2f, .09f, .14f, .01f), M_PORTE) float a = -S.porte * 1.9f, c = cosf(a), s = sinf(a); V l = v(k.x, k.y - .185f, k.z - .14f); l = v(l.x, c * l.y - s * l.z, s * l.y + c * l.z); U(boxr(v(l.x, l.y - .02f, l.z + .14f), .2f, .025f, .14f, .01f), M_PORTE) U(cylZ(v(k.x, k.y - .1f, k.z + .14f), .025f, .012f), M_LAITON) }
  } break;
  }
  *M = m; return r;
}
static float map(V p, int *M) {
  float r = setSDF(p, M);
  for (int i = 0; i < S.na; i++) if (S.a[i].on && (!S.a[i].refl || REFL)) { int m; float d = actorSDF(&S.a[i], p, &m, 100 + i * 10); if (d < r) { r = d; *M = m; } }
  return r;
}
static float march(V o, V d, float t, int *M) {
  for (int i = 0; i < 130; i++) { float h = map(add(o, mul(d, t)), M); if (h < .0006f * t + .0006f) return t; t += h; if (t > S.tmax) break; }
  if (t < S.tmax) return t; *M = 0; return S.tmax;
}
static float shadow(V p, V d, float L) {
  float r = 1, t = .04f; int m; for (int i = 0; i < 22 && t < L; i++) { float h = map(add(p, mul(d, t)), &m); if (h < .002f) return 0; r = mn(r, 11 * h / t); t += cl(h, .035f, 1.1f); } return r;
}

// ---------- matières ----------
typedef struct { V c, e; float sp, gl; } Mat;
static float planche(V p, V *c) { // parquet
  float x = p.x / .16f, i = floorf(x), z = p.z / 1.3f + hash3(i, 1, 0) * 3, j = floorf(z); float g = noise(v(p.x * 60, i * 7 + j, p.z * 3.f)) * .35f + .8f + .25f * (hash3(i, 2, j) - .5f);
  float e = smooth(0, .05f, mn(x - i, 1 - (x - i))) * smooth(0, .006f, mn(z - j, 1 - z + j)); *c = mul(*c, g * (.35f + .65f * e)); return e;
}
static float carreau(float a, float b, float s) { a /= s; b /= s; a -= floorf(a); b -= floorf(b); return smooth(0, .035f, mn(mn(a, 1 - a), mn(b, 1 - b))); }
static Mat mat(int m, V p, V *n) {
  Mat R = {{.5, .5, .5}, {0, 0, 0}, .05, 12}; int st = S.set;
  if (m >= 100) {
    const Actor *a = &S.a[(m - 100) / 10]; const Type *T = a->t; int k = m % 10;
    if (k == 0) { R.c = T->top; R.c = mul(R.c, .85f + .3f * noise(mul(p, 26))); if (a->type == 7) R.c = mul(R.c, .45f + .7f * fbm(mul(p, 5))); return R; }
    if (k == 1) { R.c = mul(T->pants, .85f + .3f * noise(mul(p, 30))); return R; } if (k == 4) { R.c = T->h > 2 || a->type == 7 ? T->skin : v(.12f, .10f, .09f); R.sp = .2f; return R; }
    if (k == 5) { R.c = T->skin; return R; }
    if (k == 3) { R.c = T->hair; R.sp = .25f; R.gl = 24; return R; }
    V q = mul(sub(p, a->head), 1 / a->HR); q = v(dot(q, a->hr), dot(q, a->hu), dot(q, a->hf)); R.c = T->skin; R.sp = .12f;
    if (a->type >= 7) R.c = mul(R.c, .7f + .45f * noise(mul(q, 5)));
    if (q.z < .1f) return R;
    if (T->eyes == 0) R.c = add(R.c, mul(v(.14f, -.02f, -.02f), .6f * smooth(.24f, .02f, (fabsf(q.x) - .52f) * (fabsf(q.x) - .52f) + (q.y + .22f) * (q.y + .22f))));
    float bl = fmodf(S.t + a->type * .7f, 3.1f) < .12f && T->eyes == 0 ? .12f : 1, wide = a->pose == PEUR ? 1.28f : 1;
    float ex = (fabsf(q.x) - .37f) / (.185f * wide), ey = (q.y - .06f) / (.215f * bl * wide), e = ex * ex + ey * ey;
    if (T->eyes == 0) {
      float px = (q.x - (q.x > 0 ? .37f : -.37f) - .02f * sinf(S.t * .9f)) / .105f, py = (q.y - .05f) / .12f, z = px * px + py * py;
      if (e < 1) { R.c = v(.88f, .88f, .86f); if (z < 1) { R.c = z > .45f ? v(.16f, .10f, .05f) : v(.01f, .01f, .01f); float gx = px + .35f, gy = py - .4f; if (gx * gx + gy * gy < .07f) R.e = v(.8f, .8f, .8f); } R.sp = .6f; R.gl = 50; } else if (e < 1.35f) R.c = mul(R.c, .35f);
      float by = q.y - (.36f * wide + .05f * (a->pose == PEUR ? -fabsf(q.x) * 2 + .8f : fabsf(q.x))); if (fabsf(by) < .042f && fabsf(fabsf(q.x) - .38f) < .20f) R.c = T->hair;
      float my = q.y + .50f; if (a->pose == PEUR || a->pose == FUIT) { float mm = q.x * q.x / .036f + my * my / .03f; if (mm < 1) R.c = mm < .7f ? v(.05f, .01f, .01f) : v(.45f, .16f, .14f); } else if (fabsf(my - q.x * q.x * .5f) < .028f && fabsf(q.x) < .24f) R.c = v(.38f, .12f, .10f);
    } else if (T->eyes == 1) { float z = e * 1.9f; if (z < 1) R.e = mul(v(1.8f, 2.0f, 2.2f), 1 - z * .5f); }
    else if (T->eyes == 3) { float z = e * 2.6f; if (z < 1) R.e = mul(v(3.2f, .25f, .08f), 1 - z * .6f); }
    else { if (e < 1.35f) { R.c = mul(R.c, .02f); float z = e * 26; if (z < 1) R.e = v(1.6f, 1.6f, 1.5f); R.sp = 0; } else R.c = mul(R.c, .30f + .70f * smooth(1.3f, 3.6f, e)); }
    if (T->mouth == 1) { float w = 1 - q.x * q.x / .46f; if (w > 0) { float yc = q.y + .50f - .62f * q.x * q.x, hh = .185f * sqrtf(w); if (fabsf(yc) < hh) { float tx = q.x / .095f; tx -= floorf(tx); R.c = (tx < .1f || fabsf(yc) < .014f) ? v(.06f, .01f, .01f) : v(.80f, .74f, .58f); R.sp = .4f; } else if (fabsf(yc) < hh + .035f) R.c = v(.16f, .01f, .01f); } }
    return R;
  }
  switch (m) {
  case M_MUR:
    if (st == HOPITAL) { float c = carreau(fabsf(n->x) > .5f ? p.z : p.x, p.y, .2f); R.c = p.y < 1.4f ? v(.30f, .48f, .43f) : v(.62f, .66f, .60f); R.c = mul(R.c, .55f + .45f * c); R.sp = .35f; R.gl = 40; }
    else if (st == BAIN) { float c = carreau(fabsf(n->x) > .5f ? p.z : p.x, p.y, .16f); R.c = mul(v(.42f, .58f, .57f), .4f + .6f * c); R.sp = .45f; R.gl = 50; }
    else if (st == MAISON) { float y = p.y / .2f; y -= floorf(y); R.c = mul(v(.36f, .36f, .40f), (.45f + .55f * smooth(0, .18f, y)) * (.7f + .5f * fbm(mul(p, 3)))); }
    else { float a = (fabsf(n->x) > .5f ? p.z : p.x), s = a / .11f; s -= floorf(s); V A = v(.27f, .32f, .27f), B = v(.20f, .25f, .22f); if (st == HOTEL) { A = v(.44f, .13f, .10f); B = v(.33f, .08f, .07f); } if (st == CHAMBRE) { A = v(.27f, .29f, .42f); B = v(.21f, .23f, .35f); } if (st == ASCENSEUR) { A = B = v(.22f, .20f, .18f); } if (st == OBJET) { A = v(.22f, .17f, .17f); B = v(.17f, .13f, .14f); }
      R.c = s < .5f ? A : B; float dx = a / .22f, dy = p.y / .3f; dx -= floorf(dx) + .5f; dy -= floorf(dy) + .5f; if (dx * dx + dy * dy < .025f) R.c = mul(R.c, 1.35f); if (p.y < .95f && st != OBJET && st != ASCENSEUR) { R.c = mul(v(.24f, .13f, .07f), .8f + .4f * noise(v(a * 30, p.y * 2, 0))); float q = a / .5f; q -= floorf(q); if (q < .03f || p.y > .90f) R.c = mul(R.c, .5f); } }
    R.c = mul(R.c, .55f + .6f * fbm(v(p.x * 1.3f, p.y * .8f, p.z * 1.3f))); break;
  case M_SOL: if (st == HOPITAL || st == BAIN) { float a = floorf(p.x / .4f) + floorf(p.z / .4f); int k = ((int)a) & 1; R.c = mul(k ? v(.55f, .57f, .53f) : v(.16f, .22f, .21f), .5f + .5f * carreau(p.x, p.z, .4f)); R.sp = .55f; R.gl = 60; }
    else if (st == CAVE) { R.c = mul(v(.26f, .23f, .20f), .5f + .7f * fbm(mul(p, 4))); R.sp = .1f; } else if (st == ASCENSEUR) { R.c = mul(v(.12f, .11f, .11f), .7f + .5f * noise(mul(p, 40))); R.sp = .3f; }
    else { R.c = v(.34f, .19f, .10f); planche(p, &R.c); R.sp = .28f; R.gl = 30; if ((st == COULOIR || st == HOTEL) && fabsf(p.x) < .62f) { R.sp = 0; float q = fabsf(p.x), zz = p.z / .5f; zz -= floorf(zz) + .5f; R.c = q > .52f ? v(.50f, .36f, .14f) : (q * 1.6f + fabsf(zz) < .42f ? v(.30f, .07f, .06f) : v(.42f, .045f, .05f)); R.c = mul(R.c, .75f + .4f * noise(mul(p, 60))); }
      if (st == CHAMBRE) { float dx = (p.x - .9f) / 1.1f, dz = (p.z + .2f) / .9f, q = dx * dx + dz * dz; if (q < 1) { R.sp = 0; R.c = q > .82f ? v(.55f, .48f, .36f) : (q > .5f ? v(.36f, .09f, .11f) : v(.20f, .20f, .32f)); R.c = mul(R.c, .75f + .4f * noise(mul(p, 60))); } } } break;
  case M_PLAF: R.c = mul(v(.40f, .39f, .36f), .5f + .6f * fbm(mul(p, 1.7f))); break;
  case M_BOIS: R.c = mul(v(.27f, .15f, .08f), .6f + .6f * noise(v(p.x * 22, p.y * 5, p.z * 22))); R.sp = .15f; break;
  case M_PORTE: R.c = mul(st == HOPITAL ? v(.40f, .52f, .52f) : (st == HOTEL ? v(.30f, .16f, .07f) : v(.33f, .17f, .09f)), .65f + .5f * noise(v(p.x * 26, p.y * 2.5f, p.z * 26))); R.sp = .2f; break;
  case M_LAMPE: { V c = st == HOPITAL || st == BAIN || st == ASCENSEUR ? v(.9f, 1.05f, 1.0f) : v(1.3f, .85f, .45f); R.e = mul(c, 2.2f * S.fl); if (S.fx & E_ROUGE) R.e = mul(v(2, .2f, .1f), S.fl); R.c = v(.5f, .5f, .5f); } break;
  case M_CADRE: R.c = mul(v(.42f, .33f, .22f), .3f + .8f * fbm(mul(p, 9))); break;
  case M_DRAP: { float a = p.x / .24f, b = p.z / .24f; int k = ((int)(floorf(a) + floorf(b))) & 1; R.c = st == BAIN ? v(.60f, .62f, .58f) : (k ? v(.34f, .10f, .13f) : v(.46f, .17f, .18f)); R.c = mul(R.c, .7f + .4f * noise(mul(p, 9))); } break;
  case M_OREI: R.c = v(.62f, .61f, .58f); break;
  case M_VITRE: { float a, b; if (st == MAISON) { a = p.x; b = p.y; } else { a = p.z; b = p.y; } int bar; if (st == MAISON) { float x = fabsf(p.x) - 1.95f, y = p.y - (p.y > 2.2f ? 3.05f : 1.5f); if (p.y > 4.f) { x = p.x; y = p.y - 4.55f; } bar = fabsf(x) < .03f || fabsf(y) < .03f; int id = (p.x > 0) + 2 * (p.y > 2.2f); float on = p.y > 4 ? 1.5f * (S.t > S.dur * .4f) : (id == 1 ? 1.2f : (id == 2 ? .9f : .06f)); R.e = bar ? v(0, 0, 0) : mul(p.y > 4 ? v(1.3f, .16f, .08f) : v(1.3f, .72f, .28f), on * S.fl * (.7f + .5f * noise(mul(p, 3)))); }
      else if (st == CAVE) R.e = mul(v(1.2f, .75f, .4f), .8f); else { bar = fabsf(a - .4f) < .025f || fabsf(b - 1.5f) < .025f; R.e = bar ? v(0, 0, 0) : mul(v(.35f, .55f, .95f), .8f + .5f * noise(v(a * 2, b * 2, 3))); } R.c = v(.05f, .05f, .06f); R.sp = .6f; } break;
  case M_TERRE: R.c = mix(v(.14f, .12f, .08f), v(.13f, .18f, .09f), smooth(.35f, .65f, fbm(mul(p, 1.4f)))); R.c = mul(R.c, .55f + .8f * noise(mul(p, 17))); if ((st == FORET || st == MAISON) && fabsf(p.x + .3f * sinf(p.z * .6f)) < .7f) R.c = mix(R.c, v(.27f, .22f, .16f), .6f); n->x += (noise(mul(p, 14)) - .5f) * .5f; n->z += (noise(add(mul(p, 14), v(9, 0, 0))) - .5f) * .5f; *n = norm(*n); break;
  case M_ARBRE: R.c = mul(v(.20f, .16f, .13f), .4f + .9f * noise(v(p.x * 14, p.y * 2.5f, p.z * 14))); n->y += (noise(v(p.x * 9, p.y * 5, p.z * 9)) - .5f) * .5f; *n = norm(*n); break;
  case M_BITUME: { R.c = mul(v(.12f, .12f, .13f), .7f + .6f * noise(mul(p, 45))); R.sp = S.fx & E_PLUIE ? .9f : .25f; R.gl = 30; float z = p.z / 3; z -= floorf(z); if (fabsf(p.x) < .06f && z < .5f) R.c = v(.6f, .58f, .5f); if (fabsf(fabsf(p.x) - 2.95f) < .06f) R.c = v(.55f, .54f, .48f); } break;
  case M_CARO: R.c = st == ROUTE ? S.cart : v(.16f, .11f, .08f); R.sp = .8f; R.gl = 60; break;
  case M_VERRE: R.c = v(.03f, .035f, .04f); R.sp = 1.f; R.gl = 80; break;
  case M_PNEU: R.c = v(.03f, .03f, .03f); break;
  case M_PHARE: R.e = st == ASCENSEUR ? v(1.0f, .7f, .3f) : mul(v(2.6f, 2.3f, 1.7f), S.fl); break;
  case M_METAL: R.c = mul(v(.36f, .38f, .40f), .7f + .4f * noise(v(p.x * 3, p.y * 90, p.z * 3))); R.sp = .7f; R.gl = 22; break;
  case M_PIERRE: if (st == CAVE) { float a = (fabsf(n->x) > .5f ? p.z : p.x), y = p.y / .16f, j = floorf(y), x = a / .36f + .5f * (((int)j) & 1), i = floorf(x); float e = smooth(0, .09f, mn(y - j, 1 - y + j)) * smooth(0, .05f, mn(x - i, 1 - x + i)); R.c = mul(mix(v(.36f, .20f, .15f), v(.30f, .27f, .24f), hash3(i, 4, j)), (.35f + .65f * e) * (.55f + .6f * fbm(mul(p, 2)))); } else { R.c = mul(v(.38f, .39f, .38f), .4f + .8f * fbm(mul(p, 6))); R.c = mix(R.c, v(.14f, .20f, .10f), .5f * smooth(.5f, .8f, noise(mul(p, 3)))); } break;
  case M_TOIT: { float y = p.y / .16f; y -= floorf(y); R.c = mul(v(.15f, .12f, .14f), .5f + .7f * y); } break;
  case M_BLANC: R.c = st == MAISON ? mul(v(.55f, .55f, .54f), .5f + .7f * noise(mul(p, 11))) : v(.68f, .70f, .68f); R.sp = st == BAIN ? .7f : .05f; R.gl = 50; if (st == BAIN && p.y > .8f && fabsf(p.x) < .3f && (S.fx & E_ROUGE)) R.c = v(.30f, .01f, .01f); break;
  case M_NOIR: R.c = v(.008f, .008f, .01f); break;
  case M_ECRAN: { float x = p.x / .094f, y = (p.y - .91f) / .17f; V c = v(.10f, .22f, .42f); if (fabsf(x) < .8f && fabsf(y - .15f) < .20f) c = v(.75f, .82f, .92f); if (fabsf(x) < .55f && (fabsf(y - .22f) < .025f || (fabsf(y - .10f) < .025f && x < .2f))) c = v(.10f, .10f, .16f); float q = (x + .45f) * (x + .45f) + (y + .6f) * (y + .6f) * 3; if (q < .07f) c = v(.9f, .12f, .10f); q = (x - .45f) * (x - .45f) + (y + .6f) * (y + .6f) * 3; if (q < .07f) c = v(.12f, .8f, .25f); R.e = mul(c, .75f * (.85f + .15f * sinf(S.t * 14))); } break;
  case M_BOUGIE: R.c = v(.72f, .64f, .48f); R.e = mul(v(.9f, .42f, .12f), .5f * smooth(.85f, .98f, p.y)); break;
  case M_FLAMME: R.e = v(3.6f, 2.1f, .7f); break;
  case M_TELE: { int X = p.x * 150, Y = p.y * 150, F = S.t * 24; float g = hash3(X, Y, F); float sil = 0; if (S.u > .3f) { float x = (p.x + .05f) / .1f, y = (p.y - 1.f) / .1f; sil = (x * x + (y - .45f) * (y - .45f) < .22f || (fabsf(x) < .62f && y < .0f)) ? .85f * smooth(.3f, .6f, S.u) : 0; } R.e = mul(v(.75f, .9f, 1.05f), g * (1 - sil) * (.55f + .4f * sinf(p.y * 40 - S.t * 6))); } break;
  case M_LAITON: R.c = v(.50f, .36f, .14f); R.sp = .8f; R.gl = 30; break;
  case M_PHOTO: { float x = p.x / .165f, y = (p.y - 1.f) / .2f; R.c = v(.42f, .36f, .27f); for (int i = -1; i < 2; i++) { float dx = x - i * .5f, hh = i ? .1f : -.12f; if (dx * dx * 1.0f + (y - hh) * (y - hh) < .035f) R.c = v(.70f, .60f, .48f); else if (fabsf(dx) < .2f && y < hh - .15f) R.c = v(.12f, .10f, .09f); } if (S.fx & E_APPARAIT && S.u > .45f) { float dx = x - .26f; if (dx * dx + (y - .5f) * (y - .5f) < .03f) R.c = v(.005f, .005f, .005f); else if (fabsf(dx) < .1f && y < .4f && y > .15f) R.c = v(.01f, .01f, .01f); } R.c = mul(R.c, .7f + .5f * noise(mul(p, 40))); R.sp = .3f; } break;
  case M_ROUGE: R.e = v(1.9f, .10f, .05f); break;
  }
  return R;
}

// ---------- lumières ----------
static V nightsky(V d) { float y = cl(d.y, 0, 1); V c = mix(S.fogc, S.sky, smooth(0, .5f, y)); V m = norm(v(-.35f, .42f, .83f)); float k = dot(d, m); if (k > .9968f) return mul(v(1.25f, 1.28f, 1.2f), .75f + .35f * noise(mul(d, 40))); c = add(c, mul(v(.45f, .52f, .65f), .9f * powf(mx(k, 0), 90))); float cl2 = fbm(v(d.x * 5 + S.t * .03f, d.y * 9, d.z * 5)); return mul(c, .7f + .7f * cl2); }
static V shade(V o, V d, float t, int m) {
  V col = v(0, 0, 0);
  if (!m) { col = S.set == FORET || S.set == ROUTE || S.set == MAISON || S.set == CIMETIERE ? nightsky(d) : S.fogc; }
  else {
    V p = add(o, mul(d, t)); const float e = .0009f + .0004f * t; int q;
    V n = v(0, 0, 0); static const float K[4][3] = {{1, -1, -1}, {-1, -1, 1}, {-1, 1, -1}, {1, 1, 1}};
    for (int i = 0; i < 4; i++) { V k = v(K[i][0], K[i][1], K[i][2]); n = add(n, mul(k, map(add(p, mul(k, e)), &q))); } n = norm(n);
    V gn = n; Mat M = mat(m, p, &n); float ao = 0, w = 1; for (int i = 1; i < 4; i++) { float h = .07f * i; ao += w * (h - map(add(p, mul(gn, h)), &q)); w *= .6f; } ao = cl(1 - 2.6f * ao, .12f, 1);
    col = had(M.c, mul(S.amb, ao * (.65f + .35f * n.y)));
    for (int i = 0; i < S.nl; i++) {
      const Light *L = &S.L[i]; V l = sub(L->p, p); float D = len(l); l = mul(l, 1 / D); float nl = dot(n, l); float wrap = m >= 100 ? .15f : 0; nl = (nl + wrap) / (1 + wrap); if (nl <= 0) continue;
      float at = L->fall > 0 ? 1.f / (1 + D * D * L->fall) : 1; if (L->spot) { float c = -dot(l, L->d); at *= smooth(L->cb, L->ca, c); } if (at < .004f) continue;
      float s = L->shadow ? shadow(add(p, mul(gn, .012f)), l, mn(D - .38f, 14)) : ao; if (s <= 0) continue;
      V h = norm(sub(l, d)); float sp = M.sp * powf(mx(dot(n, h), 0), M.gl) * 1.3f; col = add(col, had(add(mul(M.c, nl), v(sp, sp, sp)), mul(L->c, at * s)));
    }
    if (m >= 100) { float f = powf(1 - fabsf(dot(n, d)), 3); int mo = S.a[(m - 100) / 10].type >= 6; col = add(col, mul(mo ? (S.a[(m - 100) / 10].type == 6 ? v(.10f, .14f, .20f) : v(.22f, .30f, .40f)) : v(.16f, .22f, .32f), f * .55f * ao)); }
    col = add(col, M.e);
  }
  float f = 1 - expf(-S.fog * t); if (S.vfog > 0 && t > 0) { V p = add(o, mul(d, mn(t, 14) * .75f)); float g = fbm(v(p.x * .45f + S.t * .12f, p.y * .8f, p.z * .45f)); f = 1 - (1 - f) * expf(-S.vfog * mn(t, 16) * smooth(.3f, .75f, g) * expf(-mx(p.y, 0) * .7f)); }
  col = mix(col, S.fogc, m ? f : f * .35f);
  for (int i = 0; i < S.nl; i++) if (S.L[i].glow) { const Light *L = &S.L[i]; V q = sub(o, L->p); float b = dot(q, d), h = sqrtf(mx(dot(q, q) - b * b, .02f)); float g = (atanf((b + t) / h) - atanf(b / h)) / h; col = add(col, mul(L->c, .012f * g * (S.vfog > 0 ? 1.8f : 1))); }
  return col;
}
static V tracer(V o, V d, float t0) {
  int m; REFL = 0; float t = march(o, d, t0, &m);
  if (m == M_MIROIR) { V p = add(o, mul(d, t)); V r = v(d.x, d.y, -d.z); REFL = 1; int k; float t2 = march(add(p, mul(r, .06f)), r, 0, &k); V c = shade(p, r, t2, k); REFL = 0; float s = fbm(v(p.x * 5, p.y * 5, 0)); return add(mul(had(c, v(.86f, .95f, .93f)), .75f + .35f * s), v(.006f, .01f, .01f)); }
  return shade(o, d, t, m);
}
static void lumiere(V p, V c, float fall, int sh, int glow) { Light *L = &S.L[S.nl++]; memset(L, 0, sizeof *L); L->p = p; L->c = c; L->fall = fall; L->shadow = sh; L->glow = glow; }

// ---------- mise en scène ----------
typedef struct { V H, A, B, C, E, seat, T; float lat, fov; int out; } Scene;
static const Scene SC[NSET] = {
  /*COULOIR*/ {{0,1.5,-2.7},{.1,0,1.7},{0,0,6.6},{0,0,9.9},{-.7,0,4.2},{.4,0,1.7},{0,1.3,6},.55,1.05,0},
  /*HOPITAL*/ {{0,1.5,-2.7},{.1,0,1.7},{0,0,6.6},{0,0,9.9},{-.7,0,4.2},{.4,0,1.7},{0,1.3,6},.55,1.05,0},
  /*HOTEL*/   {{0,1.5,-2.7},{.1,0,1.7},{0,0,6.6},{0,0,9.9},{-.7,0,4.2},{.4,0,1.7},{0,1.3,6},.55,1.05,0},
  /*CHAMBRE*/ {{.8,1.55,-2.4},{.65,0,.7},{-1.95,0,1.7},{1.7,0,2.62},{.95,0,1.7},{-.8,.64,1.02},{0,1.0,2.3},.7,.95,0},
  /*FORET*/   {{0,1.55,-4.4},{0,0,0},{.5,0,6.5},{-1.5,0,3.6},{1.6,0,2.4},{0,.3,0},{0,1.6,6},1.4,1.15,1},
  /*ROUTE*/   {{-.7,1.5,-5.2},{-.9,0,-.6},{-.7,0,8},{-2.2,0,3.6},{-.6,0,2.6},{-.9,.4,-.6},{.6,1.2,4},1.5,1.15,1},
  /*CAVE*/    {{-.3,1.6,-2.5},{-.45,0,.4},{-1.0,0,2.3},{.95,2.32,4.3},{-1.4,0,1.2},{-.5,.3,.7},{.4,1.7,3.6},.8,.95,0},
  /*MAISON*/  {{0,1.6,-6.2},{.2,0,-1.6},{-1.6,0,4.6},{0,.3,5.75},{1.9,0,4.4},{.2,.3,-1.6},{0,2.7,8},1.8,1.2,1},
  /*BAIN*/    {{.45,1.62,-1.75},{-.10,0,.75},{1.05,0,.9},{.5,0,-.55},{-.9,0,-.7},{0,.4,.4},{0,1.4,1.7},.45,.95,0},
  /*CIMETIERE*/{{0,1.5,-5},{0,0,-.6},{-.6,0,6},{1.0,0,2.3},{-1.1,0,2.2},{0,.3,-.6},{0,1.2,5},1.4,1.15,1},
  /*ASCENSEUR*/{{-.2,1.55,-1.05},{.35,0,.45},{0,0,6.4},{0,0,1.95},{-.55,0,.6},{.3,.3,.4},{0,1.2,3},.35,.78,0},
  /*OBJET*/   {{0,1.22,-1.25},{0,.76,0},{.35,0,1.6},{-.55,0,1.3},{0,0,2.4},{0,.5,1.4},{0,.97,0},.35,1.25,0},
};
static V CO, CR, CU, CF; static float FOV;
static float ease(float x) { x = cl(x, 0, 1); return x * x * (3 - 2 * x); }
static void frame_setup(int f) {
  const Scene *C = &SC[S.set]; float t = S.t = f / 24.f * 1.f, u = S.u; float s1 = hash3(S.seed, 1, 1) - .5f, s2 = hash3(S.seed, 2, 1) - .5f;
  // vacillement
  S.fl = 1; if (S.fx & E_FLICK) { float n = noise(v(t * 9, S.seed, 0)), k = noise(v(t * 23, 5, S.seed)); S.fl = n < .36f ? .06f : (k < .35f ? .45f : 1.08f); }
  if (S.fx & E_NOIR) { if (u > .45f) S.fl = 0; else if (u > .32f) S.fl *= noise(v(t * 30, 1, 1)) > .5f; }
  S.porte = S.fx & E_PORTE ? .04f + .96f * ease((u - .15f) / .7f) : 0; S.bulb = .35f * sinf(t * 1.5f);
  for (int i = 0; i < S.na; i++) if (S.a[i].spot == 2 && (S.set == COULOIR || S.set == HOPITAL || S.set == HOTEL || S.set == CHAMBRE || S.set == ASCENSEUR) && !(S.fx & E_PORTE)) S.porte = S.set == CHAMBRE ? .55f : .8f;
  // acteurs
  for (int i = 0; i < S.na; i++) {
    Actor *a = &S.a[i]; V p = a->spot == 0 ? C->A : a->spot == 1 ? C->B : a->spot == 2 ? C->C : C->E; float yaw = 3.14159f; a->on = 1; a->refl = S.set == BAIN && a->spot == 2;
    if (S.set == OBJET && a->spot == 0) p = C->B;
    if (a->spot == 2 && a->t->h > 2 && S.set <= HOTEL) p.z = 7.9f;            // trop grand pour l'encadrement
    if (a->spot == 2 && S.set == CHAMBRE && S.cam == CHOCZ) p = v(1.35f, 0, 1.7f); // sort de l'armoire
    V to = sub(C->H, p); yaw = atan2f(to.x, to.z) + (a->type < 6 ? .25f * (hash3(S.seed, i, 4) - .5f) : 0); if (S.set == BAIN) yaw = a->spot == 2 ? 0 : (a->spot == 0 && i == 0 ? 0 : yaw);
    if (S.set == FORET || S.set == ROUTE || S.set == CIMETIERE || S.set == MAISON) if (a->spot == 0) p.x += s1 * .5f;
    if (a->pose == DOS || a->pose == MARCHE) yaw = S.set == BAIN ? 0 : .12f * s2; if (a->pose == MARCHE) p.z += (S.set == BAIN || S.set == ASCENSEUR || S.set == CHAMBRE ? .12f : .75f) * t - .5f;
    if (a->pose == FUIT) { p.z -= mn(1.3f * t, C->out ? 2.8f : 2.2f) - (C->out ? 2.f : (S.set == CHAMBRE || S.set == BAIN || S.set == ASCENSEUR ? .3f : 2.f)); }
    if (a->pose == APPROCHE) { float L = len(to), k = mn(.55f * t * (C->out ? 1.3f : 1), L * .55f); p = add(p, mul(norm(v(to.x, 0, to.z)), k)); if (S.set == CAVE && a->spot == 2) p.y = mx(p.y - .75f * k * 1.f, 0); }
    if (a->pose == ASSIS) { p = C->seat; if (S.set == OBJET) p = v(.0f, .5f, 1.4f); } if (a->pose == COUCHE) p = S.set == CHAMBRE ? v(-.8f, .60f, 1.0f) : v(p.x, .12f, p.z - .3f);
    build(a, p, yaw, t + i * 1.3f); if (S.fx & E_APPARAIT && a->type >= 6 && u < .42f) a->on = 0;
    if (S.fx & E_NOIR && a->type >= 6 && u < .45f) a->on = 0;
  }
  // lumières
  S.nl = 0; S.vfog = 0; S.tmax = C->out ? 42 : 22; int R = S.fx & E_ROUGE; float fl = S.fl; V warm = R ? v(1.9f, .16f, .10f) : v(1.85f, 1.12f, .58f), moon = v(.34f, .50f, .82f); S.sky = v(.020f, .035f, .075f);
#define X(c, k) mul(c, k)
  switch (S.set) {
  case COULOIR: case HOTEL: S.amb = v(.10f, .125f, .18f); S.fogc = v(.010f, .014f, .022f); S.fog = .05f; lumiere(v(0, 2.4f, 0), X(warm, .9f * fl), .22f, 0, 1); lumiere(v(0, 2.42f, 3), X(warm, 1.5f * fl), .20f, 1, 1); lumiere(v(0, 2.4f, 6), X(warm, .8f * fl * (noise(v(t * 11, 3, 3)) > .3f)), .25f, 0, 1); lumiere(v(0, 1.8f, 8.3f), v(.12f, .22f, .42f), .3f, 0, 0); break;
  case HOPITAL: S.amb = v(.13f, .18f, .18f); S.fogc = v(.016f, .026f, .026f); S.fog = .045f; warm = R ? warm : v(1.05f, 1.45f, 1.32f); lumiere(v(0, 2.5f, 0), X(warm, .8f * fl), .22f, 0, 1); lumiere(v(0, 2.5f, 3), X(warm, 1.3f * fl), .2f, 1, 1); lumiere(v(0, 2.5f, 6), X(warm, .8f * fl * (noise(v(t * 13, 3, 3)) > .35f)), .25f, 0, 1); break;
  case CHAMBRE: S.amb = v(.10f, .13f, .20f); S.fogc = v(.012f, .016f, .028f); S.fog = .04f; lumiere(v(.42f, 1.15f, 2.35f), X(warm, 1.25f * fl), .5f, 1, 1); lumiere(v(-2.1f, 1.9f, -.2f), v(.55f, .85f, 1.5f), .16f, 1, 0); lumiere(v(.8f, 2.2f, -2.2f), X(R ? warm : v(.42f, .48f, .62f), .55f), .12f, 0, 0); break;
  case FORET: S.amb = v(.075f, .115f, .17f); S.fogc = v(.055f, .085f, .125f); S.fog = .055f; S.vfog = .11f; lumiere(v(-14, 17, 30), X(moon, 1.5f), 0, 1, 0); lumiere(v(3, 5, -7), X(R ? warm : moon, .75f), 0, 0, 0); break;
  case ROUTE: S.amb = v(.07f, .10f, .15f); S.fogc = v(.045f, .065f, .10f); S.fog = .045f; S.vfog = .09f; lumiere(v(-2.1f, 4.45f, 4.f), X(warm, 4.2f * fl), .13f, 1, 1); lumiere(v(.8f, .7f, .1f), X(v(1.6f, 1.45f, 1.1f), .8f * fl), .3f, 0, 1); lumiere(v(3, 6, -8), X(moon, .85f), 0, 0, 0); break;
  case CAVE: S.amb = v(.085f, .095f, .125f); S.fogc = v(.012f, .013f, .018f); S.fog = .05f; lumiere(v(-.3f + S.bulb, 2.3f, .9f), X(warm, 1.9f * fl), .2f, 1, 1); lumiere(v(.95f, 3.4f, 4.4f), X(v(1.5f, .95f, .5f), .8f), .45f, 0, 1); lumiere(v(0, 2.4f, -2.6f), v(.20f, .28f, .42f), .12f, 0, 0); break;
  case MAISON: S.amb = v(.075f, .10f, .16f); S.fogc = v(.05f, .072f, .11f); S.fog = .036f; S.vfog = .09f; lumiere(v(-12, 15, -4), X(moon, 1.7f), 0, 1, 0); lumiere(v(1.95f, 1.5f, 5.7f), X(warm, 1.1f * fl), .4f, 0, 1); lumiere(v(-1.95f, 3.05f, 5.7f), X(warm, .8f * fl), .5f, 0, 1); break;
  case BAIN: S.amb = v(.13f, .17f, .18f); S.fogc = v(.012f, .02f, .02f); S.fog = .03f; warm = R ? warm : v(1.15f, 1.35f, 1.2f); lumiere(v(0, 2.2f, 1.4f), X(warm, 1.35f * fl), .35f, 1, 1); lumiere(v(.6f, 2.2f, -1.6f), X(R ? warm : v(.5f, .62f, .75f), .7f * (.3f + .7f * fl)), .25f, 0, 0); break;
  case CIMETIERE: S.amb = v(.075f, .11f, .15f); S.fogc = v(.055f, .085f, .105f); S.fog = .045f; S.vfog = .17f; lumiere(v(-12, 14, 14), X(moon, 1.7f), 0, 1, 0); lumiere(v(4, 6, -8), X(R ? warm : v(.38f, .55f, .62f), .75f), 0, 0, 0); break;
  case ASCENSEUR: S.amb = v(.11f, .12f, .13f); S.fogc = v(.008f, .009f, .012f); S.fog = .07f; warm = R ? warm : v(1.25f, 1.25f, 1.05f); lumiere(v(0, 2.3f, .1f), X(warm, 1.15f * fl), .3f, 1, 0); lumiere(v(0, 2.2f, 5.f), X(v(.5f, .7f, 1.f), .5f * (noise(v(t * 12, 8, 1)) > .4f)), .3f, 0, 1); break;
  case OBJET: S.amb = v(.075f, .085f, .12f); S.fogc = v(.012f, .012f, .018f); S.fog = .05f; if (S.obj == 0) lumiere(v(0, 1.02f, -.28f), X(v(.6f, .85f, 1.3f), .9f), 1.5f, 1, 1); else if (S.obj == 1) lumiere(v(0, 1.05f, -.5f), X(v(.65f, .85f, 1.1f), 1.1f * (.7f + .5f * noise(v(t * 17, 0, 0)))), .9f, 1, 1); else if (S.obj == 2) lumiere(v(.012f * sinf(t * 9), 1.13f, -.06f), X(v(1.9f, 1.0f, .38f), 1.2f * (.8f + .4f * noise(v(t * 8, 0, 0)))), 1.f, 1, 1); else lumiere(v(-.5f, 1.7f, -.6f), X(warm, 1.35f * fl), .8f, 1, 0);
    lumiere(v(.9f, 1.9f, -1.2f), X(R ? warm : v(.6f, .5f, .5f), .45f), .4f, 0, 0); lumiere(v(-1.8f, 2.4f, 1.8f), v(.22f, .34f, .62f), .3f, 0, 0); break;
  }
  float ec = 0; if (S.fx & E_ECLAIR) { float q = u * 1.0f; ec = expf(-powf((q - .22f) * 26, 2)) + .8f * expf(-powf((q - .30f) * 34, 2)) + .9f * expf(-powf((q - .72f) * 30, 2)); S.amb = add(S.amb, mul(v(.55f, .65f, .9f), ec)); S.fogc = add(S.fogc, mul(v(.25f, .3f, .42f), ec)); S.sky = add(S.sky, mul(v(.5f, .55f, .8f), ec)); }
  // caméra
  int foc = 0; for (int i = 0; i < S.na; i++) if (S.a[i].type >= 6) foc = i; const Actor *A = S.na ? &S.a[S.cam == MONSTRE || S.cam == CHOCZ ? foc : 0] : 0;
  V H = C->H, T = C->T; if (S.set == OBJET) H.z = S.obj == 1 ? -1.9f : -1.45f; H.x += s1 * C->lat * .9f; if (A) { T = add(mul(A->head, .55f), mul(A->pelv, .45f)); if (S.na > 1 && S.cam != MONSTRE && S.cam != CHOCZ && S.cam != GROS && S.cam != SUIT) T = add(mul(T, .68f), mul(add(mul(S.a[1].head, .6f), mul(S.a[1].pelv, .4f)), .32f)); if (S.set == OBJET && S.cam != MONSTRE && S.cam != CHOCZ && S.cam != GROS) T = C->T; if (A->refl) T = v(.15f, 1.6f, 1.77f); }
  FOV = C->fov; V P = H, D = sub(T, H); float e = ease(u) * .5f + u * .5f, sg = s2 > 0 ? 1 : -1;
  switch (S.cam) {
  case AVANCE: P = add(H, mul(D, .03f + .37f * e)); break;
  case RECULE: P = add(H, mul(D, .42f - .38f * e)); break;
  case TRAVEL: P = add(H, mul(D, .14f)); P.x += sg * C->lat * (1.6f * e - .8f); break;
  case ORBITE: { float L = len(v(D.x, 0, D.z)) * .72f, a = atan2f(-D.x, -D.z) + sg * (C->out ? .8f : .4f) * (e - .5f); P = v(T.x + sinf(a) * L, lerp(1.3f, 1.8f, e), T.z + cosf(a) * L); if (S.set == OBJET) P.y = 1.25f; if (!C->out) P.x = cl(P.x, -1.05f, 1.05f); } break;
  case PLONGEE: P = add(H, mul(D, .18f + .12f * e)); P.y = C->out ? 4.6f - .8f * e : (S.set == OBJET ? 1.9f - .2f * e : 2.32f); break;
  case CONTRE: P = add(H, mul(D, .10f + .2f * e)); P.y = S.set == OBJET ? .86f : .32f; T.y += .15f; break;
  case GROS: if (A && !A->refl) { V fr = A->pose == COUCHE ? norm(v(.35f, .75f, -.75f)) : norm(add(A->f, mul(A->r, sg * .38f))); float L = lerp(1.15f, .78f, e) * (A->t->h > 2 ? 1.1f : 1); T = A->head; T.y -= A->HR * .25f; P = add(T, mul(fr, L)); P.y += .04f; if (S.set == BAIN && A->spot == 0) { P = v(.42f, 1.60f, -.35f + .2f * e); T = v(-.02f, 1.60f, 1.77f); } FOV = 1.15f; } else P = add(H, mul(D, .3f + .25f * e)); break;
  case SUIT: if (A) { P = add(A->chest, add(mul(A->f, -1.55f - .2f * e), mul(A->r, sg * .32f))); P.y += .32f; T = add(A->head, mul(A->f, 3.f)); T.y -= .2f; if (!C->out) P.z = mx(P.z, C->H.z); } break;
  case SUBJ: P = H; P.z += (C->out ? 1.1f : (H.z < -2.6f ? .8f : .25f)) * t; P.y += .035f * sinf(t * 6.2f); P.x += .03f * sinf(t * 3.1f); T = A ? T : C->T; if (P.z > T.z - 1.6f) P.z = T.z - 1.6f; break;
  case MONSTRE: P = add(H, mul(D, len(D) > 3.5f ? .42f + .2f * e : .12f + .2f * e)); if (A && !A->refl) T = add(mul(A->head, .8f), mul(A->pelv, .2f)); FOV *= 1.05f; break;
  case CHOCZ: { float z = 1 - expf(-t * 7); if (A) { T = A->head; T.y -= .03f; V dir = norm(sub(A->refl ? v(T.x, T.y, 1.8f) : T, H)); float L = len(sub(T, H)); if (A->refl) { T = v(.3f, 1.62f, 1.77f); P = add(H, mul(sub(T, H), .5f * z)); } else P = add(H, mul(dir, mx(L - 1.0f, 0) * z + mn(t * .06f, .15f))); } else P = add(H, mul(D, .5f * z)); FOV *= 1 + .18f * z; } break;
  }
  float hh = S.fx & (E_TREMBLE) ? 3.2f : 1.f; if (S.cam == CHOCZ) hh += 6 * expf(-t * 3); if (S.cam == SUBJ) hh += .8f;
  P.x += .012f * hh * (noise(v(t * 1.6f, 0, S.seed)) - .5f) * 2; P.y += .012f * hh * (noise(v(t * 1.9f, 9, S.seed)) - .5f) * 2; T.x += .035f * hh * (noise(v(t * 2.1f * (hh > 2 ? 4 : 1), 5, S.seed)) - .5f); T.y += .035f * hh * (noise(v(t * 2.3f * (hh > 2 ? 4 : 1), 7, S.seed)) - .5f);
  // sort des murs / objets si la caméra est coincée
  int q; for (int i = 0; i < 14; i++) { float dd = map(P, &q); if (dd > .16f) break; V bk = norm(sub(C->H, P)); P = add(P, mul(bk, .1f)); }
  CO = P; CF = norm(sub(T, P)); float rl = .02f * s2 + (S.fx & E_TREMBLE ? .03f * sinf(t * 5) : 0) + (S.cam == CONTRE ? .06f * sg : 0); CR = norm(cross(v(rl, 1, 0), CF)); CU = cross(CF, CR);
  if (S.fx & E_LAMPE) { Light *L = &S.L[S.nl++]; memset(L, 0, sizeof *L); L->p = add(P, add(mul(CR, .18f), mul(CU, -.22f))); L->c = mul(v(2.1f, 1.95f, 1.6f), noise(v(t * 14, 2, S.seed)) < .16f ? .2f : 1); L->fall = .06f; L->shadow = 1; L->spot = 1; L->d = norm(add(CF, add(mul(CR, .05f * sinf(t * 1.3f)), mul(CU, .04f * sinf(t * 1.9f))))); L->ca = .97f; L->cb = .86f; for (int i = 0; i < S.nl - 1; i++) S.L[i].c = mul(S.L[i].c, C->out ? .55f : .35f); S.amb = mul(S.amb, .7f); }
  if ((S.fx & E_NOIR) && u > .45f) { S.amb = v(.05f, .07f, .11f); lumiere(add(C->H, v(0, .9f, -.1f)), v(.15f, .22f, .36f), .05f, 0, 0); }
}

static float *RGB, *BL, *TMP, *TT; static int WW, HH;
static V rayon(float x, float y) { float a = (x - WW * .5f) / HH * 2, b = (HH * .5f - y) / HH * 2; return norm(add(CF, add(mul(CR, a / FOV), mul(CU, b / FOV)))); }
static void rendre(uint8_t *out, int f) {
  const int B = 8; int bw = (WW + B - 1) / B, bh = (HH + B - 1) / B; float cone = 1.5f * B / HH / FOV;
#pragma omp parallel for schedule(dynamic, 1)
  for (int by = 0; by < bh; by++) for (int bx = 0; bx < bw; bx++) {
    V d = rayon((bx + .5f) * B, (by + .5f) * B); float t = .01f; int m; REFL = 0;
    for (int i = 0; i < 60; i++) { float h = map(add(CO, mul(d, t)), &m); float rr = t * cone; if (h < rr * 1.1f + .004f) break; t += (h - rr) * .92f; if (t > S.tmax) break; }
    t = mx(t - .02f, .01f); TT[by * bw + bx] = t;
    for (int y = by * B; y < mn(HH, by * B + B); y++) for (int x = bx * B; x < mn(WW, bx * B + B); x++) { V c = tracer(CO, rayon(x + .5f, y + .5f), t); float *p = RGB + 3 * (y * WW + x); p[0] = c.x; p[1] = c.y; p[2] = c.z; }
  }
  // anticrénelage adaptatif
#define LUM(p) (sqrtf(mx((p)[0] * .3f + (p)[1] * .6f + (p)[2] * .1f, 0)))
  memcpy(TMP, RGB, sizeof(float) * 3 * WW * HH);
#pragma omp parallel for schedule(dynamic, 8)
  for (int y = 1; y < HH - 1; y++) for (int x = 1; x < WW - 1; x++) { float *p = TMP + 3 * (y * WW + x); float l = LUM(p), e = mx(mx(fabsf(l - LUM(p - 3)), fabsf(l - LUM(p + 3))), mx(fabsf(l - LUM(p - 3 * WW)), fabsf(l - LUM(p + 3 * WW)))); if (e > .15f) { int tx = x / B, ty = y / B, x0 = x % B == 0 && tx ? tx - 1 : tx, y0 = y % B == 0 && ty ? ty - 1 : ty; float ts = mn(mn(TT[ty * bw + tx], TT[ty * bw + x0]), TT[y0 * bw + tx]); V a = tracer(CO, rayon(x + .15f, y + .35f), ts), b = tracer(CO, rayon(x + .85f, y + .65f), ts); float *o = RGB + 3 * (y * WW + x); o[0] = (mn(o[0], 2) + mn(a.x, 2) + mn(b.x, 2)) / 3; o[1] = (mn(o[1], 2) + mn(a.y, 2) + mn(b.y, 2)) / 3; o[2] = (mn(o[2], 2) + mn(a.z, 2) + mn(b.z, 2)) / 3; } }
  // halo lumineux
  int w = WW / 4, h = HH / 4; memset(BL, 0, sizeof(float) * 6 * w * h); float *b2 = BL + 3 * w * h;
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) { float s = 0; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) s += mn(RGB[3 * ((y * 4 + j) * WW + x * 4 + i) + c], 4); BL[3 * (y * w + x) + c] = mx(s / 16 - .55f, 0); }
  for (int k = 0; k < 3; k++) { int r = 3 + k * 3; for (int pass = 0; pass < 2; pass++) { float *a = pass ? b2 : BL, *o = pass ? BL : b2; int st = pass ? w : 1, L = pass ? h : w, N = pass ? w : h, sn = pass ? 1 : w; for (int n = 0; n < N; n++) for (int c = 0; c < 3; c++) { float s = 0; for (int i = -r; i <= r; i++) s += a[3 * (n * sn + (int)cl(i, 0, L - 1) * st) + c]; for (int i = 0; i < L; i++) { o[3 * (n * sn + i * st) + c] = s / (2 * r + 1); s += a[3 * (n * sn + (int)cl(i + r + 1, 0, L - 1) * st) + c] - a[3 * (n * sn + (int)cl(i - r, 0, L - 1) * st) + c]; } } } }
  // finition : couleurs, grain, vignette, VHS, glitch, pluie, flash
  float t = S.t, u = S.u, ca = .0012f * WW; int gl = 0; float flash = 0, red = 0; if (S.fx & E_CHOC) { flash = f < 2 ? .75f : .35f * expf(-t * 9); ca += .02f * WW * expf(-t * 4); red = .5f * expf(-t * 1.6f); gl = f < 7; } if (S.fx & E_GLITCH) gl |= noise(v(t * 7, S.seed, 2)) > .60f; if (S.fx & E_VHS) ca += .004f * WW;
  float fade = 1; if (S.fx & E_FONDU) fade = 1 - smooth(.72f, 1.f, u);
#pragma omp parallel for schedule(static)
  for (int y = 0; y < HH; y++) {
    int sh = 0; if (gl) { int band = y / (HH / 26); if (hash3(band, f / 2, 3) > .72f) sh = (hash3(band, f / 2, 4) - .5f) * .16f * WW; } if (S.fx & E_VHS) sh += (int)(1.5f * sinf(y * .05f + t * 9) + (noise(v(y * .3f, t * 20, 0)) > .9f ? 4 : 0));
    for (int x = 0; x < WW; x++) {
      int xx = S.flip ? WW - 1 - x : x; float c[3]; float dx = (x - WW * .5f) / (WW * .5f), dy = (y - HH * .5f) / (HH * .5f);
      for (int k = 0; k < 3; k++) { int X = cl(xx + sh + (k - 1) * ca * dx * (S.flip ? -1 : 1), 0, WW - 1); c[k] = RGB[3 * (y * WW + X) + k] + .55f * BL[3 * ((int)mn(y / 4, h - 1) * w + (int)mn(X / 4, w - 1)) + k]; }
      float vg = 1 - .42f * smooth(.45f, 1.5f, dx * dx * .8f + dy * dy); float L = c[0] * .3f + c[1] * .6f + c[2] * .1f;
      if (red > .02f) { c[0] = lerp(c[0], L * 1.9f + .03f, red); c[1] = lerp(c[1], L * .25f, red); c[2] = lerp(c[2], L * .2f, red); }
      static const float tint[3] = {.004f, .010f, .020f}; float gr = (hash3(x, y, f) - .5f) * (S.fx & E_VHS ? .11f : .055f);
      if (S.fx & E_PLUIE) for (int k = 0; k < 3; k++) { float sc = 1.f + k * .7f, X = (x + y * .09f) * sc / WW * 46, Y = (y / (float)HH * 3.f * sc - t * (7 + k)) ; int cx = floorf(X); Y += hash3(cx, k, 1) * 9; int cy = floorf(Y); float fx2 = X - cx, fy = Y - cy; if (hash3(cx, cy, k + 9) > .72f && fx2 < .10f && fy < .35f) { float a = .13f * (1 - fy / .35f); c[0] += a * .8f; c[1] += a * .9f; c[2] += a; } }
      for (int k = 0; k < 3; k++) { float z = c[k] * vg * .92f + tint[k]; z = z * (2.51f * z + .03f) / (z * (2.43f * z + .59f) + .14f); z = powf(cl(z, 0, 1), 1 / 2.05f) + gr; if (S.fx & E_VHS && (y & 3) == 0) z *= .86f; z = lerp(z, 1, flash) * fade; out[3 * (y * WW + x) + k] = (uint8_t)(cl(z, 0, 1) * 255); }
    }
  }
}
int main(int ac, char **av) {
  if (ac < 5) { fprintf(stderr, "usage: moteur L H FPS plans.txt [images]\n"); return 2; }
  WW = atoi(av[1]); HH = atoi(av[2]); int fps = atoi(av[3]); FILE *F = fopen(av[4], "r"); if (!F) return 3;
  int want[256], nw = 0; if (ac > 5) for (char *s = strtok(av[5], ","); s && nw < 256; s = strtok(0, ",")) want[nw++] = atoi(s);
  size_t N = 3 * (size_t)WW * HH; RGB = malloc(N * 4); TMP = malloc(N * 4); BL = malloc(N * 4); TT = malloc(N); uint8_t *out = malloc(N); int g = 0, n;
  static const V cars[4] = {{.30f, .03f, .03f}, {.05f, .11f, .24f}, {.30f, .30f, .30f}, {.05f, .13f, .09f}};
  while (fscanf(F, "%d", &n) == 1) {
    memset(&S, 0, sizeof S); S.n = n; if (fscanf(F, "%d %d %d %d %d %d", &S.set, &S.cam, &S.obj, &S.seed, &S.fx, &S.na) != 6 || S.set < 0 || S.set >= NSET || S.na > 4) return 4;
    S.dur = n / (float)fps; S.flip = hash3(S.seed, 8, 8) > .5f; S.cart = cars[S.seed & 3];
    for (int i = 0; i < S.na; i++) { Actor *a = &S.a[i]; if (fscanf(F, "%d %d %d", &a->type, &a->pose, &a->spot) != 3 || a->type < 0 || a->type > 11) return 5; a->t = &TY[a->type]; }
    for (int f = 0; f < n; f++, g++) {
      if (ac > 5) { int ok = 0; for (int i = 0; i < nw; i++) ok |= want[i] == g; if (!ok) continue; }
      S.u = n > 1 ? f / (float)(n - 1) : 0; frame_setup(f * 24 / (float)fps); rendre(out, f); if (fwrite(out, 1, N, stdout) != N) return 6;
    }
  }
  return 0;
}
