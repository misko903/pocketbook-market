/* From github.com/eVersor-HN/POCKETBOOK-APPS (MIT, see LICENSE); the command "wait" was added here.
 * Nachbau der InkView-Bibliothek fuer den PC.
 *
 * Genug von InkView, um unsere Apps auf dem Rechner zu uebersetzen und
 * laufen zu lassen: Zeichnen in einen Graustufen-Bildspeicher von
 * 1072 x 1448 Punkten, Schrift ueber FreeType mit den Roboto-Dateien aus der
 * Firmware, Ereignisse aus einer Skriptdatei, Bildschirmfotos als PGM.
 *
 * Kein Emulator des Geraets - nur unsere eigenen Programme laufen hier, mit
 * denselben Quelltexten wie auf dem PocketBook. Was hier richtig aussieht,
 * sieht auf dem Geraet fast sicher auch richtig aus; die Wortumbrueche und
 * Schriftmasse koennen um ein paar Punkte abweichen.
 *
 * Umgebung:
 *   NACHBAU_SKRIPT    Datei mit Ereignissen (Standard: Standardeingabe)
 *   NACHBAU_AUSGABE   Ordner fuer Bildschirmfotos (Standard: .)
 *   NACHBAU_FONTS     Ordner mit Roboto-Regular.ttf und Roboto-Bold.ttf
 *   NACHBAU_LANG      Sprache fuer currentLang() (Standard: de)
 *
 * Skriptbefehle, eine je Zeile:
 *   tap X Y            Fingertipp (EVT_POINTERUP)
 *   key NAME           Taste: back next prev next2 prev2 up down left right ok menu home
 *   text ...           Antwort auf die offene Bildschirmtastatur
 *   dialog N           Knopf N (1 oder 2) im offenen Dialog
 *   timer              alle wartenden Zeitgeber ausloesen
 *   wait               fires timers until none is left (background work is over)
 *   dark               switches the dark mode of the firmware
 *   shot NAME          Bildschirmfoto NAME.pgm
 *   end                Programm beenden
 *   # ...              Kommentar
 */
#include "inkview.h"
#include <math.h>
#include <unistd.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#define W 1072
#define H 1448

static unsigned char fb[W * H];
static iv_handler handler;
extern int simNegative(int change);  /* extras.cpp */
static int laeuft = 1;
static int panel = PANEL_DISABLED;
static FT_Library ft;
static const ifont *aktuell;
static int aktuell_farbe = BLACK;
static FILE *skript;
static char ausgabe[512] = ".";
static int schuss = 0;

/* wartende Rueckrufe */
static iv_keyboardhandler kb_handler;
static char *kb_buffer; static int kb_max;
static iv_dialoghandler dlg_handler;
static struct { const char *name; iv_timerproc proc; int ms; } timer[16];
static int n_timer = 0;

/* ---------- Bildspeicher ---------- */

