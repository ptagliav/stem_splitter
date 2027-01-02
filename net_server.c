#include "net_server.h"
#include "proc_silent.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define INVALID_SOCK INVALID_SOCKET
#define close_sock closesocket
#define mkdir_p(p) _mkdir(p)
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <sys/socket.h>
#include <unistd.h>
#include <signal.h>
typedef int sock_t;
#define INVALID_SOCK (-1)
#define close_sock close
#define mkdir_p(p) mkdir((p), 0755)
#endif

static uint32_t crc32_calc(FILE *f) {
  uint32_t crc = 0xFFFFFFFFu;
  unsigned char buf[32768];
  size_t n;
  fseek(f, 0, SEEK_SET);
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
    for (size_t i = 0; i < n; i++) {
      crc ^= buf[i];
      for (int k = 0; k < 8; k++)
        crc = (crc >> 1) ^ (0xEDB88320u & (-(int)(crc & 1)));
    }
  }
  fseek(f, 0, SEEK_SET);
  return ~crc;
}

static void write_le16(FILE *f, uint16_t v) {
  unsigned char b[2] = {(unsigned char)(v & 0xFF),
                        (unsigned char)((v >> 8) & 0xFF)};
  fwrite(b, 1, 2, f);
}

static void write_le32(FILE *f, uint32_t v) {
  unsigned char b[4] = {
      (unsigned char)(v & 0xFF), (unsigned char)((v >> 8) & 0xFF),
      (unsigned char)((v >> 16) & 0xFF), (unsigned char)((v >> 24) & 0xFF)};
  fwrite(b, 1, 4, f);
}

/* Crea un archivio ZIP standard (metodo STORE) con tutti i file nella directory
 * out_dir */
static bool create_zip_from_dir(const char *dir_path, const char *zip_path) {
  DIR *d = opendir(dir_path);
  if (!d)
    return false;
  FILE *zf = fopen(zip_path, "wb");
  if (!zf) {
    closedir(d);
    return false;
  }

  typedef struct {
    char name[256];
    uint32_t crc;
    uint32_t size;
    uint32_t offset;
  } ZipEntry;
  ZipEntry entries[32];
  int count = 0;
  struct dirent *ent;

  while ((ent = readdir(d)) != NULL && count < 32) {
    if (ent->d_name[0] == '.')
      continue;
    char full[1400];
    snprintf(full, sizeof(full), "%s/%s", dir_path, ent->d_name);
    struct stat st;
    if (stat(full, &st) != 0 || !S_ISREG(st.st_mode))
      continue;

    FILE *in = fopen(full, "rb");
    if (!in)
      continue;
    uint32_t fsize = (uint32_t)st.st_size;
    uint32_t crc = crc32_calc(in);
    uint32_t off = (uint32_t)ftell(zf);
    uint16_t nlen = (uint16_t)strlen(ent->d_name);

    /* Local file header */
    write_le32(zf, 0x04034b50u);
    write_le16(zf, 20);
    write_le16(zf, 0);
    write_le16(zf, 0); /* STORE */
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le32(zf, crc);
    write_le32(zf, fsize);
    write_le32(zf, fsize);
    write_le16(zf, nlen);
    write_le16(zf, 0);
    fwrite(ent->d_name, 1, nlen, zf);

    unsigned char buf[65536];
    size_t r;
    while ((r = fread(buf, 1, sizeof(buf), in)) > 0)
      fwrite(buf, 1, r, zf);
    fclose(in);

    snprintf(entries[count].name, sizeof(entries[count].name), "%s",
             ent->d_name);
    entries[count].crc = crc;
    entries[count].size = fsize;
    entries[count].offset = off;
    count++;
  }
  closedir(d);

  uint32_t cd_offset = (uint32_t)ftell(zf);
  for (int i = 0; i < count; i++) {
    uint16_t nlen = (uint16_t)strlen(entries[i].name);
    write_le32(zf, 0x02014b50u);
    write_le16(zf, 20);
    write_le16(zf, 20);
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le32(zf, entries[i].crc);
    write_le32(zf, entries[i].size);
    write_le32(zf, entries[i].size);
    write_le16(zf, nlen);
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le16(zf, 0);
    write_le32(zf, 0);
    write_le32(zf, entries[i].offset);
    fwrite(entries[i].name, 1, nlen, zf);
  }
  uint32_t cd_size = (uint32_t)ftell(zf) - cd_offset;

  /* End of central directory */
  write_le32(zf, 0x06054b50u);
  write_le16(zf, 0);
  write_le16(zf, 0);
  write_le16(zf, (uint16_t)count);
  write_le16(zf, (uint16_t)count);
  write_le32(zf, cd_size);
  write_le32(zf, cd_offset);
  write_le16(zf, 0);

  fclose(zf);
  return count > 0;
}

