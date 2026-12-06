#!/usr/bin/env python3
# =====================================================================
#  gen_landmask.py — Natural Earth 1:110m land -> 1 bit kara/deniz maskesi
#                    (lib/graymap/src/landmask_data.cpp, RLE, flash'ta const)
#
#  Kaynak: Natural Earth "ne_110m_land" (kamu malı / public domain),
#    https://www.naturalearthdata.com/  ve resmi GitHub deposu
#    https://github.com/nvkelso/natural-earth-vector  (geojson/ne_110m_land.geojson)
#  Ham dosya depoya KONMAZ; bu betik yalnız derleme zamanı veri üretir.
#
#  Kullanım (yalnız Python 3 standart kütüphanesi):
#    python tools/gen_landmask.py --download                  # GitHub'dan indirir
#    python tools/gen_landmask.py C:\yol\ne_110m_land.geojson  # yerel dosya
#    python tools/gen_landmask.py <dosya> --ascii              # kaba önizleme
#
#  Izgara: eşdikdörtgen (equirectangular), GM_W x GM_H piksel, boylam
#  -180..+180, enlem GM_LAT_TOP..(GM_LAT_TOP - GM_LAT_SPAN). Piksel merkezi
#  örneklenir; çokgenler satır taramasıyla çift-tek kuralına göre doldurulur
#  (Natural Earth kara çokgenleri birbiriyle çakışmaz; delikler de doğru çıkar).
#
#  Çıktı biçimi (lib/graymap/src/graymap.h ile aynı sabitler):
#    gmMaskRowOfs[GM_H + 1] : her satırın gmMaskRle içindeki başlangıcı
#    gmMaskRle[]            : satır başına sırayla deniz, kara, deniz... koşu
#                             uzunlukları (bayt). 255'ten uzun koşu 255, 0, ...
#                             biçiminde bölünür (0 = diğer renkten sıfır piksel).
# =====================================================================
import hashlib
import json
import os
import sys
import urllib.request

GM_W = 640
GM_H = 240
GM_LAT_TOP = 78.0
GM_LAT_SPAN = 135.0

URL = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_110m_land.geojson"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib", "graymap", "src", "landmask_data.cpp")


def rings_of(geojson):
    for f in geojson["features"]:
        g = f["geometry"]
        if g["type"] == "Polygon":
            polys = [g["coordinates"]]
        elif g["type"] == "MultiPolygon":
            polys = g["coordinates"]
        else:
            continue
        for poly in polys:
            for ring in poly:
                yield ring


def rasterize(rings):
    edges = []
    for ring in rings:
        n = len(ring)
        for i in range(n):
            x1, y1 = ring[i][0], ring[i][1]
            x2, y2 = ring[(i + 1) % n][0], ring[(i + 1) % n][1]
            if y1 == y2:
                continue
            edges.append((x1, y1, x2, y2))
    rows = []
    for y in range(GM_H):
        lat = GM_LAT_TOP - (y + 0.5) * GM_LAT_SPAN / GM_H
        xs = []
        for (x1, y1, x2, y2) in edges:
            if (y1 > lat) != (y2 > lat):
                xs.append(x1 + (lat - y1) * (x2 - x1) / (y2 - y1))
        xs.sort()
        row = [0] * GM_W
        for k in range(0, len(xs) - 1, 2):
            a, b = xs[k], xs[k + 1]
            for x in range(GM_W):
                lon = -180.0 + (x + 0.5) * 360.0 / GM_W
                if a <= lon < b:
                    row[x] = 1
        rows.append(row)
    return rows


def rle(rows):
    data = []
    ofs = []
    for row in rows:
        ofs.append(len(data))
        color = 0
        x = 0
        while x < GM_W:
            n = 0
            while x < GM_W and row[x] == color:
                n += 1
                x += 1
            while n > 255:
                data += [255, 0]
                n -= 255
            data.append(n)
            color ^= 1
    ofs.append(len(data))
    return ofs, data


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if "--download" in sys.argv:
        with urllib.request.urlopen(URL, timeout=120) as r:
            raw = r.read()
        src = URL
    elif args:
        with open(args[0], "rb") as f:
            raw = f.read()
        src = os.path.basename(args[0])
    else:
        print(__doc__ or "kullanım: gen_landmask.py <ne_110m_land.geojson> | --download")
        return 2
    sha = hashlib.sha256(raw).hexdigest()
    gj = json.loads(raw.decode("utf-8"))
    rows = rasterize(list(rings_of(gj)))
    if "--ascii" in sys.argv:
        for y in range(0, GM_H, 6):
            print("".join("#" if rows[y][x] else "." for x in range(0, GM_W, 5)))
        return 0
    ofs, data = rle(rows)
    land = sum(sum(r) for r in rows)
    with open(OUT, "w", encoding="utf-8", newline="\n") as o:
        o.write("// =====================================================================\n")
        o.write("//  landmask_data.cpp — OTOMATİK ÜRETİLDİ (tools/gen_landmask.py), elle düzenlemeyin\n")
        o.write("//  Kaynak: Natural Earth 1:110m land (kamu malı), %s\n" % src)
        o.write("//  Natural Earth sürümü: nvkelso/natural-earth-vector master (VERSION 5.2.0-pre, 2026-12-06)\n")
        o.write("//  SHA-256: %s\n" % sha)
        o.write("//  Izgara %d x %d, enlem %.1f .. %.1f, boylam -180 .. 180; kara pikseli %d (%%%.1f)\n"
                % (GM_W, GM_H, GM_LAT_TOP, GM_LAT_TOP - GM_LAT_SPAN, land, 100.0 * land / (GM_W * GM_H)))
        o.write("//  RLE %d bayt + satır tablosu %d bayt (ham 1 bit: %d bayt)\n" % (len(data), 2 * len(ofs), GM_W * GM_H // 8))
        o.write("// =====================================================================\n")
        o.write('#include "graymap.h"\n\n')
        o.write("static_assert(GM_W == %d && GM_H == %d, \"tools/gen_landmask.py ile graymap.h uyuşmuyor\");\n\n" % (GM_W, GM_H))
        o.write("const uint16_t gmMaskRowOfs[GM_H + 1] = {\n")
        for i in range(0, len(ofs), 16):
            o.write("    " + ", ".join(str(v) for v in ofs[i:i + 16]) + ",\n")
        o.write("};\n\n")
        o.write("const uint8_t gmMaskRle[%d] = {\n" % len(data))
        for i in range(0, len(data), 24):
            o.write("    " + ", ".join(str(v) for v in data[i:i + 24]) + ",\n")
        o.write("};\n")
    print("yazildi: %s (RLE %d B, kara %%%.1f)" % (os.path.normpath(OUT), len(data), 100.0 * land / (GM_W * GM_H)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
