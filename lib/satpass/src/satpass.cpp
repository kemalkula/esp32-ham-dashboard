// satpass.cpp — bkz. satpass.h
#include "satpass.h"
#include "hamcalc.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

// ---------------------------------------------------------------------
//  Katalog (2026-12-06 doğrulama: Celestrak gp.php NAME/CATNR sorguları,
//  AMSAT https://www.amsat.org/status/ son 6 gün). Sıra NVS maskelerinin
//  bit sırasıdır: yeni uydu SONA eklenir, araya eklenmez.
// ---------------------------------------------------------------------
const SatInfo SAT_CATALOG[] = {
    // Hava (137 MHz LRPT; SatDump ile çözülür). Etkin frekans dönem dönem
    // değişiyor: 137.100 / 137.900 MHz (güncelini kontrol edin).
    {57166, "Meteor-M2 3",    SG_WX,  "137.1/137.9 LRPT", true,  true,  0},
    {59051, "Meteor-M2 4",    SG_WX,  "137.1/137.9 LRPT", true,  true,  0},
    // Amatör FM
    {25544, "ISS",            SG_HAM, "145.800 FM, APRS 145.825", true, false, 0},
    {27607, "SO-50",          SG_HAM, "436.795 FM (up 145.850 67Hz)", true, true, 0},
    {61781, "AO-123",         SG_HAM, "FM (ASRTU-1)",      true,  true,  0},
    {43017, "AO-91",          SG_HAM, "145.960 FM (up 435.250 67Hz)", false, true, 0},
    // Yerli alçak yörünge
    {56178, "İMECE",          SG_TR,  "X bandı (görüntü)", true,  false, 0},
    {41875, "Göktürk-1",      SG_TR,  "-",                 true,  false, 0},
    {39030, "Göktürk-2",      SG_TR,  "-",                 true,  false, 0},
    {37791, "RASAT",          SG_TR,  "S bandı",           true,  false, 0},
    {39152, "Türksat-3USAT",  SG_TR,  "küp uydu (durum?)", true,  true,  0},
    {55012, "Connecta T1.2",  SG_TR,  "IoT (Plan-S)",      true,  false, 0},
    // Yerli yer eşzamanlı (GEO): geçiş yok, çanak yönü
    {39522, "Türksat 4A",     SG_GEO, "Ku/Ka",             true,  false, 42.0f},
    {40984, "Türksat 4B",     SG_GEO, "Ku/Ka",             true,  false, 50.0f},
    {47306, "Türksat 5A",     SG_GEO, "Ku",                true,  false, 31.0f},
    {50212, "Türksat 5B",     SG_GEO, "Ku/Ka",             true,  false, 42.0f},
    {60233, "Türksat 6A",     SG_GEO, "Ku",                true,  false, 42.0f},
    // Sonradan eklenenler: seçim maskesi (NVS "satOn") katalog sırasına bağlı,
    // eski kayıtlar kaymasın diye yeni uydular HEP sona eklenir.
    {35935, "ITUpSAT1",       SG_TR,  "437.325 CW/GMSK", true,  true,  0},
};
const int SAT_COUNT = (int)(sizeof(SAT_CATALOG) / sizeof(SAT_CATALOG[0]));
static_assert(sizeof(SAT_CATALOG) / sizeof(SAT_CATALOG[0]) <= SAT_MAX, "maske 32 bit");

const char *SAT_GROUP_NAMES[SG_COUNT] = {"Hava", "Amatör", "Yerli", "Yerli GEO"};

uint32_t spDefaultOnMask() {
    uint32_t m = 0;
    for (int i = 0; i < SAT_COUNT; i++)
        if (SAT_CATALOG[i].defOn) m |= 1u << i;
    return m;
}

uint32_t spMigrateOnMask(uint32_t saved, int savedCount) {
    if (savedCount < 0) savedCount = 0;
    for (int i = savedCount; i < SAT_COUNT && i < 32; i++)
        if (SAT_CATALOG[i].defOn) saved |= 1u << i;
    return saved;
}

uint32_t spDefaultRemMask() {
    int i = spIndexOfNorad(25544);
    return i >= 0 ? 1u << i : 0;
}

int spIndexOfNorad(uint32_t norad) {
    for (int i = 0; i < SAT_COUNT; i++)
        if (SAT_CATALOG[i].norad == norad) return i;
    return -1;
}

bool spSatEnabled(int idx, uint8_t grpMask, uint32_t onMask) {
    if (idx < 0 || idx >= SAT_COUNT) return false;
    return ((grpMask >> SAT_CATALOG[idx].group) & 1) && ((onMask >> idx) & 1);
}

