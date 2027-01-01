#include "i18n.h"
#include "models_ui.h"
#include "proc_silent.h"
#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define CURL_BIN "curl.exe"
#else
#define CURL_BIN "curl"
#endif

static const char *HF_HOST = "https://huggingface.co";

typedef struct {
  const char *filename;
  const char *label;
  const char *repo_path;
  gint64 approx_bytes;
  bool recommended;
} ModelSpec;

static const ModelSpec MODELS[] = {
    {"htdemucs_fp16weights.onnx", "4 Stems — Fast FP16 (Recommended)",
     "StemSplitio/htdemucs-onnx/resolve/main/htdemucs_fp16weights.onnx",
     174000000, true},
    {"htdemucs.onnx", "4 Stems — Standard FP32",
     "StemSplitio/htdemucs-onnx/resolve/main/htdemucs.onnx", 331000000, false},
    {"htdemucs_ft.onnx", "4 Stems — Maximum Quality (Fine-Tuned)",
     "smank/htdemucs-onnx/resolve/main/htdemucs_ft.onnx", 850000000, false},
    {"htdemucs_6s_fp16weights.onnx", "6 Stems (+Guitar/Piano) — Fast FP16",
     "StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s_fp16weights.onnx",
     142000000, true},
    {"htdemucs_6s.onnx", "6 Stems (+Guitar/Piano) — Standard FP32",
     "StemSplitio/htdemucs-6s-onnx/resolve/main/htdemucs_6s.onnx", 270000000,
     false},
    {"logmel.onnx", "AI Metronome — Log-Mel Front-end",
     "nilsbc/beat-this-onnx/resolve/main/logmel.onnx", 4600000, true},
    {"beat_this_small0.onnx", "AI Metronome — Beat & Downbeat Tracker",
     "nilsbc/beat-this-onnx/resolve/main/beat_this_small0.onnx", 11000000,
     true},
    {"basic_pitch.onnx", "AI Score & Tablature — Polyphonic MIDI",
     "ossia-music/basic-pitch-onnx/resolve/main/nmp.onnx", 235000, true},
};

#define NUM_MODELS ((int)(sizeof(MODELS) / sizeof(MODELS[0])))

static GtkWidget *win = NULL;
static GtkWidget *status_labels[NUM_MODELS];
static GtkWidget *dl_buttons[NUM_MODELS];
static GtkWidget *btn_rec = NULL, *btn_check_models = NULL, *prog_bar = NULL;
static volatile bool busy = false;
static volatile bool task_finished = false;
static volatile bool task_ok = false;
static char task_summary[512] = {0};
static volatile int active_idx = -1;
static volatile gint64 active_total_bytes = 0;

