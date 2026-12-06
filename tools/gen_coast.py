#!/usr/bin/env python3
# =====================================================================
#  gen_coast.py — Natural Earth 1:10m coastline -> APRS haritası kıyı verisi
#                 (lib/aprsmap/src/coast_data.cpp, flash'ta const)
#
#  Kaynak: Natural Earth "ne_10m_coastline" (kamu malı / public domain),
#    https://www.naturalearthdata.com/  ve resmi GitHub deposu
#    https://github.com/nvkelso/natural-earth-vector  (geojson/ne_10m_coastline.geojson)
#  Ham dosya (~10 MB) depoya KONMAZ; bu betik yalnız derleme zamanı veri üretir.
#
#  Kullanım (yalnız Python 3 standart kütüphanesi):
#    python tools/gen_coast.py --download                        # GitHub'dan indirir
#    python tools/gen_coast.py C:\yol\ne_10m_coastline.geojson    # yerel dosya
#    python tools/gen_coast.py <dosya> --stats                    # yalnız boyut/nokta sayısı
#    python tools/gen_coast.py <dosya> --ascii                    # kaba önizleme
#  Seçenekler: --center=41.98,28.54  --radius=520 (km)  --tol=10 (m)  --unit=25 (1e-5°)
#  (varsayılanlar depodaki coast_data.cpp'nin üretildiği değerlerdir)
#
#  Yöntem:
#   1) Bölge kutusu: merkez çevresinde `radius` km'lik dairenin enlem/boylam
#      kutusu (boylam payı en kuzey kenarın cos'una göre, daire tam sığar).
#   2) Her kıyı çizgisi parçası kutuya kırpılır (Liang-Barsky), kutudan çıkan
#      çizgi bölünür.
#   3) Douglas-Peucker sadeleştirme, `tol` metre (yerel düz izdüşümde).
#   4) Nicemleme: `unit` x 1e-5° (varsayılan 0.00025° = enlemde ~28 m),
#      kutu merkezine göre int16.
#   5) Kodlama (lib/aprsmap/src/aprsmap.h AmCoastSet ile aynı):
#        satır başına ilk nokta mutlak int16 enlem, int16 boylam (LE, 4 B);
#        sonraki noktalar int8 (dEnlem, dBoylam) farkı; fark [-127,127]
#        dışındaysa -128 kaçış baytı + mutlak int16 enlem, int16 boylam.
#      lineOfs[n+1] (uint32, akıştaki bayt başlangıcı), lineBox[n*4]
#      (int16: enlemMin, enlemMax, boylamMin, boylamMax; birim cinsinden).
# =====================================================================
import hashlib
import json
import math
import os
import struct
import sys
import urllib.request

URL = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_10m_coastline.geojson"
NE_VERSION = "nvkelso/natural-earth-vector master (VERSION 5.2.0-pre)"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib", "aprsmap", "src", "coast_data.cpp")
KM_PER_DEG = 111.195  # R = 6371 km (lib/hamcalc ile aynı küre)


def opt(name, default):
    for a in sys.argv[1:]:
        if a.startswith("--" + name + "="):
            return a.split("=", 1)[1]
    return default


def lines_of(gj):
    for f in gj["features"]:
        g = f.get("geometry") or {}
        if g.get("type") == "LineString":
            yield g["coordinates"]
        elif g.get("type") == "MultiLineString":
            for c in g["coordinates"]:
                yield c


def clip_seg(x0, y0, x1, y1, xmin, xmax, ymin, ymax):
    """Liang-Barsky. Dönen (t0, t1) ya da None. x = boylam, y = enlem."""
    dx, dy = x1 - x0, y1 - y0
    t0, t1 = 0.0, 1.0
    for p, q in ((-dx, x0 - xmin), (dx, xmax - x0), (-dy, y0 - ymin), (dy, ymax - y0)):
        if p == 0:
            if q < 0:
                return None
        else:
            r = q / p
            if p < 0:
                if r > t1:
                    return None
                if r > t0:
                    t0 = r
            else:
                if r < t0:
                    return None
                if r < t1:
                    t1 = r
    return t0, t1


