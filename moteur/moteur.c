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

enum { COULOIR, HOPITAL, HOTEL, CHAMBRE, FORET, ROUTE, CAVE, MAISON, BAIN, CIMETIERE, ASCENSEUR, OBJET, CUISINE, SALON, GRENIER, EGLISE, BUREAU, NSET };
enum { AVANCE, RECULE, TRAVEL, ORBITE, PLONGEE, CONTRE, GROS, SUIT, SUBJ, CHOCZ, MONSTRE, FIXE };
enum { DEBOUT, MARCHE, DOS, FUIT, ASSIS, COUCHE, PEUR, BRAS, PENCHE, APPROCHE, LEVITE, MUR, CROIX, TORCHE, PRIE, CONVULSE, TELEPH };
enum { E_FLICK = 1, E_ECLAIR = 2, E_CHOC = 4, E_GLITCH = 8, E_VHS = 16, E_ROUGE = 32, E_NOIR = 64, E_TREMBLE = 128,
       E_PLUIE = 256, E_PORTE = 512, E_LAMPE = 1024, E_APPARAIT = 2048, E_FONDU = 4096, E_GYRO = 8192, E_VOLE = 16384, E_CHAISE = 32768, E_MOUCHES = 65536, E_VISAGE = 131072, E_EAU = 262144, E_TERRE = 524288, E_LIT = 1048576, E_LEVE = 2097152, E_SIEGE = 4194304 };

typedef struct { float h, r, sh, hd; V top, pants, skin, hair; int hairT, dress, eyes, mouth; float mon; int acc; } Type;
// cheveux : 0 court 1 long 2 chauve 3 mèches mouillées 4 capuche 5 clairsemé   yeux : 0 normal 1 voilés 2 orbites noires 3 braise
// bouche : 0 fermée 1 fendue jusqu'aux joues 2 aucune 3 béante      mon : 0 vivant -> 1 cadavérique
enum { A_CASQ = 1, A_COL = 2, A_VESTE = 4, A_BADGE = 8, A_CORNES = 16, A_FELE = 32, A_COIFFE = 64, A_LUN = 128, A_BARBE = 256, A_BLOUSE = 512, A_PYJ = 1024, A_SALE = 2048, A_FUMEE = 4096, A_ROBE = 8192 };
static const Type TY[] = {
  /*homme*/   {1.77, .056, .205, .106, {.13,.17,.22}, {.07,.07,.09}, {.60,.40,.30}, {.06,.04,.03}, 0, 0, 0, 0, 0, 0},
  /*femme*/   {1.67, .048, .170, .102, {.30,.09,.09}, {.08,.09,.14}, {.66,.45,.35}, {.10,.05,.03}, 1, 0, 0, 0, 0, 0},
  /*garcon*/  {1.28, .042, .135, .100, {.34,.25,.10}, {.09,.11,.17}, {.66,.45,.35}, {.14,.08,.04}, 0, 0, 0, 0, 0, 0},
  /*fille*/   {1.26, .038, .125, .100, {.50,.46,.42}, {.50,.46,.42}, {.68,.48,.38}, {.13,.07,.03}, 1, 1, 0, 0, 0, 0},
  /*vieux*/   {1.70, .053, .185, .104, {.17,.15,.12}, {.09,.08,.08}, {.58,.40,.31}, {.42,.42,.41}, 0, 0, 0, 0, .28, 0},
  /*vieille*/ {1.58, .050, .165, .102, {.16,.13,.17}, {.13,.11,.13}, {.60,.42,.34}, {.46,.46,.45}, 1, 1, 0, 0, .32, 0},
  /*ombre*/   {2.35, .040, .185, .118, {.010,.010,.012}, {.010,.010,.012}, {.016,.015,.016}, {.006,.006,.007}, 2, 0, 1, 3, 1.f, A_FUMEE},
  /*dame*/    {1.80, .041, .160, .106, {.36,.35,.31}, {.34,.33,.30}, {.30,.32,.29}, {.010,.009,.009}, 3, 1, 2, 3, 1.f, A_SALE},
  /*sourire*/ {2.06, .047, .200, .112, {.014,.014,.016}, {.014,.014,.016}, {.42,.40,.35}, {.02,.02,.02}, 5, 0, 2, 1, 1.f, A_VESTE},
  /*blafard*/ {1.24, .036, .120, .100, {.17,.17,.16}, {.10,.10,.10}, {.36,.38,.37}, {.02,.02,.02}, 0, 0, 2, 0, .75f, A_SALE},
  /*poupee*/  {.86, .034, .090, .092, {.17,.20,.26}, {.4,.38,.34}, {.66,.60,.52}, {.07,.035,.02}, 1, 1, 2, 0, .12f, A_FELE | A_SALE},
  /*capuche*/ {1.90, .056, .205, .110, {.022,.019,.017}, {.02,.02,.02}, {.16,.15,.13}, {.022,.019,.017}, 4, 1, 2, 3, 1.f, 0},
  /*policier*/{1.80, .058, .210, .106, {.035,.048,.095}, {.025,.032,.065}, {.60,.41,.31}, {.05,.035,.025}, 0, 0, 0, 0, .05f, A_CASQ | A_BADGE},
  /*pretre*/  {1.75, .055, .195, .105, {.016,.016,.018}, {.016,.016,.018}, {.60,.42,.33}, {.30,.29,.28}, 0, 1, 0, 0, .18f, A_COL},
  /*medecin*/ {1.75, .054, .195, .105, {.60,.62,.60}, {.08,.09,.11}, {.60,.42,.33}, {.20,.18,.16}, 0, 0, 0, 0, .10f, A_BLOUSE | A_LUN},
  /*infirmiere*/{1.66, .047, .165, .102, {.58,.61,.60}, {.58,.61,.60}, {.66,.46,.36}, {.09,.05,.03}, 1, 1, 0, 0, 0, A_COIFFE},
  /*enqueteur*/{1.78, .057, .205, .106, {.10,.085,.065}, {.07,.06,.05}, {.60,.41,.32}, {.10,.08,.06}, 0, 0, 0, 0, .12f, A_VESTE | A_BARBE},
  /*juge*/    {1.72, .056, .200, .104, {.014,.013,.015}, {.014,.013,.015}, {.58,.41,.33}, {.44,.44,.43}, 0, 1, 0, 0, .30f, A_COL | A_LUN},
  /*demon*/   {2.25, .050, .215, .122, {.055,.022,.018}, {.045,.018,.015}, {.085,.032,.025}, {.01,.01,.01}, 2, 0, 3, 3, 1.f, A_CORNES},
  /*possede*/ {1.42, .040, .140, .101, {.33,.35,.38}, {.31,.33,.36}, {.44,.42,.36}, {.07,.045,.03}, 0, 0, 1, 3, .70f, A_PYJ | A_SALE},
  /*possedee*/{1.62, .043, .160, .102, {.42,.41,.37}, {.40,.39,.36}, {.44,.42,.37}, {.04,.03,.02}, 3, 1, 1, 3, .75f, A_SALE},
};
#define NTY ((int)(sizeof TY / sizeof *TY))
#define MON(ty) (((ty) >= 6 && (ty) <= 11) || (ty) >= 18)
typedef struct {
  const Type *t; int type, pose, spot, on, refl; V pos, r, u, f, hr, hu, hf;
  V pelv, chest, neck, head, hip[2], kn[2], ft[2], so[2], el[2], ha[2]; float R, HR, ouv, clig; V bc; float br; V ct, cb;
} Actor;
typedef struct { V p, c; float fall; int shadow, spot, glow; V d; float ca, cb; } Light;
static struct {
  int set, cam, obj, seed, fx, n, na, flip; float t, u, dur, porte, fl, off, monte;
  Actor a[4]; Light L[12]; int nl; V amb, fogc, sky; float fog, tmax, vfog; V carp, cart; float bulb;
} S;
static _Thread_local int REFL;
I float smax(float a, float b, float k) { return -smin(-a, -b, k); }
I float ell(V p, float a, float b, float c) { V q = v(p.x / a, p.y / b, p.z / c); float k0 = len(q), k1 = len(v(q.x / a, q.y / b, q.z / c)); return k1 < 1e-5f ? -mn(a, mn(b, c)) : k0 * (k0 - 1) / k1; }