static void get_model_filepath(const char *fname, char *out, size_t sz) {
  const char *home = g_get_home_dir();
  char cands[3][512];
  snprintf(cands[0], sizeof(cands[0]), "onnx_out/%s", fname);
  snprintf(cands[1], sizeof(cands[1]), "%s/.local/share/stem_splitter/onnx_out/%s", home ? home : ".", fname);
  snprintf(cands[2], sizeof(cands[2]), "%s/c-projects/stem_splitter/onnx_out/%s", home ? home : ".", fname);

  for (int i = 0; i < 3; i++) {
    GStatBuf st;
    if (g_stat(cands[i], &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 1024) {
      snprintf(out, sz, "%s", cands[i]);
      return;
    }
  }
  if (g_file_test("onnx_out", G_FILE_TEST_IS_DIR)) {
    snprintf(out, sz, "%s", cands[0]);
  } else {
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/.local/share/stem_splitter/onnx_out", home ? home : ".");
    g_mkdir_with_parents(dir, 0755);
    snprintf(out, sz, "%s", cands[1]);
  }
}

static gint64 get_file_size(const char *path) {
  GStatBuf st;
  if (g_stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
    return (gint64)st.st_size;
  }
  return -1;
}

static void refresh_row_status(int idx) {
  if (!status_labels[idx])
    return;
  char path[512], txt[128];
  get_model_filepath(MODELS[idx].filename, path, sizeof(path));
  gint64 sz = get_file_size(path);
  if (sz > 1024) {
    if (sz >= 1024 * 1024)
      snprintf(txt, sizeof(txt), "[OK] %.1f MB",
               (double)sz / (1024.0 * 1024.0));
    else
      snprintf(txt, sizeof(txt), "[OK] %.0f KB", (double)sz / 1024.0);
    gtk_button_set_label(GTK_BUTTON(dl_buttons[idx]), TR(STR_MOD_BTN_REINST));
  } else {
    snprintf(txt, sizeof(txt), "[--] ~%.1f MB",
             (double)MODELS[idx].approx_bytes / (1024.0 * 1024.0));
    gtk_button_set_label(GTK_BUTTON(dl_buttons[idx]), TR(STR_MOD_BTN_DL));
  }
  gtk_label_set_text(GTK_LABEL(status_labels[idx]), txt);
}

static void refresh_all_rows(void) {
  for (int i = 0; i < NUM_MODELS; i++)
    refresh_row_status(i);
}

static void set_controls_sensitive(bool sens) {
  if (btn_rec)
    gtk_widget_set_sensitive(btn_rec, sens);
  if (btn_check_models)
    gtk_widget_set_sensitive(btn_check_models, sens);
  for (int i = 0; i < NUM_MODELS; i++) {
    if (dl_buttons[i])
      gtk_widget_set_sensitive(dl_buttons[i], sens);
  }
}

static gboolean on_progress_tick(gpointer data) {
  (void)data;
  if (task_finished) {
    task_finished = false;
    busy = false;
    active_idx = -1;
    set_controls_sensitive(true);
    refresh_all_rows();
    if (prog_bar) {
      gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar),
                                    task_ok ? 1.0 : 0.0);
      gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), task_summary);
    }
    if (win)
      gtk_widget_queue_draw(win);
    return G_SOURCE_REMOVE;
  }
  if (!busy)
    return G_SOURCE_REMOVE;
  int idx = active_idx;
  if (idx >= 0 && idx < NUM_MODELS && prog_bar) {
    char part_path[528];
    snprintf(part_path, sizeof(part_path), "onnx_out/%s.part",
             MODELS[idx].filename);
    gint64 cur = get_file_size(part_path);
    gint64 tot = (active_total_bytes > 0) ? active_total_bytes
                                          : MODELS[idx].approx_bytes;
    if (cur > 0 && tot > 0) {
      double frac = (double)cur / (double)tot;
      if (frac > 0.99)
        frac = 0.99;
      gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), frac);
      char msg[160];
      snprintf(msg, sizeof(msg), "%s: %.1f / %.1f MB (%.0f%%)",
               MODELS[idx].filename, (double)cur / (1024.0 * 1024.0),
               (double)tot / (1024.0 * 1024.0), frac * 100.0);
      gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), msg);
      if (win)
        gtk_widget_queue_draw(win);
    }
  }
  return G_SOURCE_CONTINUE;
}

static void get_curl_args_prefix(char **argv, int *argc) {
  argv[(*argc)++] = CURL_BIN;
#ifdef _WIN32
  if (g_file_test("ssl/ca-bundle.crt", G_FILE_TEST_EXISTS)) {
    argv[(*argc)++] = "--cacert";
    argv[(*argc)++] = "ssl/ca-bundle.crt";
  }
#endif
}

static gint64 fetch_remote_content_length(const char *repo_path) {
  char full_url[768];
  snprintf(full_url, sizeof(full_url), "%s/%s", HF_HOST, repo_path);

  char *argv[12];
  int argc = 0;
  get_curl_args_prefix(argv, &argc);
  argv[argc++] = "-sIL";
  argv[argc++] = "--connect-timeout";
  argv[argc++] = "8";
  argv[argc++] = full_url;
  argv[argc] = NULL;

  char *hdr_buf = calloc(1, 16384);
  int exit_code = -1;
  gint64 last_len = -1;

  if (hdr_buf && proc_run_silent(argv, hdr_buf, 16384, &exit_code) &&
      exit_code == 0) {
    char *line = strtok(hdr_buf, "\r\n");
    while (line) {
      if (g_ascii_strncasecmp(line, "content-length:", 15) == 0) {
        gint64 v = g_ascii_strtoll(line + 15, NULL, 10);
        if (v > 0)
          last_len = v;
      }
      line = strtok(NULL, "\r\n");
    }
  }
  free(hdr_buf);
  return last_len;
}

