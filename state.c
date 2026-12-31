#include "deck_ui.h"
#include "library.h"
#include "mixer_ui.h"
#include "player.h"
#include "state.h"
#include "stem_store.h"
#include <stdio.h>
#include <string.h>

static char *get_state_path(void) {
  char *dir = g_build_filename(g_get_user_config_dir(), "stem_splitter", NULL);
  g_mkdir_with_parents(dir, 0755);
  char *path = g_build_filename(dir, "session.cfg", NULL);
  g_free(dir);
  return path;
}

void state_save(GtkWindow *win, const char *folder) {
  char *path = get_state_path();
  FILE *f = fopen(path, "w");
  g_free(path);
  if (!f)
    return;

  int w = 660, h = 540, x = -1, y = -1;
  gtk_window_get_size(win, &w, &h);
  gtk_window_get_position(win, &x, &y);

  fprintf(f, "win_w=%d\nwin_h=%d\nwin_x=%d\nwin_y=%d\n", w, h, x, y);
  fprintf(f, "lib_dir=%s\n", library_get_dir());
  fprintf(f, "folder=%s\n", folder ? folder : "");
  fprintf(f, "pos=%.6f\n", player_get_progress());
  fprintf(f, "loop=%d\nloop_start=%.6f\nloop_end=%.6f\n",
          player_get_loop() ? 1 : 0, player_get_loop_start(),
          player_get_loop_end());
  fprintf(f, "vel=%.1f\npitch=%.1f\n", player_get_tempo(), player_get_pitch());
  fprintf(f, "master=%.3f\n", player_get_master_gain());
  for (int i = 0; i < STEMS; i++) {
    fprintf(f, "stem%d=%.3f,%d,%d\n", i, player_get_gain(i),
            player_get_mute(i) ? 1 : 0, player_get_solo(i) ? 1 : 0);
  }
  fclose(f);
}

void state_load_window(GtkWindow *win) {
  char *path = get_state_path();
  FILE *f = fopen(path, "r");
  g_free(path);
  if (!f)
    return;

  int w = 660, h = 540, x = -1, y = -1;
  char line[600];
  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    sscanf(line, "win_w=%d", &w);
    sscanf(line, "win_h=%d", &h);
    sscanf(line, "win_x=%d", &x);
    sscanf(line, "win_y=%d", &y);
    if (strncmp(line, "lib_dir=", 8) == 0 && strlen(line + 8) > 0) {
      library_set_dir(line + 8);
    }
  }
  fclose(f);
  if (w >= 400 && h >= 350)
    gtk_window_set_default_size(win, w, h);
  if (x >= 0 && y >= 0)
    gtk_window_move(win, x, y);
}

void state_restore_session(GtkListBox *playlist_box, char *out_folder,
                           size_t max_len) {
  char *path = get_state_path();
  FILE *f = fopen(path, "r");
  g_free(path);
  if (!f)
    return;

  char line[600], folder[256] = {0};
  double pos = 0.0, ls = 0.0, le = 1.0;
  int loop = 0;
  float vel = 100.0f, pitch = 0.0f, master = 1.0f;
  float gains[STEMS] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.5f};
  int mutes[STEMS] = {0}, solos[STEMS] = {0};

  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (strncmp(line, "folder=", 7) == 0)
      snprintf(folder, sizeof(folder), "%.*s", (int)(sizeof(folder) - 1),
               line + 7);
    else
      sscanf(line, "pos=%lf", &pos);
    sscanf(line, "loop=%d", &loop);
    sscanf(line, "loop_start=%lf", &ls);
    sscanf(line, "loop_end=%lf", &le);
    sscanf(line, "vel=%f", &vel);
    sscanf(line, "pitch=%f", &pitch);
    sscanf(line, "master=%f", &master);
    for (int i = 0; i < STEMS; i++) {
      char fmt[32];
      snprintf(fmt, sizeof(fmt), "stem%d=%%f,%%d,%%d", i);
      sscanf(line, fmt, &gains[i], &mutes[i], &solos[i]);
    }
  }
  fclose(f);

  if (strlen(folder) > 0) {
    GList *rows = gtk_container_get_children(GTK_CONTAINER(playlist_box));
    for (GList *it = rows; it; it = it->next) {
      GtkWidget *lbl = gtk_bin_get_child(GTK_BIN(it->data));
      const char *row_folder =
          (const char *)g_object_get_data(G_OBJECT(lbl), "folder");
      if (row_folder && strcmp(row_folder, folder) == 0) {
        gtk_list_box_select_row(playlist_box, GTK_LIST_BOX_ROW(it->data));
        break;
      }
    }
    g_list_free(rows);
    if (out_folder)
      snprintf(out_folder, max_len, "%s", folder);
  }

  player_set_loop_bounds(ls, le);
  player_set_loop(loop != 0);
  player_set_tempo(vel);
  player_set_pitch(pitch);
  player_set_master_gain(master);
  player_seek(pos);
  for (int i = 0; i < STEMS; i++) {
    player_set_gain(i, gains[i]);
    player_set_mute(i, mutes[i] != 0);
    player_set_solo(i, solos[i] != 0);
  }

  deck_sync_ui(vel, pitch, loop != 0);
  mixer_sync_ui();
}
