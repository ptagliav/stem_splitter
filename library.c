#include "analyzer.h"
#include "i18n.h"
#include "library.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static char cur_lib_dir[512] = "stems_library";

const char *library_get_dir(void) { return cur_lib_dir; }

void library_set_dir(const char *path) {
  if (path && *path) {
    snprintf(cur_lib_dir, sizeof(cur_lib_dir), "%.*s",
             (int)(sizeof(cur_lib_dir) - 1), path);
    g_mkdir_with_parents(cur_lib_dir, 0755);
  }
}

static void copy_str(char *dst, size_t dst_size, const char *src) {
  snprintf(dst, dst_size, "%.*s", (int)(dst_size - 1), src);
}

void library_get_meta(const char *folder, SongMeta *m) {
  memset(m, 0, sizeof(SongMeta));
  copy_str(m->title, sizeof(m->title), folder);

  char dir_path[768], auto_info[64];
  snprintf(dir_path, sizeof(dir_path), "%s/%s", library_get_dir(), folder);
  analyzer_get_info(dir_path, auto_info, sizeof(auto_info));
  char *sep = strstr(auto_info, " BPM  |  ");
  if (sep) {
    *sep = '\0';
    copy_str(m->bpm, sizeof(m->bpm), auto_info);
    copy_str(m->key, sizeof(m->key), sep + 9);
  }

  char path[768], line[256];
  snprintf(path, sizeof(path), "%s/%s/title.txt", library_get_dir(), folder);
  FILE *ft = fopen(path, "r");
  if (ft) {
    if (fgets(line, sizeof(line), ft)) {
      line[strcspn(line, "\r\n")] = '\0';
      if (strlen(line) > 0)
        copy_str(m->title, sizeof(m->title), line);
    }
    fclose(ft);
  }

  snprintf(path, sizeof(path), "%s/%s/info.txt", library_get_dir(), folder);
  FILE *f = fopen(path, "r");
  if (!f)
    return;

  while (fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = '\0';
    if (strncmp(line, "title=", 6) == 0 && strlen(line + 6) > 0)
      copy_str(m->title, sizeof(m->title), line + 6);
    else if (strncmp(line, "author=", 7) == 0)
      copy_str(m->author, sizeof(m->author), line + 7);
    else if (strncmp(line, "band=", 5) == 0)
      copy_str(m->band, sizeof(m->band), line + 5);
    else if (strncmp(line, "genre=", 6) == 0)
      copy_str(m->genre, sizeof(m->genre), line + 6);
    else if (strncmp(line, "bpm=", 4) == 0 && strlen(line + 4) > 0)
      copy_str(m->bpm, sizeof(m->bpm), line + 4);
    else if (strncmp(line, "key=", 4) == 0 && strlen(line + 4) > 0)
      copy_str(m->key, sizeof(m->key), line + 4);
  }
  fclose(f);
}

void library_set_meta(const char *folder, const SongMeta *m) {
  char path[768];
  snprintf(path, sizeof(path), "%s/%s/info.txt", library_get_dir(), folder);
  FILE *f = fopen(path, "w");
  if (f) {
    fprintf(f, "title=%s\nauthor=%s\nband=%s\ngenre=%s\nbpm=%s\nkey=%s\n",
            m->title, m->author, m->band, m->genre, m->bpm, m->key);
    fclose(f);
  }
}

void library_delete_song(const char *folder) {
  if (!folder || !*folder)
    return;
  char dir_path[768], file_path[1024];
  snprintf(dir_path, sizeof(dir_path), "%s/%s", library_get_dir(), folder);

  GDir *d = g_dir_open(dir_path, 0, NULL);
  if (d) {
    const char *name;
    while ((name = g_dir_read_name(d))) {
      snprintf(file_path, sizeof(file_path), "%s/%s", dir_path, name);
      unlink(file_path);
    }
    g_dir_close(d);
  }
  rmdir(dir_path);
}

void library_populate_list(GtkListBox *box) {
  GList *ch = gtk_container_get_children(GTK_CONTAINER(box));
  for (GList *it = ch; it; it = it->next)
    gtk_widget_destroy(GTK_WIDGET(it->data));
  g_list_free(ch);

  GDir *dir = g_dir_open(library_get_dir(), 0, NULL);
  if (!dir)
    return;
  const char *folder;
  while ((folder = g_dir_read_name(dir))) {
    SongMeta m;
    library_get_meta(folder, &m);

    char display[768];
    snprintf(display, sizeof(display), "%s%s%s%s%s%s%s%s  [%s BPM | %s]",
             m.title, strlen(m.band) ? " - " : "", m.band,
             strlen(m.author) ? " (" : "", m.author,
             strlen(m.author) ? ")" : "", strlen(m.genre) ? " • " : "", m.genre,
             strlen(m.bpm) ? m.bpm : "---", strlen(m.key) ? m.key : "--");

    GtkWidget *lbl = gtk_label_new(display);
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lbl, 6);
    gtk_widget_set_margin_top(lbl, 4);
    gtk_widget_set_margin_bottom(lbl, 4);
    g_object_set_data_full(G_OBJECT(lbl), "folder", g_strdup(folder), g_free);
    gtk_list_box_insert(box, lbl, -1);
  }
  g_dir_close(dir);
  gtk_widget_show_all(GTK_WIDGET(box));
}