static bool download_single_model(int idx) {
  /* dir ensured in get_model_filepath */
  active_idx = idx;
  gint64 rlen = fetch_remote_content_length(MODELS[idx].repo_path);
  active_total_bytes = (rlen > 0) ? rlen : MODELS[idx].approx_bytes;

  char final_path[512], part_path[528], full_url[768];
  get_model_filepath(MODELS[idx].filename, final_path, sizeof(final_path));
  snprintf(part_path, sizeof(part_path), "%s.part", final_path);
  snprintf(full_url, sizeof(full_url), "%s/%s", HF_HOST, MODELS[idx].repo_path);
  g_unlink(part_path);

  char *argv[16];
  int argc = 0;
  get_curl_args_prefix(argv, &argc);
  argv[argc++] = "-fL";
  argv[argc++] = "--connect-timeout";
  argv[argc++] = "15";
  argv[argc++] = "-o";
  argv[argc++] = part_path;
  argv[argc++] = full_url;
  argv[argc] = NULL;

  int exit_code = -1;
  bool ok = proc_run_silent(argv, NULL, 0, &exit_code);
  if (ok && exit_code == 0 && get_file_size(part_path) > 1024) {
    g_rename(part_path, final_path);
    return true;
  }
  g_unlink(part_path);
  return false;
}

typedef struct {
  int single_idx;
} TaskArg;

typedef struct {
  bool ok;
  char summary[512];
} TaskDoneMsg;

static gpointer worker_thread_fn(gpointer data) {
  TaskArg *arg = (TaskArg *)data;
  TaskDoneMsg *res = g_new0(TaskDoneMsg, 1);

  if (arg->single_idx >= 0) {
    int idx = arg->single_idx;
    bool ok = download_single_model(idx);
    res->ok = ok;
    snprintf(res->summary, sizeof(res->summary),
             ok ? "%s OK!" : "Download failed: %s", MODELS[idx].filename);
  } else if (arg->single_idx == -1) {
    int downloaded = 0, failed = 0;
    for (int i = 0; i < NUM_MODELS; i++) {
      if (!MODELS[i].recommended)
        continue;
      char p[512];
      get_model_filepath(MODELS[i].filename, p, sizeof(p));
      if (get_file_size(p) > 1024)
        continue;
      if (download_single_model(i))
        downloaded++;
      else
        failed++;
    }
    res->ok = (failed == 0);
    if (failed > 0)
      snprintf(res->summary, sizeof(res->summary), "Done: %d, Failed: %d",
               downloaded, failed);
    else if (downloaded == 0)
      snprintf(res->summary, sizeof(res->summary),
               "All recommended models OK!");
    else
      snprintf(res->summary, sizeof(res->summary), "Installed %d models!",
               downloaded);
  } else if (arg->single_idx == -2) {
    int outdated = 0, checked = 0;
    for (int i = 0; i < NUM_MODELS; i++) {
      char p[512];
      get_model_filepath(MODELS[i].filename, p, sizeof(p));
      gint64 local_sz = get_file_size(p);
      if (local_sz <= 1024)
        continue;
      checked++;
      gint64 remote_sz = fetch_remote_content_length(MODELS[i].repo_path);
      if (remote_sz > 1024 && remote_sz != local_sz) {
        outdated++;
      }
    }
    res->ok = true;
    if (checked == 0)
      snprintf(res->summary, sizeof(res->summary), "No models installed.");
    else if (outdated > 0)
      snprintf(res->summary, sizeof(res->summary), "Updates found: %d",
               outdated);
    else
      snprintf(res->summary, sizeof(res->summary), "All %d models up to date!",
               checked);
  }

  g_free(arg);
  task_ok = res->ok;
  snprintf(task_summary, sizeof(task_summary), "%s", res->summary);
  g_free(res);
  task_finished = true;
  g_main_context_wakeup(NULL);
  return NULL;
}

