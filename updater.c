#include "updater.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define CURL_BIN "curl.exe"
#else
#define CURL_BIN "curl"
#endif

static const char *GH_API_HOST = "https://api.github.com";
static const char *GH_REPO_PATH =
    "repos/ptagliav/stem_splitter/releases/latest";
static const char *GH_REL_PAGE =
    "https://github.com/ptagliav/stem_splitter/releases";

static GtkWindow *main_parent = NULL;
static GtkLabel *main_status = NULL;

typedef struct {
  bool silent;
  bool update_found;
  char latest_tag[64];
  char html_url[512];
} AppCheckResult;

static int parse_ver_tuple(const char *v, int out[3]) {
  out[0] = out[1] = out[2] = 0;
  if (!v)
    return 0;
  if (*v == 'v' || *v == 'V')
    v++;
  return sscanf(v, "%d.%d.%d", &out[0], &out[1], &out[2]);
}

static bool is_newer_version(const char *remote_tag, const char *local_ver) {
  int r[3], l[3];
  parse_ver_tuple(remote_tag, r);
  parse_ver_tuple(local_ver, l);
  for (int i = 0; i < 3; i++) {
    if (r[i] > l[i])
      return true;
    if (r[i] < l[i])
      return false;
  }
  return false;
}

static void extract_json_str(const char *json, const char *key, char *out,
                             size_t max_len) {
  out[0] = '\0';
  char pat[128];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char *p = strstr(json, pat);
  if (!p)
    return;
  p = strchr(p + strlen(pat), ':');
  if (!p)
    return;
  p = strchr(p, '"');
  if (!p)
    return;
  p++;
  size_t i = 0;
  while (*p && *p != '"' && i + 1 < max_len) {
    out[i++] = *p++;
  }
  out[i] = '\0';
}

static void open_browser_url(const char *url) {
  if (!url || !*url)
    return;
  char cmd[768];
#ifdef _WIN32
  snprintf(cmd, sizeof(cmd), "start \"\" \"%s\"", url);
#elif defined(__APPLE__)
  snprintf(cmd, sizeof(cmd), "open \"%s\" &", url);
#else
  snprintf(cmd, sizeof(cmd), "xdg-open \"%s\" >/dev/null 2>&1 &", url);
#endif
  int r = system(cmd);
  (void)r;
}

static gboolean on_app_check_ui(gpointer data) {
  AppCheckResult *res = (AppCheckResult *)data;
  if (res->update_found) {
    char msg[256];
    snprintf(msg, sizeof(msg), "Nuova versione disponibile: %s (attuale: v%s)",
             res->latest_tag, APP_VERSION);
    if (main_status)
      gtk_label_set_text(main_status, msg);

    GtkWidget *dlg = gtk_message_dialog_new(
        main_parent, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_YES_NO,
        "È disponibile una nuova versione di stem-split!\n\n"
        "Versione installata: v%s\n"
        "Nuova release: %s\n\n"
        "Vuoi aprire la pagina GitHub per scaricare l'aggiornamento?",
        APP_VERSION, res->latest_tag);
    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_YES) {
      open_browser_url(*res->html_url ? res->html_url : GH_REL_PAGE);
    }
    gtk_widget_destroy(dlg);
  } else if (!res->silent) {
    GtkWidget *dlg = gtk_message_dialog_new(
        main_parent, GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
        "stem-split è già aggiornato all'ultima versione (v%s).", APP_VERSION);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
  }
  g_free(res);
  return G_SOURCE_REMOVE;
}

static gpointer app_check_worker(gpointer data) {
  AppCheckResult *res = (AppCheckResult *)data;
  char api_url[512], cmd[768];
  snprintf(api_url, sizeof(api_url), "%s/%s", GH_API_HOST, GH_REPO_PATH);
  snprintf(cmd, sizeof(cmd),
           "%s -sL --connect-timeout 6 -H \"User-Agent: stem-splitter\" \"%s\"",
           CURL_BIN, api_url);

#ifdef _WIN32
  FILE *fp = _popen(cmd, "r");
#else
  FILE *fp = popen(cmd, "r");
#endif
  if (fp) {
    char *buf = calloc(1, 32768);
    if (buf) {
      size_t n = fread(buf, 1, 32767, fp);
      buf[n] = '\0';
      extract_json_str(buf, "tag_name", res->latest_tag,
                       sizeof(res->latest_tag));
      extract_json_str(buf, "html_url", res->html_url, sizeof(res->html_url));
      if (*res->latest_tag && is_newer_version(res->latest_tag, APP_VERSION)) {
        res->update_found = true;
      }
      free(buf);
    }
#ifdef _WIN32
    _pclose(fp);
#else
    pclose(fp);
#endif
  }

  g_idle_add(on_app_check_ui, res);
  return NULL;
}

void updater_init(GtkWindow *parent, GtkLabel *status_lbl) {
  main_parent = parent;
  main_status = status_lbl;
}

void updater_check_app_async(bool silent_if_latest) {
  AppCheckResult *res = g_new0(AppCheckResult, 1);
  res->silent = silent_if_latest;
  g_thread_new("app-updater", app_check_worker, res);
}
