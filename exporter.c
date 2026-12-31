#include "exporter.h"
#include "i18n.h"
#include "player.h"
#include "proc_silent.h"
#include "stem_store.h"
#include <sndfile.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef _WIN32
#define FFMPEG_BIN "ffmpeg.exe"
#else
#define FFMPEG_BIN "ffmpeg"
#endif

static bool render_and_encode(const char *out_path, const char *fmt,
                              bool use_stems[STEMS], bool only_loop) {
  size_t tot = player_get_total_frames();
  if (tot == 0)
    return false;

  size_t f_start = only_loop ? (size_t)(player_get_loop_start() * tot) : 0;
  size_t f_end = only_loop ? (size_t)(player_get_loop_end() * tot) : tot;
  if (f_end <= f_start || f_end > tot)
    f_end = tot;
  size_t len = f_end - f_start;

  float *mix = calloc(len * 2, sizeof(float));
  if (!mix)
    return false;

  for (int s = 0; s < STEMS; s++) {
    if (!use_stems[s])
      continue;
    const float *src = player_get_stem_buffer(s);
    float g = player_get_gain(s);
    if (!src || g <= 0.001f)
      continue;
    for (size_t i = 0; i < len * 2; i++) {
      mix[i] += src[f_start * 2 + i] * g;
    }
  }

  for (size_t i = 0; i < len * 2; i++) {
    if (mix[i] > 0.99f)
      mix[i] = 0.99f;
    else if (mix[i] < -0.99f)
      mix[i] = -0.99f;
  }

  char tmp_wav[512];
  snprintf(tmp_wav, sizeof(tmp_wav), "%s/stem_export_tmp_%d.wav",
           g_get_tmp_dir(), getpid());

  SF_INFO info = {.frames = (sf_count_t)len,
                  .samplerate = 44100,
                  .channels = 2,
                  .format = SF_FORMAT_WAV | SF_FORMAT_PCM_16};
  SNDFILE *sf =
      sf_open(strcmp(fmt, "wav") == 0 ? out_path : tmp_wav, SFM_WRITE, &info);
  if (!sf) {
    free(mix);
    return false;
  }
  sf_writef_float(sf, mix, (sf_count_t)len);
  sf_close(sf);
  free(mix);

  if (strcmp(fmt, "wav") == 0)
    return true;

  char *argv[16];
  int argc = 0;
  argv[argc++] = FFMPEG_BIN;
  argv[argc++] = "-y";
  argv[argc++] = "-v";
  argv[argc++] = "error";
  argv[argc++] = "-i";
  argv[argc++] = tmp_wav;

  if (strcmp(fmt, "flac") == 0) {
    argv[argc++] = "-c:a";
    argv[argc++] = "flac";
  } else if (strcmp(fmt, "mp3") == 0) {
    argv[argc++] = "-c:a";
    argv[argc++] = "libmp3lame";
    argv[argc++] = "-b:a";
    argv[argc++] = "320k";
  } else {
    argv[argc++] = "-c:a";
    argv[argc++] = "aac";
    argv[argc++] = "-b:a";
    argv[argc++] = "256k";
  }
  argv[argc++] = (char *)out_path;
  argv[argc] = NULL;

  int exit_code = -1;
  bool ok = proc_run_silent(argv, NULL, 0, &exit_code);
  unlink(tmp_wav);
  return ok && (exit_code == 0);
}

typedef struct {
  GtkWindow *parent;
  GtkWidget *busy_dlg;
  bool separate_files;
  bool only_loop;
  bool use_stems[STEMS];
  char ext[16];
  char base[256];
  char target_path[1024];
  bool ok;
} ExportJob;

static gboolean on_export_finished(gpointer data) {
  ExportJob *job = (ExportJob *)data;
  if (job->busy_dlg && GTK_IS_WIDGET(job->busy_dlg)) {
    gtk_widget_destroy(job->busy_dlg);
  }

  GtkWidget *msg = gtk_message_dialog_new(
      job->parent, GTK_DIALOG_MODAL,
      job->ok ? GTK_MESSAGE_INFO : GTK_MESSAGE_ERROR, GTK_BUTTONS_OK, "%s",
      job->ok ? TR(STR_EXP_MSG_OK) : TR(STR_EXP_MSG_ERR));
  gtk_dialog_run(GTK_DIALOG(msg));
  gtk_widget_destroy(msg);

  g_free(job);
  return G_SOURCE_REMOVE;
}