def clip_line(pts, box):
    """Kutuya kırp; kutudan çıkınca çizgi bölünür. pts: [(lon, lat), ...]"""
    xmin, xmax, ymin, ymax = box
    out, cur = [], []
    for i in range(len(pts) - 1):
        x0, y0 = pts[i]
        x1, y1 = pts[i + 1]
        r = clip_seg(x0, y0, x1, y1, xmin, xmax, ymin, ymax)
        if r is None:
            if len(cur) >= 2:
                out.append(cur)
            cur = []
            continue
        t0, t1 = r
        a = (x0 + t0 * (x1 - x0), y0 + t0 * (y1 - y0))
        b = (x0 + t1 * (x1 - x0), y0 + t1 * (y1 - y0))
        if not cur:
            cur = [a]
        elif cur[-1] != a:           # önceki parça burada bitmedi: yeni çizgi
            if len(cur) >= 2:
                out.append(cur)
            cur = [a]
        cur.append(b)
        if t1 < 1.0:                 # kutudan çıktı
            if len(cur) >= 2:
                out.append(cur)
            cur = []
    if len(cur) >= 2:
        out.append(cur)
    return out


def dp_simplify(pts, tol_km, lat0):
    """Douglas-Peucker (yığınla, özyinelemesiz). Yerel düz izdüşüm (km)."""
    n = len(pts)
    if n < 3:
        return pts
    c = math.cos(math.radians(lat0))
    xy = [(p[0] * c * KM_PER_DEG, p[1] * KM_PER_DEG) for p in pts]
    keep = [False] * n
    keep[0] = keep[-1] = True
    stack = [(0, n - 1)]
    tol2 = tol_km * tol_km
    while stack:
        i, j = stack.pop()
        ax, ay = xy[i]
        bx, by = xy[j]
        dx, dy = bx - ax, by - ay
        L2 = dx * dx + dy * dy
        best, bi = -1.0, -1
        for k in range(i + 1, j):
            px, py = xy[k]
            if L2 == 0:
                d2 = (px - ax) ** 2 + (py - ay) ** 2
            else:
                t = ((px - ax) * dx + (py - ay) * dy) / L2
                t = 0 if t < 0 else 1 if t > 1 else t
                d2 = (px - ax - t * dx) ** 2 + (py - ay - t * dy) ** 2
            if d2 > best:
                best, bi = d2, k
        if best > tol2:
            keep[bi] = True
            stack.append((i, bi))
            stack.append((bi, j))
    return [p for p, k in zip(pts, keep) if k]


