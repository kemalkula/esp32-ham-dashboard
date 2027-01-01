#pragma once
//
//  qth.h — Ev ve saha lokatörü (madde 48)
//
//  active: panonun o an kullandığı lokatör (Settings.locator)
//  home  : kullanıcının yazdığı ev lokatörü (Settings.homeLoc)
//  İkisi farklıysa pano "SAHADA"dır; ayrı bir bayrak tutulmaz.
//
#include <string.h>

#define QTH_LEN 8

static inline void qthCopy(char *d, const char *s) { strncpy(d, s, QTH_LEN - 1); d[QTH_LEN - 1] = 0; }
static inline bool qthIsField(const char *active, const char *home) { return strcmp(active, home) != 0; }
// Ev lokatörü değişti. Evdeyken etkin konum da değişir; sahadayken saha konumu korunur.
static inline void qthSetHome(char *active, char *home, const char *loc) {
    bool field = qthIsField(active, home);
    qthCopy(home, loc);
    if (!field) qthCopy(active, loc);
}
// Etkin konum; boş = eve dön. Ev 4 karakterliyse (KN40) o karenin içi de evdir.
static inline void qthSetActive(char *active, const char *home, const char *loc) {
    bool atHome = !loc[0] || (strlen(home) == 4 && strncmp(loc, home, 4) == 0);
    qthCopy(active, atHome ? home : loc);
}
// NVS'e yazılacak saha lokatörü ("" = evde)
static inline const char *qthFieldToSave(const char *active, const char *home) { return qthIsField(active, home) ? active : ""; }