static unsigned char grau(int farbe)
{
    return (unsigned char)(((farbe >> 16 & 255) + (farbe >> 8 & 255) + (farbe & 255)) / 3);
}
static void punkt(int x, int y, int farbe)
{
    if (x >= 0 && x < W && y >= 0 && y < H) fb[y * W + x] = grau(farbe);
}
int ScreenWidth() { return W; }
int ScreenHeight() { return H; }
void ClearScreen() { memset(fb, 255, sizeof fb); }
void FillArea(int x, int y, int w, int h, int farbe)
{
    int i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) punkt(i, j, farbe);
}
void InvertArea(int x, int y, int w, int h)
{
    int i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++)
        if (i >= 0 && i < W && j >= 0 && j < H) fb[j * W + i] = 255 - fb[j * W + i];
}
void DrawLine(int x1, int y1, int x2, int y2, int farbe)
{
    int dx = abs(x2 - x1), dy = -abs(y2 - y1), sx = x1 < x2 ? 1 : -1, sy = y1 < y2 ? 1 : -1, err = dx + dy;
    for (;;) {
        punkt(x1, y1, farbe);
        if (x1 == x2 && y1 == y2) break;
        { int e2 = 2 * err;                  /* einmal berechnen, sonst laeuft die Linie ueber das Ziel hinaus */
          if (e2 >= dy) { err += dy; x1 += sx; }
          if (e2 <= dx) { err += dx; y1 += sy; } }
    }
}
void DrawRect(int x, int y, int w, int h, int farbe)
{
    DrawLine(x, y, x + w - 1, y, farbe); DrawLine(x, y + h - 1, x + w - 1, y + h - 1, farbe);
    DrawLine(x, y, x, y + h - 1, farbe); DrawLine(x + w - 1, y, x + w - 1, y + h - 1, farbe);
}
void DrawRectRound(int x, int y, int w, int h, int r, int farbe)
{
    /* Ecken als Viertelkreise, dazwischen gerade Linien */
    int i;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    DrawLine(x + r, y, x + w - 1 - r, y, farbe);
    DrawLine(x + r, y + h - 1, x + w - 1 - r, y + h - 1, farbe);
    DrawLine(x, y + r, x, y + h - 1 - r, farbe);
    DrawLine(x + w - 1, y + r, x + w - 1, y + h - 1 - r, farbe);
    for (i = 0; i <= r; i++) {
        int dy = (int)(sqrt((double)r * r - (double)i * i) + 0.5);
        punkt(x + r - i, y + r - dy, farbe);           punkt(x + w - 1 - r + i, y + r - dy, farbe);
        punkt(x + r - i, y + h - 1 - r + dy, farbe);   punkt(x + w - 1 - r + i, y + h - 1 - r + dy, farbe);
        punkt(x + r - dy, y + r - i, farbe);           punkt(x + w - 1 - r + dy, y + r - i, farbe);
        punkt(x + r - dy, y + h - 1 - r + i, farbe);   punkt(x + w - 1 - r + dy, y + h - 1 - r + i, farbe);
    }
}
void DrawCircle(int x0, int y0, int r, int farbe)
{
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        punkt(x0 + x, y0 + y, farbe); punkt(x0 - x, y0 + y, farbe); punkt(x0 + x, y0 - y, farbe); punkt(x0 - x, y0 - y, farbe);
        punkt(x0 + y, y0 + x, farbe); punkt(x0 - y, y0 + x, farbe); punkt(x0 + y, y0 - x, farbe); punkt(x0 - y, y0 - x, farbe);
        y++;
        if (err < 0) err += 2 * y + 1; else { x--; err += 2 * (y - x) + 1; }
    }
}

/* ---------- Schrift ---------- */

typedef struct { ifont f; FT_Face face; } Schrift;

char *iv_get_default_font(FONT_TYPE t)
{
    return t == FONT_BOLD || t == FONT_BOLDITALIC ? "Roboto-Bold" : "Roboto-Regular";
}

ifont *OpenFont(const char *name, int size, int aa)
{
    Schrift *s = calloc(1, sizeof *s);
    char pfad[600];
    const char *ordner = getenv("NACHBAU_FONTS");
    const char *datei = (name && strstr(name, "Bold")) ? "Roboto-Bold.ttf" : "Roboto-Regular.ttf";
    snprintf(pfad, sizeof pfad, "%s/%s", ordner ? ordner : ".", datei);
    if (FT_New_Face(ft, pfad, 0, &s->face)) { fprintf(stderr, "Schrift fehlt: %s\n", pfad); exit(2); }
    FT_Set_Pixel_Sizes(s->face, 0, size);
    s->f.name = strdup(name ? name : ""); s->f.size = size; s->f.aa = aa;
    s->f.isbold = strstr(datei, "Bold") != 0;
    s->f.height = size;
    return &s->f;
}
void CloseFont(ifont *f) { if (f) { FT_Done_Face(((Schrift *)f)->face); free(f->name); free(f); } }
void SetFont(const ifont *f, int farbe) { aktuell = f; aktuell_farbe = farbe; }

/* UTF-8 -> Codepunkt */
static const char *utf8(const char *s, unsigned *cp)
{
    unsigned char c = (unsigned char)*s;
    if (c < 0x80) { *cp = c; return s + 1; }
    if ((c & 0xE0) == 0xC0 && s[1]) { *cp = ((c & 0x1F) << 6) | (s[1] & 0x3F); return s + 2; }
    if ((c & 0xF0) == 0xE0 && s[1] && s[2]) { *cp = ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F); return s + 3; }
    if (s[1] && s[2] && s[3]) { *cp = ((c & 0x07) << 18) | ((s[1] & 0x3F) << 12) | ((s[2] & 0x3F) << 6) | (s[3] & 0x3F); return s + 4; }
    *cp = '?'; return s + 1;
}

