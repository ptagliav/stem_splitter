#include "i18n.h"
#include "library.h"
#include "models_ui.h"
#include "split_dlg.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <signal.h>
#include <sys/wait.h>
#endif

static GtkWidget *win, *chooser, *combo_stems, *combo_qual;
static GtkWidget *btn_run, *btn_pause, *btn_quit, *prog_bar;
static GtkLabel *st_lbl;
static SplitDoneCb done_cb;
static char last_out[768];
static GPid pid = 0;
static guint watch_id = 0;
static bool paused = false;
static gint64 start_us = 0, pause_us = 0, paused_tot_us = 0;

static void clean_incomplete(void) {
  char *folder = g_path_get_basename(last_out);
  if (folder && *folder)
    library_delete_song(folder);
  g_free(folder);
}

void split_dlg_show(void) {
  gtk_widget_show_all(win);
  gtk_window_present(GTK_WINDOW(win));
}

void split_dlg_cleanup(void) {
  if (pid != 0) {
    if (watch_id > 0) {
      g_source_remove(watch_id);
      watch_id = 0;
    }
#ifdef _WIN32
    TerminateProcess(pid, 1);
    WaitForSingleObject(pid, INFINITE);
#else
    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
#endif
    g_spawn_close_pid(pid);
    pid = 0;
    clean_incomplete();
  }
}

static gboolean on_io(GIOChannel *ch, GIOCondition cond, gpointer d) {
  (void)d;
  if (cond & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) {
    g_io_channel_unref(ch);
    return FALSE;
  }
  gchar *line = NULL;
  if (g_io_channel_read_line(ch, &line, NULL, NULL, NULL) ==
          G_IO_STATUS_NORMAL &&
      line) {
    long done = 0, tot = 0;
    if (sscanf(line, "PROG %ld %ld", &done, &tot) == 2 && tot > 0) {
      double frac = (double)done / (double)tot;
      gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), frac);
      char txt[64];
      if (done == 0)
        snprintf(txt, sizeof(txt), "0%% — ETA...");
      else {
        double el =
            (g_get_monotonic_time() - start_us - paused_tot_us) / 1000000.0;
        int eta = (int)((el / done) * (tot - done));
        snprintf(txt, sizeof(txt), "%.0f%% — ETA: %02d:%02d", frac * 100.0,
                 eta / 60, eta % 60);
      }
      gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), txt);
    }
    g_free(line);
  }
  return TRUE;
}

static void reset_ui_state(const char *msg, bool update_main_lbl) {
  gtk_button_set_label(GTK_BUTTON(btn_pause), TR(STR_SPLIT_BTN_PAUSE));
  gtk_widget_set_sensitive(btn_pause, FALSE);
  gtk_widget_set_sensitive(btn_run, TRUE);
  gtk_widget_set_sensitive(combo_stems, TRUE);
  gtk_widget_set_sensitive(combo_qual, TRUE);
  gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);
  gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), msg);
  if (update_main_lbl)
    gtk_label_set_text(st_lbl, msg);
}

static void on_done(GPid p, gint st, gpointer d) {
  (void)d;
  watch_id = 0;
  g_spawn_close_pid(p);
  pid = 0;
  paused = false;
  if (st == 0) {
    gtk_button_set_label(GTK_BUTTON(btn_pause), TR(STR_SPLIT_BTN_PAUSE));
    gtk_widget_set_sensitive(btn_pause, FALSE);
    gtk_widget_set_sensitive(btn_run, TRUE);
    gtk_widget_set_sensitive(combo_stems, TRUE);
    gtk_widget_set_sensitive(combo_qual, TRUE);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 1.0);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), "100% — OK!");
    if (done_cb)
      done_cb(last_out);
  } else {
    clean_incomplete();
    reset_ui_state("Separation error.", true);
  }
}

static void on_quit_split(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  bool was_running = (pid != 0);
  split_dlg_cleanup();
  paused = false;
  if (was_running)
    reset_ui_state(TR(STR_SPLIT_WAIT_MSG), true);
  gtk_widget_hide(win);
}

#ifdef _WIN32
typedef LONG(NTAPI *NtProcFn)(HANDLE);
static void win_toggle_suspend(HANDLE hProc, bool suspend) {
  HMODULE ntdll = GetModuleHandleA("ntdll.dll");
  if (!ntdll)
    return;
  NtProcFn fn = (NtProcFn)GetProcAddress(ntdll, suspend ? "NtSuspendProcess"
                                                        : "NtResumeProcess");
  if (fn)
    fn(hProc);
}
#endif