static void start_task(int mode_idx, const char *init_msg) {
  if (busy)
    return;
  task_finished = false;
  busy = true;
  set_controls_sensitive(false);
  gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);
  gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), init_msg);
  TaskArg *arg = g_new0(TaskArg, 1);
  arg->single_idx = mode_idx;
  g_timeout_add(250, on_progress_tick, NULL);
  g_thread_new("models-dl", worker_thread_fn, arg);
}
static void on_dl_clicked(GtkButton *b, gpointer user_data) {
  (void)b;
  int idx = (int)(intptr_t)user_data;
  start_task(idx, "Connecting to Hugging Face...");
}
static void on_install_rec_clicked(GtkButton *b, gpointer user_data) {
  (void)b;
  (void)user_data;
  start_task(-1, "Checking recommended set...");
}
static void on_check_updates_clicked(GtkButton *b, gpointer user_data) {
  (void)b;
  (void)user_data;
  start_task(-2, "Checking updates...");
}
static void on_close_win(GtkButton *b, gpointer user_data) {
  (void)b;
  (void)user_data;
  gtk_widget_hide(win);
}
bool models_ui_has_core_models(void) {
  const char *sep_models[] = {"onnx_out/htdemucs_fp16weights.onnx",
                              "onnx_out/htdemucs.onnx",
                              "onnx_out/htdemucs_ft.onnx",
                              "onnx_out/htdemucs_6s_fp16weights.onnx",
                              "onnx_out/htdemucs_6s.onnx",
                              NULL};
  for (int i = 0; sep_models[i]; i++) {
    if (get_file_size(sep_models[i]) > 1024)
      return true;
  }
  return false;
}
void models_ui_show(void) {
  refresh_all_rows();
  gtk_widget_show_all(win);
  gtk_window_present(GTK_WINDOW(win));
}
void models_ui_init(GtkWindow *parent) {
  win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), TR(STR_MOD_WIN_TITLE));
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 650, 420);
  gtk_container_set_border_width(GTK_CONTAINER(win), 12);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);
  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  btn_rec = gtk_button_new_with_label(TR(STR_MOD_BTN_REC));
  btn_check_models = gtk_button_new_with_label(TR(STR_MOD_BTN_CHECK));
  gtk_widget_set_tooltip_text(btn_rec, TR(TIP_MOD_REC));
  gtk_widget_set_tooltip_text(btn_check_models, TR(TIP_MOD_CHECK));
  g_signal_connect(btn_rec, "clicked", G_CALLBACK(on_install_rec_clicked),
                   NULL);
  g_signal_connect(btn_check_models, "clicked",
                   G_CALLBACK(on_check_updates_clicked), NULL);
  gtk_box_pack_start(GTK_BOX(hdr), btn_rec, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(hdr), btn_check_models, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), hdr, FALSE, FALSE, 0);
  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
  for (int i = 0; i < NUM_MODELS; i++) {
    GtkWidget *lbl_name = gtk_label_new(MODELS[i].label);
    gtk_widget_set_halign(lbl_name, GTK_ALIGN_START);
    gtk_widget_set_hexpand(lbl_name, TRUE);
    status_labels[i] = gtk_label_new("");
    gtk_widget_set_halign(status_labels[i], GTK_ALIGN_END);
    dl_buttons[i] = gtk_button_new_with_label(TR(STR_MOD_BTN_DL));
    gtk_widget_set_tooltip_text(dl_buttons[i], TR(TIP_MOD_DL));
    g_signal_connect(dl_buttons[i], "clicked", G_CALLBACK(on_dl_clicked),
                     (gpointer)(intptr_t)i);
    gtk_grid_attach(GTK_GRID(grid), lbl_name, 0, i, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), status_labels[i], 1, i, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), dl_buttons[i], 2, i, 1, 1);
  }
  GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER,
                                 GTK_POLICY_AUTOMATIC);
  gtk_container_add(GTK_CONTAINER(sw), grid);
  gtk_box_pack_start(GTK_BOX(vb), sw, TRUE, TRUE, 0);
  prog_bar = gtk_progress_bar_new();
  gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(prog_bar), TRUE);
  gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), TR(STR_MOD_READY_MSG));
  gtk_box_pack_start(GTK_BOX(vb), prog_bar, FALSE, FALSE, 0);
  GtkWidget *bot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *btn_close = gtk_button_new_with_label(TR(STR_MOD_BTN_CLOSE));
  gtk_widget_set_tooltip_text(btn_close, TR(TIP_MOD_CLOSE));
  g_signal_connect(btn_close, "clicked", G_CALLBACK(on_close_win), NULL);
  gtk_box_pack_end(GTK_BOX(bot), btn_close, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), bot, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
  refresh_all_rows();
}