bool library_edit_dialog(GtkWindow *parent, const char *folder,
                         SongMeta *out_meta) {
  SongMeta m;
  library_get_meta(folder, &m);

  const char *win_titles[LANG_COUNT] = {
      "Modifica Metadati Brano", "Edit Song Metadata", "Modifier Métadonnées",
      "Editar Metadatos"};
  const char *lbls[6][LANG_COUNT] = {
      {"Nome brano:", "Song Title:", "Titre :", "Título:"},
      {"Autore:", "Author:", "Auteur :", "Autor:"},
      {"Gruppo:", "Band:", "Groupe :", "Banda:"},
      {"Genere:", "Genre:", "Genre :", "Género:"},
      {"BPM:", "BPM:", "BPM :", "BPM:"},
      {"Chiave:", "Key:", "Tonalité :", "Tonalidad:"}};
  AppLang lang = i18n_get_lang();

  GtkWidget *dlg = gtk_dialog_new_with_buttons(
      win_titles[lang], parent,
      GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT, "_Cancel",
      GTK_RESPONSE_CANCEL, "_OK", GTK_RESPONSE_OK, NULL);
  gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);

  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
  gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
  gtk_container_set_border_width(GTK_CONTAINER(grid), 10);

  gchar *st = g_utf8_make_valid(m.title, -1);
  gchar *sa = g_utf8_make_valid(m.author, -1);
  gchar *sb = g_utf8_make_valid(m.band, -1);
  gchar *sg = g_utf8_make_valid(m.genre, -1);
  gchar *sp = g_utf8_make_valid(m.bpm, -1);
  gchar *sk = g_utf8_make_valid(m.key, -1);

  GtkWidget *e_title = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(e_title), st);
  gtk_editable_set_editable(GTK_EDITABLE(e_title), TRUE);
  gtk_widget_set_can_focus(e_title, TRUE);
  gtk_entry_set_activates_default(GTK_ENTRY(e_title), TRUE);

  GtkWidget *e_author = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(e_author), sa);
  gtk_entry_set_activates_default(GTK_ENTRY(e_author), TRUE);

  GtkWidget *e_band = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(e_band), sb);
  gtk_entry_set_activates_default(GTK_ENTRY(e_band), TRUE);

  GtkWidget *e_genre = gtk_combo_box_text_new_with_entry();
  const char *genres[] = {"Rock",      "Rock progressivo",
                          "Hard Rock", "Pop",
                          "Jazz",      "Blues",
                          "Classica",  "Funk",
                          "Metal",     "Elettronica",
                          "Folk",      "Altro"};
  for (int i = 0; i < 12; i++)
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(e_genre), genres[i]);
  gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(e_genre))), sg);

  GtkWidget *e_bpm = gtk_entry_new();
  gtk_entry_set_text(GTK_ENTRY(e_bpm), sp);
  gtk_entry_set_activates_default(GTK_ENTRY(e_bpm), TRUE);

  GtkWidget *e_key = gtk_combo_box_text_new_with_entry();
  const char *keys[] = {"C Maj",  "C# Maj", "D Maj",  "D# Maj", "E Maj",
                        "F Maj",  "F# Maj", "G Maj",  "G# Maj", "A Maj",
                        "A# Maj", "B Maj",  "C Min",  "C# Min", "D Min",
                        "D# Min", "E Min",  "F Min",  "F# Min", "G Min",
                        "G# Min", "A Min",  "A# Min", "B Min"};
  for (int i = 0; i < 24; i++)
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(e_key), keys[i]);
  gtk_entry_set_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(e_key))), sk);

  g_free(st);
  g_free(sa);
  g_free(sb);
  g_free(sg);
  g_free(sp);
  g_free(sk);

  gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbls[0][lang]), 0, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), e_title, 1, 0, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbls[1][lang]), 0, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), e_author, 1, 1, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbls[2][lang]), 0, 2, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), e_band, 1, 2, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbls[3][lang]), 0, 3, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), e_genre, 1, 3, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbls[4][lang]), 0, 4, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), e_bpm, 1, 4, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), gtk_label_new(lbls[5][lang]), 0, 5, 1, 1);
  gtk_grid_attach(GTK_GRID(grid), e_key, 1, 5, 1, 1);

  gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dlg))),
                    grid);
  gtk_widget_show_all(dlg);

  gtk_window_present(GTK_WINDOW(dlg));
  gtk_widget_grab_focus(e_title);
  gtk_editable_select_region(GTK_EDITABLE(e_title), 0, -1);

  bool saved = false;
  if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
    const char *t = gtk_entry_get_text(GTK_ENTRY(e_title));
    if (t && strlen(t) > 0)
      copy_str(m.title, sizeof(m.title), t);
    copy_str(m.author, sizeof(m.author),
             gtk_entry_get_text(GTK_ENTRY(e_author)));
    copy_str(m.band, sizeof(m.band), gtk_entry_get_text(GTK_ENTRY(e_band)));
    copy_str(
        m.genre, sizeof(m.genre),
        gtk_entry_get_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(e_genre)))));
    copy_str(m.bpm, sizeof(m.bpm), gtk_entry_get_text(GTK_ENTRY(e_bpm)));
    copy_str(m.key, sizeof(m.key),
             gtk_entry_get_text(GTK_ENTRY(gtk_bin_get_child(GTK_BIN(e_key)))));

    library_set_meta(folder, &m);
    if (out_meta)
      *out_meta = m;
    saved = true;
  }
  gtk_widget_destroy(dlg);
  return saved;
}