static gpointer export_worker_thread(gpointer data) {
  ExportJob *job = (ExportJob *)data;
  const char *slugs[STEMS] = {"drums",  "bass",  "other", "vocals",
                              "guitar", "piano", "click"};

  if (!job->separate_files) {
    job->ok = render_and_encode(job->target_path, job->ext, job->use_stems,
                                job->only_loop);
  } else {
    job->ok = true;
    for (int i = 0; i < STEMS; i++) {
      if (!job->use_stems[i])
        continue;
      bool single_mask[STEMS] = {false};
      single_mask[i] = true;

      char full_path[1400];
      snprintf(full_path, sizeof(full_path), "%s/%s_%s.%s", job->target_path,
               job->base, slugs[i], job->ext);
      if (!render_and_encode(full_path, job->ext, single_mask, job->only_loop))
        job->ok = false;
    }
  }

  g_idle_add(on_export_finished, job);
  return NULL;
}

static void start_export_with_busy_popup(ExportJob *job) {
  GtkWidget *busy = gtk_dialog_new();
  gtk_window_set_title(GTK_WINDOW(busy), TR(STR_BUSY_TITLE));
  gtk_window_set_transient_for(GTK_WINDOW(busy), job->parent);
  gtk_window_set_modal(GTK_WINDOW(busy), TRUE);
  gtk_window_set_deletable(GTK_WINDOW(busy), FALSE);
  gtk_window_set_resizable(GTK_WINDOW(busy), FALSE);

  GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(busy));
  GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
  gtk_container_set_border_width(GTK_CONTAINER(hbox), 18);

  GtkWidget *spinner = gtk_spinner_new();
  gtk_widget_set_size_request(spinner, 28, 28);
  gtk_spinner_start(GTK_SPINNER(spinner));

  GtkWidget *lbl = gtk_label_new(TR(STR_BUSY_EXPORTING));
  gtk_box_pack_start(GTK_BOX(hbox), spinner, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(hbox), lbl, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(content), hbox);
  gtk_widget_show_all(busy);

  job->busy_dlg = busy;
  g_thread_new("audio_export", export_worker_thread, job);
}

