#include "deck_ui.h"
#include "i18n.h"
#include "pitch_ui.h"
#include "player.h"
#include <string.h>

static GtkWidget *slider, *time_lbl, *meta_lbl, *chord_lbl, *btn_play,
    *btn_pause, *btn_loop;
static bool dragging = false;
static const char *last_chord = "";

void deck_apply_css(void) {
  const char *css =
      "window, dialog { background-color: #1e2024; color: #e6e8ec; }"
      "tooltip, tooltip box, tooltip label { background-color: #111317; "
      "color: #ffd43b; border: 1px solid #4dabf7; border-radius: 4px; "
      "padding: 4px 8px; font-size: 12px; }"
      "entry, combobox button, combobox box, combobox cellview, combobox "
      "arrow, filechooserbutton button { background-image: none; "
      "background-color: #282c34; color: #f0f2f5; border: 1px solid #525866; }"
      "combobox button:hover, filechooserbutton button:hover { "
      "background-color: #323741; color: #ffffff; }"
      "combobox window, combobox menu, combobox popover { background-image: "
      "none; background-color: #252830; color: #f0f2f5; }"
      "textview, textview text { background-color: #141518; color: #f0f2f5; "
      "font-size: 14px; }"
      "menu, .menu, popover { background-image: none; background-color: "
      "#252830; color: #f0f2f5; border: 1px solid #525866; }"
      "menuitem, menuitem label { color: #f0f2f5; padding: 4px 8px; }"
      "menuitem:hover { background-color: #1971c2; color: #ffffff; }"
      ".deck-frame { background-color: #141518; border: 2px solid #353942; "
      "border-radius: 8px; padding: 8px; }"
      ".tape-btn { background: linear-gradient(to bottom, #3a3f4b, #252830); "
      "color: #f0f2f5; border: 1px solid #525866; border-radius: 4px; "
      "font-weight: bold; min-height: 40px; }"
      ".step-btn { background-image: none; background-color: #2c303a; color: "
      "#f0f2f5; border: 1px solid #525866; border-radius: 4px; font-weight: "
      "bold; min-width: 44px; }"
      ".play-on { background: linear-gradient(to bottom, #228b46, #145c2d); "
      "border-color: #38c96b; }"
      ".pause-on { background: linear-gradient(to bottom, #b87414, #7d4d0a); "
      "border-color: #f5a623; }"
      ".loop-btn:checked { background: linear-gradient(to bottom, #1971c2, "
      "#1864ab); border-color: #4dabf7; color: #ffffff; }"
      ".lcd { background: #0b1912; color: #39ff88; font-family: monospace; "
      "font-weight: bold; padding: 4px 8px; }"
      ".lcd-chord { background: #0b1912; color: #ffd43b; font-family: "
      "monospace; font-weight: bold; font-size: 15px; padding: 4px 10px; }";
  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
                                            GTK_STYLE_PROVIDER(p),
                                            GTK_STYLE_PROVIDER_PRIORITY_USER);
  g_object_unref(p);
}

static void set_leds(bool play, bool pause) {
  GtkStyleContext *cp = gtk_widget_get_style_context(btn_play),
                  *cu = gtk_widget_get_style_context(btn_pause);
  play ? gtk_style_context_add_class(cp, "play-on")
       : gtk_style_context_remove_class(cp, "play-on");
  pause ? gtk_style_context_add_class(cu, "pause-on")
        : gtk_style_context_remove_class(cu, "pause-on");
}

void deck_reset(void) {
  set_leds(false, false);
  gtk_range_set_value(GTK_RANGE(slider), 0.0);
  last_chord = "";
  gtk_label_set_text(GTK_LABEL(chord_lbl), "[ --  ]");
}
void deck_set_meta(const char *info) {
  gtk_label_set_text(GTK_LABEL(meta_lbl), info);
}
void deck_sync_ui(float vel, float pitch, bool loop_on) {
  pitch_sync_ui(vel, pitch);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn_loop), loop_on);
}

static void on_start(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  player_rewind();
}
static void on_rew(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  player_skip(-5.0);
}
static void on_fwd(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  player_skip(5.0);
}
static void on_play(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  if (player_get_duration() > 0) {
    player_play();
    set_leds(true, false);
  }
}
static void on_pause(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  if (player_get_duration() > 0) {
    player_pause();
    set_leds(false, true);
  }
}
static void on_stop(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  player_stop();
  set_leds(false, false);
}
static void on_loop(GtkToggleButton *b, gpointer d) {
  (void)d;
  player_set_loop(gtk_toggle_button_get_active(b));
}
static void on_loop_reset(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  player_set_loop_bounds(0.0, 1.0);
  player_set_loop(false);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn_loop), FALSE);
}
static gboolean on_press(GtkWidget *w, GdkEvent *e, gpointer d) {
  (void)w;
  (void)e;
  (void)d;
  dragging = true;
  return FALSE;
}
static gboolean on_rel(GtkWidget *w, GdkEvent *e, gpointer d) {
  (void)w;
  (void)e;
  (void)d;
  dragging = false;
  player_seek(gtk_range_get_value(GTK_RANGE(slider)) / 100.0);
  return FALSE;
}