static int breite_n(const char *s, int n)
{
    FT_Face face = ((Schrift *)aktuell)->face;
    const char *e = s + n; int b = 0; unsigned cp;
    while (s < e && *s) {
        s = utf8(s, &cp);
        if (FT_Load_Char(face, cp, FT_LOAD_DEFAULT) == 0) b += face->glyph->advance.x >> 6;
    }
    return b;
}
int StringWidth(const char *s) { return aktuell ? breite_n(s, strlen(s)) : 0; }

static void zeichne_zeile(int x, int y, const char *s, int n)
{
    /* y ist die Grundlinie */
    FT_Face face = ((Schrift *)aktuell)->face;
    const char *e = s + n; unsigned cp;
    while (s < e && *s) {
        s = utf8(s, &cp);
        if (FT_Load_Char(face, cp, FT_LOAD_RENDER)) continue;
        {
            FT_Bitmap *bm = &face->glyph->bitmap;
            int i, j, gx = x + face->glyph->bitmap_left, gy = y - face->glyph->bitmap_top;
            for (j = 0; j < (int)bm->rows; j++) for (i = 0; i < (int)bm->width; i++) {
                int a = bm->buffer[j * bm->pitch + i];
                int px = gx + i, py = gy + j;
                if (a && px >= 0 && px < W && py >= 0 && py < H) {
                    int alt = fb[py * W + px], neu = grau(aktuell_farbe);
                    fb[py * W + px] = (unsigned char)((alt * (255 - a) + neu * a) / 255);
                }
            }
            x += face->glyph->advance.x >> 6;
        }
    }
}

/* Zeilenumbruch: Zeilen als (Anfang, Laenge) */
static int umbrechen(const char *s, int w, const char **anf, int *len, int max)
{
    int n = 0;
    while (*s && n < max) {
        const char *zeile = s, *letzte_luecke = 0; int l = 0;
        while (*s && *s != '\n') {
            int lb;
            const char *wort_ende = s;
            while (*wort_ende && *wort_ende != ' ' && *wort_ende != '\n') wort_ende++;
            lb = breite_n(zeile, (int)(wort_ende - zeile));
            if (lb > w && l > 0) break;              /* passt nicht mehr: Zeile davor beenden */
            if (lb > w) {                            /* ein einzelnes Wort ist zu lang: Zeichenweise */
                const char *p = zeile;
                while (*p && *p != ' ' && *p != '\n') { const char *q = utf8(p, &(unsigned){0}); if (breite_n(zeile, (int)(q - zeile)) > w) break; p = q; }
                if (p == zeile) p = utf8(p, &(unsigned){0});
                s = p; l = (int)(p - zeile); letzte_luecke = 0; break;
            }
            s = wort_ende; l = (int)(s - zeile);
            if (*s == ' ') { letzte_luecke = s; s++; }
        }
        anf[n] = zeile; len[n] = l; n++;
        if (*s == '\n') s++;
        (void)letzte_luecke;
    }
    return n;
}

int TextRectHeight(int w, const char *s, int flags)
{
    const char *anf[400]; int len[400];
    int n = aktuell ? umbrechen(s, w, anf, len, 400) : 1;
    return n * (aktuell ? aktuell->size : 20);
}

char *DrawTextRect(int x, int y, int w, int h, const char *s, int flags)
{
    const char *anf[400]; int len[400];
    int n, i, zh, gesamt, y0;
    FT_Face face;
    if (!aktuell || !s) return 0;
    face = ((Schrift *)aktuell)->face;
    zh = aktuell->size;
    n = umbrechen(s, w, anf, len, 400);
    gesamt = n * zh;
    if (flags & VALIGN_MIDDLE) y0 = y + (h - gesamt) / 2;
    else if (flags & VALIGN_BOTTOM) y0 = y + h - gesamt;
    else y0 = y;
    for (i = 0; i < n; i++) {
        int b = breite_n(anf[i], len[i]), xz = x;
        int grund = y0 + i * zh + (face->size->metrics.ascender >> 6);
        if (i * zh + zh > h + zh / 2 && i > 0) return (char *)anf[i];   /* passt nicht mehr: Rest zurueckgeben */
        if (flags & ALIGN_CENTER) xz = x + (w - b) / 2;
        else if (flags & ALIGN_RIGHT) xz = x + w - b;
        zeichne_zeile(xz, grund, anf[i], len[i]);
    }
    return 0;
}