typedef struct {
  char status[32]; /* idle, running, done, error */
  int done;
  int total;
  char error[256];
  char zip_path[1024];
  char in_path[1024];
  bool prefer_6s;
} ServerJobState;

static ServerJobState g_job = {"idle", 0, 0, "", "", "", false};
static volatile bool g_srv_running = false;
static sock_t g_listen_sock = INVALID_SOCK;

#ifdef _WIN32
static CRITICAL_SECTION g_job_cs;
static bool g_cs_init = false;
static void job_lock(void) {
  if (!g_cs_init) {
    InitializeCriticalSection(&g_job_cs);
    g_cs_init = true;
  }
  EnterCriticalSection(&g_job_cs);
}
static void job_unlock(void) { LeaveCriticalSection(&g_job_cs); }
#else
static pthread_mutex_t g_job_mtx = PTHREAD_MUTEX_INITIALIZER;
static void job_lock(void) { pthread_mutex_lock(&g_job_mtx); }
static void job_unlock(void) { pthread_mutex_unlock(&g_job_mtx); }
#endif

static bool file_is_regular(const char *p) {
  struct stat st;
  return (stat(p, &st) == 0 && S_ISREG(st.st_mode));
}

static bool find_onnx_model(bool prefer_6s, char *out_path, size_t max_len) {
  const char *cands_6s[] = {"htdemucs_6s_fp16weights.onnx",
                            "htdemucs_6s.onnx",
                            "htdemucs_fp16weights.onnx",
                            "htdemucs.onnx",
                            "htdemucs_ft.onnx",
                            NULL};
  const char *cands_4s[] = {
      "htdemucs_fp16weights.onnx",    "htdemucs.onnx",    "htdemucs_ft.onnx",
      "htdemucs_6s_fp16weights.onnx", "htdemucs_6s.onnx", NULL};
  const char **cands = prefer_6s ? cands_6s : cands_4s;

  char home_dir[512] = "";
#ifdef _WIN32
  const char *appd = getenv("APPDATA");
  if (appd)
    snprintf(home_dir, sizeof(home_dir), "%s/stem_splitter", appd);
#else
  const char *hm = getenv("HOME");
  if (hm)
    snprintf(home_dir, sizeof(home_dir), "%s/.local/share/stem_splitter/onnx_out", hm);
#endif

  const char *dirs[5] = {"./onnx_out", ".", "./models",
                         home_dir[0] ? home_dir : NULL, NULL};
  for (int d = 0; dirs[d]; d++) {
    for (int c = 0; cands[c]; c++) {
      snprintf(out_path, max_len, "%s/%s", dirs[d], cands[c]);
      if (file_is_regular(out_path))
        return true;
    }
  }
  return false;
}