static void on_pause(GtkButton *b, gpointer d) {
  (void)d;
  if (pid == 0)
    return;
  paused = !paused;
  if (paused) {
    pause_us = g_get_monotonic_time();
#ifdef _WIN32
    win_toggle_suspend(pid, true);
#else
    kill(pid, SIGSTOP);
#endif
    gtk_button_set_label(b, TR(STR_SPLIT_BTN_RESUME));
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar),
                              TR(STR_SPLIT_BTN_PAUSE));
  } else {
    paused_tot_us += (g_get_monotonic_time() - pause_us);
#ifdef _WIN32
    win_toggle_suspend(pid, false);
#else
    kill(pid, SIGCONT);
#endif
    gtk_button_set_label(b, TR(STR_SPLIT_BTN_PAUSE));
  }
}

static void on_stems_changed(GtkComboBox *cb, gpointer d) {
  (void)d;
  int stems_idx = gtk_combo_box_get_active(cb);
  if (stems_idx == 1 &&
      gtk_combo_box_get_active(GTK_COMBO_BOX(combo_qual)) == 2) {
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo_qual), 1);
  }
}

static void on_qual_changed(GtkComboBox *cb, gpointer d) {
  (void)d;
  int qual_idx = gtk_combo_box_get_active(cb);
  if (qual_idx == 2 &&
      gtk_combo_box_get_active(GTK_COMBO_BOX(combo_stems)) == 1) {
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo_stems), 0);
  }
}

static bool resolve_model_path(char *out_path, size_t sz) {
  int stems_idx = gtk_combo_box_get_active(GTK_COMBO_BOX(combo_stems));
  int qual_idx = gtk_combo_box_get_active(GTK_COMBO_BOX(combo_qual));

  const char *fname = "htdemucs.onnx";
  if (stems_idx == 1) {
    fname =
        (qual_idx == 0) ? "htdemucs_6s_fp16weights.onnx" : "htdemucs_6s.onnx";
  } else {
    if (qual_idx == 0)
      fname = "htdemucs_fp16weights.onnx";
    else if (qual_idx == 2)
      fname = "htdemucs_ft.onnx";
    else
      fname = "htdemucs.onnx";
  }

  const char *home = g_get_home_dir();
  const char *fallbacks_6s[] = {"htdemucs_6s_fp16weights.onnx",
                                "htdemucs_6s.onnx", NULL};
  const char *fallbacks_4s[] = {"htdemucs_fp16weights.onnx", "htdemucs.onnx",
                                "htdemucs_ft.onnx", NULL};
  const char **list = (stems_idx == 1) ? fallbacks_6s : fallbacks_4s;
  const char **other_list = (stems_idx == 1) ? fallbacks_4s : fallbacks_6s;

  const char *cands[10];
  int nc = 0;
  cands[nc++] = fname;
  for (int i = 0; list[i]; i++)
    cands[nc++] = list[i];
  for (int i = 0; other_list[i]; i++)
    cands[nc++] = other_list[i];

  char dirs[3][512];
  snprintf(dirs[0], sizeof(dirs[0]), "onnx_out");
  snprintf(dirs[1], sizeof(dirs[1]), "%s/.local/share/stem_splitter/onnx_out",
           home ? home : ".");
  snprintf(dirs[2], sizeof(dirs[2]), "%s/c-projects/stem_splitter/onnx_out",
           home ? home : ".");

  for (int d = 0; d < 3; d++) {
    for (int i = 0; i < nc; i++) {
      char test_p[1024];
      snprintf(test_p, sizeof(test_p), "%s/%s", dirs[d], cands[i]);
      if (g_file_test(test_p, G_FILE_TEST_EXISTS)) {
        g_strlcpy(out_path, test_p, sz);
        return true;
      }
    }
  }
  return false;
}

static void on_run(GtkButton *b, gpointer d) {
  (void)b;
  (void)d;
  char *file = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser));
  if (!file)
    return;

  char model_path[256];
  if (!resolve_model_path(model_path, sizeof(model_path))) {
    g_free(file);
    models_ui_show();
    return;
  }

  char *base = g_path_get_basename(file), *dot = strrchr(base, '.');
  if (dot)
    *dot = '\0';
  snprintf(last_out, sizeof(last_out), "%s/%s", library_get_dir(), base);

#ifdef _WIN32
  char *argv[] = {"./stem_splitter.exe", model_path, file, last_out, NULL};
#else
  const char *bin = g_file_test("./stem_splitter", G_FILE_TEST_EXISTS)
                        ? "./stem_splitter"
                        : "stem_splitter";
  char *argv[] = {(char *)bin, model_path, file, last_out, NULL};
