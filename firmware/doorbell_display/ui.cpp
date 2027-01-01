#include <esp_heap_caps.h>
#include "ui.h"

#include <time.h>

#include "font_icons.h"
#include "font_lato_bold.h"
#include "font_lato_regular.h"
#include "cfg.h"
#include "door.h"
#include "net.h"
#include "nuki.h"
#include "ui_common.h"

const lv_font_t *f12, *f14, *f16, *f20, *f28, *f36b, *fClock, *fHome;
const lv_font_t *fi14, *fi16, *fi20, *fi28;

static const char *PAGE_NAME[2] = {"Start", "Einstellungen"};
static const char *PAGE_ICON[2] = {IC_HOUSE, IC_GEAR};

static lv_obj_t *page[2];
static lv_obj_t *navIcon[2], *navText[2];

// Startseite: Uhr, darunter je eine Karte für Schloss und Türspion mit Gerätebild
static lv_obj_t *clockL, *dateL, *cardN, *cardD, *doorIcon, *doorL, *doorAgo, *nukiIcon, *nukiState, *nukiNote;
static lv_obj_t *btnLock, *btnUnlock, *modal, *modalTitle;

static uint8_t *devBuf[DEV_SLOTS] = {nullptr, nullptr};
static lv_img_dsc_t devDsc[DEV_SLOTS];
static lv_obj_t *devImg[DEV_SLOTS], *devGlyph[DEV_SLOTS];

static int curPage = 0;
static void refresh_page(int i);

static void show_page(int i) {
  curPage = i;
  for (int p = 0; p < 2; p++) {
    if (p == i) lv_obj_clear_flag(page[p], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(page[p], LV_OBJ_FLAG_HIDDEN);
    const uint32_t c = p == i ? C_ACC : C_TEXT;
    lv_obj_set_style_text_color(navIcon[p], lv_color_hex(c), 0);
    lv_obj_set_style_text_color(navText[p], lv_color_hex(c), 0);
  }
  refresh_page(i);
}

static void nav_cb(lv_event_t *e) { show_page((int)(intptr_t)lv_event_get_user_data(e)); }
static void show_cb(lv_event_t *) { door_test(); }

static uint32_t modalSince = 0;
static void noop_cb(lv_event_t *) {}
static void lock_cb(lv_event_t *) { nuki_action(false); lv_label_set_text(nukiNote, "Zuschließen wird gesendet …"); }
static void unlock_ask_cb(lv_event_t *) { modalSince = millis(); lv_obj_clear_flag(modal, LV_OBJ_FLAG_HIDDEN); }
static void cancel_cb(lv_event_t *) { lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN); }
static void unlock_go_cb(lv_event_t *) { lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN); nuki_action(true); lv_label_set_text(nukiNote, "Aufschließen wird gesendet …"); }