/* ---------- Auffrischen, Bildschirmfotos ---------- */

static void speichern(const char *name)
{
    char pfad[700]; FILE *f;
    snprintf(pfad, sizeof pfad, "%s/%s.pgm", ausgabe, name);
    f = fopen(pfad, "wb");
    if (!f) { fprintf(stderr, "kann %s nicht schreiben\n", pfad); return; }
    fprintf(f, "P5\n%d %d\n255\n", W, H);
    if (simNegative(0)) for (int i = 0; i < W * H; i++) fputc(255 - fb[i], f);
    else fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    printf("BILD %s\n", pfad);
}
void FullUpdate() { schuss++; }
void PartialUpdate(int x, int y, int w, int h) { schuss++; }
void PartialUpdateBW(int x, int y, int w, int h) { schuss++; }

/* ---------- Leiste, Sprache, Buch ---------- */
void SetPanelType(int t) { panel = t; }
int GetPanelType() { return panel; }
int PanelHeight() { return panel == PANEL_DISABLED ? 0 : 106; }
const char *currentLang() { const char *l = getenv("NACHBAU_LANG"); return l ? l : "de"; }
int OpenBook(const char *pfad, const char *param, int flags) { printf("BUCH %s\n", pfad); return 0; }
void CloseApp() { laeuft = 0; }

/* ---------- Tastatur, Meldung, Dialog, Zeitgeber ---------- */
void OpenKeyboard(const char *titel, char *puffer, int maxlen, int flags, iv_keyboardhandler h)
{
    kb_handler = h; kb_buffer = puffer; kb_max = maxlen;
    printf("TASTATUR \"%s\" vorgabe=\"%s\"%s\n", titel ? titel : "", puffer ? puffer : "", (flags & KBD_NUMERIC) ? " (Zahlen)" : "");
    /* angedeutet: grauer Balken unten wie die Bildschirmtastatur */
    FillArea(0, H - 400, W, 400, LGRAY);
    SetFont(aktuell, BLACK);
    if (aktuell) DrawTextRect(20, H - 390, W - 40, 60, titel ? titel : "", ALIGN_LEFT);
}
void Message(int icon, const char *titel, const char *text, int timeout)
{
    printf("MELDUNG \"%s\": %s\n", titel ? titel : "", text ? text : "");
    FillArea(100, 500, W - 200, 300, WHITE); DrawRect(100, 500, W - 200, 300, BLACK); DrawRect(102, 502, W - 204, 296, BLACK);
    if (aktuell) { DrawTextRect(130, 520, W - 260, 60, titel, ALIGN_LEFT); DrawTextRect(130, 600, W - 260, 180, text, ALIGN_LEFT); }
}
void Dialog(int icon, const char *titel, const char *text, const char *k1, const char *k2, iv_dialoghandler h)
{
    dlg_handler = h;
    printf("DIALOG \"%s\": %s  [%s] [%s]\n", titel ? titel : "", text ? text : "", k1 ? k1 : "", k2 ? k2 : "");
    FillArea(100, 500, W - 200, 360, WHITE); DrawRect(100, 500, W - 200, 360, BLACK); DrawRect(102, 502, W - 204, 356, BLACK);
    if (aktuell) {
        DrawTextRect(130, 520, W - 260, 60, titel, ALIGN_LEFT); DrawTextRect(130, 600, W - 260, 160, text, ALIGN_LEFT);
        DrawRect(140, 780, 340, 60, BLACK); DrawTextRect(140, 780, 340, 60, k1, ALIGN_CENTER | VALIGN_MIDDLE);
        DrawRect(W - 480, 780, 340, 60, BLACK); DrawTextRect(W - 480, 780, 340, 60, k2, ALIGN_CENTER | VALIGN_MIDDLE);
    }
}
void SetHardTimer(const char *name, iv_timerproc p, int ms)
{
    int i;
    for (i = 0; i < n_timer; i++) if (timer[i].proc == p) { timer[i].ms = ms; return; }
    if (n_timer < 16) { timer[n_timer].name = name; timer[n_timer].proc = p; timer[n_timer].ms = ms; n_timer++; }
}
void ClearTimer(iv_timerproc p)
{
    int i, j;
    for (i = 0; i < n_timer; i++) if (timer[i].proc == p) { for (j = i; j + 1 < n_timer; j++) timer[j] = timer[j + 1]; n_timer--; return; }
}
static void timer_feuern(void)
{
    int i, n = n_timer; iv_timerproc p[16];
    for (i = 0; i < n; i++) p[i] = timer[i].proc;
    n_timer = 0;                                  /* Hard-Timer feuern einmal */
    for (i = 0; i < n; i++) p[i]();
}

