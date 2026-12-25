#include "library.h"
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

static GtkWidget *win, *chooser, *btn_run, *btn_pause, *btn_quit, *prog_bar;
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
        snprintf(txt, sizeof(txt), "0%% — Calcolo tempo rimanente...");
      else {
        double el =
            (g_get_monotonic_time() - start_us - paused_tot_us) / 1000000.0;
        int eta = (int)((el / done) * (tot - done));
        snprintf(txt, sizeof(txt), "%.0f%% — Tempo al termine: %02d:%02d",
                 frac * 100.0, eta / 60, eta % 60);
      }
      gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), txt);
    }
    g_free(line);
  }
  return TRUE;
}

static void reset_ui_state(const char *msg, bool update_main_lbl) {
  gtk_button_set_label(GTK_BUTTON(btn_pause), "Pausa");
  gtk_widget_set_sensitive(btn_pause, FALSE);
  gtk_widget_set_sensitive(btn_run, TRUE);
  gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);
  gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), msg);
  if (update_main_lbl)
    gtk_label_set_text(st_lbl, msg);
}

static void on_done(GPid p, gint st, gpointer d) {
  watch_id = 0;
  g_spawn_close_pid(p);
  pid = 0;
  paused = false;
  if (st == 0) {
    gtk_button_set_label(GTK_BUTTON(btn_pause), "Pausa");
    gtk_widget_set_sensitive(btn_pause, FALSE);
    gtk_widget_set_sensitive(btn_run, TRUE);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 1.0);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), "100% — Completato!");
    if (done_cb)
      done_cb(last_out);
  } else {
    clean_incomplete();
    reset_ui_state("Errore separazione.", true);
  }
}

static void on_quit_split(GtkButton *b, gpointer d) {
  bool was_running = (pid != 0);
  split_dlg_cleanup();
  paused = false;
  if (was_running)
    reset_ui_state("Separazione annullata (file rimossi).", true);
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
    gtk_button_set_label(b, "Riprendi");
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar), "In pausa");
  } else {
    paused_tot_us += (g_get_monotonic_time() - pause_us);
#ifdef _WIN32
    win_toggle_suspend(pid, false);
#else
    kill(pid, SIGCONT);
#endif
    gtk_button_set_label(b, "Pausa");
  }
}

static void on_run(GtkButton *b, gpointer d) {
  char *file = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(chooser));
  if (!file)
    return;
  char *base = g_path_get_basename(file), *dot = strrchr(base, '.');
  if (dot)
    *dot = '\0';
  snprintf(last_out, sizeof(last_out), "%s/%s", library_get_dir(), base);
#ifdef _WIN32
  char *argv[] = {"./stem_splitter.exe", "onnx_out/htdemucs.onnx", file,
                  last_out, NULL};
#else
  char *argv[] = {"./stem_splitter", "onnx_out/htdemucs.onnx", file, last_out,
                  NULL};
#endif
  gint out_fd = -1;
  if (g_spawn_async_with_pipes(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD,
                               NULL, NULL, &pid, NULL, &out_fd, NULL, NULL)) {
    paused = false;
    start_us = g_get_monotonic_time();
    paused_tot_us = 0;
    gtk_widget_set_sensitive(btn_run, FALSE);
    gtk_button_set_label(GTK_BUTTON(btn_pause), "Pausa");
    gtk_widget_set_sensitive(btn_pause, TRUE);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar),
                              "Avvio modello AI...");
    gtk_label_set_text(st_lbl, "Separazione in corso...");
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
  gtk_window_set_title(GTK_WINDOW(win), "Separazione Nuovo Brano (AI)");
  gtk_window_set_transient_for(GTK_WINDOW(win), parent);
  gtk_window_set_default_size(GTK_WINDOW(win), 500, 110);
  gtk_container_set_border_width(GTK_CONTAINER(win), 12);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete),
                   NULL);

  GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8),
            *r1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  chooser =
      gtk_file_chooser_button_new("Scegli brano", GTK_FILE_CHOOSER_ACTION_OPEN);
  btn_run = gtk_button_new_with_label("Separa");
  btn_pause = gtk_button_new_with_label("Pausa");
  gtk_widget_set_sensitive(btn_pause, FALSE);
  btn_quit = gtk_button_new_with_label("Quit");
  g_signal_connect(btn_run, "clicked", G_CALLBACK(on_run), NULL);
  g_signal_connect(btn_pause, "clicked", G_CALLBACK(on_pause), NULL);
  g_signal_connect(btn_quit, "clicked", G_CALLBACK(on_quit_split), NULL);
  gtk_box_pack_start(GTK_BOX(r1), chooser, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(r1), btn_run, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r1), btn_pause, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(r1), btn_quit, FALSE, FALSE, 0);

  prog_bar = gtk_progress_bar_new();
  gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(prog_bar), TRUE);
  gtk_progress_bar_set_text(GTK_PROGRESS_BAR(prog_bar),
                            "In attesa di un brano");
  gtk_box_pack_start(GTK_BOX(vb), r1, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(vb), prog_bar, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), vb);
}
