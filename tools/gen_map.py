#!/usr/bin/env python3
# =====================================================================
#  gen_map.py — APRS haritasının vektör verisi (madde 47)
#               -> data/harita.bin (firmware'e gömülür, bkz. lib/aprsmap/src/vmap.h)
#
#  Kaynaklar (ham dosyalar depoya KONMAZ):
#   - Natural Earth 1:10m (kamu malı): kara, ülke ve il sınırları
#       https://naciscdn.org/naturalearth/10m/physical/ne_10m_land.zip
#       https://naciscdn.org/naturalearth/10m/cultural/ne_10m_admin_0_boundary_lines_land.zip
#       https://naciscdn.org/naturalearth/10m/cultural/ne_10m_admin_1_states_provinces_lines.zip
#   - OpenStreetMap (© OpenStreetMap contributors, ODbL 1.0), Overpass API:
#       yollar (motorway/trunk/primary), göller, yer adları.
#       Sorgular bu dosyanın sonundaki SORGULAR metninde.
#
#  Kullanım (yalnız Python 3 standart kütüphanesi; ~2 dk):
#    python -I -X utf8 tools/gen_map.py <ham veri klasörü> [çıktı]
#    (klasörde ne/*.zip ve osm/*.json bulunur)
#
#  Biçim (little-endian):
#    başlık 32 B: "TMAP", u8 sürüm=1, u8 katman sayısı, u16 birim (1e-6 derece),
#      i32 enlemMin, enlemMax, boylamMin, boylamMax (birim; kara verisinin kutusu),
#      u32 yer ofseti, u32 yer sayısı
#    katman tablosu, 12 B: u8 tür, u8 ayrıntı (0 uzak, 1 yakın, 2 orta), u16 0, u32 parça ofseti, u32 parça sayısı
#    parça, 16 B: u32 akış ofseti, u16 nokta, u8 bayrak (1 = çizgisi çizilmez), u8 sınıf,
#      u16 x4 kutu: enlemMin, enlemMax, boylamMin, boylamMax (enlem/boylamMin'e göre, 1/100 derece; dışa yuvarlanmış)
#    akış: i32 enlem, i32 boylam (birim); sonra int8 çifti farkları; -128 kaçış + int16 çifti
#    yer: i32 enlem, i32 boylam, u8 kademe (1 en önemli), u8 uzunluk, UTF-8 ad; önem sırasında
#  Komşu parçalar uç noktayı paylaşır: kara/göl doldurması (tek-çift kuralı)
#  parça sırası ve görünmeyen parçaların atlanmasından etkilenmez.
# =====================================================================
import json
import math
import multiprocessing
import os
import struct
import sys
import unicodedata
import zipfile

UNIT = 2e-4                                  # derece (~22 m)
REG = (30.0, 48.0, 10.0, 70.0)               # kara verisi: enlem, boylam
DET = (34.8, 43.8, 23.8, 45.8)               # ayrıntılı bölge (Türkiye + çevresi)
TOL_NEAR, TOL_MID, TOL_FAR = 0.025, 0.18, 0.7               # km
CHUNK_PTS, CHUNK_DEG = 48, 0.5
LAND, LAKE, PROV, BORDER, PRIMARY, TRUNK, MOTOR = range(7)
KX = 111.195


def shp(path):
    """(parçalar, kayıt) üretir; parça = [(boylam, enlem), ...]"""
    z = zipfile.ZipFile(path)
    base = os.path.basename(path)[:-4]
    b, d = z.read(base + ".shp"), z.read(base + ".dbf")
    n, hl, rl = struct.unpack("<IHH", d[4:12])
    fld, off = [], 1
    for i in range(32, hl - 1, 32):
        fld.append((d[i:i + 11].split(b"\0")[0].decode().upper(), off, d[i + 16]))
        off += d[i + 16]
    p, r = 100, 0
    while p < len(b):
        ln = struct.unpack(">i", b[p + 4:p + 8])[0] * 2
        c = b[p + 8:p + 8 + ln]
        rec = {k: d[hl + r * rl + o:hl + r * rl + o + w].decode("utf-8", "replace").strip() for k, o, w in fld}
        if struct.unpack("<i", c[:4])[0] in (3, 5):
            np, nt = struct.unpack("<ii", c[36:44])
            idx = list(struct.unpack("<%di" % np, c[44:44 + 4 * np])) + [nt]
            xy = struct.unpack("<%dd" % (2 * nt), c[44 + 4 * np:44 + 4 * np + 16 * nt])
            yield [[(xy[2 * i], xy[2 * i + 1]) for i in range(idx[k], idx[k + 1])] for k in range(np)], rec
        p += 8 + ln
        r += 1