// ---------- personnages ----------
static void build(Actor *a, V pos, float yaw, float t) {
  const Type *T = a->t; float h = T->h, k = h / 1.75f; int mo = MON(a->type), P = a->pose;
  a->f = v(sinf(yaw), 0, cosf(yaw)); a->u = v(0, 1, 0);
  if (P == COUCHE || P == CONVULSE || P == LEVITE) { a->u = v(0, 0, 1); a->f = v(0, 1, 0); if (S.set != CHAMBRE) { a->u = norm(v(.35f, 0, .94f)); } }
  if (P == MUR) { a->u = v(-1, 0, 0); a->f = v(0, 1, 0); }
  if (P == CONVULSE) { float w = .16f * sinf(t * 17) + .07f * sinf(t * 31); a->u = norm(add(a->u, v(w * .6f, .10f + .12f * fabsf(sinf(t * 7)), 0))); a->f = norm(sub(a->f, mul(a->u, dot(a->f, a->u)))); }
  a->r = cross(a->u, a->f); a->pos = pos; a->R = T->r * .86f; a->HR = T->hd * 1.10f;
  float br = sinf(t * 1.7f + a->type) * .006f, py = .515f * h, bend = 0, lean = 0;
  int walk = P == MARCHE || P == FUIT || P == APPROCHE || P == MUR;
  float w = P == FUIT ? 11 : (P == APPROCHE ? 2.6f : 5.6f), ph = t * w;
  if (walk) { py += fabsf(sinf(ph)) * .025f * k - .02f; lean = P == FUIT ? .16f : .04f; }
  if (P == PEUR) { py -= .05f * h; lean = .07f; bend = .08f; }
  if (P == ASSIS) py = .09f * h;
  if (P == PRIE) { py = .27f * h; lean = .06f; }
  if (mo) lean += a->type == 8 ? .02f : .07f;
#define W(X, Y, Z) add(a->pos, add(add(mul(a->r, X), mul(a->u, Y)), mul(a->f, Z)))
  a->pelv = W(0, py, 0); float cy = py + .235f * h + br, cz = lean * h * .5f;
  a->chest = W(0, cy, cz); float ny = cy + .115f * h, nz = cz + lean * .10f + (mo ? .03f : .01f); a->neck = W(0, ny, nz);
  for (int s = 0; s < 2; s++) {
    float sg = s ? 1 : -1, p = ph + (s ? 3.14159f : 0), hw = .054f * h;
    a->hip[s] = W(sg * hw, py, 0);
    if (P == ASSIS) { a->kn[s] = W(sg * hw * 1.35f, py + .02f, .24f * h); a->ft[s] = W(sg * hw * 1.2f, py - .23f * h, .25f * h); }
    else if (P == PRIE) { a->kn[s] = W(sg * hw * 1.2f, .045f * h, .05f * h); a->ft[s] = W(sg * hw * 1.1f, .04f * h, -.2f * h); }
    else if (walk) {
      float sw = sinf(p) * (P == FUIT ? .24f : (P == APPROCHE ? .11f : .15f)) * h, lf = mx(cosf(p), 0) * .07f * h;
      a->kn[s] = W(sg * hw, .275f * h + lf * .6f, sw * .55f + .045f * h); a->ft[s] = W(sg * hw, .045f * h + lf, sw);
    } else { float dl = P == LEVITE ? -.07f * h : 0; a->kn[s] = W(sg * hw * 1.1f, py * .54f, bend * h * .8f + .012f * h + dl * .4f); a->ft[s] = W(sg * hw * 1.2f, .04f * h, dl); }
    float sy = cy + .040f * h, sx = T->sh * k * .82f * (h < 1.5f ? 1.15f : 1); a->so[s] = W(sg * sx, sy, cz);
    float al = (T->h > 2.1f) ? 1.30f : (mo && T->h > 1.5f ? 1.12f : 1);
    float o = sinf(t * 2.3f + s * 2) * .02f;
    if (P == PEUR) { a->el[s] = W(sg * (sx + .03f), sy - .15f * h, cz + .11f * h); a->ha[s] = W(sg * .07f * k, sy + .02f * h, cz + .14f * h); }
    else if (P == PRIE) { a->el[s] = W(sg * (sx + .01f), sy - .16f * h, cz + .06f * h); a->ha[s] = W(sg * .015f, sy - .08f * h, cz + .17f * h); }
    else if ((P == CROIX || P == TORCHE || P == TELEPH) && s == 1) {
      if (P == TELEPH) { a->el[s] = W(sx + .07f, sy - .15f * h, cz + .07f * h); a->ha[s] = W(a->HR * 1.15f, ny + a->HR * .7f, cz + .03f); }
      else { a->el[s] = W(sx + .03f, sy - (P == TORCHE ? .12f : .03f) * h, cz + .13f * h); a->ha[s] = W(sx * .55f, sy + (P == TORCHE ? -.09f : .05f) * h + o, cz + .29f * h); }
    }
    else if (P == BRAS || P == APPROCHE) {
      float q = P == APPROCHE ? -.07f * h : 0; a->el[s] = W(sg * (sx + .06f), sy - .07f * h + q * .5f, cz + .14f * h * al); a->ha[s] = W(sg * (sx - .04f), sy + .0f * h + o + q, cz + .30f * h * al);
    } else if (P == ASSIS) { a->el[s] = W(sg * (sx + .03f), sy - .16f * h, cz + .03f); a->ha[s] = W(sg * sx * .6f, py + .055f * h, cz + .17f * h); }
    else if (P == LEVITE) { a->el[s] = W(sg * (sx + .08f), sy - .13f * h, cz - .10f * h); a->ha[s] = W(sg * (sx + .12f), sy - .20f * h, cz - .25f * h); }
    else if (P == CONVULSE) { a->el[s] = W(sg * (sx + .16f), sy - .04f * h, cz + .02f * sinf(t * 19 + s)); a->ha[s] = W(sg * (sx + .20f), sy + .12f * h, cz + .05f * sinf(t * 23 + s * 2)); }
    else {
      float sw = walk ? -sinf(p) * (P == FUIT ? .16f : .09f) * h : sinf(t * 1.1f + s) * .006f;
      a->el[s] = W(sg * (sx + .035f), sy - .17f * h * al, cz + sw * .4f - .01f); a->ha[s] = W(sg * (sx + .025f), sy - .325f * h * al, cz + sw + (P == FUIT ? .1f : .03f) * h);
    }
  }
  float hy = ny + a->HR * .88f; a->head = W(0, hy, nz + a->HR * .16f);
  float jk = mo ? .05f * (noise(v(t * 14, a->type, 0)) > .72f ? sinf(t * 60) : 0) : 0;
  float tilt = P == PENCHE ? .52f + .04f * sinf(t * 1.3f) + jk : (mo ? .10f * sinf(t * .7f) + jk : .04f * sinf(t * .8f));
  float turn = mo ? 0 : .20f * sinf(t * .7f + a->type), nod = mo ? -.16f : 0; if (P == PEUR) turn = .06f * sinf(t * 21); if (P == PRIE) nod = -.35f; if (P == CONVULSE) { turn = .5f * sinf(t * 13); nod = .3f; } if (P == LEVITE) nod = .45f;
  V f = norm(add(add(a->f, mul(a->r, turn)), mul(a->u, nod))); V r = norm(cross(a->u, f)), uu = cross(f, r);
  a->hf = f; a->hr = norm(add(mul(r, cosf(tilt)), mul(uu, sinf(tilt)))); a->hu = cross(a->hf, a->hr);
  a->ouv = T->mouth == 3 ? .55f + .35f * sinf(t * 1.9f + a->type) * (a->type != 6) : (T->mouth == 1 ? .30f : 0); if (P == PEUR || P == FUIT) a->ouv = mx(a->ouv, .34f); if (P == CONVULSE) a->ouv = .75f + .25f * sinf(t * 11);
  a->clig = T->eyes == 0 && fmodf(t + a->type * .7f, 3.3f) < .13f ? 1 : 0; if ((P == LEVITE || P == COUCHE) && !mo) a->clig = 1;
  a->bc = W(0, h * (P == ASSIS ? .16f : P == PRIE ? .36f : .5f), .05f * h); a->br = h * (P == ASSIS ? .48f : .62f) + (P == CONVULSE || P == LEVITE ? .12f : 0);
}
// tête sculptée, unités = rayon du crâne.  part : 2 peau  6 œil  7 intérieur de bouche  8 dents
static float tete(const Actor *a, V q, int *M) {
  const Type *T = a->t; float m = T->mon, op = a->ouv; V s = v(fabsf(q.x), q.y, q.z); float jd = op * .42f; *M = 2; int kid = T->h < 1.5f && a->type != 10; float jw = kid ? .06f : 0;
  float e = smin(ell(v(q.x, q.y - .20f, q.z + .10f), .77f, .84f, .95f), ell(v(q.x, q.y + .40f + jd * .55f, q.z - .14f), .53f - .07f * m + jw, .60f + jd * .55f - jw, .62f), .38f);
  e = smin(e, len(v(q.x, q.y + .86f - jw + jd, q.z - .44f)) - .15f, .24f);
  e = smin(e, len(sub(s, v(.45f, -.09f, .50f))) - (.18f + .03f * m), .24f);
  e = smin(e, caps(s, v(0, .27f, .79f), v(.43f, .24f, .60f), .06f + .03f * m, .05f), .17f);
  if (m > .1f) e = smax(e, -(len(sub(s, v(.70f, -.46f, .58f))) - .30f * m), .30f);
  e = smax(e, -(len(sub(s, v(.33f, .04f, .98f))) - (.17f + .10f * m)), .12f + .04f * m);
  e = smin(e, caps(q, v(0, .16f, .82f), v(0, -.20f, 1.02f - .06f * m), .05f, .085f - .025f * m), .10f); e = smin(e, len(sub(s, v(.085f, -.235f, .90f))) - .06f, .05f);
  if (T->eyes != 0) e += .012f * noise(mul(q, 9)); 
  float my = -.55f - jd * .55f;
  if (op < .05f) { e = smin(e, caps(s, v(0, -.505f, .855f), v(.20f, -.545f, .72f), .035f, .012f), .05f); e = smin(e, caps(s, v(0, -.60f, .845f), v(.16f, -.57f, .72f), .042f, .012f), .05f); e = smax(e, -caps(s, v(0, -.553f, .93f), v(.21f, -.557f, .76f), .012f, .008f), .02f); }
  else {
    float wd = T->mouth == 1 ? .50f : .20f, curve = T->mouth == 1 ? .55f * s.x * s.x : 0; V c = v(q.x, q.y - my - curve, q.z - .80f + (T->mouth == 1 ? .5f * s.x * s.x : 0));
    float hm = .05f + op * (T->mouth == 1 ? .30f : .36f), cut = ell(c, wd, hm, .42f); if (-cut > e - .004f) { *M = 7; } e = smax(e, -cut, .035f);
    if (T->mouth == 1 || m > .5f || op > .2f) {
      float st = T->mouth == 1 ? .070f : .066f, i = roundf(q.x / st), x = q.x - i * st; if (fabsf(i * st) < wd * .88f) {
        float g = hash3(i, a->type, 3), arc = sqrtf(mx(1 - (i * st / wd) * (i * st / wd), 0)), z = .74f - (T->mouth == 1 ? .62f : .9f) * s.x * s.x, L = (T->mouth == 1 ? .075f : .04f) + .05f * g * m;
        float yt = my + curve + hm * arc, d = caps(v(x, q.y, q.z), v(0, yt + .02f, z), v((g - .5f) * .02f * m, yt - L, z + .02f), st * .47f, m > .5f ? .008f : st * .4f); if (T->mouth == 1) { float yb = my + curve - hm * arc; d = mn(d, caps(v(x, q.y, q.z), v(0, yb - .02f, z - .02f), v((g - .5f) * .02f, yb + L * .9f, z), st * .45f, .008f)); } if (d < e) { e = d; *M = 8; } } } }
  float ea = ell(sub(s, v(.79f, -.02f, -.06f)), .07f, .19f, .12f); if (T->hairT != 3 && T->hairT != 4) { if (ea < e) *M = 2; e = smin(e, ea, .05f); }
  V E = v(.33f, .045f, .66f); float re = .158f; V se = sub(s, E);
  if (T->eyes != 2) { float d = len(se) - re; if (d < e) { e = d; *M = 6; } }
  if (T->eyes == 0 || (T->eyes == 1 && a->type >= 19)) { float up = a->clig > .5f ? -.09f : (a->pose == PEUR || a->pose == FUIT ? .10f : .058f) - .10f * se.x * se.x * 10 * .5f, lo = -.075f; float d = len(se) - re * 1.10f; float slab = mx(q.y - E.y - up, -(q.y - E.y - lo)); d = mx(d, -slab); if (d < e) { e = d; *M = 2; } }
  if (T->acc & A_CORNES) { V b = v(.46f, .80f, .30f); float d = mn(caps(s, b, v(.74f, 1.28f, .12f), .15f, .10f), caps(s, v(.74f, 1.28f, .12f), v(.62f, 1.78f, -.16f), .10f, .015f)); d += .014f * sinf(q.y * 34); if (d < e + .05f) { if (d < e) *M = 9; e = smin(e, d, .08f); } }
  return e;
}
// parties : 0 haut 1 jambes 2 peau 3 cheveux 4 chaussures 5 mains 6 œil 7 bouche 8 dents 9 accessoire
static float actorSDF(const Actor *a, V p, int *M, int base) {
  float bd = len(sub(p, a->bc)) - a->br; if (bd > .25f) return bd;
  const Type *T = a->t; float k = T->h / 1.75f, R = a->R, r, d; int m = 0, mo = MON(a->type);
  V o = sub(p, a->pelv), l = v(dot(o, a->r), dot(o, a->u), dot(o, a->f)), cc = sub(a->chest, a->pelv); float cy = dot(cc, a->u), czz = dot(cc, a->f);
  V lt = v(l.x, l.y, (l.z - czz * cl(l.y / cy, 0, 1.4f)) * 1.32f);
  float ws = mo ? .80f : 1, gros = 1 + (T->acc & (A_VESTE | A_BLOUSE) ? .10f : 0);
  r = caps(lt, v(0, .035f * T->h, 0), v(0, cy, 0), R * 1.95f * ws * gros, R * 2.45f * gros) * .85f;
  float sx = dot(sub(a->so[1], a->chest), a->r); r = smin(r, caps(lt, v(-sx * .80f, cy + .038f * T->h, 0), v(sx * .80f, cy + .038f * T->h, 0), R * 1.12f, R * 1.12f) * .9f, .08f * k); r = smin(r, caps(lt, v(0, cy + .04f * T->h, 0), v(0, cy + .10f * T->h, 0), R * 1.5f, R * .9f) * .9f, .05f);
  if (mo && T->hairT == 2) { float y = l.y - cy; r -= .006f * sinf(y * 95) * smooth(-.24f, -.05f, y) * (l.z > 0); }
  for (int s = 0; s < 2; s++) {
    float e = mn(caps(p, a->so[s], a->el[s], R * .98f, R * .80f), caps(p, a->el[s], a->ha[s], R * .82f, R * .60f)); if (e < r) m = 0; r = smin(r, e, .035f);
  }
  float pl = mo || T->dress ? .006f : .003f; r += pl * (sinf(l.x * 60 + l.y * 22 + 3 * sinf(l.y * 13)) * .6f);
  if (T->dress || (T->acc & (A_BLOUSE | A_VESTE))) {
    int J = T->dress; float rx = len(v(l.x, 0, l.z * 1.12f)), top = .07f * T->h, bot = a->pose == ASSIS ? -.05f * T->h : (a->pose == PRIE ? -.24f * T->h : J ? -(.485f) * T->h + .03f : (T->acc & A_BLOUSE ? -.24f : -.12f) * T->h);
    float q = cl((top - l.y) / (top + .48f * T->h), 0, 1), rad = lerp(R * 1.85f, J ? R * (mo ? 3.3f : 3.7f) : R * 3.3f, q), ang = atan2f(l.x, l.z); rad += (.012f * sinf(ang * 7 + l.y * 3) + .007f * sinf(ang * 13 - l.y * 9)) * q * 2;
    if (T->acc & A_SALE) bot += .07f * noise(v(ang * 3.5f, a->type, 0)) + .04f * noise(v(ang * 11, 5, 0));
    d = mx((rx - rad) * .72f, mx(l.y - top, bot - l.y)); if (!J && l.z > 0) d = mx(d, .012f - fabsf(l.x)); if (d < r) m = 0; r = smin(r, d, .05f * k);
  }
  if (!T->dress) { d = caps(lt, v(-.03f * k, -.005f, 0), v(.03f * k, -.005f, 0), R * 1.62f, R * 1.62f) * .85f; if (d < r) { r = d; m = 1; } }
  for (int s = 0; s < 2; s++) {
    d = caps(p, a->kn[s], a->ft[s], R * (T->dress ? .80f : 1.08f), R * .74f); if (!T->dress) d = smin(d, caps(p, a->hip[s], a->kn[s], R * 1.38f, R * 1.04f), .02f); if (d < r) m = T->dress ? 5 : 1; r = T->dress ? mn(r, d) : smin(r, d, .025f);
    V f1 = add(a->ft[s], mul(a->f, .085f * k)); d = caps(p, sub(a->ft[s], mul(a->u, .008f)), f1, R * .82f, R * .68f); if (d < r) { r = d; m = 4; }
    V hd = norm(sub(a->ha[s], a->el[s])); d = len(sub(p, a->ha[s])) - .16f * k - (mo ? .08f : 0);
    if (d < r) { if (d > .05f) { r = d; m = 5; } else {
      V side = norm(cross(hd, fabsf(dot(hd, a->f)) > .8f ? a->u : a->f)), nn = cross(side, hd); float L = (mo ? (T->h > 2 ? .15f : .11f) : .062f) * k, th = .0105f * k * (mo ? .85f : 1); V pa = add(a->ha[s], mul(hd, .030f * k));
      d = smin(caps(p, a->ha[s], pa, R * .56f, R * .62f), caps(p, add(pa, mul(side, .02f * k)), sub(pa, mul(side, .02f * k)), .016f * k, .016f * k), .02f);
      for (int g = 0; g < 4; g++) { float x = (g - 1.5f) * .0185f * k, cu = (mo ? .32f + .10f * sinf(S.t * 3 + g * 1.7f) : .18f); V b = add(add(pa, mul(side, x)), mul(hd, .012f)), c = add(add(b, mul(hd, L * .55f)), mul(side, x * .5f)), t2 = add(add(c, mul(hd, L * .45f)), mul(nn, L * cu)); d = smin(d, mn(caps(p, b, c, th, th * .9f), caps(p, c, t2, th * .9f, mo ? th * .25f : th * .7f)), .006f); }
      V tb = add(a->ha[s], mul(side, .026f * k)); d = smin(d, caps(p, tb, add(tb, add(mul(side, .022f * k), mul(hd, L * .5f))), th * 1.1f, th * .7f), .01f); if (d < r) { r = d; m = 5; } } }
  }
  if (a->pose == CROIX) { V c = add(a->ha[1], mul(a->u, .09f)); V q = sub(p, c); q = v(dot(q, a->r), dot(q, a->u), dot(q, a->f)); d = mn(box(q, .011f, .13f, .008f), box(v(q.x, q.y - .05f, q.z), .065f, .011f, .008f)); if (d < r) { r = d; m = 9; } }
  if (a->pose == TORCHE) { V q0 = add(a->ha[1], mul(a->f, .04f)); d = caps(p, q0, add(q0, mul(a->f, .13f)), .017f, .024f); if (d < r) { r = d; m = 9; } }
  if (a->pose == TELEPH) { d = caps(p, add(a->ha[1], mul(a->u, .05f)), sub(a->ha[1], mul(a->u, .06f)), .02f, .02f); if (d < r) { r = d; m = 9; } }
  d = caps(p, a->neck, a->head, R * (mo ? .72f : .92f), R * (mo ? .66f : .86f)); if (d < r) { r = d; m = T->hairT == 4 ? 0 : 2; }
  float h = a->HR; V q = sub(p, a->head); q = mul(v(dot(q, a->hr), dot(q, a->hu), dot(q, a->hf)), 1 / h); float hb = len(q) - (T->hairT == 3 ? 3.1f : (T->acc & A_CORNES ? 2.1f : (T->hairT == 1 ? 2.5f : 1.75f)));
  if (hb * h > .06f) { if (hb * h < r) { r = hb * h; m = 3; } }
  else {
    int pm; float e = tete(a, q, &pm) * h * .86f; if (e < r) { r = e; m = pm; } else if (pm == 2) r = smin(r, e, .012f);
    int H = T->hairT; float c = 9;
    V hq = v(q.x, q.y - .20f, q.z + .12f); float st = .009f * sinf(q.x * 74 + 5 * sinf(q.y * 5 + q.z * 4)) + .012f * sinf(q.x * 13 + q.z * 9 + q.y * 4);
    if (H == 0 || H == 1 || H == 5) {
      c = ell(hq, .86f, .92f, 1.02f) + st; float line = q.z - lerp(-.18f, .56f, smooth(-.05f, .62f, q.y)) - .05f * sinf(q.x * 21); c = smax(c, line, .05f); c = smax(c, -(q.y + (H == 1 ? .9f : .20f + .55f * cl(-q.z, 0, 1))), .06f);
      if (H == 5) c = mx(c, .10f - fabsf(sinf(q.x * 9 + q.z * 6)) * .24f);
      if (H == 1) { float yb = cl(-q.y, 0, 2.1f), w = .74f - .10f * yb; float l2 = mx(ell(v(q.x, 0, q.z + .30f + .10f * yb), w + .12f, 1, .52f), mx(q.y - .4f, -q.y - 2.0f + .15f * sinf(q.x * 13))) + st; l2 = smax(l2, q.z - .10f - .12f * fabsf(q.x), .08f); c = smin(c, l2 * .8f, .15f); }
    } else if (H == 3) {
      c = ell(hq, .87f, .93f, 1.04f) + st; c = smax(c, q.z - lerp(.25f, .72f, smooth(.2f, .9f, q.y)), .05f); float yb = cl(-q.y, 0, 3.f), wv = .07f * sinf(q.y * 2.3f + 1.7f);
      float l2 = mx(ell(v(q.x, 0, q.z + .18f), .86f - .06f * yb, 1, .72f), mx(q.y - .5f, -q.y - 2.6f + .4f * noise(v(q.x * 6, 2, q.z * 5)))) + st * 1.3f; l2 = smax(l2, -(len(v(q.x * 1.05f + .06f, 0, q.z - .85f)) - .74f), .08f); c = smin(c, l2 * .8f, .12f);
      static const float X[8] = {-.50f, -.38f, -.24f, -.10f, .10f, .30f, .42f, .55f}, LG[8] = {2.5f, 2.2f, 1.1f, 2.0f, .55f, 1.5f, 2.3f, 2.5f};
      for (int g = 0; g < 8; g++) { float x = X[g] + wv * (g & 1 ? 1 : -1), z = .86f - .5f * X[g] * X[g]; float dd = mn(caps(q, v(X[g] * .6f, .98f, .42f), v(x, .30f, z + .06f), .05f, .045f), caps(q, v(x, .30f, z + .06f), v(x * 1.15f, .30f - LG[g], z + .10f), .045f, .010f)); c = mn(c, dd + st * .4f); }
    } else if (H == 4) { V b = v(q.x, q.y - .12f, q.z + .18f); c = ell(b, 1.18f, 1.36f, 1.30f); c = smax(c, -ell(v(q.x, q.y + .02f, q.z - .75f), .84f, 1.12f, 1.35f), .06f); c = smin(c, ell(v(q.x, q.y + 1.15f, q.z + .05f), 1.35f, .42f, 1.05f), .25f); c += .025f * sinf(q.x * 8 + q.y * 5); }
    if (H != 2) { c *= h * .8f; if (c < r) { r = c; m = 3; } }
    float A = 9;
    if (T->acc & A_CASQ) { V b = v(q.x, q.y - .62f, q.z + .04f); A = mx(len(v(b.x, 0, b.z * .92f)) - .92f, fabsf(b.y) - .17f); A = smin(A, ell(v(b.x, b.y - .28f, b.z), 1.10f, .20f, 1.12f), .06f); float vis = mx(ell(v(b.x, b.y + .16f + .22f * mx(b.z - .7f, 0), b.z - .62f), .78f, .5f, .72f), fabsf(b.y + .16f + .28f * mx(b.z - .7f, 0)) - .025f); A = mn(A, vis); }
    if (T->acc & A_COIFFE) A = boxr(v(q.x, q.y - 1.02f - .12f * q.z, q.z - .15f), .46f, .13f, .10f, .05f);
    if (T->acc & A_LUN) { V s = v(fabsf(q.x) - .33f, q.y - .04f, q.z - .93f); A = mn(A, mx(fabsf(len(v(s.x, s.y, 0)) - .185f) - .014f, fabsf(s.z) - .02f)); A = mn(A, caps(v(fabsf(q.x), q.y, q.z), v(.52f, .07f, .92f), v(.83f, .07f, .0f), .015f, .015f)); A = mn(A, box(v(q.x, q.y - .07f, q.z - .95f), .14f, .014f, .014f)); }
    if (A < 8) { A *= h * .8f; if (A < r) { r = A; m = 9; } }
    if (T->acc & A_BARBE) { V b = v(q.x, q.y + .60f, q.z - .42f); float g = mx(ell(b, .58f, .46f, .52f), -ell(v(q.x, q.y + .555f, q.z - .95f), .24f, .055f, .3f)) + st; g = mx(g, q.y + .36f - .5f * fabsf(q.x)) * h * .8f; if (g < r) { r = g; m = 3; } }
  }
  if (T->acc & A_FUMEE) r = (r + .030f * (noise(add(mul(p, 11), v(0, -S.t * 1.4f, 0))) - .45f)) * .72f;
  *M = base + m; return r;
}