void exporter_open_dialog(GtkWindow *parent, const char *default_name) {
  if (player_get_total_frames() == 0)
    return;

  GtkWidget *dlg = gtk_dialog_new_with_buttons(
      TR(STR_EXP_WIN_TITLE), parent, GTK_DIALOG_MODAL, TR(STR_EXP_BTN_CANCEL),
      GTK_RESPONSE_CANCEL, TR(STR_EXP_BTN_OK), GTK_RESPONSE_OK, NULL);

  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
  gtk_container_set_border_width(GTK_CONTAINER(box), 12);

  gtk_box_pack_start(GTK_BOX(box), gtk_label_new(TR(STR_EXP_STEP1)), FALSE,
                     FALSE, 0);
  GtkWidget *row_st = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  const char *names[STEMS] = {"Drums",  "Bass",  "Other", "Vocals",
                              "Guitar", "Piano", "Click"};
  GtkWidget *chks[STEMS];

  bool any_solo = false;
  for (int i = 0; i < STEMS; i++) {
    if (player_get_stem_buffer(i) && player_get_solo(i))
      any_solo = true;
  }

  for (int i = 0; i < STEMS; i++) {
    chks[i] = gtk_check_button_new_with_label(names[i]);
    bool present = (player_get_stem_buffer(i) != NULL);
    bool active =
        present && (any_solo ? player_get_solo(i) : !player_get_mute(i));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(chks[i]), active);
    if (present) {
      gtk_box_pack_start(GTK_BOX(row_st), chks[i], TRUE, TRUE, 0);
    } else {
      gtk_widget_set_no_show_all(chks[i], TRUE);
      gtk_widget_hide(chks[i]);
    }
  }
  gtk_box_pack_start(GTK_BOX(box), row_st, FALSE, FALSE, 0);

  gtk_box_pack_start(GTK_BOX(box), gtk_label_new(TR(STR_EXP_STEP2)), FALSE,
                     FALSE, 0);
  GtkWidget *rb_mix =
      gtk_radio_button_new_with_label(NULL, TR(STR_EXP_MODE_MIX));
  GtkWidget *rb_sep = gtk_radio_button_new_with_label_from_widget(
      GTK_RADIO_BUTTON(rb_mix), TR(STR_EXP_MODE_SEP));
  gtk_box_pack_start(GTK_BOX(box), rb_mix, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(box), rb_sep, FALSE, FALSE, 0);

  GtkWidget *chk_loop = gtk_check_button_new_with_label(TR(STR_EXP_CHK_LOOP));
  gtk_box_pack_start(GTK_BOX(box), chk_loop, FALSE, FALSE, 0);

  GtkWidget *row_fmt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  GtkWidget *combo = gtk_combo_box_text_new();
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "wav",
                            "WAV (Lossless 16-bit)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "flac",
                            "FLAC (Lossless compresso)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "mp3", "MP3 (320 kbps)");
  gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(combo), "m4a",
                            "AAC (.m4a 256 kbps)");
  gtk_combo_box_set_active(GTK_COMBO_BOX(combo), 0);
  gtk_box_pack_start(GTK_BOX(row_fmt), gtk_label_new(TR(STR_EXP_STEP3)), FALSE,
                     FALSE, 0);
  gtk_box_pack_start(GTK_BOX(row_fmt), combo, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(box), row_fmt, FALSE, FALSE, 0);

  gtk_container_add(GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dlg))),
                    box);
  gtk_widget_show_all(dlg);

  if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_OK) {
    bool use_stems[STEMS] = {false};
    int selected_count = 0;
    for (int i = 0; i < STEMS; i++) {
      if (player_get_stem_buffer(i) != NULL &&
          gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(chks[i]))) {
        use_stems[i] = true;
        selected_count++;
      }
    }

    if (selected_count > 0) {
      bool only_loop =
          gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(chk_loop));
      bool separate_files =
          gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(rb_sep));
      const char *ext = gtk_combo_box_get_active_id(GTK_COMBO_BOX(combo));
      const char *base =
          (default_name && strlen(default_name)) ? default_name : "brano";

      if (!separate_files) {
        GtkWidget *fc = gtk_file_chooser_dialog_new(
            TR(STR_EXP_DLG_SAVE), parent, GTK_FILE_CHOOSER_ACTION_SAVE,
            TR(STR_EXP_BTN_CANCEL), GTK_RESPONSE_CANCEL,
            TR(STR_EXP_DLG_SAVE_BTN), GTK_RESPONSE_ACCEPT, NULL);
        gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(fc),
                                                       TRUE);

        char suggested[256];
        snprintf(suggested, sizeof(suggested), "%s_mix.%s", base, ext);
        gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(fc), suggested);

        if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
          char *out_path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
          ExportJob *job = g_new0(ExportJob, 1);
          job->parent = parent;
          job->separate_files = false;
          job->only_loop = only_loop;
          memcpy(job->use_stems, use_stems, sizeof(use_stems));
          snprintf(job->ext, sizeof(job->ext), "%s", ext);
          snprintf(job->base, sizeof(job->base), "%s", base);
          snprintf(job->target_path, sizeof(job->target_path), "%s", out_path);
          g_free(out_path);
          gtk_widget_destroy(fc);
          gtk_widget_destroy(dlg);
          start_export_with_busy_popup(job);
          return;
        }
        gtk_widget_destroy(fc);
      } else {
        GtkWidget *fc = gtk_file_chooser_dialog_new(
            TR(STR_EXP_DLG_DIR), parent, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
            TR(STR_EXP_BTN_CANCEL), GTK_RESPONSE_CANCEL,
            TR(STR_EXP_DLG_DIR_BTN), GTK_RESPONSE_ACCEPT, NULL);
        if (gtk_dialog_run(GTK_DIALOG(fc)) == GTK_RESPONSE_ACCEPT) {
          char *dir_path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(fc));
          ExportJob *job = g_new0(ExportJob, 1);
          job->parent = parent;
          job->separate_files = true;
          job->only_loop = only_loop;
          memcpy(job->use_stems, use_stems, sizeof(use_stems));
          snprintf(job->ext, sizeof(job->ext), "%s", ext);
          snprintf(job->base, sizeof(job->base), "%s", base);
          snprintf(job->target_path, sizeof(job->target_path), "%s", dir_path);
          g_free(dir_path);
          gtk_widget_destroy(fc);
          gtk_widget_destroy(dlg);
          start_export_with_busy_popup(job);
          return;
        }
        gtk_widget_destroy(fc);
      }
    }
  }
  gtk_widget_destroy(dlg);
}