#endif
  gint out_fd = -1;
  if (g_spawn_async_with_pipes(NULL, argv, NULL, (GSpawnFlags)(G_SPAWN_DO_NOT_REAP_CHILD | G_SPAWN_SEARCH_PATH),
                               NULL, NULL, &pid, NULL, &out_fd, NULL, NULL)) {
    paused = false;
    start_us = g_get_monotonic_time();
    paused_tot_us = 0;
    gtk_widget_set_sensitive(btn_run, FALSE);
    gtk_widget_set_sensitive(combo_stems, FALSE);
    gtk_widget_set_sensitive(combo_qual, FALSE);
    gtk_button_set_label(GTK_BUTTON(btn_pause), TR(STR_SPLIT_BTN_PAUSE));
    gtk_widget_set_sensitive(btn_pause, TRUE);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), "AI starting...");
    gtk_label_set_text(st_lbl, "Separating...");
#ifdef _WIN32
    GIOChannel *ch = g_io_channel_win32_new_fd(out_fd);
#else
    GIOChannel *ch = g_io_channel_unix_new(out_fd);
#endif
    g_io_channel_set_close_on_unref(ch, TRUE);
    g_io_add_watch(ch, G_IO_IN | G_IO_HUP | G_IO_ERR, on_io, NULL);
    watch_id = g_child_watch_add(pid, on_done, NULL);
  }
  g_free(base);
  g_free(file);
}

void split_dlg_init(GtkWindow *parent, GtkLabel *status_lbl,
                    SplitDoneCb on_done_cb) {
  st_lbl = status_lbl;
  done_cb = on_done_cb;
  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), TR(STR_SPLIT_WIN_TITLE));
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 540, 145);
  gtk_container_set_border_width(GTK_CONTAINER(win), 12);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8),
            *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6),
            *r2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

  chooser = gtk_file_chooser_button_new(TR(STR_SPLIT_CHOOSER),
                                        GTK_FILE_CHOOSER_ACTION_OPEN);
  btn_run = gtk_button_new_with_label(TR(STR_SPLIT_BTN_RUN));
  btn_pause = gtk_button_new_with_label(TR(STR_SPLIT_BTN_PAUSE));
  gtk_widget_set_sensitive(btn_pause, FALSE);
  btn_quit = gtk_button_new_with_label(TR(STR_SPLIT_BTN_QUIT));

  gtk_widget_set_tooltip_text(chooser, TR(TIP_SPLIT_CHOOSER));
  gtk_widget_set_tooltip_text(btn_run, TR(TIP_SPLIT_RUN));
  gtk_widget_set_tooltip_text(btn_pause, TR(TIP_SPLIT_PAUSE));
  gtk_widget_set_tooltip_text(btn_quit, TR(TIP_SPLIT_QUIT));

  g_signal_connect(btn_run, "clicked", G_CALLBACK(on_run), NULL);
  g_signal_connect(btn_pause, "clicked", G_CALLBACK(on_pause), NULL);
  g_signal_connect(btn_quit, "clicked", G_CALLBACK(on_quit_split), NULL);
  gtk_box_pack_start(GTK_BOX(r1), chooser, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r1), btn_run, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r1), btn_pause, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r1), btn_quit, FALSE, FALSE, 0);
  GtkWidget *lbl_stems = gtk_label_new(TR(STR_SPLIT_LBL_STEMS));
  combo_stems = gtk_combo_box_text_new();
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_stems),
                                 TR(STR_SPLIT_STEMS_4));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_stems),
                                 TR(STR_SPLIT_STEMS_6));
  gtk_combo_box_set_active(GTK_COMBO_BOX(combo_stems), 0);
  gtk_widget_set_tooltip_text(combo_stems, TR(TIP_SPLIT_STEMS));
  GtkWidget *lbl_qual = gtk_label_new(TR(STR_SPLIT_LBL_QUAL));
  combo_qual = gtk_combo_box_text_new();
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_qual),
                                 TR(STR_SPLIT_QUAL_FAST));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_qual),
                                 TR(STR_SPLIT_QUAL_STD));
  gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo_qual),
                                 TR(STR_SPLIT_QUAL_MAX));
  gtk_combo_box_set_active(GTK_COMBO_BOX(combo_qual), 0);
  gtk_widget_set_tooltip_text(combo_qual, TR(TIP_SPLIT_QUAL));
  g_signal_connect(combo_stems, "changed", G_CALLBACK(on_stems_changed), NULL);
  g_signal_connect(combo_qual, "changed", G_CALLBACK(on_qual_changed), NULL);
  gtk_box_pack_start(GTK_BOX(r2), lbl_stems, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r2), combo_stems, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r2), lbl_qual, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r2), combo_qual, FALSE, FALSE, 0);
  prog_bar = gtk_progress_bar_new();
  gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(prog_bar), TRUE);
  gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), TR(STR_SPLIT_WAIT_MSG));
  gtk_box_pack_start(GTK_BOX(vb), r1, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), r2, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), prog_bar, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
}