// ---------------------------------------------------------------------
//  TLE
// ---------------------------------------------------------------------
bool tleLineChecksumOk(const char *line) {
    if (!line || strlen(line) < 69) return false;
    int sum = 0;
    for (int i = 0; i < 68; i++) {
        char c = line[i];
        if (c >= '0' && c <= '9') sum += c - '0';
        else if (c == '-') sum += 1;
    }
    return line[68] >= '0' && line[68] <= '9' && (sum % 10) == line[68] - '0';
}

uint32_t tleNorad(const char *l1) {
    if (!l1 || strlen(l1) < 7) return 0;
    uint32_t n = 0;
    bool any = false;
    for (int i = 2; i < 7; i++) {
        char c = l1[i];
        if (c == ' ') continue;
        if (c < '0' || c > '9') return 0;   // Alpha-5 (ör. "A0001") desteklenmiyor
        n = n * 10 + (uint32_t)(c - '0');
        any = true;
    }
    return any ? n : 0;
}

static int64_t daysFromCivil(int y, unsigned m, unsigned d) {   // H. Hinnant
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int64_t)doe - 719468;
}

bool tleEpochUnix(const char *l1, int64_t *out) {
    if (!l1 || strlen(l1) < 32) return false;
    char yy[3] = {l1[18], l1[19], 0};
    char doy[13];
    memcpy(doy, l1 + 20, 12);
    doy[12] = 0;
    if (!isdigit((unsigned char)yy[0]) || !isdigit((unsigned char)yy[1])) return false;
    int y = atoi(yy);
    y += y < 57 ? 2000 : 1900;
    double d = atof(doy);
    if (d < 1.0 || d >= 367.0) return false;
    *out = daysFromCivil(y, 1, 1) * 86400LL + (int64_t)((d - 1.0) * 86400.0 + 0.5);
    return true;
}

// Satır kopyala (CR/LF'ye kadar), sondaki boşlukları at
static const char *takeLine(const char *p, char *out, size_t n) {
    size_t k = 0;
    while (*p && *p != '\n' && *p != '\r') {
        if (k + 1 < n) out[k++] = *p;
        p++;
    }
    while (k && out[k - 1] == ' ') k--;
    out[k] = 0;
    while (*p == '\r' || *p == '\n') p++;
    return p;
}

int tleParseResponse(const char *body, uint32_t expectNorad, char *l1, char *l2) {
    if (!body) return -1;
    if (strstr(body, "No GP data found")) return 0;
    char a[80], b[80], c[80];
    const char *p = body;
    while (*p == '\r' || *p == '\n' || *p == ' ') p++;
    p = takeLine(p, a, sizeof(a));
    p = takeLine(p, b, sizeof(b));
    p = takeLine(p, c, sizeof(c));
    // Ad satırı isteğe bağlı: "1 " ile başlıyorsa iki satırlık biçim
    const char *x1 = b, *x2 = c;
    if (a[0] == '1' && a[1] == ' ') { x1 = a; x2 = b; }
    if (strlen(x1) != 69 || strlen(x2) != 69) return -1;
    if (x1[0] != '1' || x2[0] != '2') return -1;
    if (!tleLineChecksumOk(x1) || !tleLineChecksumOk(x2)) return -1;
    uint32_t n = tleNorad(x1);
    if (!n || n != tleNorad(x2) || (expectNorad && n != expectNorad)) return -1;
    strcpy(l1, x1);
    strcpy(l2, x2);
    return 1;
}

// ---------------------------------------------------------------------
//  Geçiş arama
// ---------------------------------------------------------------------
struct Look { double az, el; };

static bool lookAt(SpLookFn fn, void *ctx, int64_t t, Look &l) { return fn(ctx, t, &l.az, &l.el); }

// lo'da durum a, hi'da durum !a; sınırdaki ilk "yukarı" saniyesini bulur.
// rising: lo aşağı, hi yukarı -> ilk yukarı (hi tarafı); setting: lo yukarı,
// hi aşağı -> son yukarı (lo tarafı).
static bool bisect(SpLookFn fn, void *ctx, int64_t lo, int64_t hi, bool rising, int64_t *res) {
    Look l;
    while (hi - lo > 1) {
        int64_t mid = lo + (hi - lo) / 2;
        if (!lookAt(fn, ctx, mid, l)) return false;
        bool up = l.el > 0;
        if (up == rising) hi = mid; else lo = mid;
    }
    *res = rising ? hi : lo;
    return true;
}