def clip_poly(pts, box):
    """Sutherland-Hodgman. Kutu kenarı boyunca oluşan parçalar doldurmayı bozmaz (tek-çift)."""
    la0, la1, lo0, lo1 = box
    for ax, lim, sg in ((0, lo0, 1), (0, lo1, -1), (1, la0, 1), (1, la1, -1)):
        out = []
        for i in range(len(pts)):
            a, b = pts[i - 1], pts[i]
            ia, ib = sg * (a[ax] - lim) >= 0, sg * (b[ax] - lim) >= 0
            if ia != ib:
                t = (lim - a[ax]) / (b[ax] - a[ax])
                c = [a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])]
                c[ax] = lim
                out.append(tuple(c))
            if ib:
                out.append(b)
        pts = out
        if not pts:
            return []
    return pts


def dp(pts, tol):
    n = len(pts)
    if n < 3:
        return pts
    c = math.cos(math.radians(pts[0][1])) * KX
    xy = [(p[0] * c, p[1] * KX) for p in pts]
    keep = bytearray(n)
    keep[0] = keep[-1] = 1
    st, t2 = [(0, n - 1)], tol * tol
    while st:
        i, j = st.pop()
        ax, ay = xy[i]
        dx, dy = xy[j][0] - ax, xy[j][1] - ay
        L = dx * dx + dy * dy
        best, bi = t2, -1
        for k in range(i + 1, j):
            px, py = xy[k][0] - ax, xy[k][1] - ay
            t = 0.0 if L == 0 else (px * dx + py * dy) / L
            t = 0.0 if t < 0 else 1.0 if t > 1 else t
            d = (px - t * dx) ** 2 + (py - t * dy) ** 2
            if d > best:
                best, bi = d, k
        if bi >= 0:
            keep[bi] = 1
            st.append((i, bi))
            st.append((bi, j))
    return [p for p, k in zip(pts, keep) if k]


def near(p, m=0.0):
    return DET[0] - m <= p[1] <= DET[1] + m and DET[2] - m <= p[0] <= DET[3] + m


def dp_zone(pts, tol):
    """Ayrıntılı bölgenin dışında kaba tolerans. Bölüm uçları korunur."""
    out, i = [], 0
    while i < len(pts) - 1:
        z, j = near(pts[i], 1), i + 1
        while j < len(pts) - 1 and near(pts[j], 1) == z:
            j += 1
        out += dp(pts[i:j + 1], tol if z else max(tol, 0.4))[:-1]
        i = j
    return out + [pts[-1]]


def join(lines):
    """Uçları aynı olan çizgileri birleştirir (kavşakta ilk boşta olan)."""
    ends = {}
    for i, l in enumerate(lines):
        ends.setdefault(l[0], []).append(i)
        ends.setdefault(l[-1], []).append(i)
    used, out = bytearray(len(lines)), []
    for i, l in enumerate(lines):
        if used[i]:
            continue
        used[i] = 1
        cur = list(l)
        for _ in range(2):
            while cur[0] != cur[-1]:
                k = next((k for k in ends[cur[-1]] if not used[k]), None)
                if k is None:
                    break
                used[k] = 1
                n = lines[k]
                cur += n[1:] if n[0] == cur[-1] else n[-2::-1]
            cur.reverse()
        out.append(cur)
    return out


def length(l):
    c = math.cos(math.radians(l[0][1]))
    return sum(math.hypot((b[0] - a[0]) * c, b[1] - a[1]) for a, b in zip(l, l[1:])) * KX