static void execute_split_worker(void) {
  char in_path[1024];
  bool prefer_6s = false;
  job_lock();
  snprintf(in_path, sizeof(in_path), "%s", g_job.in_path);
  prefer_6s = g_job.prefer_6s;
  snprintf(g_job.status, sizeof(g_job.status), "running");
  g_job.done = 0;
  g_job.total = 1;
  g_job.error[0] = '\0';
  g_job.zip_path[0] = '\0';
  job_unlock();

  char model_path[1024];
  if (!find_onnx_model(prefer_6s, model_path, sizeof(model_path))) {
    job_lock();
    snprintf(g_job.status, sizeof(g_job.status), "error");
    snprintf(g_job.error, sizeof(g_job.error),
             "Nessun modello .onnx trovato sul server!");
    job_unlock();
    remove(in_path);
    return;
  }

#ifdef _WIN32
  const char *tmp_base = getenv("TEMP");
  if (!tmp_base)
    tmp_base = ".";
  const char *bin_name = "stem_splitter.exe";
#else
  const char *tmp_base = "/tmp";
  const char *bin_name = file_is_regular("./stem_splitter") ? "./stem_splitter" : "stem_splitter";
#endif

  char work_dir[512], out_dir[1024], zip_path[1024];
  unsigned int rnd = (unsigned int)rand();
  snprintf(work_dir, sizeof(work_dir), "%s/stemsplit_c_%u", tmp_base, rnd);
  snprintf(out_dir, sizeof(out_dir), "%s/out", work_dir);
  snprintf(zip_path, sizeof(zip_path), "%s/stems.zip", work_dir);
  mkdir_p(work_dir);
  mkdir_p(out_dir);

  char cmd[3200];
  snprintf(cmd, sizeof(cmd), "\"%s\" \"%s\" \"%s\" \"%s\"", bin_name,
           model_path, in_path, out_dir);
  printf("[NetServer] Avvio: %s\n", cmd);

  FILE *pipe = popen(cmd, "r");
  if (!pipe) {
    job_lock();
    snprintf(g_job.status, sizeof(g_job.status), "error");
    snprintf(g_job.error, sizeof(g_job.error),
             "Impossibile avviare stem_splitter");
    job_unlock();
    remove(in_path);
    return;
  }

  char line[256];
  while (fgets(line, sizeof(line), pipe)) {
    int d = 0, t = 0;
    if (sscanf(line, "PROG %d %d", &d, &t) == 2 && t > 0) {
      job_lock();
      g_job.done = d;
      g_job.total = t;
      job_unlock();
    }
  }
  int rc = pclose(pipe);
  remove(in_path);

  if (rc == 0) {
    const char *bp_cands[] = {"./onnx_out/basic_pitch.onnx",
                              "./basic_pitch.onnx", NULL};
    for (int i = 0; bp_cands[i]; i++) {
      FILE *src = fopen(bp_cands[i], "rb");
      if (src) {
        char dst_bp[1200];
        snprintf(dst_bp, sizeof(dst_bp), "%s/basic_pitch.onnx", out_dir);
        FILE *dst = fopen(dst_bp, "wb");
        if (dst) {
          char b[32768];
          size_t n;
          while ((n = fread(b, 1, sizeof(b), src)) > 0)
            fwrite(b, 1, n, dst);
          fclose(dst);
        }
        fclose(src);
        break;
      }
    }
  }
  if (rc != 0 || !create_zip_from_dir(out_dir, zip_path)) {
    job_lock();
    snprintf(g_job.status, sizeof(g_job.status), "error");
    snprintf(g_job.error, sizeof(g_job.error),
             "Errore separazione AI (codice %d)", rc);
    job_unlock();
    return;
  }

  printf("[NetServer] Completato! ZIP pronto: %s\n", zip_path);
  job_lock();
  snprintf(g_job.zip_path, sizeof(g_job.zip_path), "%s", zip_path);
  snprintf(g_job.status, sizeof(g_job.status), "done");
  job_unlock();
}

#ifdef _WIN32
static DWORD WINAPI worker_thread_win(LPVOID p) {
  (void)p;
  execute_split_worker();
  return 0;
}
#else
static void *worker_thread_posix(void *p) {
  (void)p;
  execute_split_worker();
  return NULL;
}
#endif