// [a, b] içinde tepe (tek tepeli varsayımı), 1 sn çözünürlük
static bool refineMax(SpLookFn fn, void *ctx, int64_t a, int64_t b, int64_t *tm, Look *lm) {
    Look l1, l2;
    while (b - a > 2) {
        int64_t m1 = a + (b - a) / 3, m2 = b - (b - a) / 3;
        if (!lookAt(fn, ctx, m1, l1) || !lookAt(fn, ctx, m2, l2)) return false;
        if (l1.el < l2.el) a = m1; else b = m2;
    }
    Look best;
    int64_t bt = a;
    if (!lookAt(fn, ctx, a, best)) return false;
    for (int64_t t = a + 1; t <= b; t++) {
        Look l;
        if (!lookAt(fn, ctx, t, l)) return false;
        if (l.el > best.el) { best = l; bt = t; }
    }
    *tm = bt;
    *lm = best;
    return true;
}

int spFindPasses(SpLookFn fn, void *ctx, int64_t t0, int64_t t1, int stepSec, double minEl,
                 SatPass *out, int maxOut) {
    if (!fn || !out || maxOut <= 0 || t1 <= t0) return 0;
    if (stepSec < 1) stepSec = 1;
    Look l;
    if (!lookAt(fn, ctx, t0, l)) return -1;
    int n = 0;
    bool up = l.el > 0;
    SatPass cur;
    memset(&cur, 0, sizeof(cur));
    double coarseMax = -90;
    int64_t coarseT = t0;
    if (up) {
        cur.aos = t0;
        cur.inProgress = true;
        cur.azAos = (float)l.az;
        coarseMax = l.el;
        coarseT = t0;
    }
    int64_t t = t0;
    while (t < t1 && n < maxOut) {
        int64_t tn = t + stepSec;
        if (tn > t1) tn = t1;
        Look ln;
        if (!lookAt(fn, ctx, tn, ln)) return -1;
        if (!up && ln.el > 0) {                       // doğuş
            int64_t aos;
            if (!bisect(fn, ctx, t, tn, true, &aos)) return -1;
            Look la;
            if (!lookAt(fn, ctx, aos, la)) return -1;
            memset(&cur, 0, sizeof(cur));
            cur.aos = aos;
            cur.azAos = (float)la.az;
            coarseMax = la.el;
            coarseT = aos;
            up = true;
        }
        if (up && ln.el > 0 && ln.el > coarseMax) { coarseMax = ln.el; coarseT = tn; }
        if (up && ln.el <= 0) {                       // batış
            int64_t los;
            if (!bisect(fn, ctx, t, tn, false, &los)) return -1;
            Look ll;
            if (!lookAt(fn, ctx, los, ll)) return -1;
            cur.los = los;
            cur.azLos = (float)ll.az;
            int64_t a = coarseT - stepSec, b = coarseT + stepSec;
            if (a < cur.aos) a = cur.aos;
            if (b > los) b = los;
            Look lm;
            int64_t tm;
            if (!refineMax(fn, ctx, a, b, &tm, &lm)) return -1;
            cur.tmax = tm;
            cur.maxEl = (float)lm.el;
            cur.azMax = (float)lm.az;
            if (cur.maxEl >= minEl) out[n++] = cur;
            up = false;
        }
        t = tn;
    }
    return n;
}

const char *spCompass8(double az) {
    static const char *N[8] = {"K", "KD", "D", "GD", "G", "GB", "B", "KB"};
    az = fmod(az, 360.0);
    if (az < 0) az += 360.0;
    int i = (int)floor((az + 22.5) / 45.0) % 8;
    return N[i];
}

void spGeoLook(double satLonDeg, double lat, double lon, double *azDeg, double *elDeg) {
    const double D2R = 3.14159265358979323846 / 180.0;
    const double k = 6378.137 / 42164.0;
    double phi = lat * D2R, dl = (satLonDeg - lon) * D2R;
    double cg = cos(phi) * cos(dl);
    if (cg > 1) cg = 1;
    if (cg < -1) cg = -1;
    double g = acos(cg);
    *elDeg = atan2(cg - k, sin(g)) / D2R;
    *azDeg = gcBearingDeg(lat, lon, 0.0, satLonDeg);
}

bool spReminderDue(int64_t now, int64_t aos, int remMin) {
    return now >= aos - (int64_t)remMin * 60 && now < aos;
}

uint8_t spClampEl(int v) { return (uint8_t)(v < SP_EL_MIN ? SP_EL_MIN : (v > SP_EL_MAX ? SP_EL_MAX : v)); }
uint8_t spClampRemMin(int v) { return (uint8_t)(v < SP_REM_MIN ? SP_REM_MIN : (v > SP_REM_MAX ? SP_REM_MAX : v)); }
