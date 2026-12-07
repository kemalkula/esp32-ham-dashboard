# Gizli bilgi taramasi: config.h degerleri baska dosyada geciyor mu? Proje kokunden: python -I tools/secscan.py
import re,os
CFG=os.path.normpath('include/config.h')
cfg=open(CFG,encoding='utf-8',errors='replace').read()
keys=['WIFI_SSID','WIFI_PASS','WEB_PASS','OPERATOR_EMAIL','OPERATOR_NAME','PORTAL_AP_PASS']
vals={}
for k in keys:
    m=re.search(r'#define\s+'+k+r'\s+"([^"]*)"',cfg)
    if m and len(m.group(1))>=4: vals[k]=m.group(1)
print('config.h anahtarlari:',sorted(vals))
ex=open('include/config.example.h',encoding='utf-8',errors='replace').read()
secret={}
for k,v in vals.items():
    same=('"'+v+'"') in ex
    print(k,'example ile ayni' if same else 'example ile FARKLI (gizli)')
    if not same: secret[k]=v
def files():
    for root,ds,fs in os.walk('.'):
        ds[:]=[d for d in ds if d not in ('.pio','.vscode','.git')]
        for f in fs:
            p=os.path.normpath(os.path.join(root,f))
            if p==CFG: continue
            try: yield p,open(p,encoding='utf-8',errors='ignore').read()
            except Exception: pass
hits=[(p,k) for p,t in files() for k,v in secret.items() if v in t]
print('sizinti:',hits if hits else 'yok')
pat=re.compile(r'(password|passwd|api[_-]?key|token|secret)\s*[=:]\s*"[^"]{6,}"',re.I)
for p,t in files():
    for m in pat.finditer(t): print('desen:',p,m.group(0)[:60])
