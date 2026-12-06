#!/usr/bin/env python3
# =====================================================================
#  gen_cty.py — AD1C cty.dat (country-files.com) -> lib/ctydb/src/cty_data.cpp
#
#  Kullanım (proje klasöründe):
#     python tools/gen_cty.py --download          # cty.dat'ı indirip üretir
#     python tools/gen_cty.py yol/cty.dat         # elinizdeki dosyadan üretir
#
#  Kaynak: Jim Reisert AD1C, "CTY files", https://www.country-files.com/
#          cty.dat (CT/N1MM biçimi). Serbestçe kullanılabilir; dosyayı
#          güncel tutmak için birkaç ayda bir yeniden üretin.
#
#  Üretilen tablo:
#   - Varlık (DXCC/WAE) tablosu: ad, birincil önek, enlem/boylam (x100),
#     kıta. cty.dat boylamı BATI POZİTİF verir; burada DOĞU POZİTİF'e çevrilir.
#   - Önek tablosu (alfabetik sıralı): önek -> varlık; önekte <enlem/boylam>
#     geçersiz kılma varsa ayrıca saklanır.
#   - '=' ile başlayan tam çağrı istisnaları ALINMAZ (flash tasarrufu).
#   - '*' ile başlayan WAE varlıkları (ör. *TA1 Avrupa Türkiyesi) alınır;
#     en uzun önek eşleşmesi zaten daha ayrıntılı olanı seçer.
# =====================================================================
import os
import re
import sys
import urllib.request

URL = "https://www.country-files.com/cty/cty.dat"
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "lib", "ctydb", "src", "cty_data.cpp")


def parse(text):
    ents = []
    # Kayıtlar ';' ile biter; başlık satırı 8 alanlı ':' listesi
    for rec in text.split(";"):
        rec = rec.strip()
        if not rec:
            continue
        parts = rec.split(":")
        if len(parts) < 9:
            continue
        name = parts[0].strip()
        cont = parts[3].strip()
        lat = float(parts[4])
        lon = -float(parts[5])          # batı+ -> doğu+
        pfx = parts[7].strip()
        aliases = [a.strip() for a in ":".join(parts[8:]).replace("\n", " ").split(",")]
        ents.append((name, pfx, lat, lon, cont, [a for a in aliases if a]))
    return ents


ALIAS_RE = re.compile(r"^([A-Z0-9/]+)((?:\(\d+\)|\[\d+\]|<[^>]*>|\{[A-Z]{2}\}|~[^~]*~)*)$")


def main():
    if len(sys.argv) < 2:
        print(__doc__ or "kullanim: gen_cty.py --download | cty.dat")
        sys.exit(2)
    if sys.argv[1] == "--download":
        req = urllib.request.Request(URL, headers={"User-Agent": "TelsizPanosu-gen/1.0"})
        text = urllib.request.urlopen(req, timeout=30).read().decode("latin-1")
    else:
        text = open(sys.argv[1], encoding="latin-1").read()

    ents = parse(text)
    prefixes = {}
    skipped_exact = 0
    dup = 0
    for ei, (name, pfx, lat, lon, cont, aliases) in enumerate(ents):
        for a in aliases:
            if a.startswith("="):
                skipped_exact += 1
                continue
            m = ALIAS_RE.match(a)
            if not m:
                print("UYARI: anlasilmayan onek:", a, file=sys.stderr)
                continue
            p, mods = m.group(1), m.group(2)
            ov = re.search(r"<([-\d.]+)/([-\d.]+)>", mods)
            olat = olon = None
            if ov:
                olat = float(ov.group(1))
                olon = -float(ov.group(2))
            if p in prefixes:
                dup += 1
                continue                    # ilk görüleni tut
            prefixes[p] = (ei, olat, olon)

    if len(ents) > 65535:
        raise SystemExit("cok fazla varlik")

    def q(v):
        return int(round(v * 100))

    lines = []
    lines.append("// cty_data.cpp - OTOMATIK URETILDI: tools/gen_cty.py (elle degistirmeyin)")
    lines.append("// Kaynak: AD1C cty.dat, https://www.country-files.com/ (serbest kullanim)")
    ver = re.search(r"VER(\d{8})", text)
    lines.append("// cty.dat surumu: %s" % (ver.group(1) if ver else "bilinmiyor"))
    lines.append("// Varlik: %d, onek: %d, atlanan tam cagri (=): %d, tekrar eden onek: %d"
                 % (len(ents), len(prefixes), skipped_exact, dup))
    lines.append('#include "ctydb.h"')
    lines.append("")
    lines.append("const CtyEntity CTY_ENTITIES[] = {")
    for (name, pfx, lat, lon, cont, _a) in ents:
        nm = name.replace("\\", "\\\\").replace('"', '\\"')
        lines.append('    {"%s", "%s", %d, %d, "%s"},' % (nm, pfx.lstrip("*"), q(lat), q(lon), cont))
    lines.append("};")
    lines.append("const uint16_t CTY_ENTITY_COUNT = %d;" % len(ents))
    lines.append("")
    lines.append("// Alfabetik (strcmp) sirali; ikili arama icin")
    # Kompakt: char[CTY_PFX_LEN] + uint16 = 8 bayt/önek (işaretçi yok)
    lines.append("const CtyPrefix CTY_PREFIXES[] = {")
    maxlen = 0
    overrides = []
    for idx, p in enumerate(sorted(prefixes.keys(), key=lambda s: s.encode("ascii"))):
        ei, olat, olon = prefixes[p]
        maxlen = max(maxlen, len(p))
        if len(p) > 5:
            raise SystemExit("onek CTY_PFX_LEN'e sigmiyor: " + p)
        lines.append('    {"%s", %d},' % (p, ei))
        if olat is not None:
            overrides.append((idx, q(olat), q(olon)))
    lines.append("};")
    lines.append("const uint16_t CTY_PREFIX_COUNT = %d;" % len(prefixes))
    lines.append("const uint8_t  CTY_PREFIX_MAXLEN = %d;" % maxlen)
    lines.append("")
    lines.append("// Onek kendi konumunu veriyorsa (cty.dat <enlem/boylam>), onek indeksine gore sirali")
    lines.append("const CtyOverride CTY_OVERRIDES[] = {")
    for (i, a, b) in overrides:
        lines.append("    {%d, %d, %d}," % (i, a, b))
    if not overrides:
        lines.append("    {0xFFFF, 0, 0},   // yok (bos dizi olmasin diye)")
    lines.append("};")
    lines.append("const uint16_t CTY_OVERRIDE_COUNT = %d;" % len(overrides))
    lines.append("")
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines))
    print("Yazildi: %s (%d varlik, %d onek, en uzun %d)" % (os.path.normpath(OUT), len(ents), len(prefixes), maxlen))


if __name__ == "__main__":
    main()
