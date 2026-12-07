# Seri log okuyucu: karti yeniden baslatir, 100 sn boyunca onemli satirlari yazar (COM9).
import serial,time
s=serial.Serial('COM9',115200,timeout=0.2)
s.dtr=False;s.rts=True;time.sleep(0.1);s.rts=False
t=time.time();buf=b''
while time.time()-t<100: buf+=s.read(4096)
s.close()
for l in buf.decode('utf-8','replace').splitlines():
    if any(k in l for k in ('[SPLASH','[WX','[SOLAR','[MEM','[NTP','[WIFI','Guru','abort','panic','[E]','[EKRAN','[BAT','[DXC','[UYDU','[APRS','[GRAY','[SAT','[WEB','tasindi','Guru')): print(l[:200])