/* ---------- Hauptschleife ---------- */

void InkViewMain(iv_handler h)
{
    char zeile[2048];
    const char *sk = getenv("NACHBAU_SKRIPT"), *aus = getenv("NACHBAU_AUSGABE");
    handler = h;
    setvbuf(stdout, NULL, _IOLBF, 0);         /* Meldungen sofort, auch wenn das Programm haengt */
    if (aus) snprintf(ausgabe, sizeof ausgabe, "%s", aus);
    if (FT_Init_FreeType(&ft)) { fprintf(stderr, "FreeType fehlt\n"); exit(2); }
    skript = sk ? fopen(sk, "r") : stdin;
    if (!skript) { fprintf(stderr, "Skript fehlt: %s\n", sk); exit(2); }
    ClearScreen();
    handler(EVT_INIT, 0, 0);
    handler(EVT_SHOW, 0, 0);
    while (laeuft && fgets(zeile, sizeof zeile, skript)) {
        char cmd[32] = ""; int a = 0, b = 0;
        zeile[strcspn(zeile, "\r\n")] = 0;
        if (!zeile[0] || zeile[0] == '#') continue;
        sscanf(zeile, "%31s %d %d", cmd, &a, &b);
        if (strcmp(cmd, "tap") == 0) handler(EVT_POINTERUP, a, b);
        else if (strcmp(cmd, "key") == 0) {
            const char *k = zeile + 4;
            static const struct { const char *name; int code; } tasten[] = {
                {"back", IV_KEY_BACK}, {"next", IV_KEY_NEXT}, {"prev", IV_KEY_PREV}, {"next2", IV_KEY_NEXT2}, {"prev2", IV_KEY_PREV2},
                {"up", IV_KEY_UP}, {"down", IV_KEY_DOWN}, {"left", IV_KEY_LEFT}, {"right", IV_KEY_RIGHT},
                {"ok", IV_KEY_OK}, {"menu", IV_KEY_MENU}, {"home", IV_KEY_HOME}};
            int code = 0;
            for (a = 0; a < (int)(sizeof tasten / sizeof tasten[0]); a++) if (strcmp(k, tasten[a].name) == 0) code = tasten[a].code;
            if (!code) { printf("UNBEKANNT: %s\n", zeile); continue; }
            handler(EVT_KEYPRESS, code, 0);
        }
        else if (strcmp(cmd, "text") == 0) {
            iv_keyboardhandler kh = kb_handler;
            if (!kh) { printf("FEHLER: keine Tastatur offen\n"); continue; }
            snprintf(kb_buffer, kb_max, "%s", strlen(zeile) > 5 ? zeile + 5 : "");
            kb_handler = 0;
            kh(kb_buffer);
        }
        else if (strcmp(cmd, "dialog") == 0) {
            iv_dialoghandler dh = dlg_handler;
            if (!dh) { printf("FEHLER: kein Dialog offen\n"); continue; }
            dlg_handler = 0; dh(a);
        }
        else if (strcmp(cmd, "dark") == 0) { simNegative(1); handler(268, 0, 0); }
        else if (strcmp(cmd, "timer") == 0) timer_feuern();
        else if (strcmp(cmd, "wait") == 0) { for (a = 0; n_timer && a < 1200; a++) { usleep(100000); timer_feuern(); } }
        else if (strcmp(cmd, "shot") == 0) speichern(zeile + 5);
        else if (strcmp(cmd, "end") == 0) break;
        else printf("UNBEKANNT: %s\n", zeile);
        if (kb_handler) printf("(Tastatur wartet auf »text ...«)\n");
        if (dlg_handler) printf("(Dialog wartet auf »dialog 1|2«)\n");
    }
    handler(EVT_EXIT, 0, 0);
    printf("ENDE nach %d Auffrischungen\n", schuss);
}