static int recv_line(sock_t s, char *buf, int max_len) {
  int idx = 0;
  while (idx < max_len - 1) {
    char c;
    int r = (int)recv(s, &c, 1, 0);
    if (r <= 0)
      break;
    buf[idx++] = c;
    if (c == '\n')
      break;
  }
  buf[idx] = '\0';
  return idx;
}

static void handle_client(sock_t client) {
  char line[1024];
  if (recv_line(client, line, sizeof(line)) <= 0) {
    close_sock(client);
    return;
  }

  char method[16] = {0}, path[512] = {0};
  sscanf(line, "%15s %511s", method, path);

  long long content_len = 0;
  bool is_chunked = false;
  while (recv_line(client, line, sizeof(line)) > 0) {
    if (strcmp(line, "\r\n") == 0 || strcmp(line, "\n") == 0)
      break;
    if (strncasecmp(line, "Content-Length:", 15) == 0) {
      content_len = atoll(line + 15);
    } else if (strncasecmp(line, "Transfer-Encoding:", 18) == 0 &&
               strstr(line, "chunked")) {
      is_chunked = true;
    }
  }

  if (strcmp(method, "GET") == 0 && strncmp(path, "/ping", 5) == 0) {
    const char *resp =
        "HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nOK";
    send(client, resp, (int)strlen(resp), 0);
  } else if (strcmp(method, "GET") == 0 && strncmp(path, "/status", 7) == 0) {
    char body[512];
    job_lock();
    snprintf(body, sizeof(body),
             "{\"status\":\"%s\",\"done\":%d,\"total\":%d,\"error\":\"%s\"}",
             g_job.status, g_job.done, g_job.total, g_job.error);
    job_unlock();
    char hdr[256];
    snprintf(
        hdr, sizeof(hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: "
        "%zu\r\nConnection: close\r\n\r\n",
        strlen(body));
    send(client, hdr, (int)strlen(hdr), 0);
    send(client, body, (int)strlen(body), 0);
  } else if (strcmp(method, "GET") == 0 && strncmp(path, "/result", 7) == 0) {
    char zp[1024] = {0};
    job_lock();
    snprintf(zp, sizeof(zp), "%s", g_job.zip_path);
    job_unlock();
    struct stat st;
    FILE *zf = (zp[0] && stat(zp, &st) == 0) ? fopen(zp, "rb") : NULL;
    if (!zf) {
      const char *nf = "HTTP/1.1 404 Not Found\r\nContent-Length: "
                       "0\r\nConnection: close\r\n\r\n";
      send(client, nf, (int)strlen(nf), 0);
    } else {
      char hdr[256];
      snprintf(
          hdr, sizeof(hdr),
          "HTTP/1.1 200 OK\r\nContent-Type: application/zip\r\nContent-Length: "
          "%lld\r\nConnection: close\r\n\r\n",
          (long long)st.st_size);
      send(client, hdr, (int)strlen(hdr), 0);
      char buf[65536];
      size_t n;
      while ((n = fread(buf, 1, sizeof(buf), zf)) > 0)
        send(client, buf, (int)n, 0);
      fclose(zf);
    }
  } else if (strcmp(method, "POST") == 0 && strncmp(path, "/split", 6) == 0) {
    bool prefer_6s = (strstr(path, "stems=6") != NULL);
#ifdef _WIN32
    const char *tmp_base = getenv("TEMP");
    if (!tmp_base)
      tmp_base = ".";
#else
    const char *tmp_base = "/tmp";
#endif
    char in_file[1024];
    snprintf(in_file, sizeof(in_file), "%s/stemsplit_rx_%u.audio", tmp_base,
             (unsigned int)rand());
    FILE *out = fopen(in_file, "wb");
    long long total_rx = 0;

    if (out) {
      char buf[65536];
      if (is_chunked) {
        while (recv_line(client, line, sizeof(line)) > 0) {
          if (line[0] == '\r' || line[0] == '\n')
            continue;
          long chunk_sz = strtol(line, NULL, 16);
          if (chunk_sz <= 0) {
            recv_line(client, line, sizeof(line));
            break;
          }
          long rem = chunk_sz;
          while (rem > 0) {
            int to_read =
                (rem > (long)sizeof(buf)) ? (int)sizeof(buf) : (int)rem;
            int r = (int)recv(client, buf, to_read, 0);
            if (r <= 0)
              break;
            fwrite(buf, 1, (size_t)r, out);
            rem -= r;
            total_rx += r;
          }
          recv_line(client, line, sizeof(line));
        }
      } else {
        long long rem = content_len;
        while (rem > 0) {
          int to_read =
              (rem > (long long)sizeof(buf)) ? (int)sizeof(buf) : (int)rem;
          int r = (int)recv(client, buf, to_read, 0);
          if (r <= 0)
            break;
          fwrite(buf, 1, (size_t)r, out);
          rem -= r;
          total_rx += r;
        }
      }
      fclose(out);
    }

    printf("[NetServer] Ricevuti %lld KB dal tablet\n", total_rx / 1024);
    job_lock();
    snprintf(g_job.in_path, sizeof(g_job.in_path), "%s", in_file);
    g_job.prefer_6s = prefer_6s;
    job_unlock();

#ifdef _WIN32
    HANDLE h = CreateThread(NULL, 0, worker_thread_win, NULL, 0, NULL);
    if (h)
      CloseHandle(h);
#else
    pthread_t th;
    if (pthread_create(&th, NULL, worker_thread_posix, NULL) == 0)
      pthread_detach(th);
#endif
    const char *resp = "HTTP/1.1 200 OK\r\nContent-Length: 7\r\nConnection: "
                       "close\r\n\r\nSTARTED";
    send(client, resp, (int)strlen(resp), 0);
  } else {
    const char *nf = "HTTP/1.1 404 Not Found\r\nContent-Length: "
                     "0\r\nConnection: close\r\n\r\n";
    send(client, nf, (int)strlen(nf), 0);
  }
  close_sock(client);
}

static void server_accept_loop(int port) {
#ifndef _WIN32
  signal(SIGPIPE, SIG_IGN);
#endif
#ifdef _WIN32
  WSADATA wsa;
  WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
  g_listen_sock = socket(AF_INET, SOCK_STREAM, 0);
  if (g_listen_sock == INVALID_SOCK) {
    g_srv_running = false;
    return;
  }

  int opt = 1;
  setsockopt(g_listen_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt,
             sizeof(opt));

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons((uint16_t)port);

  if (bind(g_listen_sock, (struct sockaddr *)&addr, sizeof(addr)) < 0 ||
      listen(g_listen_sock, 8) < 0) {
    close_sock(g_listen_sock);
    g_listen_sock = INVALID_SOCK;
    g_srv_running = false;
    return;
  }

  printf("=== StemSplit C Server attivo sulla porta %d ===\n", port);
  while (g_srv_running) {
    sock_t cl = accept(g_listen_sock, NULL, NULL);
    if (cl != INVALID_SOCK)
      handle_client(cl);
  }
}

#ifdef _WIN32
static DWORD WINAPI srv_bg_win(LPVOID p) {
  server_accept_loop((int)(intptr_t)p);
  return 0;
}
#else
static void *srv_bg_posix(void *p) {
  server_accept_loop((int)(intptr_t)p);
  return NULL;
}
#endif

static sock_t g_udp_sock;
static int g_active_port;
#ifdef _WIN32
static DWORD WINAPI udp_bg_win(LPVOID p);
#else
static void *udp_bg_posix(void *p);
#endif

bool net_server_start(int port) {
  if (g_srv_running)
    return true;
  g_active_port = port;
  g_srv_running = true;
#ifdef _WIN32
  HANDLE hu = CreateThread(NULL, 0, udp_bg_win, NULL, 0, NULL);
  if (hu)
    CloseHandle(hu);
#else
  pthread_t thu;
  if (pthread_create(&thu, NULL, udp_bg_posix, NULL) == 0)
    pthread_detach(thu);
#endif
#ifdef _WIN32
  HANDLE h = CreateThread(NULL, 0, srv_bg_win, (LPVOID)(intptr_t)port, 0, NULL);
  if (h)
    CloseHandle(h);
#else
  pthread_t th;
  if (pthread_create(&th, NULL, srv_bg_posix, (void *)(intptr_t)port) == 0)
    pthread_detach(th);
#endif
  return true;
}

void net_server_stop(void) {
  g_srv_running = false;
  if (g_udp_sock != INVALID_SOCK) {
    close_sock(g_udp_sock);
    g_udp_sock = INVALID_SOCK;
  }
  if (g_listen_sock != INVALID_SOCK) {
    close_sock(g_listen_sock);
    g_listen_sock = INVALID_SOCK;
  }
}

bool net_server_is_running(void) { return g_srv_running; }

int net_server_run_blocking(int port) {
  g_active_port = port;
  g_srv_running = true;
#ifdef _WIN32
  HANDLE hu = CreateThread(NULL, 0, udp_bg_win, NULL, 0, NULL);
  if (hu)
    CloseHandle(hu);
#else
  pthread_t thu;
  if (pthread_create(&thu, NULL, udp_bg_posix, NULL) == 0)
    pthread_detach(thu);
#endif
  server_accept_loop(port);
  return 0;
}

static sock_t g_udp_sock = INVALID_SOCK;
static int g_active_port = 8765;

void net_server_get_local_ip(char *buf, size_t max_len) {
  snprintf(buf, max_len, "127.0.0.1");
#ifdef _WIN32
  WSADATA wsa;
  WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
  sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
  if (s == INVALID_SOCK)
    return;
  struct sockaddr_in dst;
  memset(&dst, 0, sizeof(dst));
  dst.sin_family = AF_INET;
  dst.sin_port = htons(53);
  inet_pton(AF_INET, "8.8.8.8", &dst.sin_addr);
  if (connect(s, (struct sockaddr *)&dst, sizeof(dst)) == 0) {
    struct sockaddr_in local;
    socklen_t len = sizeof(local);
    if (getsockname(s, (struct sockaddr *)&local, &len) == 0) {
      inet_ntop(AF_INET, &local.sin_addr, buf, (socklen_t)max_len);
    }
  }
  close_sock(s);
}

static void udp_discovery_loop(void) {
  g_udp_sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (g_udp_sock == INVALID_SOCK)
    return;
  int opt = 1;
  setsockopt(g_udp_sock, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt,
             sizeof(opt));

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(8766);

  if (bind(g_udp_sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    close_sock(g_udp_sock);
    g_udp_sock = INVALID_SOCK;
    return;
  }

  char msg[128], reply[64];
  while (g_srv_running) {
    struct sockaddr_in sender;
    socklen_t slen = sizeof(sender);
    int n = (int)recvfrom(g_udp_sock, msg, sizeof(msg) - 1, 0,
                          (struct sockaddr *)&sender, &slen);
    if (n <= 0)
      break;
    msg[n] = '\0';
    if (strncmp(msg, "STEMSPLIT_DISCOVER", 18) == 0) {
      snprintf(reply, sizeof(reply), "STEMSPLIT_HERE:%d", g_active_port);
      sendto(g_udp_sock, reply, (int)strlen(reply), 0,
             (struct sockaddr *)&sender, slen);
    }
  }
}

#ifdef _WIN32
static DWORD WINAPI udp_bg_win(LPVOID p) {
  (void)p;
  udp_discovery_loop();
  return 0;
}
#else
static void *udp_bg_posix(void *p) {
  (void)p;
  udp_discovery_loop();
  return NULL;
}
#endif