// Gerätebilder (neu) laden; ohne Bild steht ein großes Symbol an der Stelle
static void dev_apply() {
  for (int i = 0; i < DEV_SLOTS; i++) {
    if (dev_has(i) && !devBuf[i]) devBuf[i] = (uint8_t *)heap_caps_malloc(DEV_BYTES, MALLOC_CAP_SPIRAM);
    const bool ok = devBuf[i] && dev_read(i, devBuf[i]);
    if (ok) {
      devDsc[i].header.cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
      devDsc[i].header.w = DEV_W;
      devDsc[i].header.h = DEV_H;
      devDsc[i].data_size = DEV_BYTES;
      devDsc[i].data = devBuf[i];
      lv_img_cache_invalidate_src(&devDsc[i]);
      lv_img_set_src(devImg[i], &devDsc[i]);
      lv_obj_invalidate(devImg[i]);
      lv_obj_clear_flag(devImg[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(devGlyph[i], LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(devImg[i], LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(devGlyph[i], LV_OBJ_FLAG_HIDDEN);
    }
  }
}

// Karte mit Gerätebild links; rechts Zustand, Hinweis und Tasten
static lv_obj_t *dev_card(lv_obj_t *p, int x, int dev, const char *glyph) {
  lv_obj_t *c = ui_glass(p, x, 128, 370, 280, 20);
  lv_obj_set_style_bg_color(c, lv_color_hex(th.bg), 0);   // dichter Grund, damit Text auch über hellen Hintergrundbildern lesbar ist
  lv_obj_set_style_bg_opa(c, 175, 0);
  devImg[dev] = lv_img_create(c);
  lv_obj_set_pos(devImg[dev], 12, 18);
  devGlyph[dev] = ui_icon_w(c, fi28, C_DM, glyph, 12, 124, DEV_W);
  return c;
}

// Zeile mit Zeilenumbruch in der rechten Kartenhälfte
static lv_obj_t *card_text(lv_obj_t *c, const lv_font_t *font, uint32_t color, int y, int h) {
  lv_obj_t *l = ui_label_w(c, font, color, " ", 174, y, 184, LV_TEXT_ALIGN_LEFT);
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  lv_obj_set_height(l, h);
  return l;
}

static void build_start(lv_obj_t *p) {
  clockL = ui_label_w(p, fClock, C_TEXT, "--:--", 0, 0, SCREEN_W, LV_TEXT_ALIGN_CENTER);
  dateL = ui_label_w(p, f20, C_MU, " ", 0, 88, SCREEN_W, LV_TEXT_ALIGN_CENTER);

  cardN = dev_card(p, 20, 0, IC_LOCK);
  nukiIcon = ui_icon(cardN, fi28, C_DM, IC_LOCK, 174, 16);
  nukiState = card_text(cardN, f20, C_TEXT, 52, 52);
  nukiNote = card_text(cardN, f16, C_MU, 106, 38);
  btnUnlock = ui_button_i(cardN, 174, 150, 182, 52, IC_LOCK_OPEN, "Aufschließen", C_WARM, unlock_ask_cb, nullptr);
  btnLock = ui_button_i(cardN, 174, 212, 182, 52, IC_LOCK, "Zuschließen", C_OK, lock_cb, nullptr);

  cardD = dev_card(p, 410, 1, IC_BELL);
  doorIcon = ui_icon(cardD, fi28, C_DM, IC_BELL, 174, 16);
  doorL = card_text(cardD, f20, C_TEXT, 52, 150);
  doorAgo = card_text(cardD, f16, C_MU, 106, 38);
  ui_button_i(cardD, 174, 212, 182, 52, IC_VIDEO, "Live-Bild", C_ACC, show_cb, nullptr);
  dev_apply();

  // Rückfrage zum Aufschließen: gedrückt halten, damit nichts aus Versehen aufgeht
  modal = ui_plain(lv_layer_top(), 0, 0, SCREEN_W, SCREEN_H);
  lv_obj_set_style_bg_color(modal, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(modal, LV_OPA_70, 0);
  lv_obj_add_flag(modal, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *mc = ui_plain(modal, 140, 110, 520, 250);
  lv_obj_set_style_radius(mc, 20, 0);
  lv_obj_set_style_bg_color(mc, lv_color_hex(0x1b2238), 0);
  lv_obj_set_style_bg_opa(mc, LV_OPA_COVER, 0);
  modalTitle = ui_label_w(mc, f28, 0xeef0f4, "Tür aufschließen?", 0, 28, 520, LV_TEXT_ALIGN_CENTER);
  ui_label_w(mc, f16, 0xa9b4d0, "Zum Bestätigen die Taste gedrückt halten", 0, 84, 520, LV_TEXT_ALIGN_CENTER);
  lv_obj_t *go = ui_button_i(mc, 30, 150, 270, 60, IC_LOCK_OPEN, "Gedrückt halten", C_WARM, noop_cb, nullptr);
  lv_obj_add_event_cb(go, unlock_go_cb, LV_EVENT_LONG_PRESSED, nullptr);
  ui_button(mc, 320, 150, 170, 60, "Abbrechen", C_ACC, cancel_cb, nullptr);
  lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN);
}

// TinyTTF legt den Cache für (Cachegröße / Schriftgröße²) Zeichen an: zu klein gewählt sind es null Einträge und das
// Programm teilt durch null. Darum bekommt jede Schrift Platz für eine feste Zahl Zeichen.
static const lv_font_t *ttf(const unsigned char *data, size_t len, int size) {
  const int glyphs = size <= 20 ? 160 : size <= 40 ? 80 : 16;
  return lv_tiny_ttf_create_data_ex(data, len, size, (size_t)size * size * glyphs);
}

static lv_obj_t *bgImg, *bgDim;
static lv_img_dsc_t bgDsc;
static uint8_t *bgBuf = nullptr;
static int bgLoaded = -2;
static bool bgDirty = true, rebuildPending = false;
static uint32_t bgRev = 0;

// Hintergrundbild und Abdunklung nach den Einstellungen setzen (unter der LVGL-Sperre)
static void bg_apply() {
  bgDirty = false;
  int slot = prefs.bg;
  if (slot >= 0 && !img_has(slot)) slot = -1;
  if (slot >= 0 && !bgBuf) bgBuf = img_alloc();
  if (slot >= 0 && !bgBuf) slot = -1;
  if (slot >= 0 && slot != bgLoaded) {
    if (img_read(slot, bgBuf)) {
      bgDsc.header.cf = LV_IMG_CF_TRUE_COLOR;
      bgDsc.header.w = SCREEN_W;
      bgDsc.header.h = SCREEN_H;
      bgDsc.data_size = IMG_BYTES;
      bgDsc.data = bgBuf;
      bgLoaded = slot;
      lv_img_set_src(bgImg, &bgDsc);
      lv_obj_invalidate(bgImg);
    } else slot = -1;
  }
  if (slot < 0) bgLoaded = -2;
  if (slot >= 0) { lv_obj_clear_flag(bgImg, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(bgDim, LV_OBJ_FLAG_HIDDEN); }
  else { lv_obj_add_flag(bgImg, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(bgDim, LV_OBJ_FLAG_HIDDEN); }
  lv_obj_set_style_bg_color(bgDim, lv_color_hex(th.bg), 0);
  lv_obj_set_style_bg_opa(bgDim, (lv_opa_t)(prefs.dim * 255 / 100), 0);
}

void ui_bg_changed() { bgDirty = true; }

bool ui_theme_light_wanted() {
  if (prefs.theme == 1) return true;
  if (prefs.theme == 0) return false;
  if (!net_time_ok()) return th.light;
  time_t t = time(nullptr);
  struct tm tm;
  localtime_r(&t, &tm);
  return tm.tm_hour >= 7 && tm.tm_hour < 19;
}

static void build_all() {
  lv_obj_t *scr = lv_scr_act();
  lv_obj_set_style_bg_color(scr, lv_color_hex(C_BG), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  bgImg = lv_img_create(scr);
  lv_obj_set_pos(bgImg, 0, 0);
  lv_obj_clear_flag(bgImg, LV_OBJ_FLAG_CLICKABLE);
  bgDim = ui_plain(scr, 0, 0, SCREEN_W, SCREEN_H);
  lv_obj_clear_flag(bgDim, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(bgDim, LV_OPA_COVER, 0);
  bgLoaded = -2;
  bg_apply();

  for (int i = 0; i < 2; i++) page[i] = ui_plain(scr, 0, 0, SCREEN_W, PAGE_H);
  build_start(page[0]);
  page_settings_build(page[1]);

  lv_obj_t *nav = ui_plain(scr, 0, SCREEN_H - 56, SCREEN_W, 56);
  lv_obj_set_style_bg_color(nav, lv_color_hex(th.nav), 0);
  lv_obj_set_style_bg_opa(nav, th.navOpa, 0);
  for (int i = 0; i < 2; i++) {
    lv_obj_t *b = ui_plain(nav, i * 400, 0, 400, 56);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(b, nav_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
    navIcon[i] = ui_icon_w(b, fi20, C_DM, PAGE_ICON[i], 0, 6, 400);
    navText[i] = ui_label_w(b, f14, C_DM, PAGE_NAME[i], 0, 33, 400, LV_TEXT_ALIGN_CENTER);
  }
  ui_saver_init(scr);
  ui_night_init(scr);
  ui_bright_apply();
}

static void rebuild_cb(void *) {
  rebuildPending = false;
  const int cur = curPage;
  ui_clock_reset();
  lv_obj_clean(lv_layer_top());
  lv_obj_clean(lv_scr_act());
  build_all();
  show_page(cur);
  ui_refresh();
  ui_tick();
}

void ui_theme_changed() {
  if (rebuildPending) return;
  ui_theme_apply(ui_theme_light_wanted());
  rebuildPending = true;
  lv_async_call(rebuild_cb, nullptr);       // nicht aus dem Ereignis heraus: das auslösende Objekt wird dabei gelöscht
}

void ui_init() {
  f12 = ttf(font_lato_regular, font_lato_regular_len, 12);
  f14 = ttf(font_lato_regular, font_lato_regular_len, 14);
  f16 = ttf(font_lato_regular, font_lato_regular_len, 16);
  f20 = ttf(font_lato_regular, font_lato_regular_len, 20);
  f28 = ttf(font_lato_regular, font_lato_regular_len, 28);
  f36b = ttf(font_lato_bold, font_lato_bold_len, 36);
  fClock = ttf(font_lato_regular, font_lato_regular_len, 72);
  fHome = ttf(font_lato_regular, font_lato_regular_len, 112);
  fi14 = ttf(font_icons, font_icons_len, 14);
  fi16 = ttf(font_icons, font_icons_len, 16);
  fi20 = ttf(font_icons, font_icons_len, 20);
  fi28 = ttf(font_icons, font_icons_len, 28);
  for (lv_indev_t *d = lv_indev_get_next(nullptr); d; d = lv_indev_get_next(d)) d->driver->long_press_time = 900;   // Gedrückthalten zum Bestätigen
  prefs_load();
  ui_theme_apply(prefs.theme == 1);
  ui_door_init();                           // vor build_all(): die Helligkeits-Schicht muss darüber liegen
  build_all();
  show_page(0);
  ui_refresh();
  ui_tick();
}

static void refresh_start();
static void refresh_nuki();

void ui_tick() {
  if (!clockL) return;
  static const char *WD[] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
  static const char *MO[] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"};
  char buf[48];
  if (net_time_ok()) {
    time_t t = time(nullptr);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(buf, sizeof buf, "%02d:%02d", tm.tm_hour, tm.tm_min);
    lv_label_set_text(clockL, buf);
    ui_set_clock_text(buf);
    snprintf(buf, sizeof buf, "%s, %d. %s", WD[tm.tm_wday], tm.tm_mday, MO[tm.tm_mon]);
    lv_label_set_text(dateL, buf);
  } else {
    lv_label_set_text(clockL, "--:--");
    ui_set_clock_text("--:--");
    lv_label_set_text(dateL, net_wifi_ok() ? "Uhrzeit wird geholt …" : "Suche das WLAN …");
  }
  if (!rebuildPending && ui_theme_light_wanted() != th.light) ui_theme_changed();   // Automatik: Wechsel zwischen hell und dunkel
  if (bgDirty || imgRevision != bgRev) { bgRev = imgRevision; bg_apply(); dev_apply(); }
  ui_saver_tick();
  ui_night_tick();
  page_tick();
  if (curPage == 0) { refresh_start(); refresh_nuki(); }
}

static void refresh_start() {
  char b[96], ago[24] = "";
  const char *st = door_status();
  const bool ok = cfg.door && !strcmp(st, "verbunden");
  lv_obj_set_style_text_color(doorIcon, lv_color_hex(ok ? C_OK : C_DM), 0);
  if (!net_wifi_ok()) lv_label_set_text(doorL, "Kein WLAN");
  else if (!cfg.door) lv_label_set_text(doorL, "Türspion aus (Einstellungen)");
  else if (!cfg.dhost.length()) lv_label_set_text(doorL, "Adresse fehlt (Webseite des Displays)");
  else if (!ok) { snprintf(b, sizeof b, "Türspion: %s", st); lv_label_set_text(doorL, b); }
  else if (!door_last_motion()) lv_label_set_text(doorL, "Noch keine Bewegung erkannt");
  else {
    char at[40];                              // feste Zeilen, damit die Uhrzeit nicht mittendrin umbricht
    if (door_last_parts(at, sizeof at, ago, sizeof ago)) snprintf(b, sizeof b, "Bewegung\n%s", at);
    else snprintf(b, sizeof b, "Uhrzeit wird geholt …");
    lv_label_set_text(doorL, b);
  }
  lv_label_set_text(doorAgo, ago);
}

static void refresh_nuki() {
  char b[96];
  const bool on = cfg.nuki;
  const NukiInfo n = nuki_get();
  const bool ctl = on && cfg.nctl && cfg.ntoken.length() && n.valid;
  // Anordnung: ohne Schloss steht die Türspion-Karte in der Mitte
  if (on) lv_obj_clear_flag(cardN, LV_OBJ_FLAG_HIDDEN); else lv_obj_add_flag(cardN, LV_OBJ_FLAG_HIDDEN);
  lv_obj_set_x(cardD, on ? 410 : 215);
  if (ctl) { lv_obj_clear_flag(btnLock, LV_OBJ_FLAG_HIDDEN); lv_obj_clear_flag(btnUnlock, LV_OBJ_FLAG_HIDDEN); }
  else { lv_obj_add_flag(btnLock, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(btnUnlock, LV_OBJ_FLAG_HIDDEN); lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN); }
  const lv_coord_t dy = ctl ? 0 : 70;          // ohne Tasten stehen Symbol, Zustand und Batterie mittig in der Karte
  if (lv_obj_get_style_y(nukiIcon, LV_PART_MAIN) != 16 + dy) {
    lv_obj_set_y(nukiIcon, 16 + dy);
    lv_obj_set_y(nukiState, 52 + dy);
    lv_obj_set_y(nukiNote, 106 + dy);
  }
  if (!lv_obj_has_flag(modal, LV_OBJ_FLAG_HIDDEN) && millis() - modalSince > 15000) lv_obj_add_flag(modal, LV_OBJ_FLAG_HIDDEN);   // Rückfrage nach 15 s von selbst weg
  if (!on) return;
  lv_obj_set_style_text_color(nukiState, lv_color_hex(C_TEXT), 0);
  if (!cfg.ntoken.length()) {
    lv_label_set_text(nukiState, "Schloss: Token fehlt");
    lv_label_set_text(nukiNote, "Token auf der Webseite des Displays eintragen");
    lv_obj_set_style_text_color(nukiIcon, lv_color_hex(C_DM), 0);
    return;
  }
  if (!n.valid) {
    lv_label_set_text(nukiState, n.err[0] ? "Schloss: keine Daten" : "Schloss wird abgefragt …");
    lv_label_set_text(nukiNote, n.err);
    lv_obj_set_style_text_color(nukiIcon, lv_color_hex(C_DM), 0);
    return;
  }
  const bool locked = n.state == 1, bad = n.state == 254 || n.state == 0;
  lv_label_set_text(nukiState, nuki_state_text(n.state));
  lv_label_set_text(nukiIcon, locked ? IC_LOCK : IC_LOCK_OPEN);
  lv_obj_set_style_text_color(nukiIcon, lv_color_hex(bad ? C_HOT : locked ? C_OK : C_WARM), 0);
  lv_obj_set_style_text_color(nukiState, lv_color_hex(bad ? C_HOT : C_TEXT), 0);
  // Unterzeile: Rückmeldung eines Befehls oder Fehler, sonst der Batteriestand
  if (n.msg[0] && millis() - n.msgAt < 12000) snprintf(b, sizeof b, "%s", n.msg);
  else if (n.err[0]) snprintf(b, sizeof b, "%s", n.err);
  else if (n.battery >= 0) snprintf(b, sizeof b, "Batterie %d %%%s", n.battery, n.critical ? " (schwach!)" : "");
  else b[0] = 0;
  lv_label_set_text(nukiNote, b);
}

static void refresh_page(int i) {
  if (i == 0) { refresh_start(); refresh_nuki(); } else page_settings_refresh();
}

void ui_refresh() {
  if (!clockL) return;
  refresh_page(curPage);
}