static gboolean on_tick(gpointer d) {
  (void)d;
  double dur = player_get_duration(), frac = player_get_progress();
  if (!dragging)
    gtk_range_set_value(GTK_RANGE(slider), frac * 100.0);

  bool lp = player_get_loop();
  if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(btn_loop)) != lp) {
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn_loop), lp);
  }

  int c = (int)(frac * dur), t = (int)dur;
  char buf[32];
  snprintf(buf, sizeof(buf), "%02d:%02d / %02d:%02d", c / 60, c % 60, t / 60,
           t % 60);
  gtk_label_set_text(GTK_LABEL(time_lbl), buf);
  const char *ch = player_get_chord();
  if (strcmp(ch, last_chord) != 0) {
    last_chord = ch;
    char cbuf[16];
    snprintf(cbuf, sizeof(cbuf), "[ %-3s ]", ch);
    gtk_label_set_text(GTK_LABEL(chord_lbl), cbuf);
  }
  return G_SOURCE_CONTINUE;
}

static GtkWidget *tbtn(const char *lbl, const char *tip, GCallback cb) {
  GtkWidget *b = gtk_button_new_with_label(lbl);
  gtk_widget_set_tooltip_text(b, tip);
  gtk_style_context_add_class(gtk_widget_get_style_context(b), "tape-btn");
  g_signal_connect(b, "clicked", cb, NULL);
  return b;
}

GtkWidget *deck_create_widget(void) {
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
  gtk_style_context_add_class(gtk_widget_get_style_context(box), "deck-frame");

  GtkWidget *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  slider =
      gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.0, 100.0, 0.5);
  gtk_scale_set_draw_value(GTK_SCALE(slider), FALSE);
  gtk_widget_set_tooltip_text(slider, TR(TIP_DECK_SLIDER));
  g_signal_connect(slider, "button-press-event", G_CALLBACK(on_press), NULL);
  g_signal_connect(slider, "button-release-event", G_CALLBACK(on_rel), NULL);
  chord_lbl = gtk_label_new("[ --  ]");
  gtk_widget_set_size_request(chord_lbl, 86, -1);
  gtk_label_set_xalign(GTK_LABEL(chord_lbl), 0.5f);
  gtk_style_context_add_class(gtk_widget_get_style_context(chord_lbl),
                              "lcd-chord");
  meta_lbl = gtk_label_new("--- BPM  |  --");
  gtk_style_context_add_class(gtk_widget_get_style_context(meta_lbl), "lcd");
  time_lbl = gtk_label_new("00:00 / 00:00");
  gtk_style_context_add_class(gtk_widget_get_style_context(time_lbl), "lcd");
  gtk_box_pack_start(GTK_BOX(r1), slider, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r1), chord_lbl, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r1), meta_lbl, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r1), time_lbl, FALSE, FALSE, 0);

  GtkWidget *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
  gtk_box_set_homogeneous(GTK_BOX(r2), TRUE);
  gtk_box_pack_start(
      GTK_BOX(r2),
      tbtn(TR(STR_BTN_START), TR(TIP_BTN_START), G_CALLBACK(on_start)), TRUE,
      TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r2),
                     tbtn(TR(STR_BTN_REW), TR(TIP_BTN_REW), G_CALLBACK(on_rew)),
                     TRUE, TRUE, 0);
  gtk_box_pack_start(
      GTK_BOX(r2),
      btn_play = tbtn(TR(STR_BTN_PLAY), TR(TIP_BTN_PLAY), G_CALLBACK(on_play)),
      TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r2),
                     btn_pause = tbtn(TR(STR_BTN_PAUSE), TR(TIP_BTN_PAUSE),
                                      G_CALLBACK(on_pause)),
                     TRUE, TRUE, 0);
  gtk_box_pack_start(
      GTK_BOX(r2),
      tbtn(TR(STR_BTN_STOP), TR(TIP_BTN_STOP), G_CALLBACK(on_stop)), TRUE, TRUE,
      0);
  gtk_box_pack_start(GTK_BOX(r2),
                     tbtn(TR(STR_BTN_FWD), TR(TIP_BTN_FWD), G_CALLBACK(on_fwd)),
                     TRUE, TRUE, 0);

  GtkWidget *loop_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
  btn_loop = gtk_toggle_button_new_with_label(TR(STR_BTN_LOOP));
  gtk_widget_set_tooltip_text(btn_loop, TR(TIP_BTN_LOOP));
  gtk_style_context_add_class(gtk_widget_get_style_context(btn_loop),
                              "tape-btn");
  gtk_style_context_add_class(gtk_widget_get_style_context(btn_loop),
                              "loop-btn");
  g_signal_connect(btn_loop, "toggled", G_CALLBACK(on_loop), NULL);

  GtkWidget *btn_lclr = gtk_button_new_with_label("↺");
  gtk_widget_set_tooltip_text(btn_lclr, TR(TIP_BTN_LOOP_RST));
  gtk_style_context_add_class(gtk_widget_get_style_context(btn_lclr),
                              "tape-btn");
  g_signal_connect(btn_lclr, "clicked", G_CALLBACK(on_loop_reset), NULL);

  gtk_box_pack_start(GTK_BOX(loop_box), btn_loop, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(loop_box), btn_lclr, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r2), loop_box, TRUE, TRUE, 0);

  gtk_box_pack_start(GTK_BOX(box), r1, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(box), r2, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(box), pitch_create_widget(), FALSE, FALSE, 0);
  g_timeout_add(100, on_tick, NULL);
  return box;
}