// ---------- décors ----------
#define U(e, mm) { float _d = (e); if (_d < r) { r = _d; m = mm; } }
enum { M_MUR = 1, M_SOL, M_PLAF, M_BOIS, M_PORTE, M_TAPIS, M_LAMPE, M_CADRE, M_DRAP, M_OREI, M_VITRE, M_TERRE, M_ARBRE, M_BITUME,
       M_CARO, M_VERRE, M_PNEU, M_PHARE, M_METAL, M_PIERRE, M_TOIT, M_BLANC, M_MIROIR, M_NOIR, M_ECRAN, M_BOUGIE, M_FLAMME, M_TELE, M_LAITON, M_PHOTO, M_ROUGE, M_FEU, M_TISSU, M_PAPIER, M_OUIJA, M_HORL, M_VITRAIL, M_LIVRE, M_STORE, M_GYRO, M_FONTE };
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
  if (S.fx & E_GYRO) U(boxr(v(q.x, q.y - 1.47f, q.z - .15f), .52f, .055f, .11f, .03f), M_GYRO)
  *mm = m; return r;
}
static float chaise(V q, int *m) { float b = box(v(q.x, q.y - .5f, q.z), .26f, .55f, .26f); *m = M_PORTE; if (b > .3f) return b; float d = boxr(v(q.x, q.y - .45f, q.z), .21f, .022f, .21f, .01f); d = mn(d, box(v(fabsf(q.x) - .185f, q.y - .22f, fabsf(q.z) - .185f), .018f, .23f, .018f)); d = mn(d, box(v(fabsf(q.x) - .185f, q.y - .74f, q.z - .19f), .018f, .30f, .018f)); return mn(d, box(v(q.x, fabsf(q.y - .82f) - .11f, q.z - .19f), .18f, .035f, .012f)); }
I float ease3(float x) { x = cl(x, 0, 1); return x * x * (3 - 2 * x); }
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
    V b = v(p.x + .8f, p.y - (S.fx & E_LIT ? S.monte : 0), p.z - 1.95f);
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
    if (S.fx & E_GYRO) { int k; float d = voiture(v(p.x + 1.75f, p.y, p.z - 1.0f), &k); U(d, k) }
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
    V q = v(p.x, p.y - .75f, p.z); float bb = box(v(q.x, q.y - .42f, q.z), .5f, .48f, .45f); if (bb > .2f) { U(bb, M_BOIS) break; }
    if (S.obj == 0) { float c = cosf(-.5f), s = sinf(-.5f); V k = v(q.x, q.y - .16f, q.z); k = v(k.x, c * k.y - s * k.z, s * k.y + c * k.z); U(boxr(k, .105f, .2f, .014f, .012f), M_NOIR) U(box(v(k.x, k.y, k.z + .012f), .094f, .185f, .004f), M_ECRAN) U(boxr(v(q.x, q.y - .05f, q.z - .11f), .09f, .05f, .05f, .02f), M_LAITON) }
    else if (S.obj == 1) { V k = q; U(boxr(v(k.x, k.y - .24f, k.z), .36f, .23f, .22f, .04f), M_CARO) U(boxr(v(k.x + .05f, k.y - .25f, k.z + .2f), .25f, .175f, .03f, .025f), M_TELE) U(cylZ(v(k.x - .28f, fabsf(k.y - .25f) - .07f, k.z + .22f), .03f, .02f), M_LAITON) U(caps(v(fabsf(k.x), k.y, k.z), v(.02f, .46f, 0), v(.22f, .66f, 0), .007f, .004f), M_METAL) }
    else if (S.obj == 2) { U(cylY(v(q.x, q.y - .01f, q.z), .15f, .012f), M_LAITON) U(cylY(v(q.x, q.y - .11f, q.z), .05f + .006f * sinf(atan2f(q.z, q.x) * 5), .11f) * .9f, M_BOUGIE) float fl = .012f * sinf(S.t * 9); U(caps(q, v(0, .235f, 0), v(.0f, .25f, 0), .004f, .004f), M_NOIR) U(caps(q, v(0, .265f, 0), v(fl, .335f, 0), .02f, .003f), M_FLAMME) }
    else if (S.obj == 3) { float c = cosf(-.22f), s = sinf(-.22f); V k = v(q.x, q.y - .24f, q.z); k = v(k.x, c * k.y - s * k.z, s * k.y + c * k.z); U(mx(boxr(k, .21f, .25f, .025f, .01f), -box(v(k.x, k.y, k.z + .03f), .165f, .205f, .02f)), M_LAITON) U(box(v(k.x, k.y, k.z), .17f, .21f, .012f), M_PHOTO) }
    else if (S.obj == 5) { V k = v(q.x, q.y - .27f, q.z); U(mn(boxr(k, .022f, .25f, .016f, .005f), boxr(v(k.x, k.y - .09f, k.z), .13f, .022f, .016f, .005f)), M_PORTE) U(boxr(v(q.x, q.y - .02f, q.z), .09f, .02f, .06f, .008f), M_PORTE) U(mn(caps(k, v(0, -.08f, -.022f), v(0, .10f, -.022f), .013f, .015f), mn(caps(v(fabsf(k.x), k.y, k.z), v(0, .07f, -.022f), v(.10f, .10f, -.022f), .009f, .006f), len(v(k.x, k.y - .135f, k.z + .024f)) - .02f)), M_LAITON) }
    else if (S.obj == 6) { U(boxr(v(q.x, q.y - .012f, q.z), .36f, .012f, .25f, .005f), M_OUIJA) float tx = .17f * sinf(S.t * 1.1f) + .05f * sinf(S.t * 2.9f), tz = .07f * sinf(S.t * .8f + 1); V k = v(q.x - tx, q.y - .045f, q.z - tz); U(mx(boxr(v(k.x * (1 + 2.6f * cl(k.z + .06f, 0, .2f)), k.y, k.z), .062f, .012f, .08f, .01f) * .7f, -(len(v(k.x, 0, k.z - .01f)) - .022f)), M_PORTE) }
    else if (S.obj == 7) { float c = cosf(-.35f), z = sinf(-.35f); V k = v(q.x, q.y - .12f, q.z); k = v(k.x, c * k.y - z * k.z, z * k.y + c * k.z); U(boxr(v(k.x, k.z, k.y), .30f, .010f, .22f, .003f) * .8f, M_PAPIER) U(boxr(v(q.x, q.y - .04f, q.z - .12f), .2f, .04f, .06f, .01f), M_LIVRE) }
    else if (S.obj == 8) { V k = v(q.x, q.y - .27f, q.z); U(mx(cylZ(k, .21f, .05f), -cylZ(v(k.x, k.y, k.z + .05f), .185f, .02f)), M_PORTE) U(cylZ(v(k.x, k.y, k.z + .02f), .186f, .02f), M_HORL) U(boxr(v(q.x, q.y - .035f, q.z), .2f, .035f, .07f, .01f), M_PORTE) }
    else if (S.obj == 9) { V k = v(fabsf(q.x), q.y - .42f, q.z); float d = mn(mn(box(v(k.x - .33f, k.y, fabsf(k.z) - .24f), .018f, .42f, .018f), box(v(k.x, fabsf(k.y) - .41f, fabsf(k.z) - .24f), .34f, .018f, .018f)), box(v(k.x - .33f, fabsf(k.y) - .41f, k.z), .018f, .018f, .25f)); U(d, M_PORTE) U(box(v(q.x, q.y - .42f, q.z - .245f), .33f, .42f, .008f), M_BOIS) U(boxr(v(q.x, q.y - .13f, q.z), .15f, .13f, .12f, .02f), M_BOIS) }
    else { V k = v(q.x, q.y, q.z); U(boxr(v(k.x, k.y - .09f, k.z), .2f, .09f, .14f, .01f), M_PORTE) float a = -S.porte * 1.9f, c = cosf(a), s = sinf(a); V l = v(k.x, k.y - .185f, k.z - .14f); l = v(l.x, c * l.y - s * l.z, s * l.y + c * l.z); U(boxr(v(l.x, l.y - .02f, l.z + .14f), .2f, .025f, .14f, .01f), M_PORTE) U(cylZ(v(k.x, k.y - .1f, k.z + .14f), .025f, .012f), M_LAITON) }
  } break;
  case CUISINE: {
    U(2.3f - fabsf(p.x), M_MUR) U(2.9f - p.z, M_MUR) U(p.z + 2.8f, M_MUR) U(p.y, M_SOL) U(2.6f - p.y, M_PLAF)
    if (p.z > 1.6f) { U(boxr(v(p.x + .55f, p.y - .43f, p.z - 2.6f), 1.75f, .43f, .3f, .01f), M_BOIS) U(boxr(v(p.x + .55f, p.y - .88f, p.z - 2.58f), 1.77f, .02f, .33f, .008f), M_METAL)
      float cx = p.x + .55f; cx -= .58f * cl(roundf(cx / .58f), -2, 2); U(boxr(v(cx, p.y - .42f, p.z - 2.29f), .26f, .33f, .012f, .006f), M_PORTE) U(len(v(cx - .2f, p.y - .62f, p.z - 2.27f)) - .018f, M_LAITON)
      float o = S.porte; U(box(v(fabsf(p.x + .1f) - 1.25f, p.y - 1.75f, p.z - 2.74f), .48f, .36f, .15f), M_BOIS) { V c = v(p.x + 1.83f, p.y - 1.39f, p.z - 2.57f); U(porteSDF(c, .47f, .72f, o * 1.8f), M_PORTE) c = v(.68f - (p.x - .0f) + .47f, p.y - 1.39f, p.z - 2.57f); U(porteSDF(c, .47f, .72f, o * 1.5f), M_PORTE) }
      U(boxr(v(p.x - 1.86f, p.y - .92f, p.z - 2.5f), .36f, .92f, .36f, .05f), M_BLANC) U(box(v(p.x - 1.86f, p.y - 1.22f, p.z - 2.13f), .36f, .008f, .012f), M_NOIR) U(caps(p, v(1.58f, 1.0f, 2.10f), v(1.58f, 1.16f, 2.10f), .013f, .013f), M_METAL)
      U(box(v(p.x + .1f, p.y - 1.65f, p.z - 2.89f), .5f, .42f, .03f), M_BOIS) U(box(v(p.x + .1f, p.y - 1.65f, p.z - 2.87f), .45f, .37f, .03f), M_VITRE) U(caps(p, v(-.1f, .9f, 2.72f), v(-.1f, 1.12f, 2.72f), .015f, .015f), M_METAL) U(caps(p, v(-.1f, 1.12f, 2.72f), v(-.1f, 1.10f, 2.55f), .015f, .012f), M_METAL) }
    else U(2.04f - p.z, M_BOIS)
    V t = v(p.x + 1.45f, p.y, p.z - .7f); U(boxr(v(t.x, t.y - .74f, t.z), .5f, .022f, .75f, .01f), M_BOIS) U(box(v(fabsf(t.x) - .43f, t.y - .36f, fabsf(t.z) - .66f), .03f, .36f, .03f), M_BOIS) U(cylY(v(t.x, t.y - .775f, t.z + .3f), .11f, .008f), M_BLANC)
    if (!(S.fx & E_CHAISE)) { int k; float d = chaise(v(t.z - .1f, p.y, -(t.x - .72f)), &k); U(d, k) } U(cylY(v(p.x, p.y - 2.52f, p.z - .6f), .2f, .05f), M_LAMPE)
  } break;
  case SALON: {
    U(2.6f - fabsf(p.x), M_MUR) U(3.1f - p.z, M_MUR) U(p.z + 2.9f, M_MUR) U(p.y, M_SOL) U(2.7f - p.y, M_PLAF)
    V c = v(p.x + .75f, p.y, p.z - 2.45f); if (box(v(c.x, c.y - .45f, c.z), 1.1f, .5f, .5f) < .25f) { float d = boxr(v(c.x, c.y - .25f, c.z), 1.0f, .16f, .42f, .06f); d = smin(d, boxr(v(c.x, c.y - .56f, c.z - .34f), 1.0f, .32f, .13f, .09f), .04f); d = smin(d, boxr(v(fabsf(c.x) - .95f, c.y - .38f, c.z), .12f, .26f, .43f, .08f), .03f); d = mn(d, boxr(v(fabsf(c.x) - .42f, c.y - .43f, c.z + .05f), .40f, .08f, .36f, .06f)); U(d, M_TISSU) } else U(box(v(c.x, c.y - .45f, c.z), 1.1f, .5f, .5f), M_TISSU)
    U(cylY(v(p.x - 1.0f, p.y - .02f, p.z - 2.75f), .15f, .02f), M_LAITON) U(cylY(v(p.x - 1.0f, p.y - .75f, p.z - 2.75f), .014f, .75f), M_LAITON) U(cylY(v(p.x - 1.0f, p.y - 1.62f, p.z - 2.75f), .2f - (p.y - 1.62f) * .4f, .14f) * .85f, M_LAMPE)
    V b = v(p.x - 2.05f, p.y, p.z - 2.8f); float by = p.y - .42f * roundf(p.y / .42f); U(mx(box(v(b.x, b.y - 1.05f, b.z), .5f, 1.05f, .25f), -box(v(b.x, by, b.z + .1f), .45f, .185f, .3f)), M_BOIS) { float bx = b.x - .058f * roundf(b.x / .058f), id = hash3(roundf(b.x / .058f), floorf(p.y / .42f + .5f), 2); if (fabsf(b.x) < .43f && b.y > .2f && b.y < 2.05f) U(box(v(bx, by + .19f - .13f * (.75f + .3f * id), b.z - .05f), .024f, .13f * (.75f + .3f * id), .12f), M_LIVRE) }
    U(box(v(p.x + .75f, p.y - 1.62f, p.z - 3.08f), .42f, .28f, .02f), M_CADRE) U(mn(box(v(p.x - .35f, p.y - 1.72f, p.z - 3.07f), .022f, .19f, .02f), box(v(p.x - .35f, p.y - 1.78f, p.z - 3.07f), .11f, .022f, .02f)), M_PORTE)
    U(mx(box(v(p.x + 2.6f, p.y - 1.5f, p.z - .7f), .06f, .7f, .55f), -box(v(p.x + 2.6f, p.y - 1.5f, p.z - .7f), .2f, .64f, .49f)), M_BOIS) U(box(v(p.x + 2.6f, p.y - 1.5f, p.z - .7f), .015f, .65f, .5f), M_VITRE)
    U(mx(boxr(v(p.x + .5f, p.y - .36f, p.z - 1.35f), .5f, .03f, .28f, .02f), -9), M_BOIS) U(box(v(fabsf(p.x + .5f) - .44f, p.y - .17f, fabsf(p.z - 1.35f) - .22f), .025f, .17f, .025f), M_BOIS)
  } break;
  case GRENIER: {
    float ax = fabsf(p.x); U((3.25f - p.y - ax * .95f) * .72f, M_BOIS) U(2.7f - ax, M_BOIS) U(5.6f - p.z, M_BOIS) U(p.z + 3.f, M_BOIS) U(p.y, M_SOL)
    float zc = p.z - 1.5f * roundf(p.z / 1.5f); U(mx(fabsf(3.13f - p.y - ax * .95f) * .72f - .07f, fabsf(zc) - .06f), M_PORTE) U(box(v(p.x, p.y - 2.35f, zc), 1.0f, .06f, .05f), M_PORTE)
    U(box(v(p.x, p.y - 1.45f, p.z - 5.58f), .38f, .38f, .04f), M_PORTE) U(box(v(p.x, p.y - 1.45f, p.z - 5.55f), .32f, .32f, .04f), M_VITRE)
    U(boxr(v(p.x + 1.65f, p.y - .3f, p.z - 2.1f), .5f, .3f, .34f, .02f), M_PORTE) U(boxr(v(p.x + 1.75f, p.y - .78f, p.z - 2.2f), .3f, .18f, .25f, .01f), M_CADRE) U(boxr(v(p.x - 1.75f, p.y - .27f, p.z - 3.3f), .42f, .27f, .36f, .01f), M_CADRE) U(boxr(v(p.x - 1.9f, p.y - .22f, p.z - .9f), .3f, .22f, .3f, .01f), M_CADRE)
    { V d0 = v(p.x + 1.4f, p.y, p.z - 4.2f); float d = mx(ell(v(d0.x, d0.y - .55f, d0.z), .48f, 1.05f, .42f), -p.y) + .012f * sinf(d0.x * 17 + d0.z * 9); U(d * .8f, M_OREI) } { int k; V q = v(p.x - 1.35f, p.y - .04f, p.z - 2.3f); float an = .10f * sinf(S.t * 1.6f), c = cosf(an), z = sinf(an); q = v(q.x, c * q.y - z * q.z, z * q.y + c * q.z); float d = chaise(v(q.x, q.y, q.z), &k); U(d, k) }
    V B = v(p.x - S.bulb, p.y, p.z - 1.4f); U(len(v(B.x, B.y - 2.05f, B.z)) - .055f, M_LAMPE) U(caps(v(p.x, p.y, p.z - 1.4f), v(0, 3.2f, 0), v(S.bulb, 2.1f, 0), .007f, .007f), M_NOIR)
  } break;
  case EGLISE: {
    float ax = fabsf(p.x); U(3.4f - ax, M_PIERRE) U(9.f - p.z, M_PIERRE) U(p.z + 4.f, M_PIERRE) U(p.y, M_SOL) U((6.4f - len(v(p.x * .9f, p.y - 1.5f, 0))) * .9f, M_PIERRE)
    float zc = p.z - 2.8f * roundf((p.z - .8f) / 2.8f) - .8f; U(cylY(v(ax - 2.55f, p.y - 2.5f, zc), .24f + .08f * smooth(3.4f, 4.2f, p.y) + .08f * smooth(.35f, .1f, p.y), 3.f) * .9f, M_PIERRE)
    if (p.z < 5.4f && p.z > -3) { float zb = p.z - .95f * roundf(p.z / .95f); U(mn(boxr(v(ax - 1.55f, p.y - .42f, zb), .72f, .03f, .17f, .01f), mn(boxr(v(ax - 1.55f, p.y - .66f, zb - .2f), .72f, .24f, .02f, .01f), box(v(fabsf(ax - 1.55f) - .70f, p.y - .42f, zb), .03f, .42f, .2f))), M_BOIS) }
    U(boxr(v(p.x, p.y - .1f, p.z - 7.4f), 2.1f, .1f, 1.2f, .02f), M_PIERRE) U(boxr(v(p.x, p.y - .68f, p.z - 7.5f), .95f, .48f, .38f, .02f), M_BLANC)
    U(mn(box(v(p.x, p.y - 3.1f, p.z - 8.88f), .09f, 1.15f, .06f), box(v(p.x, p.y - 3.55f, p.z - 8.88f), .62f, .09f, .06f)), M_PORTE) for (int i = 0; i < 1; i++) { float x = ax - .68f; U(cylY(v(x, p.y - 1.34f, p.z - 7.5f), .035f, .18f), M_BOUGIE) U(caps(v(x, p.y, p.z - 7.5f), v(0, 1.55f, 0), v(.006f * sinf(S.t * 11), 1.65f, 0), .017f, .003f), M_FLAMME) }
    U(box(v(ax - 3.38f, p.y - 3.2f, zc - 1.4f), .03f, 1.0f, .34f), M_VITRAIL)
  } break;
  case BUREAU: {
    U(2.5f - fabsf(p.x), M_MUR) U(3.0f - p.z, M_MUR) U(p.z + 2.9f, M_MUR) U(p.y, M_SOL) U(2.7f - p.y, M_PLAF)
    U(boxr(v(p.x + .1f, p.y - .74f, p.z - 1.75f), .95f, .025f, .42f, .01f), M_BOIS) U(boxr(v(fabsf(p.x + .1f) - .72f, p.y - .36f, p.z - 1.78f), .2f, .36f, .36f, .01f), M_BOIS) U(box(v(p.x + .1f, p.y - .45f, p.z - 2.1f), .9f, .27f, .02f), M_BOIS)
    U(box(v(p.x + .45f, p.y - .785f, p.z - 1.7f), .15f, .02f, .2f), M_PAPIER) U(box(v(p.x - .15f, p.y - .775f, p.z - 1.62f), .11f, .008f, .15f), M_PAPIER) U(cylY(v(p.x - .72f, p.y - .78f, p.z - 1.85f), .08f, .015f), M_LAITON) U(caps(p, v(.72f, .78f, 1.85f), v(.60f, 1.12f, 1.80f), .012f, .012f), M_LAITON) U(ell(v(p.x - .56f, p.y - 1.13f, p.z - 1.76f), .17f, .07f, .08f) * .8f, M_FONTE)
    { float y = p.y - .44f * cl(roundf((p.y - .26f) / .44f), 0, 2) - .26f; float x = fabsf(p.x - 1.85f) - .27f; U(boxr(v(p.x - 1.85f, p.y - .70f, p.z - 2.72f), .56f, .70f, .27f, .015f), M_METAL) U(boxr(v(x, y, p.z - 2.45f), .24f, .19f, .015f, .008f), M_METAL) U(box(v(x, y + .02f, p.z - 2.425f), .07f, .012f, .012f), M_NOIR) }
    U(box(v(p.x + .5f, p.y - 1.62f, p.z - 2.97f), .72f, .5f, .02f), M_STORE) U(cylY(v(p.x, p.y - 2.62f, p.z - .4f), .24f, .04f), M_LAMPE) U(box(v(p.x - .85f, p.y - 1.75f, p.z - 2.98f), .24f, .31f, .015f), M_PAPIER)
  } break;
  }
  if (S.fx & E_CHAISE && S.set != OBJET) { float u = ease3(S.u); V c = v(p.x - lerp(-1.15f, .95f, u), p.y, p.z - 1.25f); int k; float an = .8f * sinf(u * 3), cc = cosf(an), ss = sinf(an); float d = chaise(v(cc * c.x - ss * c.z, c.y, ss * c.x + cc * c.z), &k); U(d, k) }
  if (S.fx & (E_LEVE | E_SIEGE) && S.set != OBJET) { int k; float a = .10f * sinf(S.t * 2.1f) * (S.monte > .02f), ca = cosf(a), sa = sinf(a); V q = v(p.x - .35f, p.y - S.monte, p.z - 1.75f); float d = chaise(v(ca * q.x - sa * q.y, sa * q.x + ca * q.y, q.z), &k); U(d * .95f, k) }
  if (S.fx & E_TERRE && p.y < .5f) for (int i = 0; i < 5; i++) { static const float tx[5] = {-.05f, .42f, -.42f, .20f, -.30f}, tz[5] = {.55f, .10f, .05f, -.42f, 1.05f}, tr[5] = {.24f, .19f, .17f, .15f, .14f};
    float g = ease3(S.u * 5.5f - i * .75f); if (g < .03f) continue; float R = tr[i] * (.4f + .6f * g); V q = v(p.x - tx[i], p.y, p.z - tz[i]); float b = len(q) - R * 1.3f; if (b > .2f) { U(b, M_TERRE) continue; }
    float rr = sqrtf(q.x * q.x + q.z * q.z), an = atan2f(q.z, q.x), rj = rr / (1 + .45f * (noise(v(2.2f * cosf(an) + i * 7, 2.2f * sinf(an), i)) - .5f)), hx = R * .85f * g * powf(mx(1 - rj / R, 0), 1.35f) + (.022f * fbm(mul(p, 22)) - .004f) * smooth(R * 1.12f, R * .8f, rj) - .006f * smooth(R * .9f, R * 1.1f, rj); U((q.y - hx) * .55f, M_TERRE) }
  if (S.fx & E_VOLE) for (int i = 0; i < 6; i++) {
    float g = hash3(i, 3, S.seed), an = S.t * (1.1f + g) + i * 1.05f; V c = v(p.x - (.95f + .3f * g) * cosf(an), p.y - 1.15f - .55f * sinf(S.t * 1.3f + i * 2) - .12f * i, p.z - 1.35f - .75f * sinf(an)); float b = len(c) - .3f; if (b > .15f) { U(b, M_LIVRE) continue; }
    float a = S.t * 3 + i, ca = cosf(a), sa = sinf(a); c = v(ca * c.x - sa * c.y, sa * c.x + ca * c.y, c.z); if (i % 3 == 0) U(boxr(c, .13f, .03f, .09f, .008f), M_LIVRE) else if (i % 3 == 1) U(ell(c, .08f, .13f, .08f) * .8f, M_BLANC) else U(cylY(c, .11f, .008f), M_BLANC)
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
  float r = 1, t = .03f + .06f * hash3(p.x * 997, p.y * 991, p.z * 983); int m; for (int i = 0; i < 22 && t < L; i++) { float h = map(add(p, mul(d, t)), &m); if (h < .002f) return 0; r = mn(r, 11 * h / t); t += cl(h, .035f, 1.1f); } return r;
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
    const Actor *a = &S.a[(m - 100) / 10]; const Type *T = a->t; int k = m % 10, mo = MON(a->type); float g = T->mon;
    V o = sub(p, a->chest); V l = v(dot(o, a->r), dot(o, a->u), dot(o, a->f)); V lp = v(l.x * 1.0f, l.y, l.z); float hh = T->h / 1.75f;
    if (k == 0 || k == 1) {
      R.c = k ? T->pants : T->top; V w = mul(lp, 1 / hh); float x = w.x, y = w.y; int av = w.z > 0;
      n->x += (fbm(v(x * 7, y * 5, w.z * 7)) - .5f) * .55f; n->y += (fbm(v(x * 6 + 9, y * 9, w.z * 6)) - .5f) * .45f; *n = norm(*n); R.c = mul(R.c, .75f + .35f * noise(mul(lp, 60)));
      if (!k && av && T->acc & (A_VESTE | A_BLOUSE)) { float V0 = (y + .20f) * .36f; if (y > -.20f && fabsf(x) < V0) { R.c = v(.50f, .50f, .47f); if (fabsf(x) < .020f + .012f * cl(-y * 3, 0, 1) && T->acc & A_VESTE) R.c = a->type == 8 ? v(.05f, .008f, .008f) : v(.12f, .03f, .03f); if (a->type == 8) R.c = mul(R.c, .55f); } else if (fabsf(fabsf(x) - V0 - .018f) < .016f && y > -.24f) R.c = mul(R.c, 1.5f); if (T->acc & A_BLOUSE && fabsf(x - .11f) < .045f && fabsf(y + .02f) < .05f) R.c = mul(R.c, .75f); }
      if (T->acc & A_BADGE) { if (!k && av) { if (fabsf(x) < .006f) R.c = mul(R.c, .4f); float bx = x + .095f, by = y - .015f; if (bx * bx + by * by * .7f < .00062f) { R.c = v(.62f, .50f, .20f); R.sp = .9f; R.gl = 24; } if (fabsf(fabsf(x) - .095f) < .042f && fabsf(y + .055f) < .042f) R.c = mul(R.c, fabsf(y + .02f) < .006f ? .4f : .82f); } float py = y + .235f * 1.75f; if (py > .0f && py < .058f) { R.c = v(.018f, .016f, .016f); R.sp = .10f; if (fabsf(x) < .03f && av) { R.c = v(.45f, .37f, .17f); } } }
      if (T->acc & A_COL && !k) { if (y > .148f && av && fabsf(x) < .036f) R.c = v(.72f, .72f, .68f); else if (av && fabsf(x) < .007f) { float b = y / .045f; b -= floorf(b); if (b < .3f) { R.c = v(.10f, .10f, .10f); R.sp = .6f; } } if (a->type == 17 && av && fabsf(x) < .05f && y > .02f) R.c = v(.60f, .60f, .57f); }
      if (T->acc & A_PYJ) { float b = x / .036f; b -= floorf(b); R.c = b < .35f ? mul(v(.16f, .20f, .30f), .9f) : R.c; }
      if (T->acc & A_SALE) { float d = fbm(v(p.x * 0 + x * 6, y * 5, w.z * 6)); R.c = mul(R.c, .22f + 1.0f * smooth(.30f, .62f, d)); R.c = mix(R.c, v(.055f, .022f, .014f), .75f * smooth(.54f, .72f, fbm(v(x * 9 + 4, y * 7, w.z * 9)))); R.c = mul(R.c, lerp(.45f, 1, smooth(-1.15f, -.5f, y))); }
      if (T->hairT == 2) { float z = fabsf(noise(v(x * 20, y * 12, w.z * 20)) - .5f); R.c = mul(R.c, .55f + 1.5f * z); R.sp = a->type == 6 ? .05f : .22f; R.gl = 14; }
      return R;
    }
    if (k == 3) { R.c = T->hair; if (T->hairT == 4) { n->x += (fbm(mul(lp, 9)) - .5f) * .5f; *n = norm(*n); R.c = mul(R.c, .7f + .5f * noise(mul(lp, 70))); } else { R.c = mul(R.c, .45f + .9f * noise(v(l.x * 170, l.y * 14, l.z * 170))); R.sp = T->hairT == 3 ? .30f : .10f; R.gl = 18; } return R; }
    V q = mul(sub(p, a->head), 1 / a->HR); q = v(dot(q, a->hr), dot(q, a->hu), dot(q, a->hf)); V s = v(fabsf(q.x), q.y, q.z);
    if (k == 9) {
      if (a->pose == CROIX && len(sub(p, a->ha[1])) < .3f) { R.c = v(.30f, .20f, .09f); R.sp = .7f; R.gl = 24; return R; }
      if (a->pose == TORCHE && len(sub(p, a->ha[1])) < .3f) { R.c = v(.03f, .03f, .03f); R.sp = .5f; if (dot(sub(p, a->ha[1]), a->f) > .165f) R.e = v(3, 2.8f, 2.3f); return R; }
      if (a->pose == TELEPH && len(sub(p, a->ha[1])) < .13f) { R.c = v(.02f, .02f, .022f); R.sp = .6f; return R; }
      if (T->acc & A_CASQ) { R.c = q.y < .52f ? v(.012f, .012f, .014f) : v(.028f, .038f, .075f); R.sp = q.y < .52f ? .8f : .08f; R.gl = 30; if (q.x * q.x + (q.y - .70f) * (q.y - .70f) < .020f && q.z > 0) { R.c = v(.60f, .48f, .20f); R.sp = .8f; } if (q.y < .56f && q.y > .49f) R.c = v(.30f, .24f, .10f); return R; }
      if (T->acc & A_CORNES) { R.c = mul(v(.10f, .075f, .055f), .5f + .8f * noise(v(q.x * 9, q.y * 30, q.z * 9))); R.sp = .3f; return R; }
      if (T->acc & A_COIFFE) { R.c = v(.60f, .60f, .58f); if (fabsf(q.x) < .13f && fabsf(q.y - 1.05f) < .035f) R.c = v(.4f, .04f, .04f); if (fabsf(q.x) < .035f && fabsf(q.y - 1.05f) < .11f) R.c = v(.4f, .04f, .04f); return R; }
      R.c = v(.025f, .022f, .02f); R.sp = .8f; return R;
    }
    if (k == 4) { R.c = mo || a->type == 6 ? mul(T->skin, .7f) : v(.022f, .019f, .017f); R.sp = .35f; R.gl = 20; return R; }
    if (k == 7) { R.c = mul(v(.045f, .006f, .005f), mo ? .45f : 1); R.sp = .25f; return R; }
    if (k == 8) { R.c = mo ? mul(v(.30f, .25f, .15f), .45f + .7f * noise(mul(q, 13))) : v(.46f, .43f, .37f); R.sp = .45f; R.gl = 30; return R; }
    if (k == 6) {
      V E = norm(sub(s, v(.33f, .045f, .66f))); float lk = a->type >= 6 ? 0 : .10f * sinf(S.t * .9f); if (q.x < 0) lk = -lk; float dx = E.x - lk * .8f, dy = E.y, ir = sqrtf(dx * dx + dy * dy); R.sp = .85f; R.gl = 70;
      if (T->eyes == 1) { R.c = mul(v(.52f, .53f, .50f), .65f + .4f * noise(mul(E, 6))); if (ir < .42f) R.c = mul(R.c, .72f); if (ir < .15f) R.c = mul(R.c, .5f); R.e = mul(v(.10f, .11f, .10f), .9f); if (a->type == 6) { R.c = v(.02f, .02f, .02f); R.e = mul(v(.75f, .80f, .82f), smooth(.42f, .05f, ir)); } }
      else if (T->eyes == 3) { R.c = v(.02f, .006f, .004f); if (ir < .55f) R.e = mul(v(1.1f, .26f, .03f), 1 - ir * 1.3f); if (fabsf(dx) < .05f && fabsf(dy) < .5f) R.e = v(0, 0, 0); }
      else { R.c = v(.50f, .47f, .43f); R.c = mix(R.c, v(.42f, .16f, .13f), .55f * smooth(.55f, .95f, ir)); if (ir < .42f) R.c = ir > .37f ? v(.03f, .025f, .02f) : (ir < .17f ? v(.004f, .004f, .004f) : mul(a->type & 1 ? v(.10f, .13f, .11f) : v(.13f, .075f, .035f), .6f + .8f * noise(mul(E, 26)))); if (E.y > .42f) R.c = mul(R.c, .55f); }
      return R;
    }
    // peau
    R.c = T->skin; R.sp = .16f; R.gl = 14; V sk = k == 5 ? mul(lp, 11) : q; R.c = mul(R.c, .86f + .28f * noise(mul(sk, 6))); n->x += (noise(mul(sk, 22)) - .5f) * .16f; n->y += (noise(add(mul(sk, 22), v(7, 3, 1))) - .5f) * .16f;
    if (g > .5f) {
      float v1 = fabsf(noise(mul(sk, 3.4f)) - .5f), v2 = fabsf(noise(add(mul(sk, 6.5f), v(5, 1, 8))) - .5f); if (a->type != 6 && a->type != 18) { R.c = mix(R.c, v(.10f, .075f, .13f), .60f * smooth(.055f, .0f, v1)); R.c = mix(R.c, v(.09f, .03f, .03f), .45f * smooth(.035f, 0, v2)); }
      R.c = mix(R.c, mul(v(.10f, .085f, .05f), a->type == 6 || a->type == 18 ? .2f : 1), .55f * smooth(.52f, .74f, fbm(mul(sk, 2.6f)))); n->x += (fbm(mul(sk, 9)) - .5f) * .7f; n->z += (fbm(add(mul(sk, 9), v(3, 9, 2))) - .5f) * .7f; R.sp = a->type == 6 ? .05f : .22f; R.gl = 22;
      if (a->type == 18) { R.c = mul(R.c, .5f + 2.2f * v1); R.sp = .5f; }
    } *n = norm(*n);
    if (k == 5) return R;
    if (T->acc & A_FELE) { float c1 = fabsf(noise(mul(q, 2.3f)) - .5f), c2 = fabsf(noise(add(mul(q, 4.1f), v(2, 7, 4))) - .5f); if (c1 < .012f || (c2 < .012f && q.x > 0)) R.c = v(.02f, .015f, .012f); R.sp = .7f; R.gl = 40; float my = q.y + .56f; if (q.z > .3f && q.x * q.x / .03f + my * my / .008f < 1) R.c = v(.22f, .02f, .02f); if (q.z > .3f) { float cx = s.x - .46f, cy = q.y + .20f; R.c = mix(R.c, v(.45f, .16f, .13f), .45f * smooth(.05f, .0f, cx * cx + cy * cy)); } }
    float ex = s.x - .33f, ey = q.y - .04f, eo = ex * ex + ey * ey * 1.1f; if (q.z > .2f) {
      if (T->eyes == 2) { R.c = mul(R.c, smooth(.030f, .150f, eo)); if (eo < .012f && q.z < .78f) { R.sp = 0; float gx = ex * ex + (ey - .01f) * (ey - .01f); if (gx < .0009f && !(T->acc & A_FELE && q.x > 0)) R.e = v(.40f, .42f, .40f); } }
      else R.c = mul(R.c, lerp(1, smooth(.0f, .10f, eo), g > .5f ? .72f : (g > .2f ? .34f : .22f)));
      if (T->eyes == 0) {
        float cx = s.x - .47f, cy = q.y + .24f; R.c = add(R.c, mul(v(.075f, -.004f, -.006f), smooth(.07f, 0, cx * cx + cy * cy)));
        float wy = a->pose == PEUR || a->pose == FUIT ? .33f + .10f * (.5f - s.x) : .285f - .06f * fabsf(s.x - .32f); if (fabsf(q.y - wy) < .030f - .016f * s.x && s.x > .13f && s.x < .56f && noise(v(q.x * 60, q.y * 24, 0)) > .22f) R.c = mix(R.c, mul(T->hair, .8f), .85f);
        float my = q.y + .553f; if (s.x < .23f && fabsf(my) < .075f && q.z > .55f && (T->pants.x < 9)) { float lp2 = smooth(.075f, .03f, fabsf(my) + s.x * s.x * .7f); R.c = mix(R.c, a->type == 1 || a->type == 15 ? v(.36f, .12f, .11f) : v(.40f, .20f, .16f), .7f * lp2); }
        if (a->type == 0 || a->type == 12 || a->type == 16) R.c = mix(R.c, mul(T->hair, 1.6f), .28f * smooth(-.38f, -.62f, q.y) * noise(mul(q, 70)));
      }
      if (T->mouth == 3 && a->type != 6) { float my = q.y + .60f, mm = q.x * q.x * 3 + my * my; R.c = mix(R.c, v(.05f, .012f, .010f), .8f * smooth(.22f, .05f, mm)); if (a->type >= 19 && fbm(v(q.x * 9, q.y * 1.5f, 1)) > .5f && q.y < -.55f && s.x < .32f) R.c = mix(R.c, v(.06f, .035f, .02f), .6f); }
      if (T->mouth == 1 && a->type == 8) { float my = q.y + .56f - .55f * s.x * s.x; R.c = mix(R.c, v(.10f, .012f, .010f), .85f * smooth(.16f, .08f, fabsf(my) + (s.x > .55f ? s.x - .55f : 0))); }
    }
    if (g > .2f && g < .4f) { float w = sinf(q.y * 34 + 2 * sinf(q.x * 5)) * smooth(.35f, .6f, q.y) + sinf((s.x + q.y * .5f) * 40) * smooth(.45f, .6f, s.x) * (q.y > -.6f); R.c = mul(R.c, .92f + .08f * w); n->y += .22f * w; *n = norm(*n); }
    return R;
  }
  switch (m) {
  case M_MUR:
    if (st == HOPITAL) { float c = carreau(fabsf(n->x) > .5f ? p.z : p.x, p.y, .2f); R.c = p.y < 1.4f ? v(.30f, .48f, .43f) : v(.62f, .66f, .60f); R.c = mul(R.c, .55f + .45f * c); R.sp = .35f; R.gl = 40; }
    else if (st == BAIN) { float c = carreau(fabsf(n->x) > .5f ? p.z : p.x, p.y, .16f); R.c = mul(v(.42f, .58f, .57f), .4f + .6f * c); R.sp = .45f; R.gl = 50; }
    else if (st == MAISON) { float y = p.y / .2f; y -= floorf(y); R.c = mul(v(.36f, .36f, .40f), (.45f + .55f * smooth(0, .18f, y)) * (.7f + .5f * fbm(mul(p, 3)))); }
    else { float a = (fabsf(n->x) > .5f ? p.z : p.x), s = a / .11f; s -= floorf(s); V A = v(.20f, .22f, .18f), B = v(.15f, .17f, .145f); if (st == HOTEL) { A = v(.27f, .085f, .07f); B = v(.20f, .06f, .05f); } if (st == CHAMBRE) { A = v(.20f, .21f, .25f); B = v(.155f, .165f, .205f); } if (st == ASCENSEUR) { A = B = v(.22f, .20f, .18f); } if (st == CUISINE) { A = v(.26f, .25f, .17f); B = v(.22f, .21f, .14f); } if (st == SALON) { A = v(.20f, .15f, .11f); B = v(.15f, .11f, .085f); } if (st == BUREAU) { A = B = v(.26f, .27f, .24f); } if (st == CHAMBRE && S.obj == 1) { A = B = v(.42f, .46f, .43f); } if (st == OBJET) { A = v(.22f, .17f, .17f); B = v(.17f, .13f, .14f); }
      R.c = s < .5f ? A : B; float dx = a / .22f, dy = p.y / .3f; dx -= floorf(dx) + .5f; dy -= floorf(dy) + .5f; if (dx * dx + dy * dy < .025f) R.c = mul(R.c, 1.35f); if (p.y < .95f && st != OBJET && st != ASCENSEUR) { R.c = mul(v(.24f, .13f, .07f), .8f + .4f * noise(v(a * 30, p.y * 2, 0))); float q = a / .5f; q -= floorf(q); if (q < .03f || p.y > .90f) R.c = mul(R.c, .5f); } }
    R.c = mul(R.c, .55f + .6f * fbm(v(p.x * 1.3f, p.y * .8f, p.z * 1.3f))); break;
  case M_SOL: if (st == CUISINE && S.fx & E_VISAGE) R.c = mul(v(.27f, .255f, .23f), .55f + .6f * fbm(mul(p, 2.5f))); else if (st == CUISINE) { int k = ((int)(floorf(p.x / .33f) + floorf(p.z / .33f))) & 1; R.c = mul(k ? v(.32f, .30f, .24f) : v(.13f, .11f, .09f), (.45f + .55f * carreau(p.x, p.z, .33f)) * (.6f + .6f * fbm(mul(p, 3)))); R.sp = .25f; R.gl = 40; }
    else if (st == EGLISE) { R.c = mul(v(.24f, .22f, .19f), (.45f + .55f * carreau(p.x, p.z, .7f)) * (.55f + .6f * fbm(mul(p, 3)))); R.sp = .2f; }
    else if (st == BUREAU || (st == CHAMBRE && S.obj == 1)) { R.c = mul(v(.30f, .33f, .31f), (.6f + .4f * carreau(p.x, p.z, .5f)) * (.7f + .4f * fbm(mul(p, 2)))); R.sp = .4f; R.gl = 40; }
    else if (st == HOPITAL || st == BAIN) { float a = floorf(p.x / .4f) + floorf(p.z / .4f); int k = ((int)a) & 1; R.c = mul(k ? v(.55f, .57f, .53f) : v(.16f, .22f, .21f), .5f + .5f * carreau(p.x, p.z, .4f)); R.sp = .55f; R.gl = 60; }
    else if (st == CAVE) { R.c = mul(v(.26f, .23f, .20f), .5f + .7f * fbm(mul(p, 4))); R.sp = .1f; } else if (st == ASCENSEUR) { R.c = mul(v(.12f, .11f, .11f), .7f + .5f * noise(mul(p, 40))); R.sp = .3f; }
    else { R.c = v(.34f, .19f, .10f); planche(p, &R.c); R.sp = .28f; R.gl = 30; if ((st == COULOIR || st == HOTEL) && fabsf(p.x) < .62f) { R.sp = 0; float q = fabsf(p.x), zz = p.z / .5f; zz -= floorf(zz) + .5f; R.c = q > .52f ? v(.24f, .17f, .08f) : (q * 1.6f + fabsf(zz) < .42f ? v(.085f, .035f, .03f) : v(.115f, .028f, .026f)); R.c = mul(R.c, .75f + .4f * noise(mul(p, 60))); }
      if (st == SALON && fabsf(p.x + .4f) < 1.4f && fabsf(p.z - 1.1f) < .95f) { R.sp = 0; float ex = 1.4f - fabsf(p.x + .4f), ez = .95f - fabsf(p.z - 1.1f), e = mn(ex, ez); R.c = e < .07f ? v(.16f, .12f, .07f) : (e < .16f ? v(.10f, .03f, .03f) : mix(v(.17f, .045f, .04f), v(.10f, .07f, .05f), .5f + .5f * sinf(p.x * 14) * sinf(p.z * 14))); R.c = mul(R.c, .7f + .5f * noise(mul(p, 60))); }
      if (st == CHAMBRE) { float dx = (p.x - .9f) / 1.1f, dz = (p.z + .2f) / .9f, q = dx * dx + dz * dz; if (q < 1) { R.sp = 0; R.c = S.obj == 1 ? v(.30f, .33f, .31f) : (q > .82f ? v(.24f, .19f, .13f) : (q > .5f ? v(.16f, .065f, .06f) : v(.13f, .11f, .10f))); R.c = mul(R.c, .75f + .4f * noise(mul(p, 60))); } } } break;
  case M_PLAF: R.c = mul(v(.40f, .39f, .36f), .5f + .6f * fbm(mul(p, 1.7f))); break;
  case M_BOIS: R.c = mul(v(.27f, .15f, .08f), .6f + .6f * noise(v(p.x * 22, p.y * 5, p.z * 22))); R.sp = .15f; break;
  case M_PORTE: R.c = mul(st == HOPITAL ? v(.40f, .52f, .52f) : (st == HOTEL ? v(.30f, .16f, .07f) : v(.33f, .17f, .09f)), .65f + .5f * noise(v(p.x * 26, p.y * 2.5f, p.z * 26))); R.sp = .2f; break;
  case M_LAMPE: { V c = st == HOPITAL || st == BAIN || st == ASCENSEUR ? v(.9f, 1.05f, 1.0f) : v(1.3f, .85f, .45f); R.e = mul(c, 2.2f * S.fl); if (S.fx & E_ROUGE) R.e = mul(v(2, .2f, .1f), S.fl); R.c = v(.5f, .5f, .5f); } break;
  case M_CADRE: R.c = mul(v(.42f, .33f, .22f), .3f + .8f * fbm(mul(p, 9))); break;
  case M_DRAP: { float a = p.x / .24f, b = p.z / .24f; int k = ((int)(floorf(a) + floorf(b))) & 1; R.c = st == BAIN ? v(.60f, .62f, .58f) : (S.obj == 1 ? v(.46f, .48f, .46f) : (k ? v(.17f, .10f, .095f) : v(.21f, .135f, .12f))); R.c = mul(R.c, .7f + .4f * noise(mul(p, 9))); } break;
  case M_OREI: R.c = v(.62f, .61f, .58f); break;
  case M_VITRE: { float a, b; if (st == MAISON) { a = p.x; b = p.y; } else { a = p.z; b = p.y; } int bar; if (st == CUISINE) { int b2 = fabsf(p.x + .1f) < .02f || fabsf(p.y - 1.65f) < .02f; if (b2 == 0) R.e = mul(v(.16f, .25f, .45f), .7f + .5f * noise(v(p.x * 3, p.y * 3, 1))); R.c = v(.05f, .05f, .05f); break; }
      if (st == SALON || st == GRENIER) { float a0 = st == SALON ? p.z - .7f : p.x, b0 = p.y - (st == SALON ? 1.5f : 1.45f); if (fabsf(a0) > .02f && fabsf(b0) > .02f) R.e = mul(v(.20f, .32f, .56f), .8f); R.c = v(.05f, .05f, .05f); break; }
      if (st == MAISON) { float x = fabsf(p.x) - 1.95f, y = p.y - (p.y > 2.2f ? 3.05f : 1.5f); if (p.y > 4.f) { x = p.x; y = p.y - 4.55f; } bar = fabsf(x) < .03f || fabsf(y) < .03f; int id = (p.x > 0) + 2 * (p.y > 2.2f); float on = p.y > 4 ? 1.5f * (S.t > S.dur * .4f) : (id == 1 ? 1.2f : (id == 2 ? .9f : .06f)); R.e = bar ? v(0, 0, 0) : mul(p.y > 4 ? v(1.3f, .16f, .08f) : v(1.3f, .72f, .28f), on * S.fl * (.7f + .5f * noise(mul(p, 3)))); }
      else if (st == CAVE) R.e = mul(v(1.2f, .75f, .4f), .8f); else { bar = fabsf(a - .4f) < .025f || fabsf(b - 1.5f) < .025f; R.e = bar ? v(0, 0, 0) : mul(v(.35f, .55f, .95f), .8f + .5f * noise(v(a * 2, b * 2, 3))); } R.c = v(.05f, .05f, .06f); R.sp = .6f; } break;
  case M_TERRE: if (st <= HOTEL || st == CHAMBRE || st == CUISINE || st == SALON) { R.c = mul(v(.115f, .070f, .040f), .45f + 1.1f * noise(mul(p, 34))); break; } R.c = mix(v(.14f, .12f, .08f), v(.13f, .18f, .09f), smooth(.35f, .65f, fbm(mul(p, 1.4f)))); R.c = mul(R.c, .55f + .8f * noise(mul(p, 17))); if ((st == FORET || st == MAISON) && fabsf(p.x + .3f * sinf(p.z * .6f)) < .7f) R.c = mix(R.c, v(.27f, .22f, .16f), .6f); n->x += (noise(mul(p, 14)) - .5f) * .5f; n->z += (noise(add(mul(p, 14), v(9, 0, 0))) - .5f) * .5f; *n = norm(*n); break;
  case M_ARBRE: R.c = mul(v(.20f, .16f, .13f), .4f + .9f * noise(v(p.x * 14, p.y * 2.5f, p.z * 14))); n->y += (noise(v(p.x * 9, p.y * 5, p.z * 9)) - .5f) * .5f; *n = norm(*n); break;
  case M_BITUME: { R.c = mul(v(.12f, .12f, .13f), .7f + .6f * noise(mul(p, 45))); R.sp = S.fx & E_PLUIE ? .9f : .25f; R.gl = 30; float z = p.z / 3; z -= floorf(z); if (fabsf(p.x) < .06f && z < .5f) R.c = v(.6f, .58f, .5f); if (fabsf(fabsf(p.x) - 2.95f) < .06f) R.c = v(.55f, .54f, .48f); } break;
  case M_CARO: R.c = st == ROUTE || st == MAISON ? S.cart : v(.16f, .11f, .08f); if (S.fx & E_GYRO && st != OBJET) { float z = p.z - (st == ROUTE ? 2.6f : 1.0f); R.c = fabsf(z - .15f) < .95f && p.y < .92f ? v(.42f, .42f, .41f) : v(.02f, .025f, .05f); } R.sp = .8f; R.gl = 60; break;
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
  case M_TISSU: R.c = mul(v(.16f, .10f, .075f), .6f + .6f * noise(mul(p, 80))); R.c = mul(R.c, .7f + .5f * fbm(mul(p, 4))); break;
  case M_LIVRE: { float h = hash3(floorf(p.x / .058f + .5f), floorf(p.y / .42f + .5f), 8); R.c = h < .3f ? v(.16f, .05f, .04f) : (h < .6f ? v(.05f, .09f, .07f) : v(.17f, .13f, .08f)); R.c = mul(R.c, .7f + .4f * noise(mul(p, 40))); } break;
  case M_PAPIER: { R.c = v(.44f, .41f, .33f); float x = p.x, y = S.set == OBJET ? (p.y - .75f) * 1.2f + p.z * .3f : (S.set == BUREAU && p.y > 1 ? p.y - 1.75f : p.z - 1.65f); float a = x / .098f, l = y / .021f; if (S.set == OBJET) { float yy = p.y - .87f; if (yy > .115f && yy < .165f) { float b = x / .036f; b -= floorf(b); if (b > .15f && fabsf(x) < .26f) R.c = v(.03f, .03f, .03f); } else if (x < -.02f && x > -.26f && yy > -.09f && yy < .095f) { R.c = mul(v(.22f, .21f, .19f), .4f + 1.0f * fbm(v(x * 16, yy * 16, 2))); float ex = x + .14f, ey = yy - .02f; if (ex * ex + ey * ey * .7f < .0016f) R.c = v(.03f, .03f, .03f); } else { l -= floorf(l); if (yy < .10f && l < .45f && fabsf(x) < .27f && noise(v(p.x * 90, floorf(y / .021f), 0)) > .25f) R.c = v(.13f, .12f, .11f); } } else { l = y / .035f; l -= floorf(l); a = fabsf(x - (p.y > 1 ? .85f : 0)); if (l < .35f && noise(v(p.x * 60, floorf(y / .035f), 0)) > .3f) R.c = mul(R.c, .35f); } R.c = mul(R.c, .7f + .4f * fbm(mul(p, 7))); } break;
  case M_OUIJA: { R.c = mul(v(.30f, .19f, .09f), .65f + .5f * noise(v(p.x * 9, 0, p.z * 45))); float x = p.x, z = p.z; int ink = 0; for (int i = 0; i < 2; i++) { float R0 = .42f + i * .085f, d = sqrtf(x * x + (z + .30f - .0f) * (z + .30f)), an = atan2f(x, z + .30f) / .115f; float f = an - floorf(an) - .5f; int id = floorf(an); if (fabsf(d - R0) < .023f && fabsf(an) < 6.5f) { float a = f * .115f * R0, b = d - R0; float s1 = hash3(id, i, 5), s2 = hash3(id, i, 6); if (fabsf(fabsf(a) - .010f * (s1 > .3f)) < .0036f && fabsf(b) < .017f) ink = 1; if (fabsf(b - (s2 - .5f) * .024f) < .0034f && fabsf(a) < .013f) ink = 1; } } float cx = fabsf(x) - .28f, cz = z - .17f; float c = sqrtf(cx * cx + cz * cz); if (fabsf(c - .032f) < .0035f) ink = 1; if (fabsf(z + .185f) < .012f && fabsf(x) < .16f) { float b = x / .034f; b -= floorf(b); if (b > .25f && b < .72f) ink = 1; } if (mx(fabsf(x) - .335f, fabsf(z) - .225f) > 0 && mx(fabsf(x) - .341f, fabsf(z) - .231f) < 0) ink = 1; if (ink) R.c = v(.018f, .012f, .008f); R.sp = .3f; } break;
  case M_HORL: { float x = p.x, y = p.y - 1.02f, d = sqrtf(x * x + y * y), an = atan2f(x, y); R.c = mul(v(.46f, .42f, .32f), .75f + .4f * fbm(mul(p, 9))); float h = an / .5236f; h -= roundf(h); if (d > .140f && d < .170f && fabsf(h) < .07f) R.c = v(.02f, .02f, .02f); float A1 = 1.63f + S.t * .002f, A2 = .73f; V dd = v(x, y, 0); float t1 = x * sinf(A1) + y * cosf(A1), w1 = fabsf(x * cosf(A1) - y * sinf(A1)), t2 = x * sinf(A2) + y * cosf(A2), w2 = fabsf(x * cosf(A2) - y * sinf(A2)); if ((t1 > -.02f && t1 < .09f && w1 < .0085f) || (t2 > -.02f && t2 < .14f && w2 < .005f) || d < .012f) R.c = v(.01f, .01f, .01f); float A3 = floorf(S.t * 1.f) * .10472f, t3 = x * sinf(A3) + y * cosf(A3), w3 = fabsf(x * cosf(A3) - y * sinf(A3)); if (t3 > -.03f && t3 < .15f && w3 < .002f) R.c = v(.3f, .02f, .02f); (void)dd; } break;
  case M_VITRAIL: { float a = p.z / .17f, b = p.y / .25f; float h = hash3(floorf(a), floorf(b), 3); a -= floorf(a); b -= floorf(b); R.c = v(.02f, .02f, .02f); if (a > .1f && b > .08f) R.e = mul(h < .33f ? v(.10f, .16f, .42f) : (h < .66f ? v(.34f, .06f, .06f) : v(.26f, .20f, .07f)), .7f); } break;
  case M_STORE: { float b = p.y / .06f; b -= floorf(b); R.c = v(.30f, .29f, .25f); R.e = b < .22f ? v(.16f, .24f, .40f) : v(0, 0, 0); R.c = mul(R.c, .5f + .5f * b); } break;
  case M_GYRO: { int on = (int)floorf(S.t * 5) & 1; float x = S.set == ROUTE ? p.x - 1.35f : p.x + 1.75f; R.e = (x > 0) == on ? (x > 0 ? v(3.4f, .10f, .08f) : v(.08f, .25f, 3.6f)) : v(.05f, .02f, .06f); } break;
  case M_FONTE: R.c = v(.03f, .07f, .045f); R.sp = .6f; if (n->y < -.4f) R.e = v(1.4f, 1.1f, .6f); break;
  }
  if (m == M_SOL && S.fx & E_EAU) { float x = p.x - .25f, z = p.z - .75f, d = x * x * .8f + z * z + .35f * (fbm(v(p.x * 2.2f, 0, p.z * 2.2f)) - .5f); if (d < .55f) { R.c = mul(R.c, .30f); R.sp = 1.6f; R.gl = 120; n->x += .06f * sinf(p.x * 24 + S.t * 3); n->z += .06f * sinf(p.z * 21 + S.t * 2.6f); *n = norm(*n); } }
  if (m == M_SOL && S.fx & E_VISAGE) { float x = (p.x - .05f) / .72f, y = (p.z - .55f) / .92f, g = smooth(.05f, .75f, S.u); float o = x * x + y * y; if (o < 1.3f) { float d = fbm(v(x * 3.2f, y * 3.2f, 3)); x += .10f * (noise(v(y * 3, 1, 7)) - .5f); y += .06f * x + .08f * (d - .5f); float s1 = fabsf(x), f = .22f * smooth(1.15f, .55f, x * x * 1.7f + y * y);
    float ex = (s1 - .27f) / .15f, ey = (y - .16f) / .10f; f += .95f * expf(-(ex * ex + ey * ey) * 1.1f); f += .55f * expf(-(powf((s1 - .27f) / .22f, 2) + powf((y - .33f + .25f * s1) / .045f, 2))); f += .40f * expf(-(powf((s1 - .085f) / .05f, 2) + powf((y + .13f) / .05f, 2))) + .22f * expf(-powf((s1 - .07f) / .035f, 2)) * (y > -.12f && y < .16f);
    float mx2 = x / .22f, my2 = (y + .40f - .10f * x) / (.075f + .05f * x); f += .95f * expf(-(mx2 * mx2 + my2 * my2) * 1.2f); f += .38f * expf(-(powf((s1 - .42f) / .11f, 2) + powf((y + .22f) / .24f, 2))); f += .30f * expf(-powf((x * x * 1.9f + y * y - .82f) / .16f, 2)); f *= .45f + 1.0f * d;
    R.c = mix(R.c, v(.020f, .012f, .008f), cl(1.25f * f * g, 0, .92f)); } }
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
    if (m >= 100) { float f = powf(1 - fabsf(dot(n, d)), 3); int mo = MON(S.a[(m - 100) / 10].type); col = add(col, mul(mo ? v(.10f, .13f, .17f) : v(.11f, .14f, .19f), f * .42f * ao)); }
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
  /*CUISINE*/ {{.5,1.55,-2.5},{.55,0,.9},{1.15,0,1.75},{-.4,0,1.75},{-.35,0,.55},{-.72,.47,.75},{0,1.2,2.4},.6,.95,0},
  /*SALON*/   {{.4,1.55,-2.6},{.75,0,.9},{1.75,0,2.0},{-1.75,0,.3},{1.45,0,.35},{-.75,.52,2.05},{-.2,1.2,2.6},.7,.95,0},
  /*GRENIER*/ {{0,1.55,-2.7},{.25,0,.7},{.1,0,4.2},{-.75,0,3.0},{-.75,0,.9},{1.35,.52,2.2},{0,1.2,3.4},.4,1.0,0},
  /*EGLISE*/  {{0,1.6,-3.6},{.1,0,-.4},{.0,.2,6.5},{-.45,0,3.4},{-.6,0,.5},{1.4,.48,.95},{0,2.0,7.5},.4,1.05,0},
  /*BUREAU*/  {{.4,1.55,-2.6},{.55,0,.35},{-.1,0,2.45},{1.75,0,1.2},{-.85,0,.45},{-.1,.47,2.32},{0,1.1,1.9},.6,.95,0},
};
static V CO, CR, CU, CF; static float FOV, POUSSE = 0, BESOIN = 0; static int MESURE = 0;
static float ease(float x) { x = cl(x, 0, 1); return x * x * (3 - 2 * x); }
static void frame_setup(int f) {
  const Scene *C = &SC[S.set]; float t = S.t = f / 24.f * 1.f, u = S.u; float s1 = hash3(S.seed, 1, 1) - .5f, s2 = hash3(S.seed, 2, 1) - .5f;
  // vacillement
  S.fl = 1; if (S.fx & E_FLICK) { float n = noise(v(t * 9, S.seed, 0)), k = noise(v(t * 23, 5, S.seed)); S.fl = n < .36f ? .06f : (k < .35f ? .45f : 1.08f); }
  if (S.fx & E_NOIR) { if (u > .45f) S.fl = 0; else if (u > .32f) S.fl *= noise(v(t * 30, 1, 1)) > .5f; }
  S.porte = S.fx & E_PORTE ? .04f + .96f * ease((u - .15f) / .7f) : 0; S.bulb = .35f * sinf(t * 1.5f);
  for (int i = 0; i < S.na; i++) if (S.a[i].spot == 2 && (S.set == COULOIR || S.set == HOPITAL || S.set == HOTEL || S.set == CHAMBRE || S.set == ASCENSEUR) && !(S.fx & E_PORTE)) S.porte = S.set == CHAMBRE ? .55f : .8f;
  S.monte = S.fx & E_LIT ? .62f * ease3(u * 1.7f - .12f) + .035f * sinf(t * 5) * (u > .3f) : S.fx & E_LEVE ? .74f * ease3(u * 1.25f - .10f) + .02f * sinf(t * 2.3f) * (u > .3f) : 0;
  // acteurs
  for (int i = 0; i < S.na; i++) {
    Actor *a = &S.a[i]; float tm = t + S.off; V p = a->spot == 0 ? C->A : a->spot == 1 ? C->B : a->spot == 2 ? C->C : C->E; float yaw = 3.14159f; a->on = 1; a->refl = S.set == BAIN && a->spot == 2;
    if (S.set == OBJET && a->spot == 0) p = C->B;
    if (a->spot == 2 && a->t->h > 2 && S.set <= HOTEL) p.z = 7.9f;            // trop grand pour l'encadrement
    if (a->spot == 2 && S.set == CHAMBRE && S.cam == CHOCZ) p = v(1.35f, 0, 1.7f); // sort de l'armoire
    V to = sub(C->H, p); yaw = atan2f(to.x, to.z) + (!MON(a->type) ? .25f * (hash3(S.seed, i, 4) - .5f) : 0); if (S.set == BAIN) yaw = a->spot == 2 ? 0 : (a->spot == 0 && i == 0 ? 0 : yaw);
    if (S.set == FORET || S.set == ROUTE || S.set == CIMETIERE || S.set == MAISON) if (a->spot == 0) p.x += s1 * .5f;
    if (a->pose == DOS || a->pose == MARCHE) yaw = S.set == BAIN ? 0 : .12f * s2; if (a->pose == MARCHE) p.z += (S.set == BAIN || S.set == ASCENSEUR || S.set == CHAMBRE ? .12f * mn(tm, 6) : 4.5f * (1 - expf(-tm / 6))) - .5f;
    if (a->pose == FUIT) { p.z -= mn(1.3f * tm, C->out ? 2.8f : 2.2f) - (C->out ? 2.f : (S.set == CHAMBRE || S.set == BAIN || S.set == ASCENSEUR ? .3f : 2.f)); }
    if (a->pose == APPROCHE) { float L = len(to), k = mn(.55f * tm * (C->out ? 1.3f : 1), L * .55f); p = add(p, mul(norm(v(to.x, 0, to.z)), k)); if (S.set == CAVE && a->spot == 2) p.y = mx(p.y - .75f * k * 1.f, 0); }
    if (a->pose == LEVITE) { float e = ease3(u * 1.3f); p = S.set == CHAMBRE ? v(-.8f, .70f + .75f * e + .03f * sinf(t * 1.4f), 1.0f) : v(p.x, .35f + .85f * e, p.z - .6f); }
    if (a->pose == CONVULSE) p = S.set == CHAMBRE ? v(-.8f, .64f + .04f * fabsf(sinf(t * 9)), 1.0f) : v(p.x, .16f, p.z - .5f);
    if (a->pose == MUR) { float X = S.set == CHAMBRE ? 2.36f : (S.set == HOPITAL || S.set == COULOIR || S.set == HOTEL ? 1.25f : 2.2f); p = v(X, .55f + .42f * t, S.set == CHAMBRE ? .9f : 2.2f); yaw = 0; }
    if ((a->pose == PRIE || a->pose == CROIX || a->pose == TORCHE) && a->spot != 0 && S.na > 1 && i > 0) { V q = sub(S.a[0].pos, p); yaw = atan2f(q.x, q.z); }
    if (a->pose == ASSIS) { p = C->seat; if (i > 0 && S.set == CHAMBRE) p = v(-1.25f, .64f, 1.0f); if (S.set == OBJET) p = S.obj == 9 ? v(0, 1.02f, .02f) : v(.0f, .5f, 1.4f); else if (S.fx & (E_LEVE | E_SIEGE)) { p = v(.35f, .47f + S.monte, 1.72f); yaw = 3.14159f + .1f * s2; } } if (a->pose == COUCHE) p = S.set == CHAMBRE ? v(-.8f, .72f + (S.fx & E_LIT ? S.monte : 0), 1.0f) : v(p.x, .12f, p.z - .3f);
    if (a->pose == CONVULSE) { // la caméra vise la position moyenne : seul le corps est secoué
      V mt = v(0, 0, 0), mb = mt; for (int j = 0; j < 64; j++) { build(a, p, yaw, j * .0973f); mt = add(mt, a->head); mb = add(mb, a->pelv); }
      a->ct = mul(mt, 1 / 64.f); a->cb = mul(mb, 1 / 64.f); if (S.set == CHAMBRE) { float dy = .64f + .025f - p.y; a->ct.y += dy; a->cb.y += dy; }
    }
    build(a, p, yaw, tm + i * 1.3f); if (a->pose != CONVULSE) { a->ct = a->head; a->cb = a->pelv; } if (S.fx & E_APPARAIT && MON(a->type) && u < .42f) a->on = 0;
    if (S.fx & E_NOIR && MON(a->type) && u < .45f) a->on = 0;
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
  case CAVE: S.amb = v(.085f, .095f, .125f); S.fogc = v(.012f, .013f, .018f); S.fog = .05f; S.amb = mul(S.amb, .60f); lumiere(v(-.3f + S.bulb, 2.3f, .9f), X(warm, .55f * 1.9f * fl), .2f, 1, 1); lumiere(v(.95f, 3.4f, 4.4f), X(v(1.5f, .95f, .5f), .8f), .45f, 0, 1); lumiere(v(0, 2.4f, -2.6f), v(.20f, .28f, .42f), .12f, 0, 0); break;
  case MAISON: S.amb = v(.075f, .10f, .16f); S.fogc = v(.05f, .072f, .11f); S.fog = .036f; S.vfog = .09f; lumiere(v(-12, 15, -4), X(moon, 1.7f), 0, 1, 0); lumiere(v(1.95f, 1.5f, 5.7f), X(warm, 1.1f * fl), .4f, 0, 1); lumiere(v(-1.95f, 3.05f, 5.7f), X(warm, .8f * fl), .5f, 0, 1); break;
  case BAIN: S.amb = v(.13f, .17f, .18f); S.fogc = v(.012f, .02f, .02f); S.fog = .03f; warm = R ? warm : v(1.15f, 1.35f, 1.2f); lumiere(v(0, 2.2f, 1.4f), X(warm, 1.35f * fl), .35f, 1, 1); lumiere(v(.6f, 2.2f, -1.6f), X(R ? warm : v(.5f, .62f, .75f), .7f * (.3f + .7f * fl)), .25f, 0, 0); break;
  case CIMETIERE: S.amb = v(.075f, .11f, .15f); S.fogc = v(.055f, .085f, .105f); S.fog = .045f; S.vfog = .17f; lumiere(v(-12, 14, 14), X(moon, 1.7f), 0, 1, 0); lumiere(v(4, 6, -8), X(R ? warm : v(.38f, .55f, .62f), .75f), 0, 0, 0); break;
  case ASCENSEUR: S.amb = v(.11f, .12f, .13f); S.fogc = v(.008f, .009f, .012f); S.fog = .07f; warm = R ? warm : v(1.25f, 1.25f, 1.05f); lumiere(v(0, 2.3f, .1f), X(warm, 1.15f * fl), .3f, 1, 0); lumiere(v(0, 2.2f, 5.f), X(v(.5f, .7f, 1.f), .5f * (noise(v(t * 12, 8, 1)) > .4f)), .3f, 0, 1); break;
  case CUISINE: S.amb = v(.075f, .085f, .10f); S.fogc = v(.010f, .012f, .016f); S.fog = .04f; lumiere(v(0, 2.35f, .6f), X(warm, 1.05f * fl), .30f, 1, 1); lumiere(v(-.1f, 1.7f, 2.4f), v(.22f, .36f, .70f), .5f, 0, 0); lumiere(v(.8f, 2.f, -2.3f), v(.20f, .25f, .36f), .2f, 0, 0); break;
  case SALON: S.amb = v(.065f, .072f, .095f); S.fogc = v(.010f, .011f, .016f); S.fog = .045f; lumiere(v(1.0f, 1.62f, 2.45f), X(warm, 1.35f * fl), .42f, 1, 1); lumiere(v(-2.3f, 1.8f, .1f), v(.36f, .58f, 1.05f), .20f, 1, 0); lumiere(v(.6f, 2.f, -2.4f), v(.24f, .27f, .36f), .18f, 0, 0); break;
  case GRENIER: S.amb = v(.055f, .062f, .085f); S.fogc = v(.010f, .011f, .016f); S.fog = .06f; lumiere(v(S.bulb, 1.93f, 1.4f), X(warm, 1.15f * fl), .30f, 1, 1); lumiere(v(0, 1.5f, 5.2f), v(.35f, .55f, .95f), .22f, 0, 1); lumiere(v(0, 1.9f, -2.4f), v(.18f, .22f, .32f), .2f, 0, 0); break;
  case EGLISE: S.amb = v(.055f, .062f, .080f); S.fogc = v(.014f, .015f, .020f); S.fog = .040f; S.vfog = .03f; lumiere(v(-.68f, 1.75f, 7.35f), X(warm, 1.0f * (.8f + .3f * noise(v(t * 7, 1, 1)))), .22f, 0, 1); lumiere(v(.68f, 1.75f, 7.35f), X(warm, 1.0f * (.8f + .3f * noise(v(t * 8, 5, 1)))), .22f, 0, 1); lumiere(v(-3.0f, 4.4f, 1.5f), v(.55f, .75f, 1.25f), .045f, 1, 0); lumiere(v(.8f, 2.6f, -3.4f), X(warm, .32f), .10f, 0, 0); break;
  case BUREAU: S.amb = v(.075f, .085f, .095f); S.fogc = v(.012f, .014f, .017f); S.fog = .035f; lumiere(v(.56f, 1.03f, 1.72f), X(v(1.6f, 1.2f, .7f), .8f * fl), .8f, 0, 1); lumiere(v(0, 2.45f, .4f), X(R ? warm : v(.75f, .90f, .88f), .85f * fl), .22f, 1, 0); lumiere(v(.8f, 1.9f, -2.5f), v(.22f, .26f, .34f), .2f, 0, 0); break;
  case OBJET: S.amb = v(.075f, .085f, .12f); S.fogc = v(.012f, .012f, .018f); S.fog = .05f; if (S.obj == 0) lumiere(v(0, 1.02f, -.28f), X(v(.6f, .85f, 1.3f), .9f), 1.5f, 1, 1); else if (S.obj == 1) lumiere(v(0, 1.05f, -.5f), X(v(.65f, .85f, 1.1f), 1.1f * (.7f + .5f * noise(v(t * 17, 0, 0)))), .9f, 1, 1); else if (S.obj == 2) lumiere(v(.012f * sinf(t * 9), 1.13f, -.06f), X(v(1.9f, 1.0f, .38f), 1.2f * (.8f + .4f * noise(v(t * 8, 0, 0)))), 1.f, 1, 1); else lumiere(v(-.5f, 1.7f, -.6f), X(warm, 1.35f * fl), .8f, 1, 0);
    lumiere(v(.9f, 1.9f, -1.2f), X(R ? warm : v(.6f, .5f, .5f), .45f), .4f, 0, 0); lumiere(v(-1.8f, 2.4f, 1.8f), v(.22f, .34f, .62f), .3f, 0, 0); break;
  }
  float ec = 0; if (S.fx & E_ECLAIR) { float q = u * 1.0f; ec = expf(-powf((q - .22f) * 26, 2)) + .8f * expf(-powf((q - .30f) * 34, 2)) + .9f * expf(-powf((q - .72f) * 30, 2)); S.amb = add(S.amb, mul(v(.55f, .65f, .9f), ec)); S.fogc = add(S.fogc, mul(v(.25f, .3f, .42f), ec)); S.sky = add(S.sky, mul(v(.5f, .55f, .8f), ec)); }
  if (S.fx & E_GYRO) { int on = (int)floorf(t * 5) & 1; V g = S.set == ROUTE ? v(1.35f, 1.9f, 2.5f) : (S.set == MAISON ? v(-1.75f, 1.9f, .8f) : v(-1.8f, 1.8f, -1.6f)); lumiere(g, on ? v(2.2f, .10f, .08f) : v(.10f, .28f, 2.6f), .05f, 0, 1); }
  for (int i = 0; i < S.na; i++) if (S.a[i].pose == TORCHE && S.a[i].on && S.nl < 9) { Actor *a = &S.a[i]; Light *L = &S.L[S.nl++]; memset(L, 0, sizeof *L); L->p = add(a->ha[1], mul(a->f, .22f)); L->c = v(2.0f, 1.85f, 1.5f); L->fall = .10f; L->shadow = 1; L->spot = 1; L->glow = 1; L->d = norm(add(a->f, add(mul(a->r, .22f * sinf(t * 1.1f)), v(0, -.10f + .06f * sinf(t * .8f), 0)))); L->ca = .95f; L->cb = .84f; }
  // caméra
  int foc = 0; for (int i = 0; i < S.na; i++) if (MON(S.a[i].type)) foc = i; const Actor *A = S.na ? &S.a[S.cam == MONSTRE || S.cam == CHOCZ ? foc : 0] : 0;
  V H = C->H, T = C->T; if (S.set == OBJET) { H.z = S.obj == 1 ? -1.9f : (S.obj == 9 ? -1.75f : -1.45f); if (S.obj == 6) { H.y = 1.55f; H.z = -.95f; T.y = .78f; } if (S.obj == 9) T.y = 1.15f; } H.x += s1 * C->lat * .9f; if (A) { T = add(mul(A->ct, .55f), mul(A->cb, .45f)); if (S.na > 1 && S.cam != MONSTRE && S.cam != CHOCZ && S.cam != GROS && S.cam != SUIT) T = add(mul(T, .68f), mul(add(mul(S.a[1].ct, .6f), mul(S.a[1].cb, .4f)), .32f)); if (S.set == OBJET && S.cam != MONSTRE && S.cam != CHOCZ && S.cam != GROS) T = C->T; if (A->refl) T = v(.15f, 1.6f, 1.77f); }
  FOV = C->fov; V P = H, D = sub(T, H); float e = ease(u) * .5f + u * .5f, sg = s2 > 0 ? 1 : -1;
  switch (S.cam) {
  case AVANCE: P = add(H, mul(D, .03f + .37f * e)); break;
  case RECULE: P = add(H, mul(D, .42f - .38f * e)); break;
  case TRAVEL: P = add(H, mul(D, .14f)); P.x += sg * C->lat * (1.6f * e - .8f); break;
  case ORBITE: { float L = len(v(D.x, 0, D.z)) * .72f, a = atan2f(-D.x, -D.z) + sg * (C->out ? .8f : .4f) * (e - .5f); P = v(T.x + sinf(a) * L, lerp(1.3f, 1.8f, e), T.z + cosf(a) * L); if (S.set == OBJET) P.y = 1.25f; if (!C->out) P.x = cl(P.x, -1.05f, 1.05f); } break;
  case PLONGEE: P = add(H, mul(D, .18f + .12f * e)); P.y = C->out ? 4.6f - .8f * e : (S.set == OBJET ? 1.9f - .2f * e : 2.32f); break;
  case CONTRE: P = add(H, mul(D, .10f + .2f * e)); P.y = S.set == OBJET ? .86f : .32f; T.y += .15f; break;
  case GROS: if (A && !A->refl) { V fr = A->pose == COUCHE ? norm(v(.35f, .75f, -.75f)) : A->pose == LEVITE || A->pose == CONVULSE ? norm(v(.80f, .42f, -.62f)) : A->pose == MUR ? norm(v(-.8f, .1f, -.6f)) : norm(add(A->f, mul(A->r, sg * .38f))); float L = lerp(.92f, .62f, e) * (A->t->h > 2 ? 1.1f : 1); T = A->ct; T.y -= A->HR * .25f; P = add(T, mul(fr, L)); P.y += .04f; if (S.set == BAIN && A->spot == 0) { P = v(.42f, 1.60f, -.35f + .2f * e); T = v(-.02f, 1.60f, 1.77f); } FOV = 1.15f; } else P = add(H, mul(D, .3f + .25f * e)); break;
  case SUIT: if (A) { P = add(A->chest, add(mul(A->f, -1.55f - .2f * e), mul(A->r, sg * .32f))); P.y += .32f; T = add(A->ct, mul(A->f, 3.f)); T.y -= .2f; if (!C->out) P.z = mx(P.z, C->H.z); } break;
  case SUBJ: P = H; P.z += (C->out ? 1.1f : (H.z < -2.6f ? .8f : .25f)) * t; P.y += .035f * sinf(t * 6.2f); P.x += .03f * sinf(t * 3.1f); T = A ? T : C->T; if (P.z > T.z - 1.6f) P.z = T.z - 1.6f; break;
  case MONSTRE: P = add(H, mul(D, len(D) > 3.5f ? .42f + .2f * e : .12f + .2f * e)); if (A && !A->refl) T = add(mul(A->ct, .8f), mul(A->cb, .2f)); FOV *= 1.05f; break;
  case CHOCZ: { float z = 1 - expf(-t * 7); if (A) { T = A->ct; T.y -= .03f; V dir = norm(sub(A->refl ? v(T.x, T.y, 1.8f) : T, H)); float L = len(sub(T, H)); if (A->refl) { T = v(.3f, 1.62f, 1.77f); P = add(H, mul(sub(T, H), .5f * z)); } else P = add(H, mul(dir, mx(L - .66f, 0) * z + mn(t * .05f, .12f))); if (S.nl < 9) lumiere(add(P, v(.10f, -.42f, 0)), mul(v(.85f, .95f, 1.0f), .55f * (noise(v(t * 21, 4, 4)) > .3f ? 1 : .25f)), 1.1f, 0, 0); } else P = add(H, mul(D, .5f * z)); FOV *= 1 + .18f * z; } break;
  }
  float hh = S.fx & (E_TREMBLE) ? 2.1f : 1.f; if (S.cam == CHOCZ) hh += 6 * expf(-t * 3); if (S.cam == SUBJ) hh += .8f;
  P.x += .012f * hh * (noise(v(t * 1.6f, 0, S.seed)) - .5f) * 2; P.y += .012f * hh * (noise(v(t * 1.9f, 9, S.seed)) - .5f) * 2; float pr = mn(len(sub(T, P)) / 2.2f, 1); T.x += .035f * pr * hh * (noise(v(t * 2.1f * (hh > 2 ? 4 : 1), 5, S.seed)) - .5f); T.y += .035f * pr * hh * (noise(v(t * 2.3f * (hh > 2 ? 4 : 1), 7, S.seed)) - .5f);
  // sort des murs / objets si la caméra est coincée
  // (le recul est mesuré sur tout le plan puis lissé : la caméra ne saute jamais)
  { V bk = sub(C->H, P); float L = len(bk); bk = L > 1e-4f ? mul(bk, 1 / L) : v(0, 0, 0); L = mn(L, 1.6f); int q;
    if (MESURE) { BESOIN = 0; for (float k = 0; k <= L; k += .02f) { if (map(add(P, mul(bk, k)), &q) > .16f) { BESOIN = k; break; } } }
    else P = add(P, mul(bk, mn(POUSSE, L))); }
  CO = P; CF = norm(sub(T, P)); float rl = .02f * s2 + (S.fx & E_TREMBLE ? .03f * sinf(t * 5) : 0) + (S.cam == CONTRE ? .06f * sg : 0); CR = norm(cross(v(rl, 1, 0), CF)); CU = cross(CF, CR);
  if (S.fx & E_LAMPE) { Light *L = &S.L[S.nl++]; memset(L, 0, sizeof *L); L->p = add(P, add(mul(CR, .18f), mul(CU, -.22f))); L->c = mul(v(2.1f, 1.95f, 1.6f), noise(v(t * 14, 2, S.seed)) < .16f ? .2f : 1); L->fall = .06f; L->shadow = 1; L->spot = 1; L->d = norm(add(CF, add(mul(CR, .05f * sinf(t * 1.3f)), mul(CU, .04f * sinf(t * 1.9f))))); L->ca = .97f; L->cb = .86f; for (int i = 0; i < S.nl - 1; i++) S.L[i].c = mul(S.L[i].c, C->out ? .55f : .35f); S.amb = mul(S.amb, .7f); }
  if ((S.fx & E_NOIR) && u > .45f) { S.amb = v(.10f, .14f, .21f); lumiere(add(C->H, v(0, .7f, -.1f)), v(.42f, .60f, .95f), .06f, 0, 0); }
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
      float vg = 1 - .60f * smooth(.45f, 1.5f, dx * dx * .8f + dy * dy); float L = c[0] * .3f + c[1] * .6f + c[2] * .1f;
      if (red > .02f) { c[0] = lerp(c[0], L * 1.9f + .03f, red); c[1] = lerp(c[1], L * .25f, red); c[2] = lerp(c[2], L * .2f, red); }
      if (S.fx & E_MOUCHES) for (int i = 0; i < 34; i++) { float fx3 = .5f + .55f * sinf(t * (1.3f + (i % 5) * .5f) + i * 2.4f) * cosf(t * .7f + i), fy3 = .45f + .42f * cosf(t * (1.7f + (i % 7) * .3f) + i * 1.3f); float ax = x / (float)WW - fx3, ay = (y / (float)HH - fy3) * HH / WW, rr = .0045f + .0035f * (i % 3); if (ax * ax + ay * ay < rr * rr) { c[0] *= .08f; c[1] *= .08f; c[2] *= .08f; } }
      static const float tint[3] = {.004f, .010f, .020f}; float gr = (hash3(x, y, f) - .5f) * (S.fx & E_VHS ? .11f : .055f);
      if (S.fx & E_PLUIE) for (int k = 0; k < 3; k++) { float sc = 1.f + k * .7f, X = (x + y * .09f) * sc / WW * 46, Y = (y / (float)HH * 3.f * sc - t * (7 + k)) ; int cx = floorf(X); Y += hash3(cx, k, 1) * 9; int cy = floorf(Y); float fx2 = X - cx, fy = Y - cy; if (hash3(cx, cy, k + 9) > .72f && fx2 < .10f && fy < .35f) { float a = .13f * (1 - fy / .35f); c[0] += a * .8f; c[1] += a * .9f; c[2] += a; } }
      for (int k = 0; k < 3; k++) { float z = lerp(L, c[k], .80f) * vg * .66f + tint[k]; z = z * z / (z + .028f) * 1.03f; z = z * (2.51f * z + .03f) / (z * (2.43f * z + .59f) + .14f); z = powf(cl(z, 0, 1), 1 / 2.05f) + gr; if (S.fx & E_VHS && (y & 3) == 0) z *= .86f; z = lerp(z, 1, flash) * fade; out[3 * (y * WW + x) + k] = (uint8_t)(cl(z, 0, 1) * 255); }
    }
  }
}
int main(int ac, char **av) {
  if (ac < 5) { fprintf(stderr, "usage: moteur L H FPS plans.txt [images]\n"); return 2; }
  WW = atoi(av[1]); HH = atoi(av[2]); int fps = atoi(av[3]); FILE *F = fopen(av[4], "r"); if (!F) return 3;
  int want[256], nw = 0; if (ac > 5 && strcmp(av[5], "camera")) for (char *s = strtok(av[5], ","); s && nw < 256; s = strtok(0, ",")) want[nw++] = atoi(s);
  size_t N = 3 * (size_t)WW * HH; RGB = malloc(N * 4); TMP = malloc(N * 4); BL = malloc(N * 4); TT = malloc(N); uint8_t *out = malloc(N); int g = 0, n;
  int ps = -1, po = -1, pna = 0, sens[NSET][2]; Actor pa[4]; float poff = 0, pdur = 0; memset(pa, 0, sizeof pa); memset(sens, -1, sizeof sens);
  static const V cars[4] = {{.30f, .03f, .03f}, {.05f, .11f, .24f}, {.30f, .30f, .30f}, {.05f, .13f, .09f}};
  while (fscanf(F, "%d", &n) == 1) {
    memset(&S, 0, sizeof S); S.n = n; if (fscanf(F, "%d %d %d %d %d %d", &S.set, &S.cam, &S.obj, &S.seed, &S.fx, &S.na) != 6 || S.set < 0 || S.set >= NSET || S.na > 4) return 4;
    S.dur = n / (float)fps; S.flip = hash3(S.seed, 8, 8) > .5f && !(S.set == OBJET && S.obj >= 6 && S.obj <= 8); S.cart = cars[S.seed & 3];
    for (int i = 0; i < S.na; i++) { Actor *a = &S.a[i]; if (fscanf(F, "%d %d %d", &a->type, &a->pose, &a->spot) != 3 || a->type < 0 || a->type >= NTY) return 5; a->t = &TY[a->type]; }
    // un même lieu garde le même sens pendant toute la vidéo ; une scène coupée en deux continue
    if (S.set != OBJET) { int *k = &sens[S.set][S.obj != 0]; if (*k < 0) *k = S.flip; S.flip = *k; }
    int suite = S.set == ps && S.obj == po && S.na == pna && S.cam != CHOCZ; for (int i = 0; i < S.na; i++) suite = suite && S.a[i].type == pa[i].type && S.a[i].pose == pa[i].pose && S.a[i].spot == pa[i].spot;
    S.off = suite ? poff + pdur : 0; ps = S.set; po = S.obj; pna = S.na; poff = S.off; pdur = S.dur; memcpy(pa, S.a, sizeof pa);
    float *bs = calloc(n, sizeof *bs), *mb = calloc(n, sizeof *mb), *lb = calloc(n, sizeof *lb); const int RY = 14;
    MESURE = 1; for (int f = 0; f < n; f++) { S.u = n > 1 ? f / (float)(n - 1) : 0; frame_setup(f * 24 / (float)fps); bs[f] = BESOIN; } MESURE = 0;
    for (int f = 0; f < n; f++) for (int j = f - RY; j <= f + RY; j++) if (j >= 0 && j < n) mb[f] = mx(mb[f], bs[j]);
    for (int f = 0; f < n; f++) { float a = 0, w = 0; for (int j = -RY; j <= RY; j++) { float c = 1 + cosf(3.14159f * j / (RY + 1)); a += c * mb[f + j < 0 ? 0 : f + j >= n ? n - 1 : f + j]; w += c; } lb[f] = a / w; }
    for (int f = 0; f < n; f++, g++) {
      POUSSE = lb[f];
      if (ac > 5 && !strcmp(av[5], "camera")) { S.u = n > 1 ? f / (float)(n - 1) : 0; frame_setup(f * 24 / (float)fps); printf("%d %d %d %d %f %f %f %f %f %f %f %f\n", g, f, S.set, S.cam, CO.x, CO.y, CO.z, CF.x, CF.y, CF.z, bs[f], POUSSE); continue; }
      if (ac > 5) { int ok = 0; for (int i = 0; i < nw; i++) ok |= want[i] == g; if (!ok) continue; }
      S.u = n > 1 ? f / (float)(n - 1) : 0; frame_setup(f * 24 / (float)fps); rendre(out, f); if (fwrite(out, 1, N, stdout) != N) return 6;
    }
    free(bs); free(mb); free(lb);
  }
  return 0;
}
