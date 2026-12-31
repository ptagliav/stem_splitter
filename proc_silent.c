#include "proc_silent.h"
#ifndef __ANDROID__
#include <glib.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__ANDROID__)

bool proc_run_silent(char *const *argv, char *out_buf, int out_sz,
                     int *out_exit) {
  (void)argv;
  if (out_buf && out_sz > 0)
    out_buf[0] = '\0';
  if (out_exit)
    *out_exit = -1;
  return false;
}

#elif defined(_WIN32)
#include <windows.h>

static void build_win_cmdline(char *const *argv, char *cmd, size_t max_len) {
  size_t pos = 0;
  cmd[0] = '\0';
  for (int i = 0; argv && argv[i]; i++) {
    if (i > 0 && pos + 1 < max_len)
      cmd[pos++] = ' ';
    bool need_quotes = (strchr(argv[i], ' ') != NULL ||
                        strchr(argv[i], '\t') != NULL || argv[i][0] == '\0');
    if (need_quotes && pos + 1 < max_len)
      cmd[pos++] = '"';
    for (const char *p = argv[i]; *p && pos + 2 < max_len; p++) {
      if (*p == '"')
        cmd[pos++] = '\\';
      cmd[pos++] = *p;
    }
    if (need_quotes && pos + 1 < max_len)
      cmd[pos++] = '"';
  }
  cmd[pos] = '\0';
}

bool proc_run_silent(char *const *argv, char *out_buf, int out_sz,
                     int *out_exit) {
  if (out_buf && out_sz > 0)
    out_buf[0] = '\0';
  if (out_exit)
    *out_exit = -1;
  if (!argv || !argv[0])
    return false;

  char cmdline[4096];
  build_win_cmdline(argv, cmdline, sizeof(cmdline));

  SECURITY_ATTRIBUTES sa = {sizeof(SECURITY_ATTRIBUTES), NULL, TRUE};
  HANDLE hRead = NULL, hWrite = NULL;
  HANDLE hNull = CreateFileA("NUL", GENERIC_WRITE, FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

  STARTUPINFOA si;
  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
  si.wShowWindow = SW_HIDE;
  si.hStdError = hNull;

  if (out_buf && out_sz > 1) {
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
      if (hNull != INVALID_HANDLE_VALUE)
        CloseHandle(hNull);
      return false;
    }
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);
    si.hStdOutput = hWrite;
  } else {
    si.hStdOutput = hNull;
  }

  PROCESS_INFORMATION pi;
  ZeroMemory(&pi, sizeof(pi));

  BOOL ok = CreateProcessA(NULL, cmdline, NULL, NULL, TRUE, CREATE_NO_WINDOW,
                           NULL, NULL, &si, &pi);

  if (hWrite)
    CloseHandle(hWrite);
  if (hNull != INVALID_HANDLE_VALUE)
    CloseHandle(hNull);

  if (!ok) {
    if (hRead)
      CloseHandle(hRead);
    return false;
  }

  if (hRead && out_buf && out_sz > 1) {
    int total = 0;
    DWORD bytes_read = 0;
    while (total < out_sz - 1 &&
           ReadFile(hRead, out_buf + total, (DWORD)(out_sz - 1 - total),
                    &bytes_read, NULL) &&
           bytes_read > 0) {
      total += (int)bytes_read;
    }
    out_buf[total] = '\0';
    char discard[512];
    while (ReadFile(hRead, discard, sizeof(discard), &bytes_read, NULL) &&
           bytes_read > 0) {
    }
    CloseHandle(hRead);
  }

  WaitForSingleObject(pi.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  if (out_exit)
    *out_exit = (int)code;

  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  return true;
}

#else

bool proc_run_silent(char *const *argv, char *out_buf, int out_sz,
                     int *out_exit) {
  if (out_buf && out_sz > 0)
    out_buf[0] = '\0';
  if (out_exit)
    *out_exit = -1;
  if (!argv || !argv[0])
    return false;

  gchar *std_out = NULL;
  gint status = -1;
  GSpawnFlags flags = G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL;
  if (!out_buf || out_sz <= 1)
    flags |= G_SPAWN_STDOUT_TO_DEV_NULL;

  bool ok = g_spawn_sync(NULL, (gchar **)argv, NULL, flags, NULL, NULL,
                         (out_buf && out_sz > 1) ? &std_out : NULL, NULL,
                         &status, NULL);
  if (ok) {
    if (out_buf && out_sz > 1 && std_out)
      snprintf(out_buf, (size_t)out_sz, "%s", std_out);
    if (out_exit)
      *out_exit = status;
  }
  g_free(std_out);
  return ok && (status == 0);
}

#endif