def encode(lines_q):
    stream = bytearray()
    ofs, boxes = [], []
    for ln in lines_q:
        ofs.append(len(stream))
        la = [p[0] for p in ln]
        lo = [p[1] for p in ln]
        boxes.append((min(la), max(la), min(lo), max(lo)))
        stream += struct.pack("<hh", ln[0][0], ln[0][1])
        for k in range(1, len(ln)):
            d0 = ln[k][0] - ln[k - 1][0]
            d1 = ln[k][1] - ln[k - 1][1]
            if -127 <= d0 <= 127 and -127 <= d1 <= 127:
                stream += struct.pack("<bb", d0, d1)
            else:
                stream += struct.pack("<bhh", -128, ln[k][0], ln[k][1])
    ofs.append(len(stream))
    return stream, ofs, boxes


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    clat, clon = (float(v) for v in opt("center", "41.98,28.54").split(","))
    radius = float(opt("radius", "520"))
    tol_m = float(opt("tol", "10"))
    unit_e5 = int(opt("unit", "25"))
    if "--download" in sys.argv:
        with urllib.request.urlopen(URL, timeout=180) as r:
            raw = r.read()
        src = URL
    elif args:
        with open(args[0], "rb") as f:
            raw = f.read()
        src = os.path.basename(args[0])
    else:
        print("kullanım: gen_coast.py <ne_10m_coastline.geojson> | --download  [--stats] [--ascii]")
        return 2
    sha = hashlib.sha256(raw).hexdigest()
    gj = json.loads(raw.decode("utf-8"))

    dlat = radius / KM_PER_DEG
    latmin, latmax = clat - dlat, clat + dlat
    dlon = radius / (KM_PER_DEG * math.cos(math.radians(max(abs(latmin), abs(latmax)))))
    lonmin, lonmax = clon - dlon, clon + dlon
    box = (lonmin, lonmax, latmin, latmax)

    unit = unit_e5 * 1e-5
    q0lat = round(clat / unit)              # nicemleme orijini (birim cinsinden)
    q0lon = round(clon / unit)
    src_pts = 0
    lines_q = []
    for ln in lines_of(gj):
        pts = [(float(p[0]), float(p[1])) for p in ln]
        src_pts += len(pts)
        for part in clip_line(pts, box):
            simp = dp_simplify(part, tol_m / 1000.0, clat)
            q = []
            for lon, lat in simp:
                p = (round(lat / unit) - q0lat, round(lon / unit) - q0lon)
                if not q or q[-1] != p:
                    q.append(p)
            if len(q) >= 2:
                lines_q.append(q)
    for ln in lines_q:
        for a, b in ln:
            assert -32767 <= a <= 32767 and -32767 <= b <= 32767, "int16 taşması: unit'i büyütün"
    stream, ofs, boxes = encode(lines_q)
    npts = sum(len(l) for l in lines_q)
    total = len(stream) + 4 * len(ofs) + 8 * len(boxes)
    print("kutu enlem %.3f..%.3f boylam %.3f..%.3f, tol %.0f m, birim %.5f°" % (latmin, latmax, lonmin, lonmax, tol_m, unit))
    print("cizgi %d, nokta %d, akis %d B, ofs %d B, kutu %d B, toplam %d B (%.1f KB)"
          % (len(lines_q), npts, len(stream), 4 * len(ofs), 8 * len(boxes), total, total / 1024.0))
    if "--stats" in sys.argv:
        return 0
    if "--ascii" in sys.argv:
        W, H = 100, 50
        g = [[" "] * W for _ in range(H)]
        for ln in lines_q:
            for a, b in ln:
                lat = (a + q0lat) * unit
                lon = (b + q0lon) * unit
                x = int((lon - lonmin) / (lonmax - lonmin) * (W - 1))
                y = int((latmax - lat) / (latmax - latmin) * (H - 1))
                g[y][x] = "#"
        print("\n".join("".join(r) for r in g))
        return 0

    E5 = lambda v: int(round(v * 1e5))
    with open(OUT, "w", encoding="utf-8", newline="\n") as o:
        o.write("// =====================================================================\n")
        o.write("//  coast_data.cpp — OTOMATİK ÜRETİLDİ (tools/gen_coast.py), elle düzenlemeyin\n")
        o.write("//  Kaynak: Natural Earth 1:10m coastline (kamu malı), %s\n" % src)
        o.write("//  Natural Earth sürümü: %s\n" % NE_VERSION)
        o.write("//  SHA-256: %s\n" % sha)
        o.write("//  Merkez %.4f, %.4f; yarıçap %.0f km -> kutu enlem %.4f..%.4f, boylam %.4f..%.4f\n"
                % (clat, clon, radius, latmin, latmax, lonmin, lonmax))
        o.write("//  Douglas-Peucker %.0f m, birim %d x 1e-5 derece; kaynak %d nokta -> %d çizgi, %d nokta\n"
                % (tol_m, unit_e5, src_pts, len(lines_q), npts))
        o.write("//  Flash: akış %d B + ofset %d B + kutu %d B = %d B\n"
                % (len(stream), 4 * len(ofs), 8 * len(boxes), total))
        o.write("// =====================================================================\n")
        o.write('#include "aprsmap.h"\n\n')
        o.write("static const uint32_t kLineOfs[%d] = {\n" % len(ofs))
        for i in range(0, len(ofs), 12):
            o.write("    " + ", ".join(str(v) for v in ofs[i:i + 12]) + ",\n")
        o.write("};\n\n")
        o.write("static const int16_t kLineBox[%d] = {\n" % (4 * len(boxes)))
        for i in range(0, len(boxes), 4):
            o.write("    " + ", ".join("%d, %d, %d, %d" % b for b in boxes[i:i + 4]) + ",\n")
        o.write("};\n\n")
        o.write("static const uint8_t kStream[%d] = {\n" % len(stream))
        for i in range(0, len(stream), 24):
            o.write("    " + ", ".join(str(v) for v in stream[i:i + 24]) + ",\n")
        o.write("};\n\n")
        o.write("const AmCoastSet amCoast = {\n")
        o.write("    %d, %d, %d, %d,   // kutu (1e-5 derece): enlem min/max, boylam min/max\n"
                % (E5(latmin), E5(latmax), E5(lonmin), E5(lonmax)))
        o.write("    %d, %d,   // nicemleme orijini (birim): enlem, boylam\n" % (q0lat, q0lon))
        o.write("    %d,   // birim (1e-5 derece)\n" % unit_e5)
        o.write("    %d, %d,   // çizgi, nokta\n" % (len(lines_q), npts))
        o.write("    kLineOfs, kLineBox, kStream, %d,\n" % len(stream))
        o.write("};\n")
    print("yazildi: %s" % os.path.normpath(OUT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