def dedupe(lines, gap=0.07, step=0.06, minlen=0.25):
    """Bölünmüş yolun iki yönü tek çizgiye iner: başka bir çizginin `gap` km
    yakınından geçen bölümler atılır. Çizgiler uzundan kısaya işlenir."""
    gapd, grid, out = gap / KX, {}, []
    cell, c0 = gapd * 1.1, 0.777             # ızgara her çizgide aynı olmalı
    for li, l in enumerate(sorted(lines, key=length, reverse=True)):
        c = math.cos(math.radians(l[0][1]))
        sm = []
        for a, b in zip(l, l[1:]):
            n = max(1, int(math.hypot((b[0] - a[0]) * c, b[1] - a[1]) * KX / step))
            sm += [(a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n) for k in range(n)]
        sm.append(l[-1])
        cov = bytearray(len(sm))
        keys = [(int(p[0] * c0 // cell), int(p[1] // cell)) for p in sm]
        for i, (kx, ky) in enumerate(keys):
            p = sm[i]
            for gx in (kx - 1, kx, kx + 1):
                for gy in (ky - 1, ky, ky + 1):
                    for q, qi, qk in grid.get((gx, gy), ()):
                        if (qi != li or abs(qk - i) > 40) and math.hypot((q[0] - p[0]) * c, q[1] - p[1]) < gapd:
                            cov[i] = 1
                            break
                    if cov[i]:
                        break
                if cov[i]:
                    break
            if not cov[i]:
                grid.setdefault((kx, ky), []).append((p, li, i))
        i = 0
        while i < len(sm):
            if cov[i]:
                i += 1
                continue
            j = i
            while j < len(sm) and not cov[j]:
                j += 1
            part = sm[max(0, i - 2):j + 2]   # kavşakta boşluk kalmasın
            if len(part) > 1 and (length(part) >= minlen or (i == 0 and j == len(sm))):
                out.append(part)
            i = j
    return out


class Layer:
    def __init__(self, kind, lod):
        self.kind, self.lod, self.ch = kind, lod, []

    def add(self, pts, cls=0, edge=None):
        q = []
        for lo, la in pts:
            p = (round(la / UNIT), round(lo / UNIT))
            if q and p != q[-1]:             # int16 kaçışına sığmayan uzun parçayı böl
                n = max(abs(p[0] - q[-1][0]), abs(p[1] - q[-1][1])) // 30000 + 1
                a = q[-1]
                q += [(a[0] + (p[0] - a[0]) * k // n, a[1] + (p[1] - a[1]) * k // n) for k in range(1, n)]
            if not q or p != q[-1]:
                q.append(p)
        if len(q) < 2:
            return
        ends = [round(v / UNIT) for v in edge] if edge else None

        def hidden(a, b):
            return ends and ((a[0] == b[0] and a[0] in ends[:2]) or (a[1] == b[1] and a[1] in ends[2:]))
        i, lim = 0, CHUNK_DEG / UNIT
        while i < len(q) - 1:
            h, j = bool(hidden(q[i], q[i + 1])), i + 1
            bx = [min(q[i][0], q[j][0]), max(q[i][0], q[j][0]), min(q[i][1], q[j][1]), max(q[i][1], q[j][1])]
            while j < len(q) - 1 and j - i < CHUNK_PTS - 1 and bool(hidden(q[j], q[j + 1])) == h:
                n = q[j + 1]
                nb = [min(bx[0], n[0]), max(bx[1], n[0]), min(bx[2], n[1]), max(bx[3], n[1])]
                if nb[1] - nb[0] > lim or nb[3] - nb[2] > lim:
                    break
                bx, j = nb, j + 1
            self.ch.append((q[i:j + 1], int(h), cls, bx))
            i = j


TR = "ğüşıöçĞÜŞİÖÇ"


def latin(s):
    """Yazı tipinde olan harflere indir; Latin değilse None."""
    o = ""
    for ch in s:
        if ch in TR or 32 <= ord(ch) < 127:
            o += ch
            continue
        ch = {"ə": "e", "Ə": "E", "ß": "ss", "đ": "d", "Đ": "D", "ł": "l", "’": "'", "‘": "'", "ʻ": "", "–": "-"}.get(ch, ch)
        d = "".join(c for c in unicodedata.normalize("NFD", ch) if not unicodedata.combining(c))
        if any(not 32 <= ord(c) < 127 for c in d):
            return None
        o += d
    return " ".join(o.split()) or None


def places(osm):
    out = []
    for fn in ("yerler.json", "semt.json"):
        for e in json.load(open(os.path.join(osm, fn), encoding="utf-8"))["elements"]:
            t = e["tags"]
            name = None
            for k in ("name:tr", "name", "name:en", "int_name", "name:ku"):
                name = latin(t[k].split(";")[0].split(" / ")[0].split(", ")[0]) if t.get(k) else None
                if name:
                    break
            if not name or len(name.encode()) > 40 or not near((e["lon"], e["lat"])):
                continue
            try:
                pop = int("".join(c for c in t.get("population", "0").split(";")[0] if c.isdigit()) or 0)
            except ValueError:
                pop = 0
            k = t["place"]
            if k == "suburb":
                for s in (" Mahallesi", " Mah.", " Mh.", " mahallesi"):
                    if name.endswith(s):
                        name = name[:-len(s)]
                tier = 5
            elif pop >= 400000 and k == "city":
                tier = 1
            elif k == "city":
                tier = 2
            else:
                tier = 3 if pop >= 30000 else 4
            out.append((tier, -pop, name, e["lat"], e["lon"]))
    out.sort()
    res, seen = [], {}
    for p in out:                            # aynı adın yakın tekrarı (ilçe + semt)
        if any(abs(a - p[3]) < 0.08 and abs(b - p[4]) < 0.1 for a, b in seen.get(p[2], ())):
            continue
        seen.setdefault(p[2], []).append((p[3], p[4]))
        res.append(p)
    return res


def roads(osm, files):
    l = []
    for f in files:
        for e in json.load(open(os.path.join(osm, f), encoding="utf-8"))["elements"]:
            g = [(p["lon"], p["lat"]) for p in e["geometry"] if p]
            if len(g) > 1:
                l.append(g)
    return dedupe([dp(x, 0.008) for x in join(l)])


def main():
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "harita.bin")
    ne, osm = os.path.join(src, "ne"), os.path.join(src, "osm")
    L = {(k, d): Layer(k, d) for k in range(7) for d in (0, 1, 2)}
    edge = REG

    for parts, _ in shp(os.path.join(ne, "ne_10m_land.zip")):
        for ring in parts:
            xs, ys = [p[0] for p in ring], [p[1] for p in ring]
            if max(ys) < REG[0] or min(ys) > REG[1] or max(xs) < REG[2] or min(xs) > REG[3]:
                continue
            c = clip_poly(ring[:-1], REG)
            if len(c) < 3:
                continue
            c.append(c[0])
            L[LAND, 1].add(dp_zone(c, 0.01), 0, edge)
            if length(c) > 1.5:
                L[LAND, 2].add(dp_zone(c, TOL_MID), 0, edge)
            if length(c) > 6:
                L[LAND, 0].add(dp(c, TOL_FAR), 0, edge)

    nl = 0
    for e in json.load(open(os.path.join(osm, "gol_sinir.json"), encoding="utf-8"))["elements"]:
        ways = [e["geometry"]] if e["type"] == "way" else [m["geometry"] for m in e["members"] if m["type"] == "way" and m.get("geometry")]
        rings = [r for r in join([[(p["lon"], p["lat"]) for p in w if p] for w in ways if len(w) > 1]) if r[0] == r[-1] and len(r) > 3]
        for r in rings:
            ln = length(r)
            if ln < 2:
                continue
            nl += 1
            L[LAKE, 1].add(dp(r, 0.05 if ln > 200 else 0.03))
            if ln > 5:
                s = dp(r, TOL_MID)
                if len(s) > 3:
                    L[LAKE, 2].add(s)
            if ln > 25:
                s = dp(r, TOL_FAR)
                if len(s) > 3:
                    L[LAKE, 0].add(s)

    for fn, kind in (("ne_10m_admin_0_boundary_lines_land.zip", BORDER), ("ne_10m_admin_1_states_provinces_lines.zip", PROV)):
        for parts, rec in shp(os.path.join(ne, fn)):
            if kind == PROV and rec.get("ADM0_A3") != "TUR":
                continue
            for ln in parts:
                seg = []
                for p in ln + [None]:
                    if p and near(p, 3 if kind == BORDER else 1):
                        seg.append(p)
                    else:
                        if len(seg) > 1:
                            L[kind, 1].add(dp(seg, TOL_NEAR))
                            L[kind, 2].add(dp(seg, TOL_MID))
                            L[kind, 0].add(dp(seg, TOL_FAR))
                        seg = []

    cls = ((MOTOR, ["otoyol.json"]), (TRUNK, ["devlet.json"]), (PRIMARY, ["anayol_bati.json", "anayol_dogu.json"]))
    with multiprocessing.Pool(3) as pool:
        res = pool.starmap(roads, [(osm, f) for _, f in cls])
    for (kind, _), rs in zip(cls, res):
        for r in rs:
            L[kind, 1].add(dp(r, TOL_NEAR))
            if length(r) > 0.7:
                L[kind, 2].add(dp(r, TOL_MID))
            if kind != PRIMARY and length(r) > 3:
                L[kind, 0].add(dp(r, TOL_FAR))

    lay = [L[k] for k in sorted(L) if L[k].ch]
    pl = places(osm)
    head = 32 + 12 * len(lay)
    chs, stream = bytearray(), bytearray()
    nch = sum(len(l.ch) for l in lay)
    sofs = head + 16 * nch
    tab = bytearray()
    for l in lay:
        tab += struct.pack("<BBHII", l.kind, l.lod, 0, head + len(chs), len(l.ch))
        a, pts = len(stream), 0
        for q, hid, cls, bx in l.ch:
            b = [math.floor((bx[0] * UNIT - REG[0]) * 100 - 1e-6), math.ceil((bx[1] * UNIT - REG[0]) * 100 + 1e-6),
                 math.floor((bx[2] * UNIT - REG[2]) * 100 - 1e-6), math.ceil((bx[3] * UNIT - REG[2]) * 100 + 1e-6)]
            chs += struct.pack("<IHBB4H", sofs + len(stream), len(q), hid, cls, *[max(0, min(65535, v)) for v in b])
            stream += struct.pack("<ii", *q[0])
            pts += len(q)
            for u, v in zip(q, q[1:]):
                d = (v[0] - u[0], v[1] - u[1])
                stream += struct.pack("<bb", *d) if max(map(abs, d)) <= 127 else struct.pack("<bhh", -128, *d)
        print("katman %d/%d: %6d parça %7d nokta %8d B" % (l.kind, l.lod, len(l.ch), pts, len(stream) - a + 16 * len(l.ch)))
    pofs = sofs + len(stream)
    pb = bytearray()
    for tier, _, name, la, lo in pl:
        nb = name.encode("utf-8")
        pb += struct.pack("<iiBB", round(la / UNIT), round(lo / UNIT), tier, len(nb)) + nb
    hd = b"TMAP" + struct.pack("<BBH4iII", 1, len(lay), round(UNIT * 1e6), *[round(v / UNIT) for v in REG], pofs, len(pl))
    data = bytes(hd + tab + chs + stream + pb)
    assert len(hd) == 32
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(data)
    print("göl halkası %d, yer %d (%s), toplam %d B" % (nl, len(pl), [sum(p[0] == t for p in pl) for t in range(1, 6)], len(data)))


SORGULAR = """
B = (35.0,24.0,43.6,45.6)   [out:json][timeout:240]
yerler.json      (node[place~"^(city|town)$"]B;);out body;
otoyol.json      way[highway=motorway]B;out ids geom;
devlet.json      way[highway=trunk]B;out ids geom;
anayol_bati.json way[highway=primary](35.7,25.6,42.2,35.0);out ids geom;
anayol_dogu.json way[highway=primary](35.7,35.0,42.2,45.0);out ids geom;
semt.json        node[place=suburb][name](35.7,25.6,42.2,45.0);out body;
gol_sinir.json   adı olan natural=water (göl, baraj gölü; kutusu 4 km2'den büyük) way + relation; out geom;
"""

if __name__ == "__main__":
    main()
